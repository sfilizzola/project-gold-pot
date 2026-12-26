#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SandboxOrderTestHelpers.h"
#include "SandboxMenu.h"
#include "SkirmishTeam.h"
#include "GeneratedMap.h"
#include "SandboxEnemy.h"
#include "SandboxProjectile.h"
#include "UI/SandboxHudState.h"
#include "UI/SandboxHudWidgets.h"
#include "UI/SandboxBuilderWidget.h"
#include "UI/SandboxMenuWidgets.h"
#include "Components/ProgressBar.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"

#define MENU_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Menu." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter) \
    bool Class::RunTest(const FString&)

MENU_TEST(FMenuStepsTest, "StepsForwardAndBack")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;

    C->EnterMainMenu();
    TestTrue(TEXT("main menu"), C->GetStep() == ESandboxStep::MainMenu);
    TestEqual(TEXT("no squad"), C->GetSquad().Num(), 0);
    TestTrue(TEXT("nobody possessed"), C->GetPawn() == nullptr);
    TestTrue(TEXT("cursor shown"), C->bShowMouseCursor);
    C->ContinueToBuilder();
    TestTrue(TEXT("continue does nothing on the main menu"), C->GetStep() == ESandboxStep::MainMenu);

    C->SetArmy(ESandboxArmy::OrcsAndGoblins);
    C->EnterNewGame();
    TestTrue(TEXT("new game"), C->GetStep() == ESandboxStep::NewGame);
    C->ContinueToBuilder();
    TestTrue(TEXT("builder"), C->GetStep() == ESandboxStep::Builder && C->IsInTeamBuilder());
    TestEqual(TEXT("only the Commander"), C->GetTeam().Num(), 1);
    const FString Team = C->GetTeam().ToString();

    C->MenuBack();
    TestTrue(TEXT("back to new game"), C->GetStep() == ESandboxStep::NewGame);
    C->MenuBack();
    TestTrue(TEXT("back to the main menu"), C->GetStep() == ESandboxStep::MainMenu);
    C->MenuBack();
    TestTrue(TEXT("no further back"), C->GetStep() == ESandboxStep::MainMenu);
    TestTrue(TEXT("the army is remembered"), C->GetArmy() == ESandboxArmy::OrcsAndGoblins);
    TestEqual(TEXT("the team is unchanged"), C->GetTeam().ToString(), Team);

    C->EnterNewGame();
    C->ContinueToBuilder();
    C->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true);
    TestTrue(TEXT("controller B leaves the builder"), C->GetStep() == ESandboxStep::NewGame);
    C->ContinueToBuilder();
    C->CancelPressed();
    TestTrue(TEXT("Esc leaves the builder"), C->GetStep() == ESandboxStep::NewGame);

    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    TestTrue(TEXT("match"), C->GetStep() == ESandboxStep::Match);
    C->MenuBack();
    TestTrue(TEXT("no menu back in a match"), C->GetStep() == ESandboxStep::Match);
    return true;
}

MENU_TEST(FMenuInputTest, "MatchInputIgnored")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    for (const ESandboxStep Step : { ESandboxStep::MainMenu, ESandboxStep::NewGame })
    {
        if (Step == ESandboxStep::NewGame) { C->EnterNewGame(); }
        const FString Team = C->GetTeam().ToString();
        C->ReturnToTeamBuilder();
        C->GamepadMenuPressed();
        TestFalse(TEXT("no start"), C->BuilderStart());
        TestFalse(TEXT("no add"), C->BuilderAdd(ESkirmishSelectionType::SmallGroup));
        TestTrue(TEXT("same screen"), C->GetStep() == Step);
        TestEqual(TEXT("same team"), C->GetTeam().ToString(), Team);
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
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    C->EnterNewGame();
    const int32 Seed = C->GetPreviewSeed();
    TestNotEqual(TEXT("a preview"), Seed, 0);
    TestEqual(TEXT("the preview is the map in the world"), MapSeed(Sandbox.World), Seed);
    C->ContinueToBuilder();
    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    TestEqual(TEXT("the match plays the shown seed"), MapSeed(Sandbox.World), Seed);
    C->ReturnToTeamBuilder();
    TestTrue(TEXT("rematch"), C->BuilderStart());
    TestNotEqual(TEXT("a rematch gets a new map"), MapSeed(Sandbox.World), Seed);
    return true;
}

MENU_TEST(FMenuRegenerateTest, "Regenerate")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    C->EnterNewGame();
    TestTrue(TEXT("can regenerate"), C->CanRegenerate());
    int32 Last = C->GetPreviewSeed();
    for (int32 i = 0; i < 2; ++i)
    {
        C->RegenerateMap();
        TestNotEqual(TEXT("a new seed"), C->GetPreviewSeed(), Last);
        Last = C->GetPreviewSeed();
        TestEqual(TEXT("one map, of that seed"), MapSeed(Sandbox.World), Last);
    }
    TestEqual(TEXT("no enemies"), MenuActors<ASandboxEnemy>(Sandbox.World).Num(), 0);
    TestEqual(TEXT("no shots"), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), 0);
    C->ContinueToBuilder();
    C->RegenerateMap();
    TestEqual(TEXT("not from the builder"), C->GetPreviewSeed(), Last);
    C->MenuBack();
    TestEqual(TEXT("back keeps the map"), C->GetPreviewSeed(), Last);
    return true;
}

