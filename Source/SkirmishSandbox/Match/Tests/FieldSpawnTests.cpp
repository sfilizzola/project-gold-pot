#include "Characters/SandboxArmyBodies.h"
#include "TestSupport/SandboxOrderTestHelpers.h"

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
