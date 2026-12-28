#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Characters/SkirmishRosterComponent.h"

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

    for (const TCHAR* Name : { TEXT("Side"), TEXT("Slot"), TEXT("GroupId"), TEXT("NetArmy"), TEXT("UnitId"), TEXT("SpawnIndex"), TEXT("GroupHealth"), TEXT("GroupMaxHealth") })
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
    TestEqual(TEXT("and its speed"), Copy->GetMover()->GetSpeed(), static_cast<float>(ArmySpeedCm(TestUnit(TEXT("Guards")).Stats, UArmyRulesSettings::GetRules().Field)));

    Copy->GetMover()->SetMoveOrder(FVector(1000, 900, 98));
    Copy->Tick(1.f / 60.f);
    TestTrue(TEXT("walks no order of its own"), Copy->GetPendingMovementInputVector().IsZero());
    TestTrue(TEXT("idle on its feet"), Copy->GetGait() == ESkirmishGait::Idle);
    Copy->SetIsCrouched(true);
    TestTrue(TEXT("guarding when the host crouched it"), Copy->GetGait() == ESkirmishGait::Guard);
    return true;
}

#endif