MENU_TEST(FMenuFixedSeedTest, "FixedSeed")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=31")));
    C->EnterMainMenu();
    C->EnterNewGame();
    TestEqual(TEXT("the flag is previewed"), C->GetPreviewSeed(), 31);
    TestFalse(TEXT("no regenerate"), C->CanRegenerate());
    C->RegenerateMap();
    TestEqual(TEXT("kept"), C->GetPreviewSeed(), 31);
    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    TestEqual(TEXT("and played"), MapSeed(Sandbox.World), 31);
    FCommandLine::Set(*Launch);
    return true;
}

MENU_TEST(FMenuAfterMatchTest, "NewGameAfterMatch")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterTeamBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    const int32 Played = MapSeed(Sandbox.World);
    TestTrue(TEXT("enemies in the match"), MenuActors<ASandboxEnemy>(Sandbox.World).Num() > 0);
    Sandbox.World->SpawnActor<ASandboxProjectile>(FVector(0, 0, 2000), FRotator::ZeroRotator);
    C->ReturnToTeamBuilder();
    C->MenuBack();
    TestEqual(TEXT("New game shows the map just played"), C->GetPreviewSeed(), Played);
    C->MenuBack();
    C->EnterNewGame();
    TestNotEqual(TEXT("a new map"), C->GetPreviewSeed(), Played);
    TestEqual(TEXT("no enemies"), MenuActors<ASandboxEnemy>(Sandbox.World).Num(), 0);
    TestEqual(TEXT("no shots"), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), 0);
    return true;
}

MENU_TEST(FMenuFlatArenaTest, "FlatArena")
{
    FSandboxTestWorld Sandbox(false);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    C->EnterNewGame();
    TestEqual(TEXT("no map to preview"), C->GetPreviewSeed(), 0);
    TestFalse(TEXT("no regenerate"), C->CanRegenerate());
    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    return true;
}

MENU_TEST(FMenuArmyArtTest, "ArmyArt")
{
    TestEqual(TEXT("dwarves, yours"), EmblemTextureName(ESandboxArmy::Dwarves, false), FString(TEXT("T_Emblem_Dwarves")));
    TestEqual(TEXT("dwarves, theirs"), EmblemTextureName(ESandboxArmy::Dwarves, true), FString(TEXT("T_Emblem_Orcs")));
    TestEqual(TEXT("orcs, yours"), EmblemTextureName(ESandboxArmy::OrcsAndGoblins, false), FString(TEXT("T_Emblem_Orcs_Blue")));
    TestEqual(TEXT("orcs, theirs"), EmblemTextureName(ESandboxArmy::OrcsAndGoblins, true), FString(TEXT("T_Emblem_Dwarves_Red")));
    TestEqual(TEXT("dwarf portrait"), PortraitTextureName(ESandboxArmy::Dwarves, ESandboxPortrait::Small), FString(TEXT("T_Portrait_Small")));
    TestEqual(TEXT("orc portrait"), PortraitTextureName(ESandboxArmy::OrcsAndGoblins, ESandboxPortrait::Commander),
        FString(TEXT("T_Portrait_Orc_Commander")));

    TestEqual(TEXT("elves, yours"), EmblemTextureName(ESandboxArmy::Elves, false), FString(TEXT("T_Emblem_Elves")));
    TestEqual(TEXT("elves, theirs"), EmblemTextureName(ESandboxArmy::Elves, true), FString(TEXT("T_Emblem_Orcs")));
    TestEqual(TEXT("elf portrait"), PortraitTextureName(ESandboxArmy::Elves, ESandboxPortrait::Large), FString(TEXT("T_Portrait_Elf_Large")));

    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Controller->SetArmy(ESandboxArmy::OrcsAndGoblins);
    TestTrue(TEXT("the HUD gets the army"), BuildHudState(*Sandbox.Controller).Army == ESandboxArmy::OrcsAndGoblins);
    return true;
}

namespace
{
    template <class T>
    T* MakeMenuWidget(UWorld* World, const TCHAR* Asset)
    {
        UClass* Class = LoadClass<T>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset));
        return Class ? CreateWidget<T>(World, Class) : nullptr;
    }
}

MENU_TEST(FMenuMainScreenTest, "MainMenuAssets")
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    USandboxMainMenuWidget* Menu = MakeMenuWidget<USandboxMainMenuWidget>(Sandbox.World, TEXT("WBP_MainMenu"));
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
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    USandboxMainMenuWidget* Main = MakeMenuWidget<USandboxMainMenuWidget>(Sandbox.World, TEXT("WBP_MainMenu"));
    USandboxNewGameWidget* NewGame = MakeMenuWidget<USandboxNewGameWidget>(Sandbox.World, TEXT("WBP_NewGame"));
    if (!TestNotNull(TEXT("main menu"), Main) || !TestNotNull(TEXT("new game"), NewGame)) { return false; }
    TestTrue(TEXT("main menu complete"), Main->IsComplete());
    TestTrue(TEXT("new game complete"), NewGame->IsComplete());
    USandboxBuilderWidget* Builder = MakeMenuWidget<USandboxBuilderWidget>(Sandbox.World, TEXT("WBP_Builder"));
    if (!TestNotNull(TEXT("builder"), Builder)) { return false; }

    const auto Without = [this](const USandboxScreenWidget* Screen, auto& Slot, const TCHAR* What)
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
    Without(Builder, Builder->MediumRow, TEXT("no row"));
    Without(Builder, Builder->SmallRow->AddButton, TEXT("row without its button"));
    Without(Builder, Builder->StartButton, TEXT("no start"));
    Without(Builder, Builder->EnemyText, TEXT("no enemy value"));
    Without(Builder, Builder->NextEnemyButton, TEXT("no enemy arrow"));
    return true;
}

