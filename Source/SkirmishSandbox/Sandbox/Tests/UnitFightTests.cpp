#include "Sandbox/SandboxTestComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Match/SkirmishFieldComponent.h"
#include "UI/SkirmishHudState.h"
#include "UI/SandboxSetupWidget.h"
#include "UI/SkirmishMenuWidgets.h"
#include "Components/TextBlock.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Sandbox/SandboxCombatLog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Map/GeneratedMap.h"
#include "Characters/SkirmishProjectile.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Sandbox/TestCourse.h"
#include "Sandbox/SandboxPostsComponent.h"

#define UNIT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Sandbox.Unit." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace UnitFight
{
    // Dwarf Berserkers against Orc Warriors.
    FSandboxTestSetup Setup(int32 Foes, ESandboxMove Moves, ESandboxChoice Attacks)
    {
        FSandboxTestSetup Out;
        Out.FoeArmy = ESkirmishArmy::OrcsAndGoblins;
        Out.FoeUnit = TEXT("Warriors");
        Out.Foes = Foes;
        Out.Moves = Moves;
        Out.Attacks = Attacks;
        return Out;
    }

    FVector2D Anchor(UGroupCommandComponent* Side, int32 Group) { return FVector2D(Side->GetRoster()->GetAnchor(Group)->GetActorLocation()); }

    // Moves a whole Group so that its anchor is at To.
    float MapCm(UWorld* World)
    {
        const AGeneratedMap* Map = AGeneratedMap::Find(World);
        return Map ? Map->GetPlan().SizeCm : 0.f;
    }
}

using namespace UnitFight;

UNIT_TEST(FUnitSpawnsTest, "Spawns")
bool FUnitSpawnsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(2, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    TestTrue(TEXT("sandbox, held"), C->GetSandbox()->IsSandboxTest() && C->GetSandbox()->IsSandboxHeld());
    TestEqual(TEXT("the course"), MapCm(Skirmish.World), 5000.f);
    TestEqual(TEXT("one Group of mine"), C->GetMatch()->GetCommands()->GetRoster()->GetGroupCount(), 1);
    TestEqual(TEXT("no Commander"), C->GetMatch()->GetCommands()->GetRoster()->GetCommanderGroup(), int32(INDEX_NONE));
    TestEqual(TEXT("its figures"), C->GetMatch()->GetCommands()->GetRoster()->GetMembers(0).Num(), ArmyFigures(EArmyRole::Archers));
    TestTrue(TEXT("controlled"), C->GetPawn() != nullptr);
    TestTrue(TEXT("at the start"), FVector2D::Distance(Anchor(C->GetMatch()->GetCommands(), 0), TestCourseStart()) < 250.0);
    UGroupCommandComponent* Theirs = C->GetMatch()->GetEnemyCommands();
    TestEqual(TEXT("two foes"), Theirs->GetRoster()->GetGroupCount(), 2);
    for (int32 Group = 0; Group < Theirs->GetRoster()->GetGroupCount(); ++Group)
    {
        TestTrue(TEXT("passive"), Theirs->IsPassive(Group));
        TestTrue(TEXT("on its spot"), FVector2D::Distance(Anchor(Theirs, Group), TestCourseFoeSpot(Group, 2)) < 250.0);
    }
    return true;
}

UNIT_TEST(FUnitHeldTest, "Held")
bool FUnitHeldTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(1, ESandboxMove::Advance, ESandboxChoice::Yes));
    Skirmish.Tick(2);
    UGroupCommandComponent* Mine = C->GetMatch()->GetCommands();
    UGroupCommandComponent* Theirs = C->GetMatch()->GetEnemyCommands();
    MoveGroupTo(Mine, 0, Anchor(Theirs, 0) + FVector2D(-150, 0));
    const FVector2D Before = Anchor(Theirs, 0);
    const int32 MyHealth = Mine->GetRoster()->GetHealth(0), TheirHealth = Theirs->GetRoster()->GetHealth(0);
    Skirmish.Tick(300);
    TestEqual(TEXT("nobody strikes me"), Mine->GetRoster()->GetHealth(0), MyHealth);
    TestEqual(TEXT("nor them"), Theirs->GetRoster()->GetHealth(0), TheirHealth);
    TestTrue(TEXT("enemy stands"), FVector2D::Distance(Anchor(Theirs, 0), Before) < 20.0);
    const FVector2D From = Anchor(Mine, 0);
    for (int32 i = 0; i < 60; ++i) { C->MoveRight(1.f); Skirmish.Tick(1); }
    TestTrue(TEXT("I walk"), FVector2D::Distance(Anchor(Mine, 0), From) > 100.0);
    MoveGroupTo(Mine, 0, Anchor(Theirs, 0) + FVector2D(-150, 0));
    C->GetSandbox()->BeginSandboxFight();
    TestFalse(TEXT("no longer held"), C->GetSandbox()->IsSandboxHeld());
    Skirmish.Tick(300);
    TestTrue(TEXT("now they fight"), !Mine->GetRoster()->GetAnchor(0) || Mine->GetRoster()->GetHealth(0) < MyHealth);
    return true;
}

