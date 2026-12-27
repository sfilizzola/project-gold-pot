#include "ArmyBattleComponent.h"
#include "SandboxCombatLog.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GeneratedMap.h"
#include "SandboxProjectile.h"
#include "SandboxTestWorld.h"
#include "TestCourse.h"

#define UNIT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Unit." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace UnitFight
{
    // Dwarf Berserkers against Orc Warriors.
    FSandboxTestSetup Setup(int32 Foes, ESandboxMove Moves, ESandboxChoice Attacks)
    {
        FSandboxTestSetup Out;
        Out.FoeArmy = ESandboxArmy::OrcsAndGoblins;
        Out.FoeUnit = TEXT("Warriors");
        Out.Foes = Foes;
        Out.Moves = Moves;
        Out.Attacks = Attacks;
        return Out;
    }

    FVector2D Anchor(UGroupCommandComponent* Side, int32 Group) { return FVector2D(Side->GetAnchor(Group)->GetActorLocation()); }

    // Moves a whole Group so that its anchor is at To.
    void Put(UGroupCommandComponent* Side, int32 Group, const FVector2D& To)
    {
        const FVector2D Delta = To - Anchor(Side, Group);
        for (ASandboxDummy* Member : Side->GetMembers(Group)) { Member->SetActorLocation(Member->GetActorLocation() + FVector(Delta, 0.0)); }
    }

    int32 Projectiles(UWorld* World)
    {
        int32 Count = 0;
        for (TActorIterator<ASandboxProjectile> It(World); It; ++It) { Count += IsValid(*It) ? 1 : 0; }
        return Count;
    }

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
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    C->StartSandboxTest(Setup(2, ESandboxMove::No, ESandboxChoice::No));
    Sandbox.Tick(2);
    TestTrue(TEXT("sandbox, held"), C->IsSandboxTest() && C->IsSandboxHeld());
    TestEqual(TEXT("the course"), MapCm(Sandbox.World), 5000.f);
    TestEqual(TEXT("one Group of mine"), C->GetCommands()->GetGroupCount(), 1);
    TestEqual(TEXT("no Commander"), C->GetCommands()->GetCommanderGroup(), int32(INDEX_NONE));
    TestEqual(TEXT("its figures"), C->GetCommands()->GetMembers(0).Num(), ArmyFigures(EArmyRole::Archers));
    TestTrue(TEXT("controlled"), C->GetPawn() != nullptr);
    TestTrue(TEXT("at the start"), FVector2D::Distance(Anchor(C->GetCommands(), 0), TestCourseStart()) < 250.0);
    UGroupCommandComponent* Theirs = C->GetEnemyCommands();
    TestEqual(TEXT("two foes"), Theirs->GetGroupCount(), 2);
    for (int32 Group = 0; Group < Theirs->GetGroupCount(); ++Group)
    {
        TestTrue(TEXT("passive"), Theirs->IsPassive(Group));
        TestTrue(TEXT("on its spot"), FVector2D::Distance(Anchor(Theirs, Group), TestCourseFoeSpot(Group, 2)) < 250.0);
    }
    return true;
}

UNIT_TEST(FUnitHeldTest, "Held")
bool FUnitHeldTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    C->StartSandboxTest(Setup(1, ESandboxMove::Advance, ESandboxChoice::Yes));
    Sandbox.Tick(2);
    UGroupCommandComponent* Mine = C->GetCommands();
    UGroupCommandComponent* Theirs = C->GetEnemyCommands();
    Put(Mine, 0, Anchor(Theirs, 0) + FVector2D(-150, 0));
    const FVector2D Before = Anchor(Theirs, 0);
    const int32 MyHealth = Mine->GetHealth(0), TheirHealth = Theirs->GetHealth(0);
    Sandbox.Tick(300);
    TestEqual(TEXT("nobody strikes me"), Mine->GetHealth(0), MyHealth);
    TestEqual(TEXT("nor them"), Theirs->GetHealth(0), TheirHealth);
    TestTrue(TEXT("enemy stands"), FVector2D::Distance(Anchor(Theirs, 0), Before) < 20.0);
    const FVector2D From = Anchor(Mine, 0);
    for (int32 i = 0; i < 60; ++i) { C->MoveRight(1.f); Sandbox.Tick(1); }
    TestTrue(TEXT("I walk"), FVector2D::Distance(Anchor(Mine, 0), From) > 100.0);
    Put(Mine, 0, Anchor(Theirs, 0) + FVector2D(-150, 0));
    C->BeginSandboxFight();
    TestFalse(TEXT("no longer held"), C->IsSandboxHeld());
    Sandbox.Tick(300);
    TestTrue(TEXT("now they fight"), !Mine->GetAnchor(0) || Mine->GetHealth(0) < MyHealth);
    return true;
}