// Esc peels off one thing at a time, then opens the menu. The match goes on behind it, without the player's hands.
MENU_TEST(FMenuMatchTest, "MatchMenu")
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    FSandboxAim Ground;
    Ground.Kind = ESandboxAim::Ground;
    Ground.Point = FVector(600.f, 0.f, 0.f);

    C->ClickRecipient(1, false);
    C->BeginOrder(Ground, EOrderVerb::AttackMove);
    C->CancelPressed();
    TestFalse(TEXT("first the gesture"), C->IsPlacing());
    TestEqual(TEXT("not the selection"), C->GetRecipients().Num(), 1);
    TestFalse(TEXT("no menu yet"), C->IsMatchMenuOpen());
    C->CancelPressed();
    TestEqual(TEXT("then the selection"), C->GetRecipients().Num(), 0);
    TestFalse(TEXT("still no menu"), C->IsMatchMenuOpen());
    C->ClickRecipient(1, false);
    C->OrderMoveTo(FVector(1200.f, -600.f, 0.f));
    C->ClickRecipient(INDEX_NONE, false);
    C->CancelPressed();
    TestTrue(TEXT("then the menu"), C->IsMatchMenuOpen());
    TestTrue(TEXT("still in the match"), C->GetStep() == ESandboxStep::Match);
    TestTrue(TEXT("with a cursor"), C->bShowMouseCursor);

    // The match goes on; nothing reaches it from the player.
    const FVector Walker = At(C, 1), Own = At(C, 0);
    const FRotator Look = C->GetControlRotation();
    const double Before = Sandbox.World->GetTimeSeconds();
    for (int32 i = 0; i < 60; ++i)
    {
        C->MoveForward(1.f);
        C->MoveRight(1.f);
        C->LookYaw(1.f);
        C->LookPitch(1.f);
        C->LookYawRate(1.f);
        C->LookPitchRate(1.f);
        Sandbox.Tick(1);
    }
    TestFalse(TEXT("not paused"), Sandbox.World->IsPaused());
    TestEqual(TEXT("time runs as before"), Sandbox.World->GetTimeSeconds() - Before, 1.0, 0.02);
    TestTrue(TEXT("an ordered group walks on"), FVector::Dist2D(Walker, At(C, 1)) > 100.0);
    TestTrue(TEXT("you do not"), FVector::Dist2D(Own, At(C, 0)) < 5.0);
    TestTrue(TEXT("nor turn"), C->GetControlRotation().Equals(Look, 0.5));
    C->SelectPressed();
    Sandbox.Tick(5);
    TestEqual(TEXT("no attack"), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), 0);
    C->SelectReleased();
    C->TapNumber(1, false, 0.0);
    TestEqual(TEXT("no selection"), C->GetRecipients().Num(), 0);
    C->TacticalPressed(0.0);
    TestFalse(TEXT("no tactical view"), C->IsTacticalView());
    C->SelectAllForCommand();
    C->BeginOrder(Ground);
    TestFalse(TEXT("no order"), C->IsPlacing());
    C->ClickRecipient(INDEX_NONE, false);
    C->ToggleWheel();
    TestFalse(TEXT("no wheel"), C->IsWheelOpen());

    C->CloseMatchMenu();
    TestFalse(TEXT("closed"), C->IsMatchMenuOpen());
    TestFalse(TEXT("the cursor goes"), C->bShowMouseCursor);
    for (int32 i = 0; i < 30; ++i) { C->MoveForward(1.f); Sandbox.Tick(1); }
    TestTrue(TEXT("you walk again"), FVector::Dist2D(Own, At(C, 0)) > 50.0);

    // Whatever was held is let go.
    C->SelectPressed();
    const int32 Shots = MenuActors<ASandboxProjectile>(Sandbox.World).Num();
    TestTrue(TEXT("a held button fires"), Shots > 0);
    C->OpenMatchMenu();
    Sandbox.Tick(130);
    TestEqual(TEXT("until the menu opens"), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), Shots);
    C->CloseMatchMenu();
    Sandbox.Tick(130);
    TestEqual(TEXT("and does not start again"), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), Shots);
    C->SelectAllForCommand();
    C->BeginOrder(Ground);
    C->OpenMatchMenu();
    TestFalse(TEXT("a gesture is dropped"), C->IsPlacing() || C->EndOrder());
    C->CloseMatchMenu();
    C->ClickRecipient(INDEX_NONE, false);
    C->ToggleWheel();
    C->OpenMatchMenu();
    TestFalse(TEXT("the wheel closes"), C->IsWheelOpen());
    C->CloseMatchMenu();

    // A view that stays up is there again afterwards; one held up by Q is not, since its release never arrives.
    C->TacticalPressed(0.0);
    C->TacticalReleased(0.1);
    C->OpenMatchMenu();
    C->CloseMatchMenu();
    TestTrue(TEXT("tactical view kept"), C->IsTacticalView() && C->bShowMouseCursor);
    C->TacticalPressed(1.0);
    C->TacticalReleased(1.1);
    C->TacticalPressed(2.0);
    C->OpenMatchMenu();
    C->CloseMatchMenu();
    TestFalse(TEXT("a peek ends"), C->IsTacticalView() || C->bShowMouseCursor);

    // A controller's Menu button opens and closes it.
    C->GamepadMenuPressed();
    TestTrue(TEXT("Menu opens"), C->IsMatchMenuOpen() && C->GetStep() == ESandboxStep::Match);
    C->GamepadMenuPressed();
    TestFalse(TEXT("and closes"), C->IsMatchMenuOpen());

    // Everyone lost behind it: the menu keeps its cursor.
    C->TacticalPressed(0.0);
    C->TacticalReleased(0.1);
    C->OpenMatchMenu();
    for (ASandboxDummy* Dummy : TArray<TObjectPtr<ASandboxDummy>>(C->GetSquad())) { if (IsValid(Dummy)) { Dummy->Destroy(); } }
    Sandbox.Tick(5);
    TestTrue(TEXT("still open, with its cursor"), C->IsMatchMenuOpen() && C->bShowMouseCursor);
    C->CloseMatchMenu();
    TestFalse(TEXT("then none"), C->bShowMouseCursor);
    C->CancelPressed();
    TestTrue(TEXT("Esc still opens it with nobody left"), C->IsMatchMenuOpen());

    C->ReturnToTeamBuilder();
    TestFalse(TEXT("gone in the builder"), C->IsMatchMenuOpen());
    C->OpenMatchMenu();
    TestFalse(TEXT("and only for a match"), C->IsMatchMenuOpen());
    TestTrue(TEXT("rematch"), C->BuilderStart());
    TestFalse(TEXT("which starts without it"), C->IsMatchMenuOpen() || C->bShowMouseCursor);
    return true;
}