UNIT_TEST(FUnitRestartTest, "Restart")
bool FUnitRestartTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    FSandboxTestSetup Random;   // everything rolled
    C->GetSandbox()->StartSandboxTest(Random);
    Skirmish.Tick(2);
    TArray<FName> Ids;
    TArray<bool> Passive;
    TArray<FVector2D> Spots;
    for (int32 Group = 0; Group < C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(); ++Group)
    {
        Ids.Add(C->GetMatch()->GetEnemyCommands()->GetRoster()->GetUnit(Group)->Id);
        Passive.Add(C->GetMatch()->GetEnemyCommands()->IsPassive(Group));
        Spots.Add(Anchor(C->GetMatch()->GetEnemyCommands(), Group));
    }
    const int32 MyHealth = C->GetMatch()->GetCommands()->GetRoster()->GetHealth(0);
    for (int32 Twice = 0; Twice < 2; ++Twice)
    {
        C->GetSandbox()->BeginSandboxFight();
        C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(0, 100);
        C->GetMatch()->GetEnemyCommands()->GetRoster()->DamageGroup(0, 100);
        MoveGroupTo(C->GetMatch()->GetEnemyCommands(), 0, FVector2D(0, -400));
        Skirmish.World->SpawnActor<ASkirmishProjectile>(FVector(0, 0, 300), FRotator::ZeroRotator);
        C->GetSandbox()->RestartSandboxTest();
        Skirmish.Tick(2);
    }
    UGroupCommandComponent* Theirs = C->GetMatch()->GetEnemyCommands();
    TestEqual(TEXT("same count"), Theirs->GetRoster()->GetGroupCount(), Ids.Num());
    for (int32 Group = 0; Group < Theirs->GetRoster()->GetGroupCount() && Group < Ids.Num(); ++Group)
    {
        TestEqual(TEXT("same type"), Theirs->GetRoster()->GetUnit(Group)->Id, Ids[Group]);
        TestEqual(TEXT("same behaviour"), Theirs->IsPassive(Group), Passive[Group]);
        TestEqual(TEXT("full health"), Theirs->GetRoster()->GetHealth(Group), Theirs->GetRoster()->GetMaxHealth(Group));
        TestTrue(TEXT("back on its spot"), FVector2D::Distance(Anchor(Theirs, Group), Spots[Group]) < 30.0);
    }
    TestEqual(TEXT("my health"), C->GetMatch()->GetCommands()->GetRoster()->GetHealth(0), MyHealth);
    TestEqual(TEXT("no shots left"), CountProjectiles(Skirmish.World), 0);
    TestTrue(TEXT("held again"), C->GetSandbox()->IsSandboxHeld());
    return true;
}

UNIT_TEST(FUnitRestartSpotTest, "RestartKeepsSpot")
bool FUnitRestartSpotTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    const FVector2D Spot(-1400, 500);
    MoveGroupTo(C->GetMatch()->GetCommands(), 0, Spot);
    C->GetSandbox()->BeginSandboxFight();
    MoveGroupTo(C->GetMatch()->GetCommands(), 0, FVector2D(-1000, -500));
    C->GetSandbox()->RestartSandboxTest();
    Skirmish.Tick(2);
    TestTrue(TEXT("where I placed it"), FVector2D::Distance(Anchor(C->GetMatch()->GetCommands(), 0), Spot) < 50.0);
    TestTrue(TEXT("held"), C->GetSandbox()->IsSandboxHeld());
    return true;
}

UNIT_TEST(FUnitHeldScoutTest, "PlacingScoutsNothing")
bool FUnitHeldScoutTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(2, ESandboxMove::No, ESandboxChoice::No));
    C->GetMatch()->GetSight()->bRevealAll = false;
    const auto SeenCells = [C]()
    {
        const FScoutedGround& Ground = C->GetMatch()->GetSight()->GetScouted();
        int32 Seen = 0;
        for (int32 Cell = 0; Cell < Ground.Num(); ++Cell) { Seen += Ground.IsCellSeen(Cell) ? 1 : 0; }
        return Seen;
    };
    Skirmish.Tick(30);
    TestEqual(TEXT("walking round to pick a spot sees nothing"), SeenCells(), 0);
    TestNull(TEXT("no gray while placing"), BuildHudState(*C).Scouted);
    C->GetSandbox()->BeginSandboxFight();
    TestNotNull(TEXT("gray once the fight starts"), BuildHudState(*C).Scouted);
    Skirmish.Tick(30);
    TestTrue(TEXT("and it clears"), SeenCells() > 0);
    return true;
}

UNIT_TEST(FUnitNoResultTest, "NoResult")
bool FUnitNoResultTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(2, ESandboxMove::No, ESandboxChoice::No));
    C->GetSandbox()->BeginSandboxFight();
    for (int32 Group = 0; Group < 2; ++Group) { C->GetMatch()->GetEnemyCommands()->GetRoster()->DamageGroup(Group, 100000); }
    Skirmish.Tick(2);
    C->GetMatch()->UpdateOutcome();
    TestTrue(TEXT("still in the match"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    TestTrue(TEXT("told how to go again"), C->GetNotices()->GetNotice().Contains(TEXT("R to restart")));
    return true;
}

UNIT_TEST(FUnitLeaveTest, "LeaveThenMatch")
bool FUnitLeaveTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), TeamFrom(TEXT("S1")), TeamFrom(TEXT("S1")));
    Skirmish.Tick(2);
    TestEqual(TEXT("full map"), MapCm(Skirmish.World), 20000.f);
    TestFalse(TEXT("not a sandbox fight"), C->GetSandbox()->IsSandboxTest());
    TestFalse(TEXT("not held"), C->GetSandbox()->IsSandboxHeld());
    for (int32 Group = 0; Group < C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(); ++Group)
    {
        TestFalse(TEXT("nobody passive"), C->GetMatch()->GetEnemyCommands()->IsPassive(Group));
    }
    TestTrue(TEXT("a Commander"), C->GetMatch()->GetCommands()->GetRoster()->GetCommanderGroup() != INDEX_NONE);
    return true;
}

