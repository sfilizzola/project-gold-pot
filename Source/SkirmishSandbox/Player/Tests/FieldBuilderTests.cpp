#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishArrangeComponent.h"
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
    C->GetBuilder()->EnterTeamBuilder();
    TestEqual(TEXT("opens with nothing bought"), C->GetBuilder()->GetTeam().Units.Num(), 0);
    TestEqual(TEXT("Dwarves have 900"), C->GetBuilder()->GetTeam().Remaining(Rules), 900);
    for (int32 i = 0; i < 4; ++i) { TestTrue(TEXT("elite Brute or Guards fits"), C->GetBuilder()->BuilderAdd(TEXT("Brute"))); }
    TestFalse(TEXT("over budget is refused"), C->GetBuilder()->BuilderAdd(TEXT("Brute")));
    TestFalse(TEXT("an unknown one is refused"), C->GetBuilder()->BuilderAdd(TEXT("Dragons")));
    TestTrue(TEXT("removing frees the points"), C->GetBuilder()->BuilderRemove(TEXT("Brute")));
    TestEqual(TEXT("300 left"), C->GetBuilder()->GetTeam().Remaining(Rules), 300);
    C->GetBuilder()->SetArmy(ESkirmishArmy::Elves);
    TestEqual(TEXT("another army empties the team"), C->GetBuilder()->GetTeam().Units.Num(), 0);
    TestEqual(TEXT("Elves have 1,000"), C->GetBuilder()->GetTeam().Remaining(Rules), 1000);
    TestTrue(TEXT("the Commander alone may start"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    TestEqual(TEXT("one Group"), C->GetSelection()->GetGroupCount(), 1);
    TestTrue(TEXT("against a team"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount() > 0);
    return true;
}

#endif
