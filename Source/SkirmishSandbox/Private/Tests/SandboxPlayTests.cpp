#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
#include "SandboxEnemy.h"
#include "SandboxArena.h"
#include "SandboxProjectile.h"
#include "SkirmishTeamSettings.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "SandboxGameMode.h"
#include "SkirmishFormation.h"
#include "SkirmishTeam.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"

namespace
{
    FVector2D XY(const FVector& V) { return FVector2D(V.X, V.Y); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSpawnTest, "SkirmishSandbox.Spawn.FourDummiesInsideArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxSpawnTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);

    const auto& Squad = Sandbox.Controller->GetSquad();
    TestEqual(TEXT("dummy count"), Squad.Num(), 4);
    const float HalfArenaCm = ASandboxGameMode::ArenaSizeMeters * 100.f / 2.f;
    for (const ASandboxDummy* Dummy : Squad)
    {
        const FVector Location = Dummy->GetActorLocation();
        TestTrue(FString::Printf(TEXT("slot %d inside arena"), Dummy->GetSlot()),
            FMath::Abs(Location.X) < HalfArenaCm && FMath::Abs(Location.Y) < HalfArenaCm);
    }

    // The arena's light keeps its component names, which the actor placed in the level is saved under.
    const TActorIterator<ASandboxArena> Arena(Sandbox.World);
    if (!TestTrue(TEXT("an arena exists"), static_cast<bool>(Arena))) { return false; }
    TArray<UActorComponent*> Components;
    Arena->GetComponents(Components);
    for (const TCHAR* Name : { TEXT("Sun"), TEXT("Atmosphere"), TEXT("Sky") })
    {
        TestTrue(Name, Components.ContainsByPredicate([Name](const UActorComponent* Component) { return Component->GetName() == Name; }));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSwitchTest, "SkirmishSandbox.Switch.SelectByIndexAndCycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxSwitchTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(5);

    const auto& Squad = Sandbox.Controller->GetSquad();
    for (int32 Slot : {1, 3, 2, 0})
    {
        Sandbox.Controller->SelectSlot(Slot);
        TestEqual(FString::Printf(TEXT("active slot after SelectSlot(%d)"), Slot), Sandbox.Controller->GetActiveSlot(), Slot);
        TestTrue(FString::Printf(TEXT("possessed pawn is slot %d"), Slot), Sandbox.Controller->GetPawn() == Squad[Slot]);
    }
    // Cycling from slot 0 visits 1, 2, 3 and wraps to 0.
    for (int32 Expected : {1, 2, 3, 0})
    {
        Sandbox.Controller->SelectNext();
        TestEqual(FString::Printf(TEXT("active slot after SelectNext toward %d"), Expected), Sandbox.Controller->GetActiveSlot(), Expected);
        TestTrue(TEXT("possessed pawn follows the cycle"), Sandbox.Controller->GetPawn() == Squad[Expected]);
    }
    // Cycling backwards from slot 0 wraps to the last group, then walks down.
    for (int32 Expected : {3, 2, 1, 0})
    {
        Sandbox.Controller->SelectPrevious();
        TestEqual(FString::Printf(TEXT("active slot after SelectPrevious toward %d"), Expected), Sandbox.Controller->GetActiveSlot(), Expected);
        TestTrue(TEXT("possessed pawn follows the backwards cycle"), Sandbox.Controller->GetPawn() == Squad[Expected]);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMoveTest, "SkirmishSandbox.Move.OnlyPossessedMoves",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxMoveTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);

    const auto& Squad = Sandbox.Controller->GetSquad();
    TArray<FVector2D> Start;
    for (const ASandboxDummy* Dummy : Squad) { Start.Add(XY(Dummy->GetActorLocation())); }

    APawn* Possessed = Sandbox.Controller->GetPawn();
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Possessed->AddMovementInput(FVector::ForwardVector, 1.f);
        Sandbox.Tick(1);
    }

    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        const float Moved = FVector2D::Distance(Start[Slot], XY(Squad[Slot]->GetActorLocation()));
        if (Squad[Slot] == Possessed) { TestTrue(TEXT("possessed dummy moved more than 10 cm"), Moved > 10.f); }
        else { TestTrue(FString::Printf(TEXT("slot %d stayed put"), Slot), Moved < 0.1f); }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFollowTest, "SkirmishSandbox.Follow.FollowersTrackTheActiveDummy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxFollowTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();
    APawn* Leader = Sandbox.Controller->GetPawn();

    // Followers need the leader to be moving away from them, so walk it along -X for two seconds.
    Sandbox.Controller->GetSquad()[0]->SetCommander(true);   // F follows the Commander, which this squad lacks
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->FollowCommander();
    TestTrue(TEXT("follow is on"), Sandbox.Controller->IsFollowing());
    TArray<float> StartDistance;
    for (const ASandboxDummy* Dummy : Squad) { StartDistance.Add(FVector2D::Distance(XY(Dummy->GetActorLocation()), XY(Leader->GetActorLocation()))); }
    for (int32 Frame = 0; Frame < 120; ++Frame)
    {
        Leader->AddMovementInput(-FVector::ForwardVector, 1.f);
        Sandbox.Tick(1);
    }
    // Let the followers catch up once the leader stops.
    Sandbox.Tick(240);
    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        if (Squad[Slot] == Leader) { continue; }
        const float Now = FVector2D::Distance(XY(Squad[Slot]->GetActorLocation()), XY(Leader->GetActorLocation()));
        TestTrue(FString::Printf(TEXT("slot %d is following"), Slot), Squad[Slot]->IsFollowing());
        TestTrue(FString::Printf(TEXT("slot %d ended within 450 cm of the leader (was %.0f, now %.0f)"), Slot, StartDistance[Slot], Now), Now < 450.f);
    }