// A key still down from closing the menu repeats into the match, where the engine takes the first repeat for a press.
MENU_TEST(FMenuMatchHeldKeyTest, "HeldKeyDoesNotReopenMatchMenu")
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    if (!TestNotNull(TEXT("player input"), C->PlayerInput.Get())) { return false; }
    const auto Send = [C](const FKey& Key, EInputEvent Event)
    {
        static_cast<APlayerController*>(C)->InputKey(FInputKeyEventArgs(nullptr, FInputDeviceId::CreateFromInternalId(0), Key, Event, 1.f, false, 0));
        C->PlayerInput->ProcessInputStack({ C->InputComponent.Get() }, 1.f / 60.f, false);
    };
    for (const FKey& Key : { EKeys::Escape, EKeys::Gamepad_Special_Right })
    {
        Send(Key, IE_Repeat);
        TestFalse(Key.ToString() + TEXT(" repeating does not open it"), C->IsMatchMenuOpen());
        Send(Key, IE_Released);
        Send(Key, IE_Pressed);
        TestTrue(Key.ToString() + TEXT(" pressed does"), C->IsMatchMenuOpen());
        Send(Key, IE_Released);
        C->CloseMatchMenu();
    }
    return true;
}

MENU_TEST(FMenuMatchScreenTest, "MatchMenuAssets")
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    USandboxMatchMenuWidget* Menu = MakeMenuWidget<USandboxMatchMenuWidget>(Sandbox.World, TEXT("WBP_MatchMenu"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Menu)) { return false; }
    if (!TestTrue(TEXT("complete"), Menu->IsComplete())) { return false; }
    Menu->SetController(C);
    const auto Label = [](const USandboxButtonWidget* Button) { return Button->Label->GetText().ToString(); };
    const auto Click = [](const USandboxButtonWidget* Button) { Button->Button->OnClicked.Broadcast(); };
    const auto Shown = [](const UWidget* Widget) { return Widget->GetVisibility() != ESlateVisibility::Collapsed; };
    TestEqual(TEXT("first"), Label(Menu->ResumeButton), FString(TEXT("Resume")));
    TestEqual(TEXT("second"), Label(Menu->ControlsButton), FString(TEXT("Controls")));
    TestEqual(TEXT("third"), Label(Menu->BuilderButton), FString(TEXT("Back to team builder")));
    TestEqual(TEXT("last"), Label(Menu->ExitButton), FString(TEXT("Exit")));

    C->OpenMatchMenu();
    Click(Menu->ResumeButton);
    TestFalse(TEXT("Resume closes"), C->IsMatchMenuOpen());

    C->OpenMatchMenu();
    TestTrue(TEXT("the buttons, not the controls"), Shown(Menu->MenuPanel) && !Shown(Menu->ControlsPanel));
    Click(Menu->ControlsButton);
    TestTrue(TEXT("the controls, not the buttons"), !Shown(Menu->MenuPanel) && Shown(Menu->ControlsPanel));
    const FString Keys = Menu->LeftKeysText->GetText().ToString() + TEXT("\n") + Menu->RightKeysText->GetText().ToString();
    TArray<FString> Lines;
    Keys.ParseIntoArrayLines(Lines);
    for (const TCHAR* Key : { TEXT("1-7"), TEXT("Shift + 1-7"), TEXT("0 (zero)"), TEXT("Right click"), TEXT("E"), TEXT("C"), TEXT("X"), TEXT("V"),
        TEXT("F"), TEXT("H"), TEXT("Left click"), TEXT("Q"), TEXT("Tab"), TEXT("Esc") })
    {
        TestTrue(FString::Printf(TEXT("lists %s"), Key), Lines.Contains(Key));
    }
    const auto Count = [](const UTextBlock* Block)
    {
        TArray<FString> Rows;
        return Block->GetText().ToString().ParseIntoArrayLines(Rows, false);
    };
    TestEqual(TEXT("each key has its line"), Count(Menu->LeftKeysText), Count(Menu->LeftActionsText));
    TestEqual(TEXT("on both sides"), Count(Menu->RightKeysText), Count(Menu->RightActionsText));
    Menu->HandleBack();
    TestTrue(TEXT("back from the controls"), C->IsMatchMenuOpen() && Shown(Menu->MenuPanel) && !Shown(Menu->ControlsPanel));
    C->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    Click(Menu->ControlsButton);
    TestTrue(TEXT("a controller's own buttons"), Menu->LeftKeysText->GetText().ToString().Contains(TEXT("LT")));
    TestEqual(TEXT("as many lines"), Count(Menu->LeftKeysText) + Count(Menu->RightKeysText), Count(Menu->LeftActionsText) + Count(Menu->RightActionsText));
    Click(Menu->ControlsBackButton);

    Menu->HandleBack();
    TestFalse(TEXT("Esc on the menu closes it"), C->IsMatchMenuOpen());
    C->OpenMatchMenu();

    // Exit asks, and cancelling changes nothing. (Saying yes would quit the test run.)
    Click(Menu->ExitButton);
    TestTrue(TEXT("Exit asks"), Menu->Popup->IsOpen());
    TestEqual(TEXT("naming it"), Label(Menu->Popup->ConfirmButton), FString(TEXT("Quit game")));
    TestFalse(TEXT("the menu behind is off"), Menu->MenuPanel->GetIsEnabled());
    Click(Menu->Popup->CancelButton);
    TestTrue(TEXT("cancelled"), !Menu->Popup->IsOpen() && Menu->MenuPanel->GetIsEnabled() && C->IsMatchMenuOpen());

    Click(Menu->BuilderButton);
    TestTrue(TEXT("leaving asks"), Menu->Popup->IsOpen() && C->GetStep() == ESandboxStep::Match);
    TestEqual(TEXT("naming it"), Label(Menu->Popup->ConfirmButton), FString(TEXT("Leave match")));
    Menu->HandleBack();
    TestTrue(TEXT("Esc cancels the question only"), !Menu->Popup->IsOpen() && C->IsMatchMenuOpen());
    Click(Menu->BuilderButton);
    Click(Menu->Popup->ConfirmButton);
    TestTrue(TEXT("yes goes to the builder"), C->IsInTeamBuilder() && !C->IsMatchMenuOpen());

    return true;
}