UNIT_TEST(FUnitRestartTest, "Restart")
bool FUnitRestartTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    FSandboxTestSetup Random;   // everything rolled
    C->StartSandboxTest(Random);
    Sandbox.Tick(2);
    TArray<FName> Ids;
    TArray<bool> Passive;
    TArray<FVector2D> Spots;
    for (int32 Group = 0; Group < C->GetEnemyCommands()->GetGroupCount(); ++Group)
    {
        Ids.Add(C->GetEnemyCommands()->GetUnit(Group)->Id);
        Passive.Add(C->GetEnemyCommands()->IsPassive(Group));
        Spots.Add(Anchor(C->GetEnemyCommands(), Group));
    }
    const int32 MyHealth = C->GetCommands()->GetHealth(0);
    for (int32 Twice = 0; Twice < 2; ++Twice)
    {
        C->BeginSandboxFight();
        C->GetCommands()->DamageGroup(0, 100);
        C->GetEnemyCommands()->DamageGroup(0, 100);
        Put(C->GetEnemyCommands(), 0, FVector2D(0, -400));
        Sandbox.World->SpawnActor<ASandboxProjectile>(FVector(0, 0, 300), FRotator::ZeroRotator);
        C->RestartSandboxTest();
        Sandbox.Tick(2);
    }
    UGroupCommandComponent* Theirs = C->GetEnemyCommands();
    TestEqual(TEXT("same count"), Theirs->GetGroupCount(), Ids.Num());
    for (int32 Group = 0; Group < Theirs->GetGroupCount() && Group < Ids.Num(); ++Group)
    {
        TestEqual(TEXT("same type"), Theirs->GetUnit(Group)->Id, Ids[Group]);
        TestEqual(TEXT("same behaviour"), Theirs->IsPassive(Group), Passive[Group]);
        TestEqual(TEXT("full health"), Theirs->GetHealth(Group), Theirs->GetMaxHealth(Group));
        TestTrue(TEXT("back on its spot"), FVector2D::Distance(Anchor(Theirs, Group), Spots[Group]) < 30.0);
    }
    TestEqual(TEXT("my health"), C->GetCommands()->GetHealth(0), MyHealth);
    TestEqual(TEXT("no shots left"), Projectiles(Sandbox.World), 0);
    TestTrue(TEXT("held again"), C->IsSandboxHeld());
    return true;
}

UNIT_TEST(FUnitRestartSpotTest, "RestartKeepsSpot")
bool FUnitRestartSpotTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    C->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Sandbox.Tick(2);
    const FVector2D Spot(-1400, 500);
    Put(C->GetCommands(), 0, Spot);
    C->BeginSandboxFight();
    Put(C->GetCommands(), 0, FVector2D(-1000, -500));
    C->RestartSandboxTest();
    Sandbox.Tick(2);
    TestTrue(TEXT("where I placed it"), FVector2D::Distance(Anchor(C->GetCommands(), 0), Spot) < 50.0);
    TestTrue(TEXT("held"), C->IsSandboxHeld());
    return true;
}

UNIT_TEST(FUnitNoResultTest, "NoResult")
bool FUnitNoResultTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    C->StartSandboxTest(Setup(2, ESandboxMove::No, ESandboxChoice::No));
    C->BeginSandboxFight();
    for (int32 Group = 0; Group < 2; ++Group) { C->GetEnemyCommands()->DamageGroup(Group, 100000); }
    Sandbox.Tick(2);
    C->UpdateOutcome();
    TestTrue(TEXT("still in the match"), C->GetStep() == ESandboxStep::Match);
    TestTrue(TEXT("told how to go again"), C->GetNotice().Contains(TEXT("R to restart")));
    return true;
}

