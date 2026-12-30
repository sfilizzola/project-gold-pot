#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "UI/SkirmishScreenComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishTestWorld.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Army/ArmyRulesSettings.h"
#include "Player/SkirmishMenu.h"
#include "Map/GeneratedMap.h"
#include "Characters/SkirmishProjectile.h"
#include "UI/SkirmishHudState.h"
#include "UI/SkirmishHudWidgets.h"
#include "UI/SkirmishBuilderWidget.h"
#include "Player/SkirmishLinkComponent.h"
#include "UI/SkirmishMatchScreens.h"
#include "UI/SkirmishMenuWidgets.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"

#define MENU_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.UI.Menu." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter) \
    bool Class::RunTest(const FString&)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FScreenWiringTest, "SkirmishSandbox.UI.StepChangeShowsItsScreen", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FScreenWiringTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    ASkirmishController* C = Skirmish.Controller;
    // There is no local player here, so no widget can be shown: what is checked is that a change reaches the screens.
    TestTrue(TEXT("screens follow the step"), C->GetFlow()->OnStepChanged.IsBoundToObject(C->GetScreens()));
    TestTrue(TEXT("the sandbox ends when the match is left"), C->GetFlow()->OnLeavingMatch.IsBoundToObject(C->GetSandbox()));
    return true;
}