MENU_TEST(FMenuBuilderScreenTest, "BuilderAssets")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->SetArmy(ESandboxArmy::Elves);
    C->EnterMainMenu();
    C->EnterNewGame();
    C->ContinueToBuilder();
    USandboxBuilderWidget* Screen = MakeMenuWidget<USandboxBuilderWidget>(Sandbox.World, TEXT("WBP_Builder"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen)) { return false; }
    TestTrue(TEXT("complete"), Screen->IsComplete());
    Screen->SetController(C);
    const auto Words = [](const UTextBlock* Block) { return Block->GetText().ToString(); };
    const auto Click = [](const USandboxButtonWidget* Button) { Button->Button->OnClicked.Broadcast(); };
    USandboxBuilderRowWidget* Small = Screen->SmallRow;
    USandboxBuilderRowWidget* Commander = Screen->CommanderRow;

    TestEqual(TEXT("heading"), Words(Screen->HeadingText), FString(TEXT("Build your team")));
    TestEqual(TEXT("army"), Words(Screen->ArmyText), FString(TEXT("Elves")));
    TestEqual(TEXT("points"), Words(Screen->PointsText), FString(TEXT("Points 150 / 1200")));
    TestEqual(TEXT("slots"), Words(Screen->SlotsText), FString(TEXT("Command slots 1 / 8, 1 character")));
    TestEqual(TEXT("small"), Words(Small->NameText), FString(TEXT("Small group (1)")));
    TestEqual(TEXT("its stats"), Words(Small->DetailText),
        FString(TEXT("150 points, 4 x Small, HP 12, Ranged 2, Melee 3, Defense 5, 6.0 m/s")));
    TestEqual(TEXT("commander chosen"), Words(Commander->CountText), FString(TEXT("1")));
    TestEqual(TEXT("why no second"), Words(Commander->ReasonText), FString(TEXT("Only one Commander")));
    TestFalse(TEXT("second refused"), Commander->AddButton->Button->GetIsEnabled());
    TestFalse(TEXT("nothing to remove"), Small->RemoveButton->Button->GetIsEnabled());
    TestTrue(TEXT("start allowed"), Screen->StartButton->Button->GetIsEnabled());
    // With only the Commander, a controller must still reach the other rows from its - button.
    USandboxBuilderRowWidget* Large = Screen->LargeRow;
    TestTrue(TEXT("up from Start"), Screen->Neighbour(Screen->StartButton, EUINavigation::Up) == Commander->RemoveButton);
    TestTrue(TEXT("up past a switched-off column"), Screen->Neighbour(Commander->RemoveButton, EUINavigation::Up) == Large->AddButton);
    TestTrue(TEXT("up the + column"), Screen->Neighbour(Large->AddButton, EUINavigation::Up) == Screen->MediumRow->AddButton);
    TestTrue(TEXT("down the + column"), Screen->Neighbour(Large->AddButton, EUINavigation::Down) == Commander->RemoveButton);
    TestTrue(TEXT("down to Start"), Screen->Neighbour(Commander->RemoveButton, EUINavigation::Down) == Screen->BackButton);
    TestTrue(TEXT("no further up"), Screen->Neighbour(Small->AddButton, EUINavigation::Up) == Small->AddButton);
    TestTrue(TEXT("left of a + with nothing to remove"), Screen->Neighbour(Large->AddButton, EUINavigation::Left) == Large->AddButton);
    TestTrue(TEXT("Back to the enemy picker"), Screen->Neighbour(Screen->BackButton, EUINavigation::Right) == Screen->PreviousEnemyButton);
    const UObject* Picture = Small->Portrait->GetBrush().GetResourceObject();
    TestEqual(TEXT("the army's portrait"), Picture ? Picture->GetName() : FString(), FString(TEXT("T_Portrait_Elf_Small")));

    Click(Small->AddButton);
    TestEqual(TEXT("added"), C->GetTeam().Num(), 2);
    TestEqual(TEXT("counted"), Words(Small->CountText), FString(TEXT("1")));
    TestEqual(TEXT("elf commander and four"), Words(Screen->SlotsText), FString(TEXT("Command slots 2 / 8, 5 characters")));
    C->SetArmy(ESandboxArmy::Dwarves);
    Screen->Refresh();
    TestEqual(TEXT("dwarf small group"), Words(Small->NameText), FString(TEXT("Berserkers (1)")));
    TestTrue(TEXT("three per group"), Words(Small->DetailText).Contains(TEXT("3 x Small")));
    TestEqual(TEXT("dwarf commander and three"), Words(Screen->SlotsText), FString(TEXT("Command slots 2 / 8, 4 characters")));
    C->SetArmy(ESandboxArmy::Elves);
    Screen->Refresh();
    TestEqual(TEXT("points follow"), Words(Screen->PointsText), FString(TEXT("Points 300 / 1200")));
    Click(Small->RemoveButton);
    TestEqual(TEXT("removed"), C->GetTeam().Num(), 1);

    TestTrue(TEXT("key 1"), Screen->HandleKey(EKeys::One, false));
    TestTrue(TEXT("key 2"), Screen->HandleKey(EKeys::Two, false));
    TestEqual(TEXT("two added"), C->GetTeam().Num(), 3);
    Screen->HandleKey(EKeys::One, true);
    TestEqual(TEXT("shift removes"), C->GetTeam().CountOf(ESkirmishSelectionType::SmallGroup), 0);
    Screen->HandleKey(EKeys::BackSpace, false);
    TestEqual(TEXT("undo"), C->GetTeam().Num(), 1);
    TestFalse(TEXT("other keys pass"), Screen->HandleKey(EKeys::Q, false));

    for (int32 i = 0; i < 7; ++i) { Screen->HandleKey(EKeys::Three, false); }
    TestEqual(TEXT("full"), Words(Small->ReasonText), FString(TEXT("No free slot")));
    TestFalse(TEXT("no more"), Small->AddButton->Button->GetIsEnabled());
    // Focus must not jump to Start match when the focused button switches off: A would start the match.
    TestTrue(TEXT("from a full Large + to its -"), Screen->FocusAfter(Screen->LargeRow->AddButton) == Screen->LargeRow->RemoveButton);
    TestTrue(TEXT("from a row with nothing on it to another row"),
        Screen->FocusAfter(Small->AddButton) == Screen->LargeRow->RemoveButton);

    while (C->GetTeam().Num() > 0) { Screen->HandleKey(EKeys::BackSpace, false); }
    TestFalse(TEXT("an empty team cannot start"), Screen->StartButton->Button->GetIsEnabled());

    Click(Screen->BackButton);
    TestTrue(TEXT("back"), C->GetStep() == ESandboxStep::NewGame);
    C->ContinueToBuilder();
    Screen->HandleKey(EKeys::Gamepad_Special_Right, false);
    TestTrue(TEXT("controller Menu starts"), C->GetStep() == ESandboxStep::Match);
    C->ReturnToTeamBuilder();
    Screen->Refresh();
    Click(Screen->StartButton);
    TestTrue(TEXT("the button starts"), C->GetStep() == ESandboxStep::Match);
    return true;
}