    // F never stops a follower; X does.
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->StopSelected();
    for (const ASandboxDummy* Dummy : Squad) { TestFalse(TEXT("nobody follows after stopping"), Dummy->IsFollowing()); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxJumpCrouchTest, "SkirmishSandbox.Move.JumpAndCrouch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxJumpCrouchTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(60);   // settle onto the floor
    ACharacter* Body = Cast<ACharacter>(Sandbox.Controller->GetPawn());
    if (!TestNotNull(TEXT("possessed character"), Body)) { return false; }

    const float StandingHalfHeight = Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    const float RestZ = Body->GetActorLocation().Z;
    Sandbox.Controller->StartJump();
    float PeakZ = RestZ;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Sandbox.Tick(1);
        PeakZ = FMath::Max(PeakZ, Body->GetActorLocation().Z);
        Sandbox.Controller->StopJump();
    }
    TestTrue(FString::Printf(TEXT("jump rose more than 50 cm (peak %.0f above rest)"), PeakZ - RestZ), PeakZ - RestZ > 50.f);
    Sandbox.Tick(90);
    TestTrue(TEXT("landed again"), FMath::Abs(Body->GetActorLocation().Z - RestZ) < 5.f);

    Sandbox.Controller->StartCrouch();
    Sandbox.Tick(10);
    TestTrue(TEXT("is crouched"), Body->bIsCrouched);
    TestTrue(TEXT("capsule shrank"), Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() < StandingHalfHeight - 20.f);
    Sandbox.Controller->StopCrouch();
    Sandbox.Tick(10);
    TestFalse(TEXT("stood up again"), Body->bIsCrouched);
    TestTrue(TEXT("capsule restored"), FMath::IsNearlyEqual(Body->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), StandingHalfHeight, 1.f));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxStanceTest, "SkirmishSandbox.Stance.GroupOrdersAndPosture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxStanceTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();

    const auto Kind = [&Sandbox](int32 Slot) { return Sandbox.Controller->GetCommands()->GetOrder(Slot).Kind; };
    const FVector Far(1500.f, 0.f, 0.f);
    Squad[0]->SetCommander(true);   // F follows the Commander, which this squad lacks

    // With nothing selected an order reaches nobody, and says so; the controlled group takes none either way.
    TestEqual(TEXT("nobody is sent"), Sandbox.Controller->OrderMoveTo(Far, 0.f, EGroupOrder::AttackMove), 0);
    TestFalse(TEXT("and it says why"), Sandbox.Controller->GetNotice().IsEmpty());
    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot) { TestTrue(TEXT("still defending"), Kind(Slot) == EGroupOrder::Defend); }
    Sandbox.Controller->SelectSlot(1);
    Sandbox.Tick(10);
    TestTrue(TEXT("unit 1 defends once let go"), Kind(0) == EGroupOrder::Defend);
    TestTrue(TEXT("a released defender crouches"), Squad[0]->bIsCrouched);
    Sandbox.Controller->SelectSlot(0);
    Sandbox.Tick(10);

    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->StopSelected();
    Sandbox.Tick(10);
    for (int32 Slot = 0; Slot < Squad.Num(); ++Slot)
    {
        if (Squad[Slot] == Sandbox.Controller->GetPawn())
        {
            TestFalse(TEXT("the controlled dummy is not crouched"), Squad[Slot]->bIsCrouched);
        }
        else
        {
            TestTrue(FString::Printf(TEXT("slot %d is defending"), Slot), Kind(Slot) == EGroupOrder::Defend);
            TestTrue(FString::Printf(TEXT("slot %d crouches while defending"), Slot), Squad[Slot]->bIsCrouched);
        }
    }

    // Take slot 1 out of the selection: an attack order must not reach it.
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->ToggleCommandGroup(1);
    TestEqual(TEXT("two are sent"), Sandbox.Controller->OrderMoveTo(Far, 0.f, EGroupOrder::AttackMove), 2);
    TestTrue(TEXT("the controlled dummy keeps its own order"), Kind(0) == EGroupOrder::Defend);
    TestTrue(TEXT("slot 1 kept Defend"), Kind(1) == EGroupOrder::Defend);
    TestTrue(TEXT("slot 2 now attacks"), Kind(2) == EGroupOrder::AttackMove);
    Sandbox.Tick(10);
    TestFalse(TEXT("an attacking dummy stands up"), Squad[2]->bIsCrouched);

    // Select only slot 2 (Shift+3 style): a later order reaches it and nobody else.
    Sandbox.Controller->SelectSlot(0);
    TestTrue(TEXT("pressing your own group keeps the selection"), Sandbox.Controller->IsInCommandGroup(2));
    Sandbox.Controller->SelectSlot(1);
    Sandbox.Controller->SelectSlot(0);
    TestFalse(TEXT("switching group clears the selection"), Sandbox.Controller->IsInCommandGroup(2));
    Sandbox.Controller->ToggleCommandGroup(2);
    Sandbox.Controller->StopSelected();
    TestTrue(TEXT("the selected unit obeys"), Kind(2) == EGroupOrder::Defend);
    TestTrue(TEXT("an unselected unit keeps its order"), Kind(3) == EGroupOrder::AttackMove);

    // Switching to a defending dummy stands it up; the previously controlled one defends.
    Sandbox.Controller->SelectSlot(1);
    Sandbox.Tick(10);
    TestFalse(TEXT("the newly controlled dummy stands"), Squad[1]->bIsCrouched);
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->FollowCommander();
    TestTrue(TEXT("follow turns on for the group"), Sandbox.Controller->IsFollowing());
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->StopSelected();
    TestFalse(TEXT("follow turns off again"), Sandbox.Controller->IsFollowing());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxMoveOrderTest, "SkirmishSandbox.Orders.MoveToPoint",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxMoveOrderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    const auto& Squad = Sandbox.Controller->GetSquad();
    const ASandboxDummy* Active = Cast<ASandboxDummy>(Sandbox.Controller->GetPawn());
    const FVector ActiveStart = Active->GetActorLocation();

    TestEqual(TEXT("with nothing selected a move order reaches nobody"), Sandbox.Controller->OrderMoveTo(FVector(-800.f, 0.f, 0.f)), 0);
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Controller->StopSelected();   // defenders crouch; a move order must stand them up
    Sandbox.Controller->SelectAllForCommand();
    Sandbox.Tick(10);
    const FVector Goal(-800.f, 0.f, 0.f);
    TestEqual(TEXT("three dummies got the order"), Sandbox.Controller->OrderMoveTo(Goal), 3);
    for (const ASandboxDummy* Dummy : Squad) { TestEqual(TEXT("only the three AI dummies have orders"), Dummy->HasMoveOrder(), Dummy != Active); }
    Sandbox.Tick(480);   // 8 s at 450 cm/s covers any spawn point in the arena
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (Dummy == Active) { continue; }
        const float Left = FVector2D::Distance(XY(Dummy->GetActorLocation()), XY(Goal));
        TestFalse(FString::Printf(TEXT("slot %d finished its order"), Dummy->GetSlot()), Dummy->HasMoveOrder());
        // Three lone bodies stand abreast, about 185 cm apart.
        TestTrue(FString::Printf(TEXT("slot %d is within 260 cm of the goal (%.0f)"), Dummy->GetSlot(), Left), Left < 260.f);
        TestTrue(FString::Printf(TEXT("slot %d crouches again after arriving (Defend)"), Dummy->GetSlot()), Dummy->bIsCrouched);
    }
    TestTrue(TEXT("the controlled dummy did not move"), FVector::Dist2D(ActiveStart, Active->GetActorLocation()) < 1.f);

    // A Defend order cancels a walk in progress.
    Sandbox.Controller->OrderMoveTo(FVector(800.f, 0.f, 0.f));
    Sandbox.Controller->StopSelected();
    TestEqual(TEXT("X cleared the selection"), Sandbox.Controller->GetRecipients().Num(), 0);
    for (const ASandboxDummy* Dummy : Squad) { TestFalse(TEXT("defend order cleared the move order"), Dummy->HasMoveOrder()); }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBerserkerTest, "SkirmishSandbox.Team.DwarfSmallGroup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxBerserkerTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->SetArmy(ESandboxArmy::Dwarves);
    C->EnterTeamBuilder();
    for (int32 i = 0; i < 2; ++i) { TestTrue(TEXT("add small group"), C->BuilderAdd(ESkirmishSelectionType::SmallGroup)); }
    TestEqual(TEXT("builder counts the commander and six dwarves"), C->GetTeam().TotalCharacters(C->GetTeamRules()), 7);
    Sandbox.GameMode->SetNextSeed(5);
    if (!TestTrue(TEXT("start"), C->BuilderStart())) { return false; }
    Sandbox.Tick(30);
    TestEqual(TEXT("one command slot per selection"), C->GetGroupCount(), 3);
    TestFalse(TEXT("commander unchanged"), C->GetGroupAnchor(0)->IsA<ASandboxBerserker>());
    for (int32 Group : {1, 2})
    {
        const auto Members = C->GetGroupMembers(Group);
        if (!TestEqual(TEXT("three members"), Members.Num(), 3)) { return false; }
        for (const ASandboxDummy* Unit : Members)
        {
            const USkeletalMeshComponent* Body = Unit->GetMesh();
            TestTrue(TEXT("berserker mesh"), Body->GetSkeletalMeshAsset() && Body->GetSkeletalMeshAsset()->GetName() == TEXT("SK_Berserker"));
            TestTrue(TEXT("animation blueprint"), Body->GetAnimInstance() && Body->GetAnimInstance()->GetClass()->GetName() == TEXT("ABP_Berserker_C"));
            TestTrue(TEXT("native size"), Body->GetComponentScale().Equals(FVector::OneVector));
            TestEqual(TEXT("standing half height"), Unit->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Unit->bIsCrouched ? 66.f : 75.f);
            TestEqual(TEXT("feet at capsule bottom"), Body->GetRelativeLocation().Z, -double(Unit->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), 0.1);
        }
    }
    C->ReturnToTeamBuilder();
    C->SetArmy(ESandboxArmy::OrcsAndGoblins);
    if (!TestTrue(TEXT("switch armies and restart"), C->BuilderStart())) { return false; }
    TestEqual(TEXT("orc groups still have four members"), C->GetGroupMembers(1).Num(), 4);
    TestEqual(TEXT("orc scale"), C->GetGroupAnchor(1)->GetBodyScale(), 0.5f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTeamSpawnTest, "SkirmishSandbox.Team.SpawnsSizedDummiesWithRealStats",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxTeamSpawnTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }

    Sandbox.Controller->SetArmy(ESandboxArmy::Elves); // The four-member Stickman formation.
    FSkirmishTeam Team;
    if (!TestTrue(TEXT("team parses"), FSkirmishTeam::Parse(TEXT("S1,M1,L1"), FSkirmishRules(), Team))) { return false; }
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
    Sandbox.Tick(60);   // settle onto the floor

    const auto& Squad = Sandbox.Controller->GetSquad();
    if (!TestEqual(TEXT("the old squad was replaced by the team (4 + 3 + 1 characters)"), Squad.Num(), 8)) { return false; }
    int32 DummyCount = 0;
    for (TActorIterator<ASandboxDummy> It(Sandbox.World); It; ++It) { ++DummyCount; }
    TestEqual(TEXT("no leftover dummies in the world"), DummyCount, 8);

    const FSkirmishRules Rules;
    const ESkirmishSize Expected[] = { ESkirmishSize::Small, ESkirmishSize::Small, ESkirmishSize::Small, ESkirmishSize::Small, ESkirmishSize::Medium, ESkirmishSize::Medium, ESkirmishSize::Medium, ESkirmishSize::Large };
    const FSkirmishCharacterStats* ExpectedStats[] = { &Rules.SmallGroup.Stats, &Rules.SmallGroup.Stats, &Rules.SmallGroup.Stats, &Rules.SmallGroup.Stats,
        &Rules.MediumGroup.Stats, &Rules.MediumGroup.Stats, &Rules.MediumGroup.Stats, &Rules.LargeUnit.Stats };
    const float Scales[] = { 0.5f, 0.5f, 0.5f, 0.5f, 1.f, 1.f, 1.f, 1.5f };
    for (int32 i = 0; i < 8; ++i)
    {
        const ASandboxDummy* Dummy = Squad[i];
        const FSkirmishCharacterStats& Stats = *ExpectedStats[i];
        TestTrue(FString::Printf(TEXT("slot %d size"), i), Dummy->GetSize() == Expected[i]);
        TestEqual(FString::Printf(TEXT("slot %d body scale"), i), float(Dummy->GetActorScale3D().X), Scales[i]);
        TestEqual(FString::Printf(TEXT("slot %d capsule height follows scale"), i),
            Dummy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), (Dummy->bIsCrouched ? 60.f : 96.f) * Scales[i], 1.f);
        TestEqual(FString::Printf(TEXT("slot %d hit points"), i), Dummy->GetHitPoints(), Stats.HitPoints);
        TestEqual(FString::Printf(TEXT("slot %d defense"), i), Dummy->GetStats().Defense, Stats.Defense);
        TestEqual(FString::Printf(TEXT("slot %d melee"), i), Dummy->GetStats().MeleeAttack, Stats.MeleeAttack);
        TestEqual(FString::Printf(TEXT("slot %d ranged"), i), Dummy->GetStats().RangedAttack, Stats.RangedAttack);
        TestEqual(FString::Printf(TEXT("slot %d walk speed setting"), i), Dummy->GetCharacterMovement()->MaxWalkSpeed, Stats.SpeedCmPerSecond);
        TestTrue(FString::Printf(TEXT("slot %d stands on the floor"), i), Dummy->GetActorLocation().Z < 96.f * Scales[i] + 15.f);
    }

    // Real speed: walk each size flat out and measure how fast it actually goes.
    for (int32 Slot : {0, 4, 7})
    {
        Sandbox.Controller->SelectSlot(Slot);
        ASandboxDummy* Walker = Squad[Slot];
        for (int32 Frame = 0; Frame < 90; ++Frame)
        {
            Walker->AddMovementInput(FVector::ForwardVector, 1.f);
            Sandbox.Tick(1);
        }
        const float Measured = Walker->GetVelocity().Size2D();
        const float Wanted = Walker->GetStats().SpeedCmPerSecond;
        TestTrue(FString::Printf(TEXT("%s walks at its stat speed (wanted %.0f cm/s, measured %.0f)"), LexToString(Walker->GetSize()), Wanted, Measured),
            FMath::Abs(Measured - Wanted) < Wanted * 0.05f);
        Sandbox.Tick(30);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBuilderFlowTest, "SkirmishSandbox.Team.BuilderFlowAndBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxBuilderFlowTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* Controller = Sandbox.Controller;

    // The test world spawned the default sandbox squad (four independent Mediums, no team). A new army opens with its Commander.
    Controller->EnterTeamBuilder();
    TestEqual(TEXT("the builder opens with one selection"), Controller->GetTeam().Num(), 1);
    TestTrue(TEXT("and it is the Commander"), Controller->GetTeam().HasExactlyOneCommander());
    TestTrue(TEXT("builder is open"), Controller->IsInTeamBuilder());
    TestEqual(TEXT("no squad while building"), Controller->GetSquad().Num(), 0);
    TestTrue(TEXT("nobody is possessed"), Controller->GetPawn() == nullptr);
    int32 DummyCount = 0;
    for (TActorIterator<ASandboxDummy> It(Sandbox.World); It; ++It) { ++DummyCount; }
    TestEqual(TEXT("no dummies in the arena while building"), DummyCount, 0);
    TestTrue(TEXT("the default Commander can be removed"), Controller->BuilderRemove(ESkirmishSelectionType::Commander));
    TestFalse(TEXT("an empty team cannot start"), Controller->BuilderStart());
    TestTrue(TEXT("still in the builder"), Controller->IsInTeamBuilder());

    TestTrue(TEXT("commander fits"), Controller->BuilderAdd(ESkirmishSelectionType::Commander));
    TestFalse(TEXT("a second commander is refused"), Controller->BuilderAdd(ESkirmishSelectionType::Commander));
    for (int32 i = 0; i < 5; ++i) { TestTrue(TEXT("large unit fits"), Controller->BuilderAdd(ESkirmishSelectionType::LargeUnit)); }
    TestTrue(TEXT("remove one large unit"), Controller->BuilderRemove(ESkirmishSelectionType::LargeUnit));
    TestTrue(TEXT("a small and a medium group fit"), Controller->BuilderAdd(ESkirmishSelectionType::SmallGroup)
        && Controller->BuilderAdd(ESkirmishSelectionType::MediumGroup));
    TestEqual(TEXT("seven selections"), Controller->GetTeam().Num(), 7);
    TestTrue(TEXT("one more fits"), Controller->BuilderAdd(ESkirmishSelectionType::LargeUnit));
    TestFalse(TEXT("a ninth selection is refused"), Controller->BuilderAdd(ESkirmishSelectionType::LargeUnit));
    TestEqual(TEXT("budget is spent"), Controller->GetTeam().RemainingPoints(FSkirmishRules()), 0);
    TestTrue(TEXT("the finished team is competitive ready"), Controller->GetTeam().IsReadyForCompetitivePlay(FSkirmishRules()));

    TestTrue(TEXT("start the match"), Controller->BuilderStart());
    TestFalse(TEXT("builder closed"), Controller->IsInTeamBuilder());
    TestEqual(TEXT("the team is the squad (1 + 5 + 3 + 3 characters)"), Controller->GetSquad().Num(), Controller->GetTeam().TotalCharacters(Controller->GetTeamRules()));
    TestTrue(TEXT("first dummy is possessed"), Controller->GetPawn() == Controller->GetSquad()[0]);
    int32 Larges = 0, Smalls = 0;
    for (const ASandboxDummy* Dummy : Controller->GetSquad())
    {
        Larges += Dummy->GetSize() == ESkirmishSize::Large;
        Smalls += Dummy->GetSize() == ESkirmishSize::Small;
    }
    TestEqual(TEXT("5 larges spawned"), Larges, 5);
    TestEqual(TEXT("3 berserkers spawned"), Smalls, 3);
    TestFalse(TEXT("builder edits are ignored during a match"), Controller->BuilderAdd(ESkirmishSelectionType::SmallGroup));

    Controller->ReturnToTeamBuilder();
    TestTrue(TEXT("back in the builder"), Controller->IsInTeamBuilder());
    TestEqual(TEXT("the team is kept for editing"), Controller->GetTeam().Num(), 8);
    TestEqual(TEXT("the squad is gone"), Controller->GetSquad().Num(), 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFormationTest, "SkirmishSandbox.Team.BiggestTeamsFitTheArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxFormationTest::RunTest(const FString&)
{
    const float HalfArenaCm = ASandboxGameMode::ArenaSizeMeters * 100.f / 2.f - 100.f;   // keep clear of the walls
    for (const int32 Count : {1, 7, 8})
    {
        TArray<FVector> Spots;
        for (int32 i = 0; i < Count; ++i)
        {
            const FVector Spot = ASandboxGameMode::FormationSpot(i, Count);
            TestTrue(FString::Printf(TEXT("spot %d of %d is inside the arena"), i, Count), FMath::Abs(Spot.X) < HalfArenaCm && FMath::Abs(Spot.Y) < HalfArenaCm);
            for (const FVector& Other : Spots) { TestTrue(TEXT("no two spots closer than 200 cm"), FVector::Dist2D(Spot, Other) >= 200.f); }
            Spots.Add(Spot);
        }
    }

    // The biggest team (a Commander and seven Small Groups, 29 characters) really spawns, and every one is selectable and in the command group.
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Controller->SetArmy(ESandboxArmy::Elves); // The four-member Stickman formation.
    FSkirmishTeam Team;
    FSkirmishTeam::Parse(TEXT("C1,S7"), FSkirmishRules(), Team);
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
    Sandbox.Tick(30);
    TestEqual(TEXT("29 dummies"), Sandbox.Controller->GetSquad().Num(), 29);
    TestEqual(TEXT("in eight groups"), Sandbox.Controller->GetGroupCount(), 8);
    Sandbox.Controller->SelectGroup(7);
    TestEqual(TEXT("the last group can be selected"), Sandbox.Controller->GetActiveGroup(), 7);
    TestFalse(TEXT("the controlled group is never in the command selection"), Sandbox.Controller->IsInCommandGroup(7));
    Sandbox.Controller->ToggleCommandGroup(3);
    TestTrue(TEXT("another group can be selected for command"), Sandbox.Controller->IsInCommandGroup(3));
    Sandbox.Controller->ToggleCommandGroup(3);
    TestFalse(TEXT("and deselected"), Sandbox.Controller->IsInCommandGroup(3));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxGroupControlTest, "SkirmishSandbox.Team.PlayerControlsWholeGroups",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxGroupControlTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* Controller = Sandbox.Controller;

    // A Commander, a Small Group (4) and a Medium Group (3): three groups, eight characters.
    Sandbox.Controller->SetArmy(ESandboxArmy::Elves); // The four-member Stickman formation.
    FSkirmishTeam Team;
    FSkirmishTeam::Parse(TEXT("C1,S1,M1"), FSkirmishRules(), Team);
    Sandbox.GameMode->SpawnTeam(Controller, Team);
    Sandbox.Tick(60);
    if (!TestEqual(TEXT("eight characters"), Controller->GetSquad().Num(), 8)) { return false; }
    TestEqual(TEXT("three groups"), Controller->GetGroupCount(), 3);
    TestEqual(TEXT("group sizes"), Controller->GetGroupMembers(0).Num() * 100 + Controller->GetGroupMembers(1).Num() * 10 + Controller->GetGroupMembers(2).Num(), 143);

    // The player controls the first group through its anchor only.
    TestEqual(TEXT("first group is active"), Controller->GetActiveGroup(), 0);
    Controller->SelectGroup(1);
    TestEqual(TEXT("small group active"), Controller->GetActiveGroup(), 1);
    ASandboxDummy* Anchor = Controller->GetGroupAnchor(1);
    TestTrue(TEXT("the anchor is the possessed pawn"), Controller->GetPawn() == Anchor);
    // Selecting a member by squad index controls the group, never the member.
    const TArray<ASandboxDummy*> Members = Controller->GetGroupMembers(1);
    TestEqual(TEXT("four members"), Members.Num(), 4);
    Controller->SelectSlot(Controller->GetSquad().Find(Members[3]));
    TestTrue(TEXT("still the anchor possessed"), Controller->GetPawn() == Anchor);
    for (int32 i = 1; i < Members.Num(); ++i) { TestTrue(TEXT("members follow the anchor"), Members[i]->IsFollowing()); }

    // Walk the anchor: the whole group comes along and keeps its shape.
    Controller->SetControlRotation(FRotator(0.f, 0.f, 0.f));
    const FVector Start = Anchor->GetActorLocation();
    float WorstSpread = 0.f;   // while walking, nobody may stray from the anchor by more than the formation plus a little
    for (int32 Frame = 0; Frame < 240; ++Frame)
    {
        Anchor->AddMovementInput(FVector::ForwardVector, 1.f);
        Sandbox.Tick(1);
        if (Frame > 90)
        {
            for (int32 i = 1; i < Members.Num(); ++i) { WorstSpread = FMath::Max(WorstSpread, FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation())); }
        }
    }
    TestTrue(FString::Printf(TEXT("the group walks as one body (worst spread %.0f cm)"), WorstSpread), WorstSpread < 320.f);
    Sandbox.Tick(120);   // let the members catch up
    TestTrue(TEXT("the anchor walked"), FVector::Dist2D(Start, Anchor->GetActorLocation()) > 500.f);
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        TestTrue(FString::Printf(TEXT("member %d stays near the anchor (%.0f cm)"), i, FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation())),
            FVector::Dist2D(Members[i]->GetActorLocation(), Anchor->GetActorLocation()) < 400.f);
    }

    // One pace: every member walks no faster than the group's slowest.
    float Slowest = 1e9f;
    for (const ASandboxDummy* Member : Members) { Slowest = FMath::Min(Slowest, Member->GetStats().SpeedCmPerSecond); }
    for (const ASandboxDummy* Member : Members)
    {
        TestTrue(TEXT("member speed is capped to the group's slowest (plus the catch-up boost)"),
            Member->GetCharacterMovement()->MaxWalkSpeed <= Slowest * 1.31f);
    }

    // The camera sits close behind a lone Commander and further back for a group, centred on the group.
    Controller->SelectGroup(0);
    TestEqual(TEXT("group 0 active"), Controller->GetActiveGroup(), 0);
    Sandbox.Tick(300);
    ASandboxDummy* CommanderAnchor = Controller->GetGroupAnchor(0);
    const float CommanderArm = CommanderAnchor->GetCameraArmLength();
    Controller->SelectGroup(2);
    TestEqual(TEXT("group 2 active"), Controller->GetActiveGroup(), 2);
    Sandbox.Tick(300);
    const float GroupArm = Controller->GetGroupAnchor(2)->GetCameraArmLength();
    TestTrue(FString::Printf(TEXT("a group camera (%.0f) sits further back than a Commander's (%.0f)"), GroupArm, CommanderArm), GroupArm > CommanderArm * 1.3f);

    // Tab cycles groups, not characters.
    Controller->SelectGroup(1);
    Controller->SelectNext();
    TestEqual(TEXT("next group"), Controller->GetActiveGroup(), 2);
    Controller->SelectNext();
    TestEqual(TEXT("wraps to the first group"), Controller->GetActiveGroup(), 0);

    // Orders reach whole groups: an order drives every member of every selected group except the controlled one.
    Controller->SelectAllForCommand();
    TestEqual(TEXT("two groups sent"), Controller->OrderMoveTo(FVector(800.f, 0.f, 0.f), 0.f, EGroupOrder::AttackMove), 2);
    for (const ASandboxDummy* Dummy : Controller->GetSquad())
    {
        const EFireRule Wanted = Controller->GroupIndexOf(Dummy) == 0 ? EFireRule::None : EFireRule::Seek;   // group 0 is the Commander, in the player's hands
        TestTrue(TEXT("the attack reached the other groups only"), Dummy->GetFireRule() == Wanted);
    }
    Controller->StopSelected();
    for (const ASandboxDummy* Dummy : Controller->GetSquad())
    {
        TestTrue(TEXT("defend reached every member"), Dummy->GetFireRule() == (Controller->GroupIndexOf(Dummy) == 0 ? EFireRule::None : EFireRule::FromSpot));
    }
    Controller->SelectAllForCommand();

    // A move order sends the other groups' anchors; members follow.
    TestEqual(TEXT("two groups got the order"), Controller->OrderMoveTo(FVector(800.f, 0.f, 0.f)), 2);
    int32 WithOrder = 0;
    for (const ASandboxDummy* Dummy : Controller->GetSquad()) { WithOrder += Dummy->HasMoveOrder(); }
    TestEqual(TEXT("only the two anchors hold the order"), WithOrder, 2);

    // Losing a member keeps the group and closes the formation to the survivors.
    ASandboxDummy* Lost = Members[2];
    Lost->Destroy();
    Controller->SelectGroup(1);
    TestEqual(TEXT("three survivors"), Controller->GetGroupMembers(1).Num(), 3);
    TestEqual(TEXT("still three groups"), Controller->GetGroupCount(), 3);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishFormationShapeTest, "SkirmishSandbox.Team.FormationShapes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishFormationShapeTest::RunTest(const FString&)
{
    const float S = 100.f;
    const TArray<FVector2D> Square = SkirmishFormationOffsets(4, S);
    if (!TestEqual(TEXT("square has four spots"), Square.Num(), 4)) { return false; }
    TestTrue(TEXT("the anchor is at the origin"), Square[0].IsZero());
    TestEqual(TEXT("square: all neighbours one spacing apart (0-1)"), float(FVector2D::Distance(Square[0], Square[1])), S, 0.5f);
    TestEqual(TEXT("square: (0-2)"), float(FVector2D::Distance(Square[0], Square[2])), S, 0.5f);
    TestEqual(TEXT("square: diagonal"), float(FVector2D::Distance(Square[0], Square[3])), S * 1.41421356f, 0.5f);

    const TArray<FVector2D> Triangle = SkirmishFormationOffsets(3, S);
    TestEqual(TEXT("triangle has three spots"), Triangle.Num(), 3);
    TestTrue(TEXT("triangle: the two rear members sit behind the anchor"), Triangle[1].X < 0.f && Triangle[2].X < 0.f);
    TestEqual(TEXT("triangle: rear members mirror each other"), float(Triangle[1].Y), float(-Triangle[2].Y), 0.01f);

    TestEqual(TEXT("a lone character"), SkirmishFormationOffsets(1, S).Num(), 1);
    TestEqual(TEXT("two side by side"), SkirmishFormationOffsets(2, S).Num(), 2);
    TestEqual(TEXT("nobody"), SkirmishFormationOffsets(0, S).Num(), 0);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCombatTest, "SkirmishSandbox.Combat.AttackStanceHitsClosestEnemy",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxCombatTest::RunTest(const FString&)
{
    // Default attack types: Small, Medium and Commander are ranged only, Large is melee only; range starts at 10 m.
    const FSkirmishRules Rules;
    for (const FSkirmishSelectionDefinition* Def : { &Rules.SmallGroup, &Rules.MediumGroup, &Rules.Commander })
    {
        TestTrue(TEXT("ranged unit can shoot"), Def->Stats.bRangedEnabled);
        TestFalse(TEXT("ranged unit has no melee"), Def->Stats.bMeleeEnabled);
        TestEqual(TEXT("range is 10 m"), Def->Stats.RangedRangeCm, 1000.f);
    }
    TestTrue(TEXT("large unit is melee"), Rules.LargeUnit.Stats.bMeleeEnabled);
    TestFalse(TEXT("large unit is not ranged"), Rules.LargeUnit.Stats.bRangedEnabled);

    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);
    TArray<ASandboxEnemy*> Enemies;
    for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { Enemies.Add(*It); }
    TestEqual(TEXT("ten enemy blocks"), Enemies.Num(), 10);
    for (ASandboxEnemy* Enemy : Enemies)
    {
        TestEqual(TEXT("enemy has 100 HP"), Enemy->GetHitPoints(), 100);
        TestTrue(TEXT("enemy is at the +X edge"), Enemy->GetActorLocation().X > 1800.f);
    }
    ASandboxEnemy* Target = Enemies[0];
    for (ASandboxEnemy* Enemy : Enemies) { if (Enemy->GetActorLocation().Y < Target->GetActorLocation().Y) { Target = Enemy; } }
    const FVector TargetSpot = Target->GetActorLocation();

    // Ranged: out of range the unit walks toward the block and fires nothing; in range it stands and shoots.
    ASandboxDummy* Shooter = Sandbox.Controller->GetSquad()[1];
    Shooter->SetFireRule(EFireRule::Seek);
    Shooter->SetActorLocation(TargetSpot + FVector(-2500.f, 0.f, 0.f));
    TestTrue(TEXT("out of range: steers toward the enemy"), Shooter->TickAttack(0.1f, true));
    TestTrue(TEXT("out of range: no shot"), !TActorIterator<ASandboxProjectile>(Sandbox.World));
    TestTrue(TEXT("closest enemy is picked"), Shooter->FindClosestEnemy() == Target);
    Shooter->SetActorLocation(TargetSpot + FVector(-900.f, 0.f, 0.f));
    Shooter->TickAttack(0.1f, true);
    ASandboxProjectile* Bullet = nullptr;
    for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { Bullet = *It; }
    if (!TestNotNull(TEXT("in range: a projectile is fired"), Bullet)) { return false; }
    TestEqual(TEXT("projectile carries the Medium damage"), Bullet->GetDamage(), Shooter->GetStats().RangedDamage);
    Shooter->TickAttack(0.1f, true);
    int32 Shots = 0;
    for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { ++Shots; }
    TestEqual(TEXT("attack timer holds the second shot"), Shots, 1);
    // Bare test worlds do not tick components, so fly the projectile by hand.
    UProjectileMovementComponent* Flight = Bullet->FindComponentByClass<UProjectileMovementComponent>();
    for (int32 Frame = 0; Frame < 120 && IsValid(Bullet) && Target->GetHitPoints() == 100; ++Frame) { Flight->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr); }
    TestEqual(TEXT("the projectile damaged the enemy"), Target->GetHitPoints(), 100 - Shooter->GetStats().RangedDamage);

    // Melee: a Large unit only hits when adjacent; at distance it walks.
    ASandboxDummy* Brute = Sandbox.Controller->GetSquad()[2];
    Brute->ApplySize(ESkirmishSize::Large, Rules.LargeUnit.Stats);
    Brute->SetFireRule(EFireRule::Seek);
    Brute->SetActorLocation(TargetSpot + FVector(-500.f, 0.f, 0.f));
    TestTrue(TEXT("melee unit not adjacent: walks"), Brute->TickAttack(0.1f, true));
    Brute->Strike();   // land any swing that started
    TestEqual(TEXT("melee unit not adjacent: no hit"), Target->GetHitPoints(), 100 - Shooter->GetStats().RangedDamage);
    Brute->SetActorLocation(TargetSpot + FVector(-(ASandboxEnemy::BlockSizeCm * 0.5f + 60.f + 10.f), 0.f, 0.f));
    Brute->TickAttack(0.1f, true);
    Sandbox.Tick(30);   // the blow lands partway through the swing
    TestEqual(TEXT("adjacent melee unit hits"), Target->GetHitPoints(), 100 - Shooter->GetStats().RangedDamage - Rules.LargeUnit.Stats.MeleeDamage);

    // HP reaching 0 removes the block.
    Target->ApplyHit(1000);
    TestTrue(TEXT("a dead block is gone"), !IsValid(Target) || Target->IsDead());
    TestTrue(TEXT("the next closest enemy is not the dead one"), Shooter->FindClosestEnemy() != Target);
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