MENU_TEST(FMenuStepsTest, "StepsForwardAndBack")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;

    C->GetFlow()->EnterMainMenu();
    TestTrue(TEXT("main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    TestEqual(TEXT("no squad"), C->GetSelection()->GetSquad().Num(), 0);
    TestTrue(TEXT("nobody possessed"), C->GetPawn() == nullptr);
    TestTrue(TEXT("cursor shown"), C->bShowMouseCursor);
    C->GetFlow()->ContinueToBuilder();
    TestTrue(TEXT("continue does nothing on the main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);

    C->GetBuilder()->SetArmy(ESkirmishArmy::OrcsAndGoblins);
    C->GetFlow()->EnterNewGame();
    TestTrue(TEXT("new game"), C->GetFlow()->GetStep() == ESkirmishStep::NewGame);
    C->GetFlow()->ContinueToBuilder();
    TestTrue(TEXT("builder"), C->GetFlow()->GetStep() == ESkirmishStep::Builder && C->GetFlow()->IsInTeamBuilder());
    TestEqual(TEXT("only the Commander"), C->GetBuilder()->GetTeam().NumGroups(), 1);
    const FString Team = C->GetBuilder()->GetTeam().ToString();

    C->GetFlow()->MenuBack();
    TestTrue(TEXT("back to new game"), C->GetFlow()->GetStep() == ESkirmishStep::NewGame);
    C->GetFlow()->MenuBack();
    TestTrue(TEXT("back to the main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    C->GetFlow()->MenuBack();
    TestTrue(TEXT("no further back"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    TestTrue(TEXT("the army is remembered"), C->GetBuilder()->GetArmy() == ESkirmishArmy::OrcsAndGoblins);
    TestEqual(TEXT("the team is unchanged"), C->GetBuilder()->GetTeam().ToString(), Team);

    C->GetFlow()->EnterNewGame();
    C->GetFlow()->ContinueToBuilder();
    C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true);
    TestTrue(TEXT("controller B leaves the builder"), C->GetFlow()->GetStep() == ESkirmishStep::NewGame);
    C->GetFlow()->ContinueToBuilder();
    C->CancelPressed();
    TestTrue(TEXT("Esc leaves the builder"), C->GetFlow()->GetStep() == ESkirmishStep::NewGame);

    C->GetFlow()->ContinueToBuilder();
    TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    TestTrue(TEXT("match"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    C->GetFlow()->MenuBack();
    TestTrue(TEXT("no menu back in a match"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    return true;
}

MENU_TEST(FMenuInputTest, "MatchInputIgnored")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetFlow()->EnterMainMenu();
    for (const ESkirmishStep Step : { ESkirmishStep::MainMenu, ESkirmishStep::NewGame })
    {
        if (Step == ESkirmishStep::NewGame) { C->GetFlow()->EnterNewGame(); }
        const FString Team = C->GetBuilder()->GetTeam().ToString();
        C->GetBuilder()->ReturnToTeamBuilder();
        C->GamepadMenuPressed();
        TestFalse(TEXT("no start"), C->GetBuilder()->BuilderStart());
        TestFalse(TEXT("no add"), C->GetBuilder()->BuilderAdd(TEXT("Guards")));
        TestTrue(TEXT("same screen"), C->GetFlow()->GetStep() == Step);
        TestEqual(TEXT("same team"), C->GetBuilder()->GetTeam().ToString(), Team);
    }
    return true;
}

namespace
{
    template <class T>
    TArray<T*> MenuActors(UWorld* World)
    {
        TArray<T*> Out;
        for (TActorIterator<T> It(World); It; ++It) { Out.Add(*It); }
        return Out;
    }

    // The seed of the only map in the world, or 0.
    int32 MapSeed(UWorld* World)
    {
        const TArray<AGeneratedMap*> Maps = MenuActors<AGeneratedMap>(World);
        return Maps.Num() == 1 ? Maps[0]->GetPlan().Seed : 0;
    }
}

MENU_TEST(FMenuSeedTest, "PreviewSeedIsPlayed")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    const int32 Seed = C->GetFlow()->GetPreviewSeed();
    TestNotEqual(TEXT("a preview"), Seed, 0);
    TestEqual(TEXT("the preview is the map in the world"), MapSeed(Skirmish.World), Seed);
    C->GetFlow()->ContinueToBuilder();
    C->GetFlow()->ContinueToBuilder();
    TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    TestEqual(TEXT("the match plays the shown seed"), MapSeed(Skirmish.World), Seed);
    C->GetBuilder()->ReturnToTeamBuilder();
    TestTrue(TEXT("rematch"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    TestNotEqual(TEXT("a rematch gets a new map"), MapSeed(Skirmish.World), Seed);
    return true;
}

MENU_TEST(FMenuRegenerateTest, "Regenerate")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    TestTrue(TEXT("can regenerate"), C->GetFlow()->CanRegenerate());
    int32 Last = C->GetFlow()->GetPreviewSeed();
    for (int32 i = 0; i < 2; ++i)
    {
        C->GetFlow()->RegenerateMap();
        TestNotEqual(TEXT("a new seed"), C->GetFlow()->GetPreviewSeed(), Last);
        Last = C->GetFlow()->GetPreviewSeed();
        TestEqual(TEXT("one map, of that seed"), MapSeed(Skirmish.World), Last);
    }
    TestEqual(TEXT("no enemies"), MenuActors<ASkirmishCharacter>(Skirmish.World).Num(), 0);
    TestEqual(TEXT("no shots"), MenuActors<ASkirmishProjectile>(Skirmish.World).Num(), 0);
    C->GetFlow()->ContinueToBuilder();
    C->GetFlow()->RegenerateMap();
    TestEqual(TEXT("not from the builder"), C->GetFlow()->GetPreviewSeed(), Last);
    C->GetFlow()->MenuBack();
    TestEqual(TEXT("back keeps the map"), C->GetFlow()->GetPreviewSeed(), Last);
    return true;
}

MENU_TEST(FMenuFixedSeedTest, "FixedSeed")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=31")));
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    TestEqual(TEXT("the flag is previewed"), C->GetFlow()->GetPreviewSeed(), 31);
    TestFalse(TEXT("no regenerate"), C->GetFlow()->CanRegenerate());
    C->GetFlow()->RegenerateMap();
    TestEqual(TEXT("kept"), C->GetFlow()->GetPreviewSeed(), 31);
    C->GetFlow()->ContinueToBuilder();
    TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    TestEqual(TEXT("and played"), MapSeed(Skirmish.World), 31);
    FCommandLine::Set(*Launch);
    return true;
}

MENU_TEST(FMenuAfterMatchTest, "NewGameAfterMatch")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetBuilder()->EnterTeamBuilder();
    TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    const int32 Played = MapSeed(Skirmish.World);
    TestTrue(TEXT("enemies in the match"), MenuActors<ASkirmishCharacter>(Skirmish.World).Num() > 0);
    Skirmish.World->SpawnActor<ASkirmishProjectile>(FVector(0, 0, 2000), FRotator::ZeroRotator);
    C->GetBuilder()->ReturnToTeamBuilder();
    C->GetFlow()->MenuBack();
    TestEqual(TEXT("New game shows the map just played"), C->GetFlow()->GetPreviewSeed(), Played);
    C->GetFlow()->MenuBack();
    C->GetFlow()->EnterNewGame();
    TestNotEqual(TEXT("a new map"), C->GetFlow()->GetPreviewSeed(), Played);
    TestEqual(TEXT("no enemies"), MenuActors<ASkirmishCharacter>(Skirmish.World).Num(), 0);
    TestEqual(TEXT("no shots"), MenuActors<ASkirmishProjectile>(Skirmish.World).Num(), 0);
    return true;
}

MENU_TEST(FMenuFlatArenaTest, "FlatArena")
{
    FSkirmishTestWorld Skirmish(false);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    TestEqual(TEXT("no map to preview"), C->GetFlow()->GetPreviewSeed(), 0);
    TestFalse(TEXT("no regenerate"), C->GetFlow()->CanRegenerate());
    C->GetFlow()->ContinueToBuilder();
    TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    return true;
}

MENU_TEST(FMenuArmyArtTest, "ArmyArt")
{
    TestEqual(TEXT("dwarves, yours"), EmblemTextureName(ESkirmishArmy::Dwarves, false), FString(TEXT("T_Emblem_Dwarves")));
    TestEqual(TEXT("orcs, yours"), EmblemTextureName(ESkirmishArmy::OrcsAndGoblins, false), FString(TEXT("T_Emblem_Orcs_Blue")));
    TestEqual(TEXT("orcs, theirs"), EmblemTextureName(ESkirmishArmy::OrcsAndGoblins, true), FString(TEXT("T_Emblem_Orcs")));
    TestEqual(TEXT("dwarf portrait"), PortraitTextureName(ESkirmishArmy::Dwarves, ESkirmishPortrait::Small), FString(TEXT("T_Portrait_Small")));
    TestEqual(TEXT("orc portrait"), PortraitTextureName(ESkirmishArmy::OrcsAndGoblins, ESkirmishPortrait::Commander),
        FString(TEXT("T_Portrait_Orc_Commander")));

    TestEqual(TEXT("elves, yours"), EmblemTextureName(ESkirmishArmy::Elves, false), FString(TEXT("T_Emblem_Elves")));
    TestEqual(TEXT("elf portrait"), PortraitTextureName(ESkirmishArmy::Elves, ESkirmishPortrait::Large), FString(TEXT("T_Portrait_Elf_Large")));

    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Controller->GetBuilder()->SetArmy(ESkirmishArmy::OrcsAndGoblins);
    TestTrue(TEXT("the HUD gets the army"), BuildHudState(*Skirmish.Controller).Army == ESkirmishArmy::OrcsAndGoblins);
    return true;
}

MENU_TEST(FMenuMirrorArmyTest, "MirrorArmyEmblem")
{
    TestEqual(TEXT("dwarves against dwarves"), EmblemTextureName(ESkirmishArmy::Dwarves, true), FString(TEXT("T_Emblem_Dwarves_Red")));
    TestEqual(TEXT("elves against elves"), EmblemTextureName(ESkirmishArmy::Elves, true), FString(TEXT("T_Emblem_Elves_Red")));
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(Skirmish.World);
    Versus->Join(0);
    Versus->Join(1);
    Versus->SubmitTeam(0, TEXT("Orcs:Guards"));
    Versus->SubmitTeam(1, TEXT("Orcs:Brute"));
    TestTrue(TEXT("the match says whose army it is"), BuildHudState(*Skirmish.Controller).EnemyArmy == ESkirmishArmy::OrcsAndGoblins);
    return true;
}

namespace
{
    // Takes everything from every Group of one side.
    void Wipe(UGroupCommandComponent* Side)
    {
        for (int32 Group = 0; Group < Side->GetRoster()->GetGroupCount(); ++Group) { Side->GetRoster()->DamageGroup(Group, 1000000); }
    }
}

MENU_TEST(FMenuOutcomeTest, "MatchEndsInAResult")
{
    const struct { bool bOurs, bTheirs; ESkirmishOutcome Outcome; const TCHAR* Name; } Cases[] = {
        { false, true, ESkirmishOutcome::FirstWins, TEXT("victory") },
        { true, false, ESkirmishOutcome::SecondWins, TEXT("defeat") },
        { true, true, ESkirmishOutcome::Draw, TEXT("draw") } };
    for (const auto& Case : Cases)
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        SpawnCodes(Skirmish, TEXT("C1,M1"));
        Skirmish.Tick(2);
        TestTrue(TEXT("running"), C->GetMatch()->GetOutcome() == ESkirmishOutcome::Ongoing && C->GetFlow()->GetStep() == ESkirmishStep::Match);
        if (Case.bOurs) { Wipe(C->GetMatch()->GetCommands()); }
        if (Case.bTheirs) { Wipe(C->GetMatch()->GetEnemyCommands()); }
        Skirmish.Tick(1);
        TestTrue(Case.Name, C->GetMatch()->GetOutcome() == Case.Outcome);
        TestTrue(TEXT("the result is shown"), C->GetFlow()->GetStep() == ESkirmishStep::Result);
        TestFalse(TEXT("match input stops"), C->GetOrderInput()->OrderContext(FSkirmishAim()));
        C->GetFlow()->OpenMatchMenu();
        TestFalse(TEXT("no match menu"), C->GetFlow()->IsMatchMenuOpen());
    }
    return true;
}

MENU_TEST(FMenuGiveUpTest, "GiveUpThenRematch")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetFlow()->EnterNewGame();
    C->GetFlow()->ContinueToBuilder();
    C->GetFlow()->GiveUp();
    TestTrue(TEXT("nothing to give up in the builder"), C->GetFlow()->GetStep() == ESkirmishStep::Builder && C->GetMatch()->GetOutcome() == ESkirmishOutcome::Ongoing);
    C->GetFlow()->Rematch();
    TestTrue(TEXT("nothing to repeat either"), C->GetFlow()->GetStep() == ESkirmishStep::Builder);
    TestTrue(TEXT("bought"), C->GetBuilder()->BuilderAdd(TEXT("Guards")));
    TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    Skirmish.Tick(2);
    const FString Team = C->GetBuilder()->GetTeam().ToString();
    C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 100);
    C->GetFlow()->OpenMatchMenu();
    C->GetFlow()->GiveUp();
    TestTrue(TEXT("a defeat"), C->GetMatch()->GetOutcome() == ESkirmishOutcome::SecondWins && C->GetFlow()->GetStep() == ESkirmishStep::Result);
    TestFalse(TEXT("the menu closed"), C->GetFlow()->IsMatchMenuOpen());

    C->GetFlow()->Rematch();
    TestTrue(TEXT("a rematch is arranged first"), C->GetFlow()->IsArranging());
    C->GetArrange()->BeginMatch();
    Skirmish.Tick(2);
    TestTrue(TEXT("a new match"), C->GetFlow()->GetStep() == ESkirmishStep::Match && C->GetMatch()->GetOutcome() == ESkirmishOutcome::Ongoing);
    TestEqual(TEXT("the same Team"), C->GetBuilder()->GetTeam().ToString(), Team);
    TestEqual(TEXT("at full strength"), C->GetMatch()->GetCommands()->GetRoster()->GetHealth(1), C->GetMatch()->GetCommands()->GetRoster()->GetMaxHealth(1));
    TestTrue(TEXT("against an enemy"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount() > 0);
    TestEqual(TEXT("and no figures left over"), EnemiesIn(Skirmish).Num() > 0, true);
    for (int32 Group = 0; Group < C->GetMatch()->GetEnemyCommands()->GetRoster()->GetGroupCount(); ++Group)
    {
        TestEqual(TEXT("enemy at full strength"), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetHealth(Group), C->GetMatch()->GetEnemyCommands()->GetRoster()->GetMaxHealth(Group));
    }

    C->GetFlow()->GiveUp();
    C->GetFlow()->EnterMainMenu();
    TestTrue(TEXT("back to the main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu && C->GetMatch()->GetOutcome() == ESkirmishOutcome::Ongoing);
    return true;
}

MENU_TEST(FMenuResultScreenTest, "ResultAssets")
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishResultWidget* Screen = MakeMenuWidget<USkirmishResultWidget>(Skirmish.World, TEXT("WBP_Result"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen)) { return false; }
    if (!TestTrue(TEXT("complete"), Screen->IsComplete())) { return false; }
    C->GetFlow()->GiveUp();
    Screen->SetController(C);
    TestEqual(TEXT("heading"), Screen->HeadingText->GetText().ToString(), FString(TEXT("Defeat")));
    TestEqual(TEXT("first"), Screen->RematchButton->Label->GetText().ToString(), FString(TEXT("Rematch")));
    TestEqual(TEXT("second"), Screen->MainMenuButton->Label->GetText().ToString(), FString(TEXT("Main menu")));
    TestTrue(TEXT("nothing to vote on alone"), Screen->NewMapButton->GetVisibility() == ESlateVisibility::Collapsed && Screen->NoteText->GetVisibility() == ESlateVisibility::Collapsed);
    Screen->MainMenuButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    return true;
}

MENU_TEST(FMenuVoteScreenTest, "ResultPutsTheRematchToTheVote")
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(Skirmish.World);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Versus)) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Versus->Join(0);
    Versus->Join(1);
    Versus->SubmitTeam(0, TEXT("Elves:Guards"));
    Versus->SubmitTeam(1, TEXT("Dwarves:Guards"));
    Versus->GiveUp(1);
    C->GetLink()->Follow();
    USkirmishResultWidget* Screen = MakeMenuWidget<USkirmishResultWidget>(Skirmish.World, TEXT("WBP_Result"));
    if (!TestTrue(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen && Screen->IsComplete())) { return false; }
    Screen->SetController(C);
    TestEqual(TEXT("heading"), Screen->HeadingText->GetText().ToString(), FString(TEXT("Victory")));
    TestEqual(TEXT("first"), Screen->RematchButton->Label->GetText().ToString(), FString(TEXT("Swap ends")));
    TestTrue(TEXT("second"), Screen->NewMapButton->GetVisibility() == ESlateVisibility::Visible && Screen->NewMapButton->Label->GetText().ToString() == TEXT("New map"));
    TestEqual(TEXT("asks"), Screen->NoteText->GetText().ToString(), FString(TEXT("Play again?")));
    Versus->VoteRematch(1, ESkirmishRematch::NewMap);
    Screen->SetController(C);
    TestEqual(TEXT("says what the other wants"), Screen->NoteText->GetText().ToString(), FString(TEXT("The other player wants a new map.")));
    TestEqual(TEXT("or that it waits"), USkirmishResultWidget::VoteText(ESkirmishRematch::Swap, ESkirmishRematch::None), FString(TEXT("Waiting for the other player.")));
    Screen->NewMapButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("agreed"), Versus->GetPhase() == ESkirmishPhase::Choosing);
    return true;
}

MENU_TEST(FMenuMainScreenTest, "MainMenuAssets")
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    USkirmishMainMenuWidget* Menu = MakeMenuWidget<USkirmishMainMenuWidget>(Skirmish.World, TEXT("WBP_MainMenu"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Menu)) { return false; }
    TestEqual(TEXT("title"), Menu->TitleText->GetText().ToString(), FString(TEXT("Fantasy Battles")));
    TestEqual(TEXT("first"), Menu->NewGameButton->Label->GetText().ToString(), FString(TEXT("New game")));
    TestEqual(TEXT("second"), Menu->SettingsButton->Label->GetText().ToString(), FString(TEXT("Settings")));
    TestEqual(TEXT("last"), Menu->ExitButton->Label->GetText().ToString(), FString(TEXT("Exit")));
    TestFalse(TEXT("no popup"), Menu->Popup->IsOpen());

    Menu->SettingsButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("settings open"), Menu->Popup->IsOpen());
    TestEqual(TEXT("heading"), Menu->Popup->Heading->GetText().ToString(), FString(TEXT("Settings")));
    TestEqual(TEXT("message"), Menu->Popup->Message->GetText().ToString(), FString(TEXT("There are no settings yet.")));
    TestTrue(TEXT("one button"), Menu->Popup->ConfirmButton->GetVisibility() == ESlateVisibility::Collapsed);
    TestFalse(TEXT("the menu behind is off"), Menu->NewGameButton->GetParent()->GetIsEnabled());
    Menu->HandleBack();
    TestFalse(TEXT("back closes it"), Menu->Popup->IsOpen());
    TestTrue(TEXT("the menu is on again"), Menu->NewGameButton->GetParent()->GetIsEnabled());

    Menu->ExitButton->Button->OnClicked.Broadcast();
    TestEqual(TEXT("asks first"), Menu->Popup->Heading->GetText().ToString(), FString(TEXT("Quit game?")));
    TestEqual(TEXT("cancel"), Menu->Popup->CancelButton->Label->GetText().ToString(), FString(TEXT("Cancel")));
    TestEqual(TEXT("named action"), Menu->Popup->ConfirmButton->Label->GetText().ToString(), FString(TEXT("Quit game")));
    Menu->Popup->CancelButton->Button->OnClicked.Broadcast();
    TestFalse(TEXT("cancelled"), Menu->Popup->IsOpen());
    return true;
}