// The picker starts on what the flag or setting gives, is changed only in the builder and lasts between matches.
MENU_TEST(FMenuEnemyPickTest, "EnemyPickIsKept")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const ASandboxGameMode* Fresh = GetDefault<ASandboxGameMode>();
    TestTrue(TEXT("Mixed when nothing says otherwise"), Fresh->GetEnemyMix() == EEnemyMix::Mixed);
    TestTrue(TEXT("starts on the value given to the game mode"), C->GetEnemyMix() == EEnemyMix::Stopped);
    TestFalse(TEXT("no pick outside the builder"), C->BuilderSetEnemyMix(EEnemyMix::Moving));

    C->EnterTeamBuilder();
    TestTrue(TEXT("picked"), C->BuilderSetEnemyMix(EEnemyMix::MovingFighting));
    for (int32 Match = 0; Match < 2; ++Match)
    {
        TestTrue(TEXT("start"), C->BuilderStart());
        const TArray<ASandboxEnemy*> Enemies = MenuActors<ASandboxEnemy>(Sandbox.World);
        TestTrue(TEXT("enemies"), Enemies.Num() > 0);
        for (const ASandboxEnemy* Enemy : Enemies) { TestTrue(TEXT("the picked state"), Enemy->GetState() == EEnemyState::MovingFighting); }
        TestFalse(TEXT("no pick in a match"), C->BuilderSetEnemyMix(EEnemyMix::Moving));
        C->ReturnToTeamBuilder();
        TestTrue(TEXT("kept"), C->GetEnemyMix() == EEnemyMix::MovingFighting);
    }
    C->MenuBack();
    C->MenuBack();
    C->EnterNewGame();
    C->ContinueToBuilder();
    TestTrue(TEXT("kept through the menus"), C->GetEnemyMix() == EEnemyMix::MovingFighting);
    return true;
}