namespace UnitFight
{
    // A sandbox fight under way, the foes passive and on their far spots unless moved.
    void Begin(FSkirmishTestWorld& Skirmish, const TCHAR* Unit)
    {
        FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
        Picks.Unit = Unit;
        Skirmish.Controller->GetSandbox()->StartSandboxTest(Picks);
        Skirmish.Tick(2);
        Skirmish.Controller->GetSandbox()->BeginSandboxFight();
    }
}

UNIT_TEST(FUnitReleaseTest, "Release")
bool FUnitReleaseTest::RunTest(const FString&)
{
    for (const TCHAR* Unit : { TEXT("Berserkers"), TEXT("Commander") })
    {
        FSkirmishTestWorld Skirmish(true);
        ASkirmishController* C = Skirmish.Controller;
        Begin(Skirmish, Unit);
        C->GetSandbox()->ToggleSandboxControl();
        TestTrue(TEXT("released"), C->GetSelection()->IsControlReleased());
        TestFalse(TEXT("its card no longer says YOU"), BuildHudState(*C).Groups[0].bActive);
        C->GetSelection()->ToggleCommandGroup(0);
        TestTrue(TEXT("and shows it selected"), BuildHudState(*C).Groups[0].bCommanded);
        C->GetSelection()->ToggleCommandGroup(0);
        const FVector2D Start = Anchor(C->GetMatch()->GetCommands(), 0);
        for (int32 i = 0; i < 120; ++i) { C->MoveForward(1.f); Skirmish.Tick(1); }
        TestTrue(TEXT("movement keys do nothing"), FVector2D::Distance(Anchor(C->GetMatch()->GetCommands(), 0), Start) < 20.0);
        C->GetSelection()->ToggleCommandGroup(0);
        const FVector Goal(Start.X + 600.0, Start.Y, C->GetMatch()->GetCommands()->GetRoster()->GetAnchor(0)->GetActorLocation().Z);
        TestTrue(FString(Unit) + TEXT(" takes an order"), C->GetOrderInput()->OrderMoveTo(Goal) > 0);
        Skirmish.Tick(300);
        TestTrue(TEXT("and gets there"), FVector2D::Distance(Anchor(C->GetMatch()->GetCommands(), 0), FVector2D(Goal)) < 100.0);
        C->GetSandbox()->ToggleSandboxControl();
        const FVector2D There = Anchor(C->GetMatch()->GetCommands(), 0);
        for (int32 i = 0; i < 60; ++i) { C->MoveForward(1.f); Skirmish.Tick(1); }
        TestTrue(TEXT("taken back, it walks"), FVector2D::Distance(Anchor(C->GetMatch()->GetCommands(), 0), There) > 100.0);
    }
    return true;
}

UNIT_TEST(FUnitReleasedFightsTest, "ReleasedFights")
bool FUnitReleasedFightsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    Begin(Skirmish, TEXT("Berserkers"));
    MoveGroupTo(C->GetMatch()->GetEnemyCommands(), 0, Anchor(C->GetMatch()->GetCommands(), 0) + FVector2D(600, 0));
    C->GetSandbox()->ToggleSandboxControl();
    const int32 Health = C->GetMatch()->GetEnemyCommands()->GetRoster()->GetHealth(0);
    int32 Shots = 0;
    for (int32 i = 0; i < 300; ++i) { Skirmish.Tick(1); Shots = FMath::Max(Shots, CountProjectiles(Skirmish.World)); }
    TestTrue(TEXT("strikes without being told"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetHealth(0) < Health);
    TestTrue(TEXT("and is seen to throw"), Shots > 0);

    // The front figure walks in by itself: its followers would hide one that just stood there.
    FSkirmishTestWorld Melee(true);
    ASkirmishController* M = Melee.Controller;
    Begin(Melee, TEXT("Warriors"));
    MoveGroupTo(M->GetMatch()->GetEnemyCommands(), 0, Anchor(M->GetMatch()->GetCommands(), 0) + FVector2D(0, 600));
    M->GetSandbox()->ToggleSandboxControl();
    const FVector2D Stood = Anchor(M->GetMatch()->GetCommands(), 0);
    Melee.Tick(400);
    TestTrue(TEXT("the released front figure closes in"), Anchor(M->GetMatch()->GetCommands(), 0).Y - Stood.Y > 200.0);
    return true;
}

UNIT_TEST(FUnitReleaseLossTest, "ReleaseSurvivesLosses")
bool FUnitReleaseLossTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    Begin(Skirmish, TEXT("Berserkers"));
    C->GetSandbox()->ToggleSandboxControl();
    C->GetSelection()->ToggleCommandGroup(0);
    const FVector Start = C->GetMatch()->GetCommands()->GetRoster()->GetAnchor(0)->GetActorLocation();
    C->GetOrderInput()->OrderMoveTo(Start + FVector(900, 0, 0));
    Skirmish.Tick(5);
    C->GetMatch()->GetCommands()->GetRoster()->GetAnchor(0)->Destroy();
    Skirmish.Tick(5);
    TestTrue(TEXT("still released"), C->GetSelection()->IsControlReleased());
    const ASkirmishCharacter* Front = Cast<ASkirmishCharacter>(C->GetPawn());
    TestTrue(TEXT("the new front figure too"), Front && !Front->IsHandDriven());
    TestTrue(TEXT("keeps its order"), C->GetMatch()->GetCommands()->GetOrder(0).Kind == EGroupOrder::Move);
    return true;
}