// A nested asset that fails to load leaves its slot in the screen empty.
MENU_TEST(FMenuIncompleteTest, "IncompleteScreen")
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    USkirmishMainMenuWidget* Main = MakeMenuWidget<USkirmishMainMenuWidget>(Skirmish.World, TEXT("WBP_MainMenu"));
    USkirmishNewGameWidget* NewGame = MakeMenuWidget<USkirmishNewGameWidget>(Skirmish.World, TEXT("WBP_NewGame"));
    if (!TestNotNull(TEXT("main menu"), Main) || !TestNotNull(TEXT("new game"), NewGame)) { return false; }
    TestTrue(TEXT("main menu complete"), Main->IsComplete());
    TestTrue(TEXT("new game complete"), NewGame->IsComplete());
    USkirmishBuilderWidget* Builder = MakeMenuWidget<USkirmishBuilderWidget>(Skirmish.World, TEXT("WBP_Builder"));
    if (!TestNotNull(TEXT("builder"), Builder)) { return false; }

    const auto Without = [this](const USkirmishScreenWidget* Screen, auto& Slot, const TCHAR* What)
    {
        const auto Kept = Slot;
        Slot = nullptr;
        TestFalse(What, Screen->IsComplete());
        Slot = Kept;
    };
    Without(Main, Main->Popup, TEXT("no popup"));
    Without(Main, Main->NewGameButton, TEXT("no menu button"));
    Without(Main, Main->Popup->CancelButton, TEXT("no popup button"));
    Without(Main, Main->ExitButton->Button, TEXT("button without its insides"));
    Without(NewGame, NewGame->Minimap, TEXT("no minimap"));
    Without(NewGame, NewGame->ElfButton, TEXT("no army button"));
    Without(NewGame, NewGame->ContinueButton, TEXT("no continue"));
    Without(Builder, Builder->UnitList, TEXT("no list"));
    Without(Builder, Builder->CommanderButton, TEXT("no Commander"));
    Without(Builder, Builder->StartButton, TEXT("no start"));
    return true;
}