// Damaged, destroyed or re-stated enemies do not carry into the next match, on either kind of map.
MENU_TEST(FMenuEnemyResetTest, "RematchResetsEnemies")
{
    for (const bool bGenerated : { false, true })
    {
        FSandboxTestWorld Sandbox(bGenerated);
        if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FString Where = bGenerated ? TEXT("generated map") : TEXT("flat arena");
        C->EnterTeamBuilder();
        TestTrue(TEXT("start"), C->BuilderStart());
        const TArray<ASandboxEnemy*> First = MenuActors<ASandboxEnemy>(Sandbox.World);
        const int32 Count = First.Num();
        if (!TestTrue(TEXT("enemies to hurt"), Count >= 2)) { return false; }
        First[0]->ApplyHit(First[0]->GetMaxHitPoints());
        First[1]->ApplyHit(1);
        Sandbox.World->SpawnActor<ASandboxProjectile>(FVector(0, 0, 2000), FRotator::ZeroRotator);

        C->ReturnToTeamBuilder();
        C->BuilderSetEnemyMix(EEnemyMix::StoppedFighting);
        TestTrue(TEXT("rematch"), C->BuilderStart());
        const TArray<ASandboxEnemy*> Again = MenuActors<ASandboxEnemy>(Sandbox.World);
        TestEqual(*(Where + TEXT(": all there again")), Again.Num(), Count);
        TestEqual(*(Where + TEXT(": no old shots")), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), 0);
        for (const ASandboxEnemy* Enemy : Again)
        {
            TestEqual(*(Where + TEXT(": unhurt")), Enemy->GetHitPoints(), Enemy->GetMaxHitPoints());
            TestTrue(*(Where + TEXT(": the new pick")), Enemy->GetState() == EEnemyState::StoppedFighting);
        }
    }
    return true;
}

// The arrows go round the five choices, and the arrows and a controller reach them from the other buttons.
MENU_TEST(FMenuEnemyPickerScreenTest, "EnemyPicker")
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterTeamBuilder();
    USandboxBuilderWidget* Screen = MakeMenuWidget<USandboxBuilderWidget>(Sandbox.World, TEXT("WBP_Builder"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen)) { return false; }
    if (!TestTrue(TEXT("complete"), Screen->IsComplete())) { return false; }
    Screen->SetController(C);
    const auto Shown = [Screen]() { return Screen->EnemyText->GetText().ToString(); };
    const auto Click = [](const USandboxButtonWidget* Button) { Button->Button->OnClicked.Broadcast(); };

    TestEqual(TEXT("shows the current value"), Shown(), FString(TEXT("Stopped")));
    for (const TCHAR* Next : { TEXT("Stopped, fighting"), TEXT("Moving"), TEXT("Moving, fighting"), TEXT("Mixed"), TEXT("Stopped") })
    {
        Click(Screen->NextEnemyButton);
        TestEqual(TEXT("next"), Shown(), FString(Next));
    }
    Click(Screen->PreviousEnemyButton);
    TestEqual(TEXT("previous goes round too"), Shown(), FString(TEXT("Mixed")));
    TestTrue(TEXT("and is picked"), C->GetEnemyMix() == EEnemyMix::Mixed);

    const auto To = [Screen](USandboxButtonWidget* From, EUINavigation Direction) { return Screen->Neighbour(From, Direction); };
    TestTrue(TEXT("Start to the picker"), To(Screen->StartButton, EUINavigation::Left) == Screen->NextEnemyButton);
    TestTrue(TEXT("along it"), To(Screen->NextEnemyButton, EUINavigation::Left) == Screen->PreviousEnemyButton);
    TestTrue(TEXT("to Back"), To(Screen->PreviousEnemyButton, EUINavigation::Left) == Screen->BackButton);
    TestTrue(TEXT("no further"), To(Screen->BackButton, EUINavigation::Left) == Screen->BackButton);
    TestTrue(TEXT("Back to the picker"), To(Screen->BackButton, EUINavigation::Right) == Screen->PreviousEnemyButton);
    TestTrue(TEXT("picker to Start"), To(Screen->NextEnemyButton, EUINavigation::Right) == Screen->StartButton);
    TestTrue(TEXT("up from the left arrow"), To(Screen->PreviousEnemyButton, EUINavigation::Up) == Screen->CommanderRow->RemoveButton);
    TestTrue(TEXT("no further down"), To(Screen->NextEnemyButton, EUINavigation::Down) == Screen->NextEnemyButton);
    // Start is switched off without a Commander: the line stays connected.
    Screen->HandleKey(EKeys::BackSpace, false);
    TestTrue(TEXT("no Start to go to"), To(Screen->NextEnemyButton, EUINavigation::Right) == Screen->NextEnemyButton);
    TestTrue(TEXT("still back to Back"), To(Screen->PreviousEnemyButton, EUINavigation::Left) == Screen->BackButton);
    return true;
}

