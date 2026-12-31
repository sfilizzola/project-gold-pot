#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"

#define NET_FIGURE_TEST(Class, Name) ORDER_TEST(Class, "Characters." Name)

NET_FIGURE_TEST(FHidingLocalTest, "HidingIsNotReplicated")
bool FHidingLocalTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1"));
    if (!TestTrue(TEXT("enemy"), EnemiesIn(Skirmish).Num() > 0)) { return false; }
    ASkirmishCharacter* Enemy = EnemiesIn(Skirmish)[0];
    Enemy->SetSeen(false);
    TestFalse(TEXT("not drawn here"), Enemy->IsDrawn());
    TestFalse(TEXT("the replicated hidden flag stays off"), Enemy->IsHidden());
    Enemy->SetSeen(true);
    TestTrue(TEXT("drawn once seen"), Enemy->IsDrawn());
    return true;
}

NET_FIGURE_TEST(FRelevancyTest, "RelevantOnlyToWhoMaySee")
bool FRelevancyTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1"));
    if (!TestTrue(TEXT("enemy"), EnemiesIn(Skirmish).Num() > 0)) { return false; }
    ASkirmishCharacter* Enemy = EnemiesIn(Skirmish)[0];
    ASkirmishController* Side0 = Skirmish.Controller;
    ASkirmishController* Side1 = Skirmish.World->SpawnActor<ASkirmishController>();
    Side1->SetViewSide(1);
    Enemy->SetSeen(false);
    TestFalse(TEXT("side 0 does not get it"), Enemy->IsNetRelevantFor(Side0, Side0, FVector::ZeroVector));
    TestTrue(TEXT("its own side does, however far"), Enemy->IsNetRelevantFor(Side1, Side1, FVector(1.e7)));
    Enemy->SetSeen(true);
    TestTrue(TEXT("side 0 once seen"), Enemy->IsNetRelevantFor(Side0, Side0, FVector::ZeroVector));
    return true;
}

NET_FIGURE_TEST(FFigureNetDataTest, "FiguresCarryWhatAGuestNeeds")
bool FFigureNetDataTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishRosterComponent* Roster = Skirmish.Controller->GetMatch()->GetCommands()->GetRoster();
    TSet<int32> Indices;
    for (const ASkirmishCharacter* Member : Roster->GetMembers(0))
    {
        Indices.Add(Member->GetSpawnIndex());
        TestEqual(TEXT("health"), Member->GroupHealth, Roster->GetHealth(0));
        TestEqual(TEXT("max health"), Member->GroupMaxHealth, Roster->GetMaxHealth(0));
    }
    TestEqual(TEXT("an index each"), Indices.Num(), Roster->GetMembers(0).Num());
    Roster->DamageGroup(0, 1);
    TestEqual(TEXT("health after a blow"), Roster->GetAnchor(0)->GroupHealth, Roster->GetMaxHealth(0) - 1);

    for (const TCHAR* Name : { TEXT("Side"), TEXT("Slot"), TEXT("GroupId"), TEXT("NetArmy"), TEXT("UnitId"), TEXT("SpawnIndex"), TEXT("GroupHealth"), TEXT("GroupMaxHealth"), TEXT("Help") })
    {
        const FProperty* Property = ASkirmishCharacter::StaticClass()->FindPropertyByName(Name);
        TestTrue(FString::Printf(TEXT("%s replicates"), Name), Property && Property->HasAnyPropertyFlags(CPF_Net));
    }
    const FProperty* Cap = USkirmishMoveComponent::StaticClass()->FindPropertyByName(TEXT("GroupSpeedCap"));
    TestTrue(TEXT("speed cap replicates"), Cap && Cap->HasAnyPropertyFlags(CPF_Net) && Roster->GetAnchor(0)->GetMover()->GetIsReplicated());
    const UFunction* Strikes = ASkirmishCharacter::StaticClass()->FindFunctionByName(TEXT("MulticastStrikes"));
    TestTrue(TEXT("strikes are sent, and may be lost"), Strikes && Strikes->HasAnyFunctionFlags(FUNC_NetMulticast) && !Strikes->HasAnyFunctionFlags(FUNC_NetReliable));
    return true;
}

// The engine keeps sending an actor on an open channel for a while without asking whether it is still relevant.
NET_FIGURE_TEST(FLostFigureTest, "LostFigureStopsAtOnce")
bool FLostFigureTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1"));
    if (!TestTrue(TEXT("enemy"), EnemiesIn(Skirmish).Num() > 0)) { return false; }
    ASkirmishCharacter* Enemy = EnemiesIn(Skirmish)[0];
    UClass* DriverClass = LoadClass<UNetDriver>(nullptr, TEXT("/Script/OnlineSubsystemUtils.IpNetDriver"));
    if (!TestNotNull(TEXT("driver class"), DriverClass)) { return false; }
    UNetDriver* Driver = NewObject<UNetDriver>(GetTransientPackage(), DriverClass);
    Driver->NetDriverName = NAME_GameNetDriver;
    Driver->SetWorld(Skirmish.World);
    FURL Url;
    Url.Port = 0;   // any free one
    FString Error;
    if (!TestTrue(TEXT("listens"), Driver->InitListen(Skirmish.World, Url, false, Error))) { return false; }
    Skirmish.World->SetNetDriver(Driver);
    ASkirmishController* Side1 = Skirmish.World->SpawnActor<ASkirmishController>();
    Side1->SetViewSide(1);
    const auto Connect = [&](APlayerController* Player)
    {
        UNetConnection* Connection = NewObject<UNetConnection>(GetTransientPackage(), USimulatedClientNetConnection::StaticClass());
        Connection->InitConnection(Driver, USOCK_Open, Url);
        Connection->InitSendBuffer();
        Driver->AddClientConnection(Connection);
        Connection->PlayerController = Player;
        UActorChannel* Channel = static_cast<UActorChannel*>(Connection->CreateChannelByName(NAME_Actor, EChannelCreateFlags::OpenedLocally));
        Channel->SetChannelActor(Enemy, ESetChannelActorFlags::None);
        return Connection;
    };
    UNetConnection* Foe = Connect(Skirmish.Controller);
    UNetConnection* Own = Connect(Side1);
    TestNotNull(TEXT("being sent to the other side"), Foe->FindActorChannelRef(Enemy));
    Enemy->SetSeen(true);
    TestNotNull(TEXT("still, while seen"), Foe->FindActorChannelRef(Enemy));
    Enemy->SetSeen(false);
    TestNull(TEXT("cut off the moment it is lost"), Foe->FindActorChannelRef(Enemy));
    TestNotNull(TEXT("its own side keeps it"), Own->FindActorChannelRef(Enemy));
    Skirmish.World->SetNetDriver(nullptr);
    Driver->Shutdown();
    Driver->SetWorld(nullptr);
    return true;
}

