#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishTestWorld.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Army/ArmyRulesSettings.h"
#include "UI/SkirmishBuilderDetails.h"
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishMenuWidgets.h"
#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"

#define BUILDER_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.UI.Builder." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter) \
    bool Class::RunTest(const FString&)

BUILDER_TEST(FBuilderFactsTest, "Facts")
{
    FArmyRules Rules = UArmyRulesSettings::GetRules();
    const auto Facts = [&Rules](const TCHAR* Id, ESkirmishArmy Army = ESkirmishArmy::Dwarves)
    {
        const FArmyUnitType* Unit = Rules.FindUnit(Army, Id);
        return Unit ? UnitFacts(*Unit, Army, Rules) : FSkirmishUnitFacts();
    };
    const FSkirmishUnitFacts Wardens = Facts(TEXT("Guards"));
    TestEqual(TEXT("name"), Wardens.Name, FString(TEXT("Gate Wardens")));
    TestEqual(TEXT("cost"), Wardens.Cost, 100);
    TestEqual(TEXT("health"), Wardens.Health, 1120);
    TestEqual(TEXT("defense"), Wardens.DefensePercent, 50);
    TestEqual(TEXT("melee"), Wardens.Melee, 45);
    TestEqual(TEXT("no shot"), Wardens.Shot, 0);
    TestEqual(TEXT("speed"), Wardens.SpeedMs, 4.0);
    TestEqual(TEXT("blows"), Wardens.BlowSeconds, 1.25);
    TestEqual(TEXT("sight"), Wardens.SightM, 16.0);
    TestEqual(TEXT("a tough one says so"), Wardens.Summary, FString(TEXT("Absorbs 50% of incoming damage and moves at 4 m/s.")));
    const FSkirmishUnitFacts Marksmen = Facts(TEXT("Marksmen"), ESkirmishArmy::OrcsAndGoblins);
    TestEqual(TEXT("marksmen shot"), Marksmen.Shot, 75);
    TestEqual(TEXT("marksmen range"), Marksmen.RangeM, 25.0);
    TestEqual(TEXT("marksmen sight"), Marksmen.SightM, 16.0);
    TestEqual(TEXT("needs a spotter"), Marksmen.Summary, FString(TEXT("Shoots 25 m but sees 16 m: a spotter helps.")));
    const FSkirmishUnitFacts Pathfinders = Facts(TEXT("Pathfinders"), ESkirmishArmy::OrcsAndGoblins);
    TestEqual(TEXT("pathfinders shot"), Pathfinders.Shot, 60);
    TestEqual(TEXT("pathfinders range"), Pathfinders.RangeM, 20.0);
    TestEqual(TEXT("pathfinders sight"), Pathfinders.SightM, 40.0);
    TestEqual(TEXT("a plain shot"), Pathfinders.Summary, FString(TEXT("Shoots for 60 at up to 20 m.")));
    const FSkirmishUnitFacts Berserkers = Facts(TEXT("Berserkers"));
    TestEqual(TEXT("berserkers melee"), Berserkers.Melee, 45);
    TestEqual(TEXT("berserkers shot"), Berserkers.Shot, 45);
    TestEqual(TEXT("berserkers range"), Berserkers.RangeM, 10.0);
    TestEqual(TEXT("berserkers blows"), Berserkers.BlowSeconds, 0.85);
    const FSkirmishUnitFacts Warriors = Facts(TEXT("Warriors"));
    TestTrue(TEXT("up close"), Warriors.Summary.StartsWith(TEXT("Fights up close for ")));

    Rules.Combat.DefensePercentPerPoint = 5;
    TestEqual(TEXT("follows the rules"), Facts(TEXT("Guards")).DefensePercent, 25);
    return true;
}