MENU_TEST(FMenuMapOnlyTest, "MapOnlyMinimap")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    USandboxMinimapWidget* Map = MakeMenuWidget<USandboxMinimapWidget>(Sandbox.World, TEXT("WBP_Minimap"));
    if (!TestNotNull(TEXT("minimap"), Map)) { return false; }
    TestTrue(TEXT("enemies in the world"), MenuActors<ASandboxEnemy>(Sandbox.World).Num() > 0);
    Map->ShowMapOnly();
    TestEqual(TEXT("no dots"), Map->GetMarkers().Num(), 0);
    TestTrue(TEXT("a picture of the plan"), Map->MapImage->GetBrush().GetResourceObject() != nullptr);
    return true;
}

MENU_TEST(FMenuNewGameScreenTest, "NewGameAssets")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    C->EnterNewGame();
    USandboxNewGameWidget* Screen = MakeMenuWidget<USandboxNewGameWidget>(Sandbox.World, TEXT("WBP_NewGame"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Screen)) { return false; }
    Screen->SetController(C);
    const auto Seed = [&]() { return Screen->SeedText->GetText().ToString(); };
    TestEqual(TEXT("seed"), Seed(), FString::Printf(TEXT("Map seed %d"), C->GetPreviewSeed()));
    TestEqual(TEXT("dwarves"), Screen->DwarfButton->Label->GetText().ToString(), FString(TEXT("Dwarves")));
    TestEqual(TEXT("orcs"), Screen->OrcButton->Label->GetText().ToString(), FString(TEXT("Orcs & Goblins")));
    TestTrue(TEXT("dwarves marked"), Screen->DwarfButton->Mark->GetVisibility() != ESlateVisibility::Collapsed);
    TestTrue(TEXT("orcs not"), Screen->OrcButton->Mark->GetVisibility() == ESlateVisibility::Collapsed);
    TestTrue(TEXT("regenerate has an icon"), Screen->RegenerateButton->Icon->GetBrush().GetResourceObject() != nullptr);

    Screen->OrcButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("orcs chosen"), C->GetArmy() == ESandboxArmy::OrcsAndGoblins);
    TestTrue(TEXT("orcs marked"), Screen->OrcButton->Mark->GetVisibility() != ESlateVisibility::Collapsed);
    TestEqual(TEXT("elves"), Screen->ElfButton->Label->GetText().ToString(), FString(TEXT("Elves")));
    Screen->ElfButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("elves chosen"), C->GetArmy() == ESandboxArmy::Elves);
    TestTrue(TEXT("only elves marked"), Screen->ElfButton->Mark->GetVisibility() != ESlateVisibility::Collapsed
        && Screen->OrcButton->Mark->GetVisibility() == ESlateVisibility::Collapsed);
    const FString Before = Seed();
    Screen->RegenerateButton->Button->OnClicked.Broadcast();
    TestNotEqual(TEXT("a new seed shown"), Seed(), Before);
    TestEqual(TEXT("and it is the map's"), Seed(), FString::Printf(TEXT("Map seed %d"), C->GetPreviewSeed()));
    Screen->ContinueButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("builder"), C->GetStep() == ESandboxStep::Builder);

    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=31")));
    C->MenuBack();
    Screen->SetController(C);
    TestFalse(TEXT("fixed seed disables regenerate"), Screen->RegenerateButton->Button->GetIsEnabled());
    TestEqual(TEXT("and says why"), Screen->ReasonText->GetText().ToString(), FString(TEXT("Seed fixed by launch option")));
    FCommandLine::Set(*Launch);
    Screen->HandleBack();
    TestTrue(TEXT("back to the main menu"), C->GetStep() == ESandboxStep::MainMenu);
    return true;
}

MENU_TEST(FMenuLaunchTest, "LaunchOpensMainMenu")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FString Launch = FCommandLine::Get();
    Sandbox.GameMode->SetTeamBuilderEnabled(true);
    FCommandLine::Set(*(Launch + TEXT(" -SandboxTeam=C1")));
    C->UnPossess();
    Sandbox.GameMode->RestartPlayer(C);
    TestTrue(TEXT("a launch team skips the menu"), C->GetStep() == ESandboxStep::Match);
    FCommandLine::Set(*Launch);
    C->UnPossess();
    Sandbox.GameMode->RestartPlayer(C);
    TestTrue(TEXT("a plain launch opens the main menu"), C->GetStep() == ESandboxStep::MainMenu);
    return true;
}

#endif