NET_FIGURE_TEST(FClientStrikesTest, "ClientCopyPlaysStrikes")
bool FClientStrikesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Target = Skirmish.World->SpawnActor<ASkirmishCharacter>(FVector(150, 900, 98), FRotator::ZeroRotator);
    ASkirmishCharacter* Copy = Skirmish.World->SpawnActor<ASkirmishCharacter>(FVector(0, 900, 98), FRotator::ZeroRotator);
    Copy->SetRole(ROLE_SimulatedProxy);
    Copy->MulticastStrikes(nullptr, true, 0.f);
    TestEqual(TEXT("swings at one it does not have"), Copy->GetAnimName(), FString(TEXT("Melee")));
    TestNull(TEXT("but attacks nobody"), Copy->GetAttack()->GetAttackedEnemy());
    Copy->MulticastStrikes(Target, true, 0.f);
    TestTrue(TEXT("notes whom it struck"), Copy->GetAttack()->GetAttackedEnemy() == Target);
    return true;
}

// A guest's copy: what replication would have filled in, on a machine with no generated map yet.
NET_FIGURE_TEST(FClientCopyTest, "ClientCopyOnlyDraws")
bool FClientCopyTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Copy = Skirmish.World->SpawnActorDeferred<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), FTransform(FVector(0, 900, 98)),
        nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    Copy->SetRole(ROLE_SimulatedProxy);
    Copy->SetNetIdentity(ESkirmishArmy::OrcsAndGoblins, 0);
    const FNameProperty* UnitId = FindFProperty<FNameProperty>(ASkirmishCharacter::StaticClass(), TEXT("UnitId"));
    if (!TestNotNull(TEXT("unit id"), UnitId)) { return false; }
    UnitId->SetPropertyValue_InContainer(Copy, TEXT("Guards"));
    Copy->FinishSpawning(FTransform(FVector(0, 900, 98)));
    TestEqual(TEXT("took its Unit type"), Copy->GetUnit().Id, FName(TEXT("Guards")));
    TestEqual(TEXT("and its speed"), Copy->GetMover()->GetSpeed(), 300.f);

    // Help from a nearby rule arrives later, as the engine brings it.
    FArmySpecialRule Rule;
    Rule.Effect = EArmyRuleEffect::Speed;
    Rule.Amount = 50;
    Rule.NearbyMetres = 10;
    GetMutableDefault<UArmyRulesSettings>()->Rules.SpecialRules = { Rule };
    FProperty* Help = ASkirmishCharacter::StaticClass()->FindPropertyByName(TEXT("Help"));
    if (!TestTrue(TEXT("help calls back"), Help && !Help->RepNotifyFunc.IsNone())) { return false; }
    *Help->ContainerPtrToValuePtr<uint64>(Copy) = 1;
    Copy->ProcessEvent(Copy->FindFunctionChecked(Help->RepNotifyFunc), nullptr);
    TestEqual(TEXT("helped: the host's speed"), Copy->GetMover()->GetSpeed(), 450.f);

    Copy->GetMover()->SetMoveOrder(FVector(1000, 900, 98));
    Copy->Tick(1.f / 60.f);
    TestTrue(TEXT("walks no order of its own"), Copy->GetPendingMovementInputVector().IsZero());
    TestTrue(TEXT("idle on its feet"), Copy->GetGait() == ESkirmishGait::Idle);
    Copy->SetIsCrouched(true);
    TestTrue(TEXT("guarding when the host crouched it"), Copy->GetGait() == ESkirmishGait::Guard);
    return true;
}

NET_FIGURE_TEST(FSteamDriverConfigTest, "SteamDriverIsSetUpLikeIp")
bool FSteamDriverConfigTest::RunTest(const FString&)
{
    for (const TCHAR* Path : { TEXT("/Script/OnlineSubsystemUtils.IpNetDriver"), TEXT("/Script/SteamSockets.SteamSocketsNetDriver") })
    {
        UClass* DriverClass = LoadClass<UNetDriver>(nullptr, Path);
        if (!TestNotNull(Path, DriverClass)) { return false; }
        const UNetDriver* Default = DriverClass->GetDefaultObject<UNetDriver>();
        TestEqual(FString::Printf(TEXT("%s RelevantTimeout"), Path), Default->RelevantTimeout, 0.2f);
        TestEqual(FString::Printf(TEXT("%s ConnectionTimeout"), Path), Default->ConnectionTimeout, 10.f);
    }
    return true;
}

#endif