// Esc peels off one thing at a time, then opens the menu. The match goes on behind it, without the player's hands.
MENU_TEST(FMenuMatchTest, "MatchMenu")
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    FSkirmishAim Ground;
    Ground.Kind = ESkirmishAim::Ground;
    Ground.Point = FVector(600.f, 0.f, 0.f);

    C->GetSelection()->ClickRecipient(1, false);
    C->GetOrderInput()->BeginOrder(Ground, EOrderVerb::AttackMove);
    C->CancelPressed();
    TestFalse(TEXT("first the gesture"), C->GetOrderInput()->IsPlacing());
    TestEqual(TEXT("not the selection"), C->GetSelection()->GetRecipients().Num(), 1);
    TestFalse(TEXT("no menu yet"), C->GetFlow()->IsMatchMenuOpen());
    C->CancelPressed();
    TestEqual(TEXT("then the selection"), C->GetSelection()->GetRecipients().Num(), 0);
    TestFalse(TEXT("still no menu"), C->GetFlow()->IsMatchMenuOpen());
    C->GetSelection()->ClickRecipient(1, false);
    C->GetOrderInput()->OrderMoveTo(FVector(1200.f, -600.f, 0.f));
    C->GetSelection()->ClickRecipient(INDEX_NONE, false);
    C->CancelPressed();
    TestTrue(TEXT("then the menu"), C->GetFlow()->IsMatchMenuOpen());
    TestTrue(TEXT("still in the match"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    TestTrue(TEXT("with a cursor"), C->bShowMouseCursor);

    // The match goes on; nothing reaches it from the player.
    const FVector Walker = At(C, 1), Own = At(C, 0);
    const FRotator Look = C->GetControlRotation();
    const double Before = Skirmish.World->GetTimeSeconds();
    for (int32 i = 0; i < 60; ++i)
    {
        C->MoveForward(1.f);
        C->MoveRight(1.f);
        C->GetView()->LookYaw(1.f);
        C->GetView()->LookPitch(1.f);
        C->GetView()->LookYawRate(1.f);
        C->GetView()->LookPitchRate(1.f);
        Skirmish.Tick(1);
    }
    TestFalse(TEXT("not paused"), Skirmish.World->IsPaused());
    TestEqual(TEXT("time runs as before"), Skirmish.World->GetTimeSeconds() - Before, 1.0, 0.02);
    TestTrue(TEXT("an ordered group walks on"), FVector::Dist2D(Walker, At(C, 1)) > 100.0);
    TestTrue(TEXT("you do not"), FVector::Dist2D(Own, At(C, 0)) < 5.0);
    TestTrue(TEXT("nor turn"), C->GetControlRotation().Equals(Look, 0.5));
    C->GetOrderInput()->SelectPressed();
    Skirmish.Tick(5);
    TestEqual(TEXT("no attack"), MenuActors<ASkirmishProjectile>(Skirmish.World).Num(), 0);
    C->GetOrderInput()->SelectReleased();
    C->GetSelection()->TapNumber(1, false, 0.0);
    TestEqual(TEXT("no selection"), C->GetSelection()->GetRecipients().Num(), 0);
    C->GetView()->TacticalPressed(0.0);
    TestFalse(TEXT("no tactical view"), C->GetView()->IsTacticalView());
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->BeginOrder(Ground);
    TestFalse(TEXT("no order"), C->GetOrderInput()->IsPlacing());
    C->GetSelection()->ClickRecipient(INDEX_NONE, false);
    C->GetGamepad()->ToggleWheel();
    TestFalse(TEXT("no wheel"), C->GetGamepad()->IsWheelOpen());

    C->GetFlow()->CloseMatchMenu();
    TestFalse(TEXT("closed"), C->GetFlow()->IsMatchMenuOpen());
    TestFalse(TEXT("the cursor goes"), C->bShowMouseCursor);
    for (int32 i = 0; i < 30; ++i) { C->MoveForward(1.f); Skirmish.Tick(1); }
    TestTrue(TEXT("you walk again"), FVector::Dist2D(Own, At(C, 0)) > 50.0);

    // Whatever was being done is dropped.
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->ArmOrder(EKeys::T, EOrderVerb::Move);
    C->GetOrderInput()->BeginOrder(Ground);
    C->GetFlow()->OpenMatchMenu();
    TestFalse(TEXT("a gesture is dropped"), C->GetOrderInput()->IsPlacing() || C->GetOrderInput()->EndOrder());
    TestFalse(TEXT("and disarmed"), C->GetOrderInput()->IsArmed());
    C->GetOrderInput()->ArmOrder(EKeys::T, EOrderVerb::Move);
    TestFalse(TEXT("nothing arms behind the menu"), C->GetOrderInput()->IsArmed());
    C->GetFlow()->CloseMatchMenu();
    C->GetSelection()->ClickRecipient(INDEX_NONE, false);
    C->GetGamepad()->ToggleWheel();
    C->GetFlow()->OpenMatchMenu();
    TestFalse(TEXT("the wheel closes"), C->GetGamepad()->IsWheelOpen());
    C->GetFlow()->CloseMatchMenu();

    // A view that stays up is there again afterwards; one held up by Q is not, since its release never arrives.
    C->GetView()->TacticalPressed(0.0);
    C->GetView()->TacticalReleased(0.1);
    C->GetFlow()->OpenMatchMenu();
    C->GetFlow()->CloseMatchMenu();
    TestTrue(TEXT("tactical view kept"), C->GetView()->IsTacticalView() && C->bShowMouseCursor);
    C->GetView()->TacticalPressed(1.0);
    C->GetView()->TacticalReleased(1.1);
    C->GetView()->TacticalPressed(2.0);
    C->GetFlow()->OpenMatchMenu();
    C->GetFlow()->CloseMatchMenu();
    TestFalse(TEXT("a peek ends"), C->GetView()->IsTacticalView() || C->bShowMouseCursor);

    // A controller's Menu button opens and closes it.
    C->GamepadMenuPressed();
    TestTrue(TEXT("Menu opens"), C->GetFlow()->IsMatchMenuOpen() && C->GetFlow()->GetStep() == ESkirmishStep::Match);
    C->GamepadMenuPressed();
    TestFalse(TEXT("and closes"), C->GetFlow()->IsMatchMenuOpen());

    // Everyone lost behind it: the menu keeps its cursor.
    C->GetView()->TacticalPressed(0.0);
    C->GetView()->TacticalReleased(0.1);
    C->GetFlow()->OpenMatchMenu();
    for (ASkirmishCharacter* Character : TArray<TObjectPtr<ASkirmishCharacter>>(C->GetSelection()->GetSquad())) { if (IsValid(Character)) { Character->Destroy(); } }
    Skirmish.Tick(5);
    TestTrue(TEXT("still open, with its cursor"), C->GetFlow()->IsMatchMenuOpen() && C->bShowMouseCursor);
    C->GetFlow()->CloseMatchMenu();
    TestFalse(TEXT("then none"), C->bShowMouseCursor);
    C->CancelPressed();
    TestTrue(TEXT("Esc still opens it with nobody left"), C->GetFlow()->IsMatchMenuOpen());

    C->GetBuilder()->ReturnToTeamBuilder();
    TestFalse(TEXT("gone in the builder"), C->GetFlow()->IsMatchMenuOpen());
    C->GetFlow()->OpenMatchMenu();
    TestFalse(TEXT("and only for a match"), C->GetFlow()->IsMatchMenuOpen());
    TestTrue(TEXT("rematch"), C->GetBuilder()->BuilderStart());
    C->GetArrange()->BeginMatch();
    TestFalse(TEXT("which starts without it"), C->GetFlow()->IsMatchMenuOpen() || C->bShowMouseCursor);
    return true;
}

// A key still down from closing the menu repeats into the match, where the engine takes the first repeat for a press.
MENU_TEST(FMenuMatchHeldKeyTest, "HeldKeyDoesNotReopenMatchMenu")
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    if (!TestNotNull(TEXT("player input"), C->PlayerInput.Get())) { return false; }
    const auto Send = [C](const FKey& Key, EInputEvent Event)
    {
        static_cast<APlayerController*>(C)->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Key, Event, 1.f, false, 0));
        C->PlayerInput->ProcessInputStack({ C->InputComponent.Get() }, 1.f / 60.f, false);
    };
    for (const FKey& Key : { EKeys::Escape, EKeys::Gamepad_Special_Right })
    {
        Send(Key, IE_Repeat);
        TestFalse(Key.ToString() + TEXT(" repeating does not open it"), C->GetFlow()->IsMatchMenuOpen());
        Send(Key, IE_Released);
        Send(Key, IE_Pressed);
        TestTrue(Key.ToString() + TEXT(" pressed does"), C->GetFlow()->IsMatchMenuOpen());
        Send(Key, IE_Released);
        C->GetFlow()->CloseMatchMenu();
    }
    return true;
}