UNIT_TEST(FUnitReleaseRestartTest, "ReleaseRestart")
bool FUnitReleaseRestartTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
    Picks.bReleased = true;
    C->GetSandbox()->StartSandboxTest(Picks);
    Skirmish.Tick(2);
    TestTrue(TEXT("starts on its own"), C->GetSelection()->IsControlReleased());
    C->GetSandbox()->ToggleSandboxControl();
    C->GetSandbox()->RestartSandboxTest();
    Skirmish.Tick(2);
    TestFalse(TEXT("restart keeps the state it was in"), C->GetSelection()->IsControlReleased());
    return true;
}

UNIT_TEST(FUnitReleaseOnlySandboxTest, "ReleaseIsSandboxOnly")
bool FUnitReleaseOnlySandboxTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), TeamFrom(TEXT("S1")), TeamFrom(TEXT("S1")));
    Skirmish.Tick(2);
    const int32 Controlled = C->GetMatch()->GetCommands()->GetControlled();
    C->GetSandbox()->ToggleSandboxControl();
    TestFalse(TEXT("nothing released"), C->GetSelection()->IsControlReleased());
    TestEqual(TEXT("same Group controlled"), C->GetMatch()->GetCommands()->GetControlled(), Controlled);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitLeaveFlagsTest, "SkirmishSandbox.Sandbox.LeavingTheFightClearsItsFlags",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FUnitLeaveFlagsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
    Picks.bReleased = true;
    C->GetSandbox()->StartSandboxTest(Picks);
    Skirmish.Tick(2);
    C->GetFlow()->EnterMainMenu();
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), TeamFrom(TEXT("C1,M1")), TeamFrom(TEXT("S1")));
    C->GetFlow()->Step = ESkirmishStep::Match;
    Skirmish.Tick(2);
    TestFalse(TEXT("battle not held"), C->GetMatch()->bHeld);
    TestFalse(TEXT("unit under hand control"), C->GetSelection()->IsControlReleased());
    TestEqual(TEXT("key 1 is the Group numbered 1"), C->GetSelection()->NumberForGroup(C->GetSelection()->GroupForNumber(1)), 1);
    C->GetSelection()->SelectGroup(C->GetSelection()->GroupForNumber(1));
    C->GetSelection()->TakeCommander();
    TestEqual(TEXT("Tab returns to the Commander"), C->GetSelection()->GetActiveGroup(), C->GetSelection()->GetCommanderGroup());
    return true;
}