UNIT_TEST(FUnitLeaveTest, "LeaveThenMatch")
bool FUnitLeaveTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    C->StartSandboxTest(Setup(1, ESandboxMove::No, ESandboxChoice::No));
    Sandbox.Tick(2);
    Sandbox.GameMode->SpawnTeams(C, TeamFrom(TEXT("S1")), TeamFrom(TEXT("S1")));
    Sandbox.Tick(2);
    TestEqual(TEXT("full map"), MapCm(Sandbox.World), 20000.f);
    TestFalse(TEXT("not a sandbox fight"), C->IsSandboxTest());
    TestFalse(TEXT("not held"), C->IsSandboxHeld());
    for (int32 Group = 0; Group < C->GetEnemyCommands()->GetGroupCount(); ++Group)
    {
        TestFalse(TEXT("nobody passive"), C->GetEnemyCommands()->IsPassive(Group));
    }
    TestTrue(TEXT("a Commander"), C->GetCommands()->GetCommanderGroup() != INDEX_NONE);
    return true;
}

namespace UnitFight
{
    // A sandbox fight under way, the foes passive and on their far spots unless moved.
    void Begin(FSandboxTestWorld& Sandbox, const TCHAR* Unit)
    {
        FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
        Picks.Unit = Unit;
        Sandbox.Controller->StartSandboxTest(Picks);
        Sandbox.Tick(2);
        Sandbox.Controller->BeginSandboxFight();
    }
}

UNIT_TEST(FUnitReleaseTest, "Release")
bool FUnitReleaseTest::RunTest(const FString&)
{
    for (const TCHAR* Unit : { TEXT("Berserkers"), TEXT("Commander") })
    {
        FSandboxTestWorld Sandbox(true);
        ASandboxController* C = Sandbox.Controller;
        Begin(Sandbox, Unit);
        C->ToggleSandboxControl();
        TestTrue(TEXT("released"), C->IsControlReleased());
        const FVector2D Start = Anchor(C->GetCommands(), 0);
        for (int32 i = 0; i < 120; ++i) { C->MoveForward(1.f); Sandbox.Tick(1); }
        TestTrue(TEXT("movement keys do nothing"), FVector2D::Distance(Anchor(C->GetCommands(), 0), Start) < 20.0);
        C->ToggleCommandGroup(0);
        const FVector Goal(Start.X + 600.0, Start.Y, C->GetCommands()->GetAnchor(0)->GetActorLocation().Z);
        TestTrue(FString(Unit) + TEXT(" takes an order"), C->OrderMoveTo(Goal) > 0);
        Sandbox.Tick(300);
        TestTrue(TEXT("and gets there"), FVector2D::Distance(Anchor(C->GetCommands(), 0), FVector2D(Goal)) < 100.0);
        C->ToggleSandboxControl();
        const FVector2D There = Anchor(C->GetCommands(), 0);
        for (int32 i = 0; i < 60; ++i) { C->MoveForward(1.f); Sandbox.Tick(1); }
        TestTrue(TEXT("taken back, it walks"), FVector2D::Distance(Anchor(C->GetCommands(), 0), There) > 100.0);
    }
    return true;
}

UNIT_TEST(FUnitReleasedFightsTest, "ReleasedFights")
bool FUnitReleasedFightsTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    Begin(Sandbox, TEXT("Berserkers"));
    Put(C->GetEnemyCommands(), 0, Anchor(C->GetCommands(), 0) + FVector2D(600, 0));
    C->ToggleSandboxControl();
    const int32 Health = C->GetEnemyCommands()->GetHealth(0);
    int32 Shots = 0;
    for (int32 i = 0; i < 300; ++i) { Sandbox.Tick(1); Shots = FMath::Max(Shots, Projectiles(Sandbox.World)); }
    TestTrue(TEXT("strikes without being told"), C->GetEnemyCommands()->GetHealth(0) < Health);
    TestTrue(TEXT("and is seen to throw"), Shots > 0);

    // The front figure walks in by itself: its followers would hide one that just stood there.
    FSandboxTestWorld Melee(true);
    ASandboxController* M = Melee.Controller;
    Begin(Melee, TEXT("Warriors"));
    Put(M->GetEnemyCommands(), 0, Anchor(M->GetCommands(), 0) + FVector2D(0, 600));
    M->ToggleSandboxControl();
    const FVector2D Stood = Anchor(M->GetCommands(), 0);
    Melee.Tick(400);
    TestTrue(TEXT("the released front figure closes in"), Anchor(M->GetCommands(), 0).Y - Stood.Y > 200.0);
    return true;
}

