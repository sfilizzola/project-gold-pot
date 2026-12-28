#include "SandboxArmyBodies.h"
#include "SandboxOrderTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSandboxFieldSpawnTest, "Match.Field.SpawnsNewSquads")
bool FSandboxFieldSpawnTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FArmyTeam Player, Enemy;
    TestTrue(TEXT("player parses"), FArmyTeam::Parse(TEXT("Dwarves:Guards,Berserkers,Brute"), Rules, Player));
    TestTrue(TEXT("enemy parses"), FArmyTeam::Parse(TEXT("Elves:Riders"), Rules, Enemy));
    Sandbox.GameMode->SpawnTeams(C, Player, Enemy);
    if (!TestEqual(TEXT("Commander and three Groups"), C->GetGroupCount(), 4)) { return false; }
    TestEqual(TEXT("the enemy's Commander and Riders"), C->GetEnemyCommands()->GetGroupCount(), 2);
    const int32 Figures[] = { 1, 4, 3, 1 };
    const float Speeds[] = { 300.f, 300.f, 450.f, 300.f };   // Dwarf Commander, Guards, Berserkers, Brute
    for (int32 Group = 0; Group < 4; ++Group)
    {
        TestEqual(TEXT("figures"), C->GetGroupMembers(Group).Num(), Figures[Group]);
        TestEqual(TEXT("speed"), C->GetGroupAnchor(Group)->GetReach().SpeedCmPerSecond, Speeds[Group]);
        TestEqual(TEXT("one health pool, full"), C->GetCommands()->GetHealth(Group), C->GetCommands()->GetUnit(Group)->Stats.Health * Rules.Combat.HealthPerPoint);
    }
    TestTrue(TEXT("the Commander leads"), C->GetGroupAnchor(0)->IsCommander());
    TestTrue(TEXT("Berserkers use their own body"), C->GetGroupAnchor(2)->IsA<ASandboxBerserker>());
    TestFalse(TEXT("Guards do not"), C->GetGroupAnchor(1)->IsA<ASandboxBerserker>());
    TestEqual(TEXT("the Brute is bigger"), float(C->GetGroupAnchor(3)->GetActorScale3D().X), 1.5f);
    TestEqual(TEXT("Guards are not"), float(C->GetGroupAnchor(1)->GetActorScale3D().X), 1.f);
    TestTrue(TEXT("the team is kept"), C->GetTeam().Units == Player.Units && C->GetArmy() == ESandboxArmy::Dwarves);
    return true;
}

ORDER_TEST(FSandboxFieldDamageTest, "Orders.Field.FiguresFallWithHealth")
bool FSandboxFieldDamageTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("ready"), SpawnSpread(Sandbox, TEXT("C1,S1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    UGroupCommandComponent* Commands = C->GetCommands();
    // Guards: 4 figures share the pool.
    const int32 Full = Commands->GetMaxHealth(1);
    ASandboxDummy* Anchor = C->GetGroupAnchor(1);
    Commands->DamageGroup(1, Full / 4 - 1);
    TestEqual(TEXT("just short of a quarter: all stand"), C->GetGroupMembers(1).Num(), 4);
    Commands->DamageGroup(1, 1);
    TestEqual(TEXT("a quarter gone: three"), C->GetGroupMembers(1).Num(), 3);
    TestTrue(TEXT("hurt is noted"), Commands->GetSecondsSinceHurt(1) < 0.1);
    Commands->DamageGroup(1, Full / 2);
    TestEqual(TEXT("a quarter left: one"), C->GetGroupMembers(1).Num(), 1);
    TestTrue(TEXT("and it is the anchor"), C->GetGroupAnchor(1) == Anchor);

    // The one the player leads goes last.
    C->SelectGroup(2);
    APawn* Led = C->GetPawn();
    Commands->DamageGroup(2, Commands->GetMaxHealth(2) - 1);
    TestEqual(TEXT("one Archer left"), C->GetGroupMembers(2).Num(), 1);
    TestTrue(TEXT("the one being led"), C->GetPawn() == Led && C->GetGroupAnchor(2) == Led);
    Commands->DamageGroup(2, 1);
    TestEqual(TEXT("then the Group is gone"), C->GetGroupMembers(2).Num(), 0);
    Sandbox.Tick(2);
    TestTrue(TEXT("and control passes on"), C->GetPawn() && C->GetPawn() != Led);
    return true;
}

ORDER_TEST(FSandboxFieldBuilderTest, "Player.Field.BuilderBuysFromTheArmyList")
bool FSandboxFieldBuilderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    C->EnterTeamBuilder();
    TestEqual(TEXT("opens with nothing bought"), C->GetTeam().Units.Num(), 0);
    TestEqual(TEXT("Dwarves have 900"), C->GetTeam().Remaining(Rules), 900);
    for (int32 i = 0; i < 4; ++i) { TestTrue(TEXT("elite Brute or Guards fits"), C->BuilderAdd(TEXT("Brute"))); }
    TestFalse(TEXT("over budget is refused"), C->BuilderAdd(TEXT("Brute")));
    TestFalse(TEXT("an unknown one is refused"), C->BuilderAdd(TEXT("Dragons")));
    TestTrue(TEXT("removing frees the points"), C->BuilderRemove(TEXT("Brute")));
    TestEqual(TEXT("300 left"), C->GetTeam().Remaining(Rules), 300);
    C->SetArmy(ESandboxArmy::Elves);
    TestEqual(TEXT("another army empties the team"), C->GetTeam().Units.Num(), 0);
    TestEqual(TEXT("Elves have 1,000"), C->GetTeam().Remaining(Rules), 1000);
    TestTrue(TEXT("the Commander alone may start"), C->BuilderStart());
    C->BeginMatch();
    TestEqual(TEXT("one Group"), C->GetGroupCount(), 1);
    TestTrue(TEXT("against a team"), C->GetEnemyCommands()->GetGroupCount() > 0);
    return true;
}

ORDER_TEST(FSandboxFieldCommandLineTest, "Match.Field.CommandLineTeams")
bool FSandboxFieldCommandLineTest::RunTest(const FString&)
{
    const FString Launch = FCommandLine::Get();
    {
        FSandboxTestWorld Sandbox;
        FCommandLine::Set(*(Launch + TEXT(" -SandboxTeam=Elves:Riders -SandboxEnemyTeam=Orcs:Guards,Brute -log")));
        Sandbox.Controller->UnPossess();
        Sandbox.GameMode->RestartPlayer(Sandbox.Controller);
        TestEqual(TEXT("the named team"), Sandbox.Controller->GetGroupCount(), 2);
        TestEqual(TEXT("the named enemy"), Sandbox.Controller->GetEnemyCommands()->GetGroupCount(), 3);
    }
    {
        FSandboxTestWorld Sandbox;
        AddExpectedError(TEXT("Ignoring SandboxTeam=S1,M1"), EAutomationExpectedErrorFlags::Contains, 1);
        FCommandLine::Set(*(Launch + TEXT(" -SandboxTeam=S1,M1")));
        Sandbox.Controller->UnPossess();
        Sandbox.GameMode->RestartPlayer(Sandbox.Controller);
        TestEqual(TEXT("a bad team is ignored: the usual start"), Sandbox.Controller->GetGroupCount(), 4);
    }
    FCommandLine::Set(*Launch);
    return true;
}

#endif