UNIT_TEST(FUnitShowHiddenTest, "ShowHidden")
bool FUnitShowHiddenTest::RunTest(const FString&)
{
    const auto Faded = [](const ASkirmishCharacter& Figure)
    {
        const UMaterialInterface* Material = Figure.GetMesh()->GetMaterial(0);
        return Material && Material->GetName() == TEXT("M_Ghost");
    };
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    // A lone foe: the ends of a wider Group show past the wall.
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
    Picks.FoeUnit = TEXT("Commander");
    C->GetSandbox()->StartSandboxTest(Picks);
    C->GetMatch()->GetSight()->bRevealAll = false;   // the test world shows everyone by default
    Skirmish.Tick(2);
    C->GetSandbox()->BeginSandboxFight();
    Skirmish.Tick(240);   // the wall hides the middle spot; past any reveal left over
    const TArray<ASkirmishCharacter*> Foes = C->GetMatch()->GetEnemyCommands()->GetRoster()->GetMembers(0);
    TestTrue(TEXT("there are foes"), Foes.Num() > 0);
    for (const ASkirmishCharacter* Foe : Foes) { TestTrue(TEXT("hidden and not drawn"), !Foe->IsSeen() && !Foe->IsDrawn()); }

    C->GetSandbox()->ToggleShowHidden();
    TestTrue(TEXT("showing"), C->GetSandbox()->IsShowingHidden());
    for (const ASkirmishCharacter* Foe : Foes) { TestTrue(TEXT("drawn faded, still Hidden"), Foe->IsDrawn() && !Foe->IsSeen() && Faded(*Foe)); }
    FSkirmishAim AtHidden;
    AtHidden.Kind = ESkirmishAim::Enemy;
    AtHidden.Enemy = Foes[0];
    AtHidden.Point = Foes[0]->GetActorLocation();
    TestFalse(TEXT("cannot be ordered against"), C->GetOrderInput()->OrderContext(AtHidden));
    const int32 Health = C->GetMatch()->GetEnemyCommands()->GetRoster()->GetHealth(0);
    Skirmish.Tick(180);
    TestEqual(TEXT("cannot be hurt"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetHealth(0), Health);

    C->GetSandbox()->ToggleShowHidden();
    for (const ASkirmishCharacter* Foe : Foes) { TestFalse(TEXT("not drawn again"), Foe->IsDrawn()); }

    C->GetSandbox()->ToggleShowHidden();
    MoveGroupTo(C->GetMatch()->GetEnemyCommands(), 0, Anchor(C->GetMatch()->GetCommands(), 0) + FVector2D(0, 700));
    Skirmish.Tick(30);
    TestTrue(TEXT("once seen it looks itself"), Foes[0]->IsSeen() && Foes[0]->IsDrawn() && !Faded(*Foes[0]));

    C->GetSandbox()->RestartSandboxTest();
    Skirmish.Tick(30);
    TestFalse(TEXT("off after a restart"), C->GetSandbox()->IsShowingHidden());
    C->GetSandbox()->ToggleShowHidden();
    C->GetSandbox()->BeginSandboxFight();
    TestFalse(TEXT("off when a fight starts"), C->GetSandbox()->IsShowingHidden());

    FSkirmishTestWorld Match(true);
    USkirmishFieldComponent::Find(Match.World)->SpawnTeams(*Match.Controller->GetMatch(), TeamFrom(TEXT("S1")), TeamFrom(TEXT("S1")));
    Match.Tick(2);
    Match.Controller->GetSandbox()->ToggleShowHidden();
    TestFalse(TEXT("sandbox only"), Match.Controller->GetSandbox()->IsShowingHidden());
    return true;
}

UNIT_TEST(FUnitBlowLineTest, "BlowLine")
bool FUnitBlowLineTest::RunTest(const FString&)
{
    FSkirmishBlowReport Report;
    Report.Damage = 30;
    Report.Context.bContact = true;
    Report.Context.Side = ESkirmishSide::Behind;
    Report.Context.bHigherGround = true;
    Report.Context.bTargetInTrees = true;   // trees only cover against shots
    TestEqual(TEXT("melee"), SandboxBlowLine(12.7f, TEXT("Berserkers"), TEXT("Orc Warriors"), Report),
        FString(TEXT("12s  Berserkers \u2192 Orc Warriors  30  melee, rear, higher ground")));
    Report.Damage = 9;
    Report.Context = FSkirmishBlowContext();
    Report.Context.bInRange = true;
    Report.Context.Side = ESkirmishSide::Side;
    Report.Context.bTargetInTrees = true;
    TestEqual(TEXT("shot"), SandboxBlowLine(3.f, TEXT("Berserkers"), TEXT("Orc Warriors"), Report),
        FString(TEXT("3s  Berserkers \u2192 Orc Warriors  9  shot, side, trees")));
    return true;
}

UNIT_TEST(FUnitBlowReportsTest, "BlowReports")
bool FUnitBlowReportsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::Yes);
    Picks.Unit = TEXT("Warriors");
    C->GetSandbox()->StartSandboxTest(Picks);
    Skirmish.Tick(2);
    MoveGroupTo(C->GetMatch()->GetEnemyCommands(), 0, Anchor(C->GetMatch()->GetCommands(), 0) + FVector2D(150, 0));
    TArray<FSkirmishBlowReport> Reports;
    C->GetMatch()->GetBattle()->OnBlow.AddLambda([&Reports](const FSkirmishBlowReport& Report) { Reports.Add(Report); });
    Skirmish.Tick(60);
    TestEqual(TEXT("no time runs while held"), C->GetSandbox()->GetFightSeconds(), 0.f);
    C->GetSandbox()->BeginSandboxFight();
    const int32 Mine = C->GetMatch()->GetCommands()->GetRoster()->GetHealth(0), Theirs = C->GetMatch()->GetEnemyCommands()->GetRoster()->GetHealth(0);
    C->GetMatch()->GetBattle()->Resolve();
    if (!TestEqual(TEXT("one report each way"), Reports.Num(), 2)) { return false; }
    for (const FSkirmishBlowReport& Report : Reports)
    {
        const int32 Lost = Report.AttackerSide == 0 ? Theirs - C->GetMatch()->GetEnemyCommands()->GetRoster()->GetHealth(0) : Mine - C->GetMatch()->GetCommands()->GetRoster()->GetHealth(0);
        TestEqual(TEXT("the damage is what was lost"), Report.Damage, Lost);
    }
    TestEqual(TEXT("one line each"), C->GetSandbox()->GetCombatLog().Num(), 2);
    TestTrue(TEXT("names"), C->GetSandbox()->GetCombatLog()[0].Contains(TEXT("Orc Warriors")));
    for (int32 i = 0; i < 10; ++i) { C->GetMatch()->GetBattle()->Resolve(); }
    TestTrue(TEXT("keeps the last 12"), C->GetSandbox()->GetCombatLog().Num() <= 12);
    Skirmish.Tick(120);
    TestTrue(TEXT("the fight is timed"), C->GetSandbox()->GetFightSeconds() > 1.5f);
    C->GetMatch()->GetEnemyCommands()->GetRoster()->DamageGroup(0, 100000);
    Skirmish.Tick(5);
    const float Ended = C->GetSandbox()->GetFightSeconds();
    Skirmish.Tick(60);
    TestEqual(TEXT("time stops when a side is gone"), C->GetSandbox()->GetFightSeconds(), Ended);
    C->GetSandbox()->RestartSandboxTest();
    Skirmish.Tick(2);
    TestEqual(TEXT("log cleared"), C->GetSandbox()->GetCombatLog().Num(), 0);
    TestEqual(TEXT("time cleared"), C->GetSandbox()->GetFightSeconds(), 0.f);

    // An Elf foe carries the Elf prefix.
    FSandboxTestSetup ElfFoe = Setup(1, ESandboxMove::No, ESandboxChoice::Yes);
    ElfFoe.Unit = TEXT("Warriors");
    ElfFoe.FoeArmy = ESkirmishArmy::Elves;
    C->GetSandbox()->StartSandboxTest(ElfFoe);
    Skirmish.Tick(2);
    MoveGroupTo(C->GetMatch()->GetEnemyCommands(), 0, Anchor(C->GetMatch()->GetCommands(), 0) + FVector2D(150, 0));
    C->GetSandbox()->BeginSandboxFight();
    C->GetMatch()->GetBattle()->Resolve();
    TestTrue(TEXT("elf foe named"), C->GetSandbox()->GetCombatLog().Num() > 0 && C->GetSandbox()->GetCombatLog()[0].Contains(TEXT("Elf Warriors")));
    return true;
}

