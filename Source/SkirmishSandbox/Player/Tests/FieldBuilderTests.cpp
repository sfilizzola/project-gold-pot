#include "Player/SkirmishSelectionComponent.h"
#include "Characters/SkirmishArmyBodies.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSkirmishFieldBuilderTest, "Player.Field.BuilderBuysFromTheArmyList")
bool FSkirmishFieldBuilderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    C->EnterTeamBuilder();
    TestEqual(TEXT("opens with nothing bought"), C->GetTeam().Units.Num(), 0);
    TestEqual(TEXT("Dwarves have 900"), C->GetTeam().Remaining(Rules), 900);
    for (int32 i = 0; i < 4; ++i) { TestTrue(TEXT("elite Brute or Guards fits"), C->BuilderAdd(TEXT("Brute"))); }
    TestFalse(TEXT("over budget is refused"), C->BuilderAdd(TEXT("Brute")));
    TestFalse(TEXT("an unknown one is refused"), C->BuilderAdd(TEXT("Dragons")));
    TestTrue(TEXT("removing frees the points"), C->BuilderRemove(TEXT("Brute")));
    TestEqual(TEXT("300 left"), C->GetTeam().Remaining(Rules), 300);
    C->SetArmy(ESkirmishArmy::Elves);
    TestEqual(TEXT("another army empties the team"), C->GetTeam().Units.Num(), 0);
    TestEqual(TEXT("Elves have 1,000"), C->GetTeam().Remaining(Rules), 1000);
    TestTrue(TEXT("the Commander alone may start"), C->BuilderStart());
    C->BeginMatch();
    TestEqual(TEXT("one Group"), C->GetSelection()->GetGroupCount(), 1);
    TestTrue(TEXT("against a team"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount() > 0);
    return true;
}

#endif