BUILDER_TEST(FBuilderSelectionTest, "Selection")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetBuilder()->SetArmy(ESkirmishArmy::Dwarves);
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    C->GetFlow()->ContinueToBuilder();
    USkirmishBuilderWidget* Screen = MakeMenuWidget<USkirmishBuilderWidget>(Skirmish.World, TEXT("WBP_Builder"));
    if (!TestNotNull(TEXT("widget"), Screen) || !TestTrue(TEXT("complete"), Screen->IsComplete())) { return false; }
    Screen->SetController(C);
    const auto Team = [C]() { return C->GetBuilder()->GetTeam().ToString(); };
    const auto Click = [](const USkirmishButtonWidget* Button) { Button->Button->OnClicked.Broadcast(); };
    const auto Usable = [](const USkirmishButtonWidget* Button) { return Button->Button->GetIsEnabled(); };
    const auto Diamond = [](const USkirmishButtonWidget* Button) { return Button->Mark->GetVisibility() != ESlateVisibility::Collapsed; };

    TestEqual(TEXT("the first offered is selected"), Screen->GetSelected(), FName(TEXT("Guards")));
    TestTrue(TEXT("and marked"), Diamond(Screen->UnitRows[0]->NameButton));
    const FString Empty = Team();
    Screen->Select(TEXT("Marksmen"));
    Click(Screen->UnitRows[1]->NameButton);
    TestEqual(TEXT("a click selects"), Screen->GetSelected(), FName(TEXT("Warriors")));
    TestTrue(TEXT("one diamond"), Diamond(Screen->UnitRows[1]->NameButton) && !Diamond(Screen->UnitRows[0]->NameButton));
    TestEqual(TEXT("selecting never buys"), Team(), Empty);
    Screen->Select(TEXT("NoSuchUnit"));
    TestEqual(TEXT("nothing that is not offered"), Screen->GetSelected(), FName(TEXT("Warriors")));

    // Commander; one line per row; Back, Start.
    const auto Lines = Screen->Lines();
    if (!TestEqual(TEXT("lines"), Lines.Num(), Screen->UnitRows.Num() + 2)) { return false; }
    TestTrue(TEXT("the Commander has no - or +"), Lines[0].Num() == 1 && Lines[0][0] == Screen->CommanderButton);
    TestTrue(TEXT("a row is name, -, +"), Lines[1].Num() == 3 && Lines[1][0] == Screen->UnitRows[0]->NameButton
        && Lines[1][1] == Screen->UnitRows[0]->RemoveButton && Lines[1][2] == Screen->UnitRows[0]->AddButton);
    TestTrue(TEXT("Back, Start"), Lines.Last().Num() == 2 && Lines.Last()[1] == Screen->StartButton);
    Click(Screen->CommanderButton);
    TestEqual(TEXT("the Commander can be looked at"), Screen->GetSelected(), UArmyRulesSettings::GetRules().FindCommander(ESkirmishArmy::Dwarves)->Id);
    TestEqual(TEXT("and is not bought"), Team(), Empty);

    USkirmishBuilderRowWidget* First = Screen->UnitRows[0];
    USkirmishBuilderRowWidget* Second = Screen->UnitRows[1];
    USkirmishBuilderRowWidget* Last = Screen->UnitRows.Last();
    TestTrue(TEXT("down the + column"), Screen->Neighbour(First->AddButton, EUINavigation::Down) == Second->AddButton);
    TestTrue(TEXT("down the names"), Screen->Neighbour(First->NameButton, EUINavigation::Down) == Second->NameButton);
    TestTrue(TEXT("a switched-off - falls back to the name"), Screen->Neighbour(Screen->CommanderButton, EUINavigation::Down) == First->NameButton
        && Screen->Neighbour(First->AddButton, EUINavigation::Left) == First->NameButton);
    TestTrue(TEXT("down to Start"), Screen->Neighbour(Last->AddButton, EUINavigation::Down) == Screen->StartButton);
    TestTrue(TEXT("up from Start"), Screen->Neighbour(Screen->StartButton, EUINavigation::Up) == Last->AddButton);
    TestTrue(TEXT("up from a name to the Commander"), Screen->Neighbour(First->NameButton, EUINavigation::Up) == Screen->CommanderButton);

    // Keys as before.
    Screen->HandleKey(EKeys::One, false);
    Screen->HandleKey(EKeys::Two, false);
    Screen->HandleKey(EKeys::One, true);
    TestEqual(TEXT("add and shift remove"), C->GetBuilder()->GetTeam().Units.Num(), 1);
    Screen->HandleKey(EKeys::BackSpace, false);
    TestEqual(TEXT("undo"), C->GetBuilder()->GetTeam().Units.Num(), 0);

    // Seven of the Dwarves' 100-point Units fill the Groups and leave 200 points.
    for (int32 i = 0; i < 7; ++i) { Screen->HandleKey(EKeys::One, false); }
    TestEqual(TEXT("points left"), C->GetBuilder()->GetTeam().Remaining(UArmyRulesSettings::GetRules()), 200);
    TestFalse(TEXT("no free Group"), Usable(First->AddButton) || Usable(Second->AddButton));
    TestTrue(TEXT("names stay"), Usable(Second->NameButton));
    TestEqual(TEXT("why"), Second->ReasonText->GetText().ToString(), FString(TEXT("No free Group")));
    TestTrue(TEXT("focus to the same row's -"), Screen->FocusAfter(First->AddButton) == First->RemoveButton);
    TestTrue(TEXT("or to its name"), Screen->FocusAfter(Last->AddButton) == Last->NameButton);
    TestTrue(TEXT("never to Start"), Screen->FocusAfter(Screen->StartButton) == Screen->BackButton);

    C->GetBuilder()->SetArmy(ESkirmishArmy::OrcsAndGoblins);
    Screen->Refresh();
    TestEqual(TEXT("another Army drops the old selection"), Screen->GetSelected(), FName(TEXT("Guards")));
    Screen->Select(TEXT("Brute"));
    Screen->SetController(C);
    TestEqual(TEXT("on entry, the first again"), Screen->GetSelected(), FName(TEXT("Guards")));
    return true;
}