UNIT_TEST(FUnitReleaseLossTest, "ReleaseSurvivesLosses")
bool FUnitReleaseLossTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    Begin(Sandbox, TEXT("Berserkers"));
    C->ToggleSandboxControl();
    C->ToggleCommandGroup(0);
    const FVector Start = C->GetCommands()->GetAnchor(0)->GetActorLocation();
    C->OrderMoveTo(Start + FVector(900, 0, 0));
    Sandbox.Tick(5);
    C->GetCommands()->GetAnchor(0)->Destroy();
    Sandbox.Tick(5);
    TestTrue(TEXT("still released"), C->IsControlReleased());
    const ASandboxDummy* Front = Cast<ASandboxDummy>(C->GetPawn());
    TestTrue(TEXT("the new front figure too"), Front && !Front->IsHandDriven());
    TestTrue(TEXT("keeps its order"), C->GetCommands()->GetOrder(0).Kind == EGroupOrder::Move);
    return true;
}

UNIT_TEST(FUnitReleaseRestartTest, "ReleaseRestart")
bool FUnitReleaseRestartTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
    Picks.bReleased = true;
    C->StartSandboxTest(Picks);
    Sandbox.Tick(2);
    TestTrue(TEXT("starts on its own"), C->IsControlReleased());
    C->ToggleSandboxControl();
    C->RestartSandboxTest();
    Sandbox.Tick(2);
    TestFalse(TEXT("restart keeps the state it was in"), C->IsControlReleased());
    return true;
}

UNIT_TEST(FUnitReleaseOnlySandboxTest, "ReleaseIsSandboxOnly")
bool FUnitReleaseOnlySandboxTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    Sandbox.GameMode->SpawnTeams(C, TeamFrom(TEXT("S1")), TeamFrom(TEXT("S1")));
    Sandbox.Tick(2);
    const int32 Controlled = C->GetCommands()->GetControlled();
    C->ToggleSandboxControl();
    TestFalse(TEXT("nothing released"), C->IsControlReleased());
    TestEqual(TEXT("same Group controlled"), C->GetCommands()->GetControlled(), Controlled);
    return true;
}

UNIT_TEST(FUnitShowHiddenTest, "ShowHidden")
bool FUnitShowHiddenTest::RunTest(const FString&)
{
    const auto Faded = [](const ASandboxDummy& Figure)
    {
        const UMaterialInterface* Material = Figure.GetMesh()->GetMaterial(0);
        return Material && Material->GetName() == TEXT("M_Ghost");
    };
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    // A lone foe: the ends of a wider Group show past the wall.
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::No);
    Picks.FoeUnit = TEXT("Commander");
    C->StartSandboxTest(Picks);
    C->GetSight()->bRevealAll = false;   // the test world shows everyone by default
    Sandbox.Tick(2);
    C->BeginSandboxFight();
    Sandbox.Tick(240);   // the wall hides the middle spot; past any reveal left over
    const TArray<ASandboxDummy*> Foes = C->GetEnemyCommands()->GetMembers(0);
    TestTrue(TEXT("there are foes"), Foes.Num() > 0);
    for (const ASandboxDummy* Foe : Foes) { TestTrue(TEXT("hidden and not drawn"), !Foe->IsSeen() && Foe->IsHidden()); }

    C->ToggleShowHidden();
    TestTrue(TEXT("showing"), C->IsShowingHidden());
    for (const ASandboxDummy* Foe : Foes) { TestTrue(TEXT("drawn faded, still Hidden"), !Foe->IsHidden() && !Foe->IsSeen() && Faded(*Foe)); }
    TestFalse(TEXT("cannot be picked"), C->PickEnemy(Foes[0]));
    const int32 Health = C->GetEnemyCommands()->GetHealth(0);
    Sandbox.Tick(180);
    TestEqual(TEXT("cannot be hurt"), C->GetEnemyCommands()->GetHealth(0), Health);

    C->ToggleShowHidden();
    for (const ASandboxDummy* Foe : Foes) { TestTrue(TEXT("not drawn again"), Foe->IsHidden()); }

    C->ToggleShowHidden();
    Put(C->GetEnemyCommands(), 0, Anchor(C->GetCommands(), 0) + FVector2D(0, 700));
    Sandbox.Tick(30);
    TestTrue(TEXT("once seen it looks itself"), Foes[0]->IsSeen() && !Foes[0]->IsHidden() && !Faded(*Foes[0]));

    C->RestartSandboxTest();
    Sandbox.Tick(30);
    TestFalse(TEXT("off after a restart"), C->IsShowingHidden());
    C->ToggleShowHidden();
    C->BeginSandboxFight();
    TestFalse(TEXT("off when a fight starts"), C->IsShowingHidden());

    FSandboxTestWorld Match(true);
    Match.GameMode->SpawnTeams(Match.Controller, TeamFrom(TEXT("S1")), TeamFrom(TEXT("S1")));
    Match.Tick(2);
    Match.Controller->ToggleShowHidden();
    TestFalse(TEXT("sandbox only"), Match.Controller->IsShowingHidden());
    return true;
}