MENU_TEST(FMenuMatchScreenTest, "MatchMenuAssets")
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishMatchMenuWidget* Menu = MakeMenuWidget<USkirmishMatchMenuWidget>(Skirmish.World, TEXT("WBP_MatchMenu"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Menu)) { return false; }
    if (!TestTrue(TEXT("complete"), Menu->IsComplete())) { return false; }
    Menu->SetController(C);
    const auto Label = [](const USkirmishButtonWidget* Button) { return Button->Label->GetText().ToString(); };
    const auto Click = [](const USkirmishButtonWidget* Button) { Button->Button->OnClicked.Broadcast(); };
    const auto Shown = [](const UWidget* Widget) { return Widget->GetVisibility() != ESlateVisibility::Collapsed; };
    TestEqual(TEXT("first"), Label(Menu->ResumeButton), FString(TEXT("Resume")));
    TestEqual(TEXT("second"), Label(Menu->ControlsButton), FString(TEXT("Controls")));
    TestEqual(TEXT("third"), Label(Menu->BuilderButton), FString(TEXT("Back to team builder")));
    TestEqual(TEXT("last"), Label(Menu->ExitButton), FString(TEXT("Exit")));

    C->GetFlow()->OpenMatchMenu();
    Click(Menu->ResumeButton);
    TestFalse(TEXT("Resume closes"), C->GetFlow()->IsMatchMenuOpen());

    C->GetFlow()->OpenMatchMenu();
    TestTrue(TEXT("the buttons, not the controls"), Shown(Menu->MenuPanel) && !Shown(Menu->ControlsPanel));
    Click(Menu->ControlsButton);
    TestTrue(TEXT("the controls, not the buttons"), !Shown(Menu->MenuPanel) && Shown(Menu->ControlsPanel));
    const FString Keys = Menu->LeftKeysText->GetText().ToString() + TEXT("\n") + Menu->RightKeysText->GetText().ToString();
    TArray<FString> Lines;
    Keys.ParseIntoArrayLines(Lines);
    for (const TCHAR* Key : { TEXT("1-7"), TEXT("Shift + 1-7"), TEXT("0 (zero)"), TEXT("Right click"), TEXT("T"), TEXT("E"), TEXT("C"), TEXT("X"), TEXT("V"),
        TEXT("F"), TEXT("H"), TEXT("Left click"), TEXT("Q"), TEXT("Tab"), TEXT("Esc") })
    {
        TestTrue(FString::Printf(TEXT("lists %s"), Key), Lines.Contains(Key));
    }
    const auto Count = [](const UTextBlock* Block)
    {
        TArray<FString> Rows;
        return Block->GetText().ToString().ParseIntoArrayLines(Rows, false);
    };
    TestFalse(TEXT("no click targets an enemy"), Menu->LeftActionsText->GetText().ToString().Contains(TEXT("Target an enemy")));
    TestTrue(TEXT("C charges"), Menu->RightActionsText->GetText().ToString().Contains(TEXT("Charge")));
    TestEqual(TEXT("each key has its line"), Count(Menu->LeftKeysText), Count(Menu->LeftActionsText));
    TestEqual(TEXT("on both sides"), Count(Menu->RightKeysText), Count(Menu->RightActionsText));
    Menu->HandleBack();
    TestTrue(TEXT("back from the controls"), C->GetFlow()->IsMatchMenuOpen() && Shown(Menu->MenuPanel) && !Shown(Menu->ControlsPanel));
    C->GetGamepad()->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    Click(Menu->ControlsButton);
    TestTrue(TEXT("a controller's own buttons"), Menu->LeftKeysText->GetText().ToString().Contains(TEXT("LT")));
    TestEqual(TEXT("as many lines"), Count(Menu->LeftKeysText) + Count(Menu->RightKeysText), Count(Menu->LeftActionsText) + Count(Menu->RightActionsText));
    Click(Menu->ControlsBackButton);

    Menu->HandleBack();
    TestFalse(TEXT("Esc on the menu closes it"), C->GetFlow()->IsMatchMenuOpen());
    C->GetFlow()->OpenMatchMenu();

    // Exit asks, and cancelling changes nothing. (Saying yes would quit the test run.)
    Click(Menu->ExitButton);
    TestTrue(TEXT("Exit asks"), Menu->Popup->IsOpen());
    TestEqual(TEXT("naming it"), Label(Menu->Popup->ConfirmButton), FString(TEXT("Quit game")));
    TestFalse(TEXT("the menu behind is off"), Menu->MenuPanel->GetIsEnabled());
    Click(Menu->Popup->CancelButton);
    TestTrue(TEXT("cancelled"), !Menu->Popup->IsOpen() && Menu->MenuPanel->GetIsEnabled() && C->GetFlow()->IsMatchMenuOpen());

    Click(Menu->BuilderButton);
    TestTrue(TEXT("leaving asks"), Menu->Popup->IsOpen() && C->GetFlow()->GetStep() == ESkirmishStep::Match);
    TestEqual(TEXT("naming it"), Label(Menu->Popup->ConfirmButton), FString(TEXT("Leave match")));
    Menu->HandleBack();
    TestTrue(TEXT("Esc cancels the question only"), !Menu->Popup->IsOpen() && C->GetFlow()->IsMatchMenuOpen());
    Click(Menu->BuilderButton);
    Click(Menu->Popup->ConfirmButton);
    TestTrue(TEXT("yes goes to the builder"), C->GetFlow()->IsInTeamBuilder() && !C->GetFlow()->IsMatchMenuOpen());

    return true;
}