UNIT_TEST(FUnitSetupScreenTest, "SetupScreen")
bool FUnitSetupScreenTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    const auto Screen = [&](const TCHAR* Asset) -> UClass*
    {
        return LoadClass<USkirmishScreenWidget>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset));
    };
    C->GetFlow()->EnterMainMenu();
    UClass* MainClass = Screen(TEXT("WBP_MainMenu"));
    USkirmishMainMenuWidget* Main = MainClass ? CreateWidget<USkirmishMainMenuWidget>(Skirmish.World, MainClass) : nullptr;
    if (!TestTrue(TEXT("main menu with the Sandbox entry"), Main && Main->IsComplete())) { return false; }
    C->GetSandbox()->EnterSandboxSetup();
    TestTrue(TEXT("setup step"), C->GetFlow()->GetStep() == ESkirmishStep::SandboxSetup);
    C->GetFlow()->MenuBack();
    TestTrue(TEXT("back to the main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    C->GetSandbox()->EnterSandboxSetup();

    UClass* Class = Screen(TEXT("WBP_Sandbox"));
    USandboxSetupWidget* Setup = Class ? CreateWidget<USandboxSetupWidget>(Skirmish.World, Class) : nullptr;
    if (!TestTrue(TEXT("setup screen"), Setup && Setup->IsComplete())) { return false; }
    Setup->SetController(C);
    TestEqual(TEXT("enemy unit"), Setup->FoeUnitButton->Label->GetText().ToString(), FString(TEXT("Any")));
    Setup->FoeArmyButton->OnPressed.Execute();   // Dwarves
    Setup->FoeArmyButton->OnPressed.Execute();   // Orcs
    Setup->FoesButton->OnPressed.Execute();      // 1
    Setup->MovesButton->OnPressed.Execute();     // No
    Setup->ControlButton->OnPressed.Execute();   // on its own
    TestEqual(TEXT("enemy"), Setup->FoeArmyButton->Label->GetText().ToString(), FString(TEXT("Orcs & Goblins")));
    TestEqual(TEXT("control"), Setup->ControlButton->Label->GetText().ToString(), FString(TEXT("On its own")));

    Setup->StartButton->OnPressed.Execute();
    Skirmish.Tick(2);
    TestTrue(TEXT("sandbox fight"), C->GetSandbox()->IsSandboxTest() && C->GetSandbox()->IsSandboxHeld() && C->GetFlow()->GetStep() == ESkirmishStep::Match);
    TestEqual(TEXT("one foe Group"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(), 1);
    TestTrue(TEXT("released"), C->GetSelection()->IsControlReleased());

    C->GetFlow()->OpenMatchMenu();
    UClass* MenuClass = Screen(TEXT("WBP_MatchMenu"));
    USkirmishMatchMenuWidget* Menu = MenuClass ? CreateWidget<USkirmishMatchMenuWidget>(Skirmish.World, MenuClass) : nullptr;
    if (!TestNotNull(TEXT("match menu"), Menu)) { return false; }
    Menu->SetController(C);
    TestEqual(TEXT("restart, not give up"), Menu->GiveUpButton->Label->GetText().ToString(), FString(TEXT("Restart test")));
    TestEqual(TEXT("setup, not builder"), Menu->BuilderButton->Label->GetText().ToString(), FString(TEXT("Back to sandbox setup")));
    Menu->GiveUpButton->OnPressed.Execute();
    Skirmish.Tick(2);
    TestTrue(TEXT("restarted without asking"), C->GetSandbox()->IsSandboxHeld() && !C->GetFlow()->IsMatchMenuOpen());

    C->GetFlow()->OpenMatchMenu();
    Menu->BuilderButton->OnPressed.Execute();
    TestTrue(TEXT("asks first"), Menu->Popup->IsOpen() && C->GetSandbox()->IsSandboxTest());
    Menu->Popup->ConfirmButton->OnPressed.Execute();
    TestTrue(TEXT("back at setup"), C->GetFlow()->GetStep() == ESkirmishStep::SandboxSetup && !C->GetSandbox()->IsSandboxTest());
    TestTrue(TEXT("picks kept"), C->GetSandbox()->GetSandboxSetup().Foes == 1 && C->GetSandbox()->GetSandboxSetup().FoeArmy == ESkirmishArmy::OrcsAndGoblins);

    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    C->GetFlow()->EnterMainMenu();
    TestTrue(TEXT("a full map behind the main menu again"), Map && Map->GetPlan().SizeCm > 10000.f);
    return true;
}

UNIT_TEST(FUnitAdvanceGoalTest, "AdvanceGoesToTheStartSpot")
bool FUnitAdvanceGoalTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(2, ESandboxMove::Advance, ESandboxChoice::No));
    Skirmish.Tick(2);
    const FVector2D Chosen(-800, 1000);
    MoveGroupTo(C->GetMatch()->GetCommands(), 0, Chosen);
    C->GetSandbox()->BeginSandboxFight();
    for (int32 Group = 0; Group < 2; ++Group)
    {
        TestTrue(TEXT("walks to where you were at Enter"),
            FVector2D::Distance(FVector2D(C->GetPosts()->GetPostGoal(Group)), Chosen) < 50.0);
    }
    return true;
}