UNIT_TEST(FUnitBlowLineTest, "BlowLine")
bool FUnitBlowLineTest::RunTest(const FString&)
{
    FArmyBlowReport Report;
    Report.Damage = 30;
    Report.Context.bContact = true;
    Report.Context.Side = EArmySide::Behind;
    Report.Context.bHigherGround = true;
    Report.Context.bTargetInTrees = true;   // trees only cover against shots
    TestEqual(TEXT("melee"), SandboxBlowLine(12.7f, TEXT("Berserkers"), TEXT("Orc Warriors"), Report),
        FString(TEXT("12s  Berserkers \u2192 Orc Warriors  30  melee, rear, higher ground")));
    Report.Damage = 9;
    Report.Context = FArmyBlowContext();
    Report.Context.bInRange = true;
    Report.Context.Side = EArmySide::Side;
    Report.Context.bTargetInTrees = true;
    TestEqual(TEXT("shot"), SandboxBlowLine(3.f, TEXT("Berserkers"), TEXT("Orc Warriors"), Report),
        FString(TEXT("3s  Berserkers \u2192 Orc Warriors  9  shot, side, trees")));
    return true;
}

UNIT_TEST(FUnitBlowReportsTest, "BlowReports")
bool FUnitBlowReportsTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    ASandboxController* C = Sandbox.Controller;
    FSandboxTestSetup Picks = Setup(1, ESandboxMove::No, ESandboxChoice::Yes);
    Picks.Unit = TEXT("Warriors");
    C->StartSandboxTest(Picks);
    Sandbox.Tick(2);
    Put(C->GetEnemyCommands(), 0, Anchor(C->GetCommands(), 0) + FVector2D(150, 0));
    TArray<FArmyBlowReport> Reports;
    C->GetBattle()->OnBlow.AddLambda([&Reports](const FArmyBlowReport& Report) { Reports.Add(Report); });
    Sandbox.Tick(60);
    TestEqual(TEXT("no time runs while held"), C->GetFightSeconds(), 0.f);
    C->BeginSandboxFight();
    const int32 Mine = C->GetCommands()->GetHealth(0), Theirs = C->GetEnemyCommands()->GetHealth(0);
    C->GetBattle()->Resolve();
    if (!TestEqual(TEXT("one report each way"), Reports.Num(), 2)) { return false; }
    for (const FArmyBlowReport& Report : Reports)
    {
        const int32 Lost = Report.AttackerSide == 0 ? Theirs - C->GetEnemyCommands()->GetHealth(0) : Mine - C->GetCommands()->GetHealth(0);
        TestEqual(TEXT("the damage is what was lost"), Report.Damage, Lost);
    }
    TestEqual(TEXT("one line each"), C->GetCombatLog().Num(), 2);
    TestTrue(TEXT("names"), C->GetCombatLog()[0].Contains(TEXT("Orc Warriors")));
    for (int32 i = 0; i < 10; ++i) { C->GetBattle()->Resolve(); }
    TestTrue(TEXT("keeps the last 12"), C->GetCombatLog().Num() <= 12);
    Sandbox.Tick(120);
    TestTrue(TEXT("the fight is timed"), C->GetFightSeconds() > 1.5f);
    C->GetEnemyCommands()->DamageGroup(0, 100000);
    Sandbox.Tick(5);
    const float Ended = C->GetFightSeconds();
    Sandbox.Tick(60);
    TestEqual(TEXT("time stops when a side is gone"), C->GetFightSeconds(), Ended);
    C->RestartSandboxTest();
    Sandbox.Tick(2);
    TestEqual(TEXT("log cleared"), C->GetCombatLog().Num(), 0);
    TestEqual(TEXT("time cleared"), C->GetFightSeconds(), 0.f);
    return true;
}

#endif