MENU_TEST(FMenuBuilderScreenTest, "BuilderAssets")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetBuilder()->SetArmy(ESkirmishArmy::OrcsAndGoblins);
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    C->GetFlow()->ContinueToBuilder();
    USkirmishBuilderWidget* Screen = MakeMenuWidget<USkirmishBuilderWidget>(Skirmish.World, TEXT("WBP_Builder"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen)) { return false; }
    TestTrue(TEXT("complete"), Screen->IsComplete());
    Screen->SetController(C);
    const auto Words = [](const UTextBlock* Block) { return Block->GetText().ToString(); };
    const auto Click = [](const USkirmishButtonWidget* Button) { Button->Button->OnClicked.Broadcast(); };
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    if (!TestEqual(TEXT("a row per Unit type"), Screen->UnitRows.Num(), Rules.FindList(ESkirmishArmy::OrcsAndGoblins)->Offered().Num())) { return false; }
    USkirmishBuilderRowWidget* First = Screen->UnitRows[0];
    USkirmishBuilderRowWidget* Last = Screen->UnitRows.Last();

    TestEqual(TEXT("heading"), Words(Screen->HeadingText), FString(TEXT("Build your team")));
    TestEqual(TEXT("army"), Words(Screen->ArmyText), FString(TEXT("Orcs & Goblins")));
    TestEqual(TEXT("points"), Words(Screen->PointsText), FString(TEXT("Points left 1000 of 1000")));
    TestEqual(TEXT("groups"), Words(Screen->SlotsText), FString(TEXT("Groups 1 / 8")));
    TestTrue(TEXT("the Commander is stated"), Words(Screen->CommanderButton->Label).Contains(TEXT("comes with the army")));
    TestEqual(TEXT("riders"), Words(Screen->UnitRows[5]->NameButton->Label), FString(TEXT("Goblin Wolf Riders (6)")));
    TestEqual(TEXT("first row"), Words(First->NameButton->Label), FString(TEXT("Tuskwall Orcs (1)")));
    TestFalse(TEXT("nothing to remove"), First->RemoveButton->Button->GetIsEnabled());
    TestTrue(TEXT("start allowed"), Screen->StartButton->Button->GetIsEnabled());
    // With nothing bought, a controller goes up and down the + column.
    TestTrue(TEXT("up from Start"), Screen->Neighbour(Screen->StartButton, EUINavigation::Up) == Last->AddButton);
    TestTrue(TEXT("up the + column"), Screen->Neighbour(Screen->UnitRows[1]->AddButton, EUINavigation::Up) == First->AddButton);
    TestTrue(TEXT("down to Back or Start"), Screen->Neighbour(Last->AddButton, EUINavigation::Down) == Screen->StartButton);
    TestTrue(TEXT("up to the Commander"), Screen->Neighbour(First->AddButton, EUINavigation::Up) == Screen->CommanderButton);
    TestTrue(TEXT("left of a + with nothing to remove"), Screen->Neighbour(First->AddButton, EUINavigation::Left) == First->NameButton);
    TestTrue(TEXT("Back to Start"), Screen->Neighbour(Screen->BackButton, EUINavigation::Right) == Screen->StartButton);

    Click(First->AddButton);
    TestEqual(TEXT("added"), C->GetBuilder()->GetTeam().Units.Num(), 1);
    TestEqual(TEXT("counted"), Words(First->CountText), FString(TEXT("1")));
    TestEqual(TEXT("points follow"), Words(Screen->PointsText), FString(TEXT("Points left 900 of 1000")));
    Click(First->RemoveButton);
    TestEqual(TEXT("removed"), C->GetBuilder()->GetTeam().Units.Num(), 0);

    TestTrue(TEXT("key 1"), Screen->HandleKey(EKeys::One, false));
    TestTrue(TEXT("key 2"), Screen->HandleKey(EKeys::Two, false));
    TestEqual(TEXT("two added"), C->GetBuilder()->GetTeam().Units.Num(), 2);
    Screen->HandleKey(EKeys::One, true);
    TestEqual(TEXT("shift removes"), C->GetBuilder()->GetTeam().Units.Num(), 1);
    Screen->HandleKey(EKeys::BackSpace, false);
    TestEqual(TEXT("undo"), C->GetBuilder()->GetTeam().Units.Num(), 0);
    TestFalse(TEXT("other keys pass"), Screen->HandleKey(EKeys::Q, false));

    for (int32 i = 0; i < 7; ++i) { Screen->HandleKey(EKeys::One, false); }
    TestEqual(TEXT("full"), Words(First->ReasonText), FString(TEXT("No free Group")));
    TestFalse(TEXT("no more"), First->AddButton->Button->GetIsEnabled());
    // Focus must not jump to Start match when the focused button switches off: A would start the match.
    TestTrue(TEXT("from a full + to its -"), Screen->FocusAfter(First->AddButton) == First->RemoveButton);
    TestTrue(TEXT("from a row with nothing on it to its name"), Screen->FocusAfter(Last->AddButton) == Last->NameButton);

    C->GetBuilder()->SetArmy(ESkirmishArmy::Dwarves);
    Screen->Refresh();
    TestEqual(TEXT("the other army's points"), Words(Screen->PointsText), FString(TEXT("Points left 900 of 900")));
    TestEqual(TEXT("guards"), Words(Screen->UnitRows[0]->NameButton->Label), FString(TEXT("Gate Wardens (1)")));
    TestEqual(TEXT("its Archers are Berserkers"), Words(Screen->UnitRows[2]->NameButton->Label), FString(TEXT("Berserkers (3)")));
    TestEqual(TEXT("brute"), Words(Screen->UnitRows.Last()->NameButton->Label), FString(TEXT("Forge Golem (7)")));

    Click(Screen->BackButton);
    TestTrue(TEXT("back"), C->GetFlow()->GetStep() == ESkirmishStep::NewGame);
    C->GetFlow()->ContinueToBuilder();
    Screen->HandleKey(EKeys::Gamepad_Special_Right, false);
    TestTrue(TEXT("controller Menu opens arranging"), C->GetFlow()->IsArranging());
    C->GamepadMenuPressed();
    TestTrue(TEXT("and again starts the match"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    C->GetBuilder()->ReturnToTeamBuilder();
    Screen->Refresh();
    Click(Screen->StartButton);
    TestTrue(TEXT("the button opens arranging"), C->GetFlow()->IsArranging());
    return true;
}

// Damaged, destroyed or re-stated enemies do not carry into the next match, on either kind of map.
MENU_TEST(FMenuEnemyResetTest, "RematchResetsEnemies")
{
    for (const bool bGenerated : { false, true })
    {
        FSkirmishTestWorld Skirmish(bGenerated);
        if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const FString Where = bGenerated ? TEXT("generated map") : TEXT("flat arena");
        C->GetBuilder()->EnterTeamBuilder();
        TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart());
        C->GetArrange()->BeginMatch();
        const int32 Figures = C->GetSelection()->GetSquad().Num();
        C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(0, 10);
        C->GetMatch()->GetEnemyCommands()->GetRoster()->DamageGroup(0, 10);
        Skirmish.World->SpawnActor<ASkirmishProjectile>(FVector(0, 0, 2000), FRotator::ZeroRotator);

        C->GetBuilder()->ReturnToTeamBuilder();
        TestTrue(TEXT("rematch"), C->GetBuilder()->BuilderStart());
        C->GetArrange()->BeginMatch();
        TestEqual(*(Where + TEXT(": ours all there again")), C->GetSelection()->GetSquad().Num(), Figures);
        TestEqual(*(Where + TEXT(": no old shots")), MenuActors<ASkirmishProjectile>(Skirmish.World).Num(), 0);
        for (const UGroupCommandComponent* Commands : { C->GetMatch()->GetCommands(), C->GetMatch()->GetEnemyCommands() })
        {
            for (int32 Group = 0; Group < Commands->GetRoster()->GetGroupCount(); ++Group)
            {
                TestEqual(*(Where + TEXT(": unhurt")), Commands->GetRoster()->GetHealth(Group), Commands->GetRoster()->GetMaxHealth(Group));
            }
        }
    }
    return true;
}