UNIT_TEST(FUnitRestartPlacesTest, "RestartKeepsEveryFigure")
bool FUnitRestartPlacesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    const auto Places = [C]()
    {
        TArray<FVector2D> Out;
        for (const ASkirmishCharacter* Member : C->GetMatch()->GetCommands()->GetRoster()->GetMembers(0)) { Out.Add(FVector2D(Member->GetActorLocation())); }
        return Out;
    };
    // Just north of the ruin wall, side by side along it: the formation offsets would reach into it.
    const TArray<ASkirmishCharacter*> Mine = C->GetMatch()->GetCommands()->GetRoster()->GetMembers(0);
    for (int32 i = 0; i < Mine.Num(); ++i)
    {
        Mine[i]->SetActorLocation(FVector(580.0, -200.0 + 200.0 * i, Mine[i]->GetActorLocation().Z + 100.0));
    }
    const TArray<FVector2D> Held = Places();
    const auto Same = [&](const TCHAR* What)
    {
        const TArray<FVector2D> Now = Places();
        if (!TestEqual(What, Now.Num(), Held.Num())) { return; }
        for (int32 i = 0; i < Now.Num(); ++i) { TestTrue(What, FVector2D::Distance(Now[i], Held[i]) < 30.0); }
    };
    C->GetSandbox()->RestartSandboxTest();
    Same(TEXT("R before Enter keeps the placement"));
    C->GetSandbox()->BeginSandboxFight();
    C->GetSandbox()->RestartSandboxTest();
    Same(TEXT("R after Enter puts every figure back"));
    return true;
}

UNIT_TEST(FUnitPadStartsTest, "PadStartsTheFight")
bool FUnitPadStartsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    C->GamepadMenuPressed();
    TestTrue(TEXT("Menu starts a held fight"), !C->GetSandbox()->IsSandboxHeld() && !C->GetFlow()->IsMatchMenuOpen());
    C->GamepadMenuPressed();
    TestTrue(TEXT("then opens the menu"), C->GetFlow()->IsMatchMenuOpen());
    TestTrue(TEXT("the pad hint says so"), USkirmishGamepadComponent::ControlHints(true, true).Contains(TEXT("Menu button start")));
    return true;
}

UNIT_TEST(FUnitCommanderTest, "CommanderKeyAndName")
bool FUnitCommanderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::Yes);
    Picks.Unit = TEXT("Commander");
    Picks.FoeUnit = TEXT("Commander");
    C->GetSandbox()->StartSandboxTest(Picks);
    Skirmish.Tick(2);
    C->GetSandbox()->ToggleSandboxControl();
    C->GetSelection()->TapNumber(1, false, 10.0);
    TestTrue(TEXT("1 selects the released Commander"), C->GetSelection()->IsInCommandGroup(0));
    MoveGroupTo(C->GetMatch()->GetEnemyCommands(), 0, Anchor(C->GetMatch()->GetCommands(), 0) + FVector2D(150, 0));
    C->GetSandbox()->BeginSandboxFight();
    C->GetMatch()->GetBattle()->Resolve();
    for (const FString& Line : C->GetSandbox()->GetCombatLog())
    {
        TestTrue(Line, Line.Contains(TEXT("Orc Commander")) && !Line.Contains(TEXT("Orc Orc")));
    }
    TestTrue(TEXT("blows logged"), C->GetSandbox()->GetCombatLog().Num() > 0);
    return true;
}