BUILDER_TEST(FBuilderDetailTest, "Detail")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetBuilder()->SetArmy(ESkirmishArmy::Dwarves);
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    C->GetFlow()->ContinueToBuilder();
    USkirmishBuilderWidget* Screen = MakeMenuWidget<USkirmishBuilderWidget>(Skirmish.World, TEXT("WBP_Builder"));
    if (!TestNotNull(TEXT("widget"), Screen) || !TestTrue(TEXT("complete"), Screen->IsComplete())) { return false; }
    Screen->SetController(C);
    const auto Words = [](const UTextBlock* Block) { return Block->GetText().ToString(); };
    const auto Picture = [](const UImage* Image) { const UObject* Art = Image->GetBrush().GetResourceObject(); return Art ? Art->GetName() : FString(); };

    // The test world plays by round numbers; Facts covers the shipped ones.
    Screen->Select(TEXT("Guards"));
    TestEqual(TEXT("name"), Words(Screen->DetailNameText), FString(TEXT("Gate Wardens")));
    TestEqual(TEXT("role"), Words(Screen->DetailRoleText), FString(TEXT("Guards")));
    TestEqual(TEXT("role icon"), Picture(Screen->DetailRoleIcon), FString(TEXT("T_Role_Guards")));
    TestEqual(TEXT("its own face"), Picture(Screen->DetailPortrait), FString(TEXT("T_Portrait_Unit_Dwarves_Guards")));
    TestTrue(TEXT("summary"), Words(Screen->DetailSummaryText).StartsWith(TEXT("Absorbs 50%")));
    const FString Values = Words(Screen->DetailValuesText);
    for (const TCHAR* Line : { TEXT("100 points"), TEXT("1120 HP shared"), TEXT("50% defense"), TEXT("30 melee"), TEXT("No ranged attack"), TEXT("3 m/s"), TEXT("20 m sight") })
    {
        TestTrue(Line, Values.Contains(Line));
    }
    TestFalse(TEXT("no figure count"), Values.Contains(TEXT("figure")));

    Screen->Select(TEXT("Berserkers"));
    TestTrue(TEXT("a shot and its range"), Words(Screen->DetailValuesText).Contains(TEXT("30 ranged at 10 m")));
    TestEqual(TEXT("selection alone follows"), Words(Screen->DetailNameText), FString(TEXT("Berserkers")));

    Screen->Select(UArmyRulesSettings::GetRules().FindCommander(ESkirmishArmy::Dwarves)->Id);
    TestTrue(TEXT("the Commander costs nothing"), Words(Screen->DetailValuesText).Contains(TEXT("Comes with the army")));

    C->GetBuilder()->SetArmy(ESkirmishArmy::Elves);
    Screen->Refresh();
    Screen->Select(UArmyRulesSettings::GetRules().FindCommander(ESkirmishArmy::Elves)->Id);
    TestEqual(TEXT("elf commander portrait"), Picture(Screen->DetailPortrait), FString(TEXT("T_Portrait_Unit_Elves_Commander")));
    TestEqual(TEXT("and the name"), Words(Screen->DetailNameText), UArmyRulesSettings::GetRules().FindCommander(ESkirmishArmy::Elves)->Name);
    Screen->Select(TEXT("Marksmen"));
    TestEqual(TEXT("elf marksmen portrait"), Picture(Screen->DetailPortrait), FString(TEXT("T_Portrait_Unit_Elves_Marksmen")));
    return true;
}

#endif