MENU_TEST(FMenuMapOnlyTest, "MapOnlyMinimap")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    USkirmishMinimapWidget* Map = MakeMenuWidget<USkirmishMinimapWidget>(Skirmish.World, TEXT("WBP_Minimap"));
    if (!TestNotNull(TEXT("minimap"), Map)) { return false; }
    TestTrue(TEXT("enemies in the world"), MenuActors<ASkirmishCharacter>(Skirmish.World).Num() > 0);
    Map->ShowMapOnly();
    TestEqual(TEXT("no dots"), Map->GetMarkers().Num(), 0);
    TestTrue(TEXT("a picture of the plan"), Map->MapImage->GetBrush().GetResourceObject() != nullptr);
    return true;
}

MENU_TEST(FMenuNewGameScreenTest, "NewGameAssets")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetFlow()->EnterMainMenu();
    C->GetFlow()->EnterNewGame();
    USkirmishNewGameWidget* Screen = MakeMenuWidget<USkirmishNewGameWidget>(Skirmish.World, TEXT("WBP_NewGame"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen)) { return false; }
    Screen->SetController(C);
    const auto Seed = [&]() { return Screen->SeedText->GetText().ToString(); };
    TestEqual(TEXT("seed"), Seed(), FString::Printf(TEXT("Map seed %d"), C->GetFlow()->GetPreviewSeed()));
    TestEqual(TEXT("dwarves"), Screen->DwarfButton->Label->GetText().ToString(), FString(TEXT("Dwarves")));
    TestEqual(TEXT("orcs"), Screen->OrcButton->Label->GetText().ToString(), FString(TEXT("Orcs & Goblins")));
    TestTrue(TEXT("dwarves marked"), Screen->DwarfButton->Mark->GetVisibility() != ESlateVisibility::Collapsed);
    TestTrue(TEXT("orcs not"), Screen->OrcButton->Mark->GetVisibility() == ESlateVisibility::Collapsed);
    TestTrue(TEXT("regenerate has an icon"), Screen->RegenerateButton->Icon->GetBrush().GetResourceObject() != nullptr);

    Screen->OrcButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("orcs chosen"), C->GetBuilder()->GetArmy() == ESkirmishArmy::OrcsAndGoblins);
    TestTrue(TEXT("orcs marked"), Screen->OrcButton->Mark->GetVisibility() != ESlateVisibility::Collapsed);
    TestTrue(TEXT("Elves can be chosen"), Screen->ElfButton->GetVisibility() != ESlateVisibility::Collapsed);
    Screen->ElfButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("elves chosen"), C->GetBuilder()->GetArmy() == ESkirmishArmy::Elves);
    TestTrue(TEXT("only elves marked"), Screen->ElfButton->Mark->GetVisibility() != ESlateVisibility::Collapsed
        && Screen->OrcButton->Mark->GetVisibility() == ESlateVisibility::Collapsed);
    const FString Before = Seed();
    Screen->RegenerateButton->Button->OnClicked.Broadcast();
    TestNotEqual(TEXT("a new seed shown"), Seed(), Before);
    TestEqual(TEXT("and it is the map's"), Seed(), FString::Printf(TEXT("Map seed %d"), C->GetFlow()->GetPreviewSeed()));
    Screen->ContinueButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("builder"), C->GetFlow()->GetStep() == ESkirmishStep::Builder);

    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=31")));
    C->GetFlow()->MenuBack();
    Screen->SetController(C);
    TestFalse(TEXT("fixed seed disables regenerate"), Screen->RegenerateButton->Button->GetIsEnabled());
    TestEqual(TEXT("and says why"), Screen->ReasonText->GetText().ToString(), FString(TEXT("Seed fixed by launch option")));
    FCommandLine::Set(*Launch);
    Screen->HandleBack();
    TestTrue(TEXT("back to the main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    return true;
}

MENU_TEST(FMenuLaunchTest, "LaunchOpensMainMenu")
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FString Launch = FCommandLine::Get();
    Skirmish.GameMode->SetTeamBuilderEnabled(true);
    FCommandLine::Set(*(Launch + TEXT(" -SandboxTeam=Elves:")));
    C->UnPossess();
    Skirmish.GameMode->RestartPlayer(C);
    TestTrue(TEXT("a launch team skips the menu"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    FCommandLine::Set(*Launch);
    C->UnPossess();
    Skirmish.GameMode->RestartPlayer(C);
    TestTrue(TEXT("a plain launch opens the main menu"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    return true;
}

#endif