UNIT_TEST(FUnitCirclesTest, "Circles")
bool FUnitCirclesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    USandboxTestComponent* Sandbox = C->GetSandbox();
    Skirmish.Tick(2);   // the engine sets the input up
    if (!TestNotNull(TEXT("input"), C->InputComponent.Get())) { return false; }
    const auto Press = [C](const FKey& Key)
    {
        int32 Bound = 0;
        for (FInputKeyBinding& Binding : C->InputComponent->KeyBindings)
        {
            if (Binding.Chord.Key == Key && Binding.KeyEvent == IE_Pressed) { Binding.KeyDelegate.Execute(Key); ++Bound; }
        }
        return Bound;
    };
    const auto Count = [Sandbox](int32 Side)
    {
        int32 Found = 0;
        for (const FSandboxCircle& Circle : Sandbox->CirclesToDraw()) { Found += Circle.Side == Side; }
        return Found;
    };

    Press(EKeys::O);
    TestEqual(TEXT("nothing outside the sandbox"), Sandbox->CirclesToDraw().Num(), 0);
    TestTrue(TEXT("and the key is ignored"), Sandbox->GetCircles() != ESandboxCircles::All);

    Sandbox->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    USkirmishRosterComponent* Mine = C->GetMatch()->GetCommands()->GetRoster();
    USkirmishRosterComponent* Theirs = C->GetMatch()->GetEnemyCommands()->GetRoster();
    const int32 MyFigures = Mine->GetMembers(0).Num(), TheirFigures = Theirs->GetMembers(0).Num();
    TestTrue(TEXT("mine at first, while held"), Sandbox->IsSandboxHeld() && Count(0) == MyFigures && Count(1) == 0);

    TestEqual(TEXT("I is bound once"), Press(EKeys::I), 1);
    TestTrue(TEXT("I: enemies"), Count(0) == 0 && Count(1) == TheirFigures);
    TestEqual(TEXT("P is bound once"), Press(EKeys::P), 1);
    TestEqual(TEXT("P: none"), Sandbox->CirclesToDraw().Num(), 0);
    TestEqual(TEXT("U is bound once"), Press(EKeys::U), 1);
    TestTrue(TEXT("U: mine"), Count(0) == MyFigures && Count(1) == 0);
    TestEqual(TEXT("O is bound once"), Press(EKeys::O), 1);
    TestTrue(TEXT("O: all"), Count(0) == MyFigures && Count(1) == TheirFigures);

    // The test world: 10 m a Sight point, 5 m a Range point, 1.5 m contact.
    const double MyBody = SkirmishBodyRadiusCm(*Mine->GetAnchor(0)), TheirBody = SkirmishBodyRadiusCm(*Theirs->GetAnchor(0));
    for (const FSandboxCircle& Circle : Sandbox->CirclesToDraw())
    {
        TestEqual(TEXT("view"), Circle.ViewCm, Circle.Side == 0 ? 4000.0 + MyBody : 2000.0 + TheirBody, 0.5);
        TestEqual(TEXT("weapon"), Circle.WeaponCm, Circle.Side == 0 ? 1000.0 + MyBody : 150.0 + TheirBody, 0.5);
    }

    Sandbox->RestartSandboxTest();
    Skirmish.Tick(2);
    TestTrue(TEXT("R keeps the choice"), Sandbox->GetCircles() == ESandboxCircles::All);

    Sandbox->BeginSandboxFight();
    C->GamepadMenuPressed();
    Press(EKeys::P);
    TestTrue(TEXT("ignored behind the match menu"), Sandbox->GetCircles() == ESandboxCircles::All);
    C->GamepadMenuPressed();

    Theirs->DamageGroup(0, 100000);
    Skirmish.Tick(2);
    TestTrue(TEXT("the fallen have none"), Count(0) == MyFigures && Count(1) == 0);

    Sandbox->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    TestTrue(TEXT("a new fight starts with mine"), Sandbox->GetCircles() == ESandboxCircles::Mine);
    Sandbox->EndSandboxTest();
    TestEqual(TEXT("none after the sandbox"), Sandbox->CirclesToDraw().Num(), 0);
    TestTrue(TEXT("in the key guide"), USkirmishGamepadComponent::ControlHints(false, true).Contains(TEXT("Range circles: U mine   I enemies   O all   P off")));
    return true;
}

UNIT_TEST(FUnitCircleOutlineTest, "CircleOutline")
bool FUnitCircleOutlineTest::RunTest(const FString&)
{
    // Two of one Group 100 cm apart, and one of the other side on the same spot as the second.
    const TArray<FSandboxCircle> Circles = { { FVector2D(0, 0), 500.0, 200.0, 0, 0 }, { FVector2D(100, 0), 500.0, 200.0, 0, 0 },
        { FVector2D(100, 0), 500.0, 200.0, 1, 0 } };
    TestTrue(TEXT("view, towards its friend"), SandboxCircleCovered(Circles, 0, true, FVector2D(500, 0)));
    TestFalse(TEXT("view, away from it"), SandboxCircleCovered(Circles, 0, true, FVector2D(-500, 0)));
    TestTrue(TEXT("weapon, towards its friend"), SandboxCircleCovered(Circles, 0, false, FVector2D(200, 0)));
    TestFalse(TEXT("weapon, away from it"), SandboxCircleCovered(Circles, 0, false, FVector2D(-200, 0)));
    TestFalse(TEXT("another side does not cut it"), SandboxCircleCovered(Circles, 2, true, FVector2D(-400, 0)));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitTabReleasesTest, "SkirmishSandbox.Sandbox.TabReleasesTheOneUnit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FUnitTabReleasesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Skirmish.Tick(2);
    C->GetSelection()->TakeCommander();   // what Tab does
    TestTrue(TEXT("Tab lets the unit go"), C->GetSelection()->IsControlReleased());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUnitSpawnClearsFlagsTest, "SkirmishSandbox.Sandbox.SpawningTeamsEndsTheSandbox",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FUnitSpawnClearsFlagsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    ASkirmishController* C = Skirmish.Controller;
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
    Picks.bReleased = true;
    C->GetSandbox()->StartSandboxTest(Picks);
    Skirmish.Tick(2);
    TestTrue(TEXT("held until Enter"), C->GetMatch()->bHeld);
    // Straight from the fight, with no menu in between.
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), TeamFrom(TEXT("C1,M1")), TeamFrom(TEXT("S1")));
    TestFalse(TEXT("no longer a sandbox fight"), C->GetSandbox()->IsSandboxTest());
    TestFalse(TEXT("battle not held"), C->GetMatch()->bHeld);
    TestFalse(TEXT("unit under hand control"), C->GetSelection()->IsControlReleased());
    return true;
}

#endif
