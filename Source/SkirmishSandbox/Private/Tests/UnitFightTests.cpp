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

#endif
