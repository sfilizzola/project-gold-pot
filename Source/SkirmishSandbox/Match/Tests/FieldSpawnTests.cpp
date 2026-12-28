#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Match/SkirmishFieldComponent.h"
#include "Characters/SkirmishArmyBodies.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSkirmishFieldSpawnTest, "Match.Field.SpawnsNewSquads")
bool FSkirmishFieldSpawnTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FArmyTeam Player, Enemy;
    TestTrue(TEXT("player parses"), FArmyTeam::Parse(TEXT("Dwarves:Guards,Berserkers,Brute"), Rules, Player));
    TestTrue(TEXT("enemy parses"), FArmyTeam::Parse(TEXT("Elves:Riders"), Rules, Enemy));
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), Player, Enemy);
    if (!TestEqual(TEXT("Commander and three Groups"), C->GetSelection()->GetGroupCount(), 4)) { return false; }
    TestEqual(TEXT("the enemy's Commander and Riders"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(), 2);
    const int32 Figures[] = { 1, 4, 3, 1 };
    const float Speeds[] = { 300.f, 300.f, 450.f, 300.f };   // Dwarf Commander, Guards, Berserkers, Brute
    for (int32 Group = 0; Group < 4; ++Group)
    {
        TestEqual(TEXT("figures"), C->GetSelection()->GetGroupMembers(Group).Num(), Figures[Group]);
        TestEqual(TEXT("speed"), C->GetSelection()->GetGroupAnchor(Group)->GetReach().SpeedCmPerSecond, Speeds[Group]);
        TestEqual(TEXT("one health pool, full"), C->GetMatch()->GetCommands()->GetRoster()->GetHealth(Group), C->GetMatch()->GetCommands()->GetRoster()->GetUnit(Group)->Stats.Health * Rules.Combat.HealthPerPoint);
    }
    TestTrue(TEXT("the Commander leads"), C->GetSelection()->GetGroupAnchor(0)->IsCommander());
    TestTrue(TEXT("Berserkers use their own body"), C->GetSelection()->GetGroupAnchor(2)->IsA<ASkirmishBerserker>());
    TestFalse(TEXT("Guards do not"), C->GetSelection()->GetGroupAnchor(1)->IsA<ASkirmishBerserker>());
    TestTrue(TEXT("the Brute is a Forge Golem"), C->GetSelection()->GetGroupAnchor(3)->IsA<ASkirmishForgeGolem>());
    TestEqual(TEXT("Guards use native scale"), float(C->GetSelection()->GetGroupAnchor(1)->GetActorScale3D().X), 1.f);
    TestTrue(TEXT("the team is kept"), C->GetBuilder()->GetTeam().Units == Player.Units && C->GetBuilder()->GetArmy() == ESkirmishArmy::Dwarves);
    return true;
}

ORDER_TEST(FSkirmishFieldCommandLineTest, "Match.Field.CommandLineTeams")
bool FSkirmishFieldCommandLineTest::RunTest(const FString&)
{
    const FString Launch = FCommandLine::Get();
    {
        FSkirmishTestWorld Skirmish;
        FCommandLine::Set(*(Launch + TEXT(" -SandboxTeam=Elves:Riders -SandboxEnemyTeam=Orcs:Guards,Brute -log")));
        Skirmish.Controller->UnPossess();
        Skirmish.GameMode->RestartPlayer(Skirmish.Controller);
        TestEqual(TEXT("the named team"), Skirmish.Controller->GetSelection()->GetGroupCount(), 2);
        TestEqual(TEXT("the named enemy"), Skirmish.Controller->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(), 3);
    }
    {
        FSkirmishTestWorld Skirmish;
        AddExpectedError(TEXT("Ignoring SandboxTeam=S1,M1"), EAutomationExpectedErrorFlags::Contains, 1);
        FCommandLine::Set(*(Launch + TEXT(" -SandboxTeam=S1,M1")));
        Skirmish.Controller->UnPossess();
        Skirmish.GameMode->RestartPlayer(Skirmish.Controller);
        TestEqual(TEXT("a bad team is ignored: the usual start"), Skirmish.Controller->GetSelection()->GetGroupCount(), 4);
    }
    FCommandLine::Set(*Launch);
    return true;
}

#endif
