#include "UI/SandboxMenuWidgets.h"
#include "UI/SandboxMenuStyle.h"
#include "Player/SandboxController.h"
#include "Army/ArmyRulesSettings.h"
#include "UI/SandboxHudWidgets.h"
#include "Engine/Texture2D.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Styling/SlateTypes.h"

namespace
{
    // Square corners with a 2 px edge.
    FSlateRoundedBoxBrush Face(const FLinearColor& Fill, const FLinearColor& Edge)
    {
        return FSlateRoundedBoxBrush(Fill, 0.f, Edge, SandboxMenuStyle::Px(2.f));
    }

    FText Words(const TCHAR* Text) { return FText::FromString(Text); }

    bool Whole(const USandboxButtonWidget* Button) { return Button && Button->IsComplete(); }

    struct FControlLine { const TCHAR* Key; const TCHAR* Action; };
    const FControlLine KeysYou[] = {
        { TEXT("W A S D"), TEXT("Move") },
        { TEXT("Mouse"), TEXT("Look and aim") },
        { TEXT("Left click"), TEXT("Target an enemy") },
        { TEXT("Space"), TEXT("Jump") },
        { TEXT("Left Ctrl"), TEXT("Crouch") },
        { TEXT("Tab"), TEXT("Back to the Commander") },
        { TEXT("Q"), TEXT("Tactical view, hold to peek") },
        { TEXT("Q, then click"), TEXT("Select a group, drag for several") },
        { TEXT("Wheel"), TEXT("Zoom") },
        { TEXT("Middle click"), TEXT("Recentre the view") },
        { TEXT("Esc"), TEXT("Cancel, clear selection, menu") } };
    const FControlLine KeysGroups[] = {
        { TEXT("1-7"), TEXT("Select a group, twice to control it") },
        { TEXT("Shift + 1-7"), TEXT("Add or remove a group") },
        { TEXT("0 (zero)"), TEXT("Select all groups") },
        { TEXT("Right click"), TEXT("Move, attack or follow") },
        { TEXT("E"), TEXT("Attack-move") },
        { TEXT("C"), TEXT("Defend there") },
        { TEXT("V"), TEXT("Scout") },
        { TEXT("X"), TEXT("Stop and defend here") },
        { TEXT("F"), TEXT("Follow the Commander") },
        { TEXT("H"), TEXT("Hold fire on or off") } };
    const FControlLine PadYou[] = {
        { TEXT("Left stick"), TEXT("Move") },
        { TEXT("Right stick"), TEXT("Look and aim") },
        { TEXT("A"), TEXT("Jump") },
        { TEXT("B"), TEXT("Cancel an order, else crouch") },
        { TEXT("LB / RB"), TEXT("Control another group") },
        { TEXT("LT"), TEXT("Tactical view, hold to peek") },
        { TEXT("R3"), TEXT("Recentre the view") },
        { TEXT("Menu"), TEXT("This menu") } };
    const FControlLine PadGroups[] = {
        { TEXT("L3"), TEXT("Selection wheel") },
        { TEXT("D-pad right"), TEXT("Select all groups") },
        { TEXT("RT or X"), TEXT("Move, attack or follow") },
        { TEXT("D-pad up"), TEXT("Attack-move") },
        { TEXT("D-pad left"), TEXT("Stop and defend here") },
        { TEXT("Y"), TEXT("Follow the Commander") } };
}

bool USandboxButtonWidget::IsComplete() const
{
    return Button && Label && FocusRing && Mark && Icon;
}

bool USandboxPopupWidget::IsComplete() const
{
    return Heading && Message && Whole(CancelButton) && Whole(ConfirmButton);
}

bool USandboxMainMenuWidget::IsComplete() const
{
    return TitleText && Whole(NewGameButton) && Whole(SandboxButton) && Whole(SettingsButton) && Whole(ExitButton) && Popup && Popup->IsComplete();
}

bool USandboxNewGameWidget::IsComplete() const
{
    return HeadingText && ArmyText && SeedText && ReasonText && Minimap && Whole(DwarfButton) && Whole(OrcButton)
        && Whole(ElfButton) && Whole(RegenerateButton) && Whole(BackButton) && Whole(ContinueButton);
}

bool USandboxButtonWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && Button)
    {
        Button->OnClicked.AddDynamic(this, &USandboxButtonWidget::Clicked);
        if (FocusRing) { FocusRing->SetVisibility(ESlateVisibility::Hidden); }
        if (Mark) { Mark->SetVisibility(ESlateVisibility::Collapsed); }
        if (Icon) { Icon->SetVisibility(ESlateVisibility::Collapsed); }
    }
    return bFirst;
}

void USandboxButtonWidget::Setup(const FText& Text, ESandboxButtonKind Kind)
{
    using namespace SandboxMenuStyle;
    const FLinearColor Fill = Kind == ESandboxButtonKind::Primary ? Enamel() : Kind == ESandboxButtonKind::Danger ? Danger() : Raised();
    // Hover brightens by 15% and turns the edge gold, pressing darkens by 15%, disabled is iron.
    FButtonStyle Style = Button->GetStyle();
    Style.SetNormal(Face(Fill, Bronze()));
    Style.SetHovered(Face(Fill * 1.15f, Gold()));
    Style.SetPressed(Face(Fill * 0.85f, Gold()));
    Style.SetDisabled(Face(Iron(), Bronze()));
    Style.SetNormalForeground(Cream());
    Style.SetHoveredForeground(Cream());
    Style.SetPressedForeground(Cream());
    Style.SetDisabledForeground(Muted());
    Button->SetStyle(Style);
    Button->SetBackgroundColor(FLinearColor::White);
    Label->SetText(Text);
    Label->SetColorAndOpacity(FSlateColor::UseForeground());
}

void USandboxButtonWidget::SetSelected(bool bSelected)
{
    Mark->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void USandboxButtonWidget::SetIcon(UTexture2D* Texture)
{
    if (!Texture) { return; }   // the label stays
    FSlateBrush Brush;
    Brush.SetResourceObject(Texture);
    Brush.ImageSize = FVector2D(SandboxMenuStyle::Px(32.f));
    Icon->SetBrush(Brush);
    Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
    Label->SetVisibility(ESlateVisibility::Collapsed);
}

void USandboxButtonWidget::Focus()
{
    if (GetOwningLocalPlayer()) { Button->SetFocus(); }   // only a screen has focus to give
}

void USandboxButtonWidget::NativeOnAddedToFocusPath(const FFocusEvent& Event)
{
    Super::NativeOnAddedToFocusPath(Event);
    if (FocusRing) { FocusRing->SetVisibility(ESlateVisibility::HitTestInvisible); }
}

void USandboxButtonWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& Event)
{
    Super::NativeOnRemovedFromFocusPath(Event);
    if (FocusRing) { FocusRing->SetVisibility(ESlateVisibility::Hidden); }
}

void USandboxButtonWidget::Clicked()
{
    OnPressed.ExecuteIfBound();
}

bool USandboxPopupWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && CancelButton && ConfirmButton)
    {
        CancelButton->OnPressed.BindUObject(this, &USandboxPopupWidget::Close);
        ConfirmButton->OnPressed.BindWeakLambda(this, [this]() { OnConfirm.ExecuteIfBound(); });
        SetVisibility(ESlateVisibility::Collapsed);
    }
    return bFirst;
}

void USandboxPopupWidget::Open(const FText& HeadingText, const FText& MessageText, const FText& Cancel, const FText& Confirm)
{
    Heading->SetText(HeadingText);
    Message->SetText(MessageText);
    CancelButton->Setup(Cancel, ESandboxButtonKind::Normal);
    if (!Confirm.IsEmpty()) { ConfirmButton->Setup(Confirm, ESandboxButtonKind::Danger); }
    ConfirmButton->SetVisibility(Confirm.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    SetVisibility(ESlateVisibility::Visible);
    CancelButton->Focus();
}

void USandboxPopupWidget::Close()
{
    if (!IsOpen()) { return; }
    SetVisibility(ESlateVisibility::Collapsed);
    OnClosed.ExecuteIfBound();
}

void USandboxScreenWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    // A click on the scenery takes focus away, which would leave a controller with nothing to act on.
    if (DefaultFocus() && !HasFocusedDescendants() && !HasKeyboardFocus()) { DefaultFocus()->Focus(); }
}

FReply USandboxScreenWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right)
    {
        // One press, one step back: the Esc that opened a menu may still be down.
        if (!Event.IsRepeat()) { HandleBack(); }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

bool USandboxMainMenuWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && IsComplete())
    {
        TitleText->SetText(Words(SandboxMenuStyle::GameTitle));
        NewGameButton->Setup(Words(TEXT("New game")), ESandboxButtonKind::Primary);
        SandboxButton->Setup(Words(TEXT("Sandbox")), ESandboxButtonKind::Normal);
        SandboxButton->OnPressed.BindWeakLambda(this, [this]()
        {
            if (ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayer())) { Controller->EnterSandboxSetup(); }
        });
        SettingsButton->Setup(Words(TEXT("Settings")), ESandboxButtonKind::Normal);
        ExitButton->Setup(Words(TEXT("Exit")), ESandboxButtonKind::Normal);
        NewGameButton->OnPressed.BindWeakLambda(this, [this]()
        {
            if (ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayer())) { Controller->EnterNewGame(); }
        });
        SettingsButton->OnPressed.BindUObject(this, &USandboxMainMenuWidget::OpenSettings);
        ExitButton->OnPressed.BindUObject(this, &USandboxMainMenuWidget::AskToQuit);
        Popup->OnConfirm.BindWeakLambda(this, [this]()
        {
            UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
        });
        Popup->OnClosed.BindWeakLambda(this, [this]()
        {
            SetMenuEnabled(true);
            if (Opener.IsValid()) { Opener->Focus(); }
        });
    }
    return bFirst;
}

void USandboxMainMenuWidget::OpenSettings()
{
    Opener = SettingsButton;
    SetMenuEnabled(false);
    Popup->Open(Words(TEXT("Settings")), Words(TEXT("There are no settings yet.")), Words(TEXT("Back")), FText::GetEmpty());
}

void USandboxMainMenuWidget::AskToQuit()
{
    Opener = ExitButton;
    SetMenuEnabled(false);
    Popup->Open(Words(TEXT("Quit game?")), Words(TEXT("Return to the desktop?")), Words(TEXT("Cancel")), Words(TEXT("Quit game")));
}

// The buttons share a column; switching it off keeps focus and clicks inside the popup.
void USandboxMainMenuWidget::SetMenuEnabled(bool bEnabled)
{
    if (UPanelWidget* Column = NewGameButton->GetParent()) { Column->SetIsEnabled(bEnabled); }
}

void USandboxMainMenuWidget::HandleBack()
{
    Popup->Close();   // on the main menu itself there is nothing to go back to
}

USandboxButtonWidget* USandboxMainMenuWidget::DefaultFocus() const
{
    return Popup->IsOpen() ? Popup->CancelButton.Get() : NewGameButton.Get();
}

bool USandboxNewGameWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(Words(TEXT("New game")));
    ArmyText->SetText(Words(TEXT("Army")));
    DwarfButton->Setup(Words(TEXT("Dwarves")), ESandboxButtonKind::Normal);
    OrcButton->Setup(Words(TEXT("Orcs & Goblins")), ESandboxButtonKind::Normal);
    ElfButton->Setup(Words(TEXT("Elves")), ESandboxButtonKind::Normal);
    // An Army with nothing to field is not on the menu.
    const FArmyList* Elves = UArmyRulesSettings::GetRules().FindList(ESandboxArmy::Elves);
    if (!Elves || Elves->Offered().IsEmpty()) { ElfButton->SetVisibility(ESlateVisibility::Collapsed); }
    RegenerateButton->Setup(Words(TEXT("New map")), ESandboxButtonKind::Normal);
    RegenerateButton->SetIcon(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Icons/T_Icon_Regenerate.T_Icon_Regenerate"), nullptr, LOAD_NoWarn | LOAD_Quiet));
    BackButton->Setup(Words(TEXT("Back")), ESandboxButtonKind::Normal);
    ContinueButton->Setup(Words(TEXT("Continue")), ESandboxButtonKind::Primary);
    DwarfButton->OnPressed.BindUObject(this, &USandboxNewGameWidget::Choose, ESandboxArmy::Dwarves);
    OrcButton->OnPressed.BindUObject(this, &USandboxNewGameWidget::Choose, ESandboxArmy::OrcsAndGoblins);
    ElfButton->OnPressed.BindUObject(this, &USandboxNewGameWidget::Choose, ESandboxArmy::Elves);
    RegenerateButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->RegenerateMap(); Refresh(); }
    });
    BackButton->OnPressed.BindUObject(this, &USandboxNewGameWidget::HandleBack);
    ContinueButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->ContinueToBuilder(); }
    });
    return bFirst;
}

void USandboxNewGameWidget::SetController(ASandboxController* InController)
{
    Controller = InController;
    Refresh();
}

void USandboxNewGameWidget::Refresh()
{
    if (!Controller.IsValid()) { return; }
    const ESandboxArmy Army = Controller->GetArmy();
    DwarfButton->SetSelected(Army == ESandboxArmy::Dwarves);
    OrcButton->SetSelected(Army == ESandboxArmy::OrcsAndGoblins);
    ElfButton->SetSelected(Army == ESandboxArmy::Elves);

    const int32 Seed = Controller->GetPreviewSeed();
    const ESlateVisibility MapShown = Seed != 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    Minimap->SetVisibility(MapShown);
    SeedText->SetVisibility(MapShown);
    SeedText->SetText(Words(*FString::Printf(TEXT("Map seed %d"), Seed)));
    if (Seed != 0) { Minimap->ShowMapOnly(); }

    const bool bCan = Controller->CanRegenerate();
    RegenerateButton->Button->SetIsEnabled(bCan);
    ReasonText->SetVisibility(bCan ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    ReasonText->SetText(Words(Seed != 0 ? TEXT("Seed fixed by launch option") : TEXT("No map in the flat arena")));
}

void USandboxNewGameWidget::Choose(ESandboxArmy Army)
{
    if (!Controller.IsValid()) { return; }
    Controller->SetArmy(Army);
    Refresh();
}

void USandboxNewGameWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->MenuBack(); }
}

USandboxButtonWidget* USandboxNewGameWidget::DefaultFocus() const
{
    return ContinueButton;
}

bool USandboxMatchMenuWidget::IsComplete() const
{
    return MenuPanel && HeadingText && NoteText && Whole(ResumeButton) && Whole(ControlsButton) && Whole(GiveUpButton) && Whole(BuilderButton) && Whole(ExitButton)
        && ControlsPanel && ControlsHeadingText && LeftKeysText && LeftActionsText && RightKeysText && RightActionsText && ControlsNoteText
        && Whole(ControlsBackButton) && Popup && Popup->IsComplete();
}

bool USandboxMatchMenuWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(Words(TEXT("Menu")));
    NoteText->SetText(Words(TEXT("The battle goes on.")));
    ResumeButton->Setup(Words(TEXT("Resume")), ESandboxButtonKind::Primary);
    ControlsButton->Setup(Words(TEXT("Controls")), ESandboxButtonKind::Normal);
    GiveUpButton->Setup(Words(TEXT("Give up")), ESandboxButtonKind::Normal);
    BuilderButton->Setup(Words(TEXT("Back to team builder")), ESandboxButtonKind::Normal);
    ExitButton->Setup(Words(TEXT("Exit")), ESandboxButtonKind::Normal);
    ControlsHeadingText->SetText(Words(TEXT("Controls")));
    ControlsBackButton->Setup(Words(TEXT("Back")), ESandboxButtonKind::Normal);
    ControlsPanel->SetVisibility(ESlateVisibility::Collapsed);
    ResumeButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->CloseMatchMenu(); }
    });
    ControlsButton->OnPressed.BindUObject(this, &USandboxMatchMenuWidget::ShowControls, true);
    ControlsBackButton->OnPressed.BindUObject(this, &USandboxMatchMenuWidget::ShowControls, false);
    GiveUpButton->OnPressed.BindUObject(this, &USandboxMatchMenuWidget::AskToGiveUp);
    BuilderButton->OnPressed.BindUObject(this, &USandboxMatchMenuWidget::AskToLeave, false);
    ExitButton->OnPressed.BindUObject(this, &USandboxMatchMenuWidget::AskToLeave, true);
    Popup->OnConfirm.BindUObject(this, &USandboxMatchMenuWidget::Confirmed);
    Popup->OnClosed.BindWeakLambda(this, [this]()
    {
        MenuPanel->SetIsEnabled(true);
        if (Opener.IsValid()) { Opener->Focus(); }
    });
    return bFirst;
}

void USandboxMatchMenuWidget::SetController(ASandboxController* InController)
{
    Controller = InController;
    const bool bSandbox = IsSandbox();
    NoteText->SetText(Words(bSandbox ? TEXT("The test goes on.") : TEXT("The battle goes on.")));
    GiveUpButton->Setup(Words(bSandbox ? TEXT("Restart test") : TEXT("Give up")), ESandboxButtonKind::Normal);
    BuilderButton->Setup(Words(bSandbox ? TEXT("Back to sandbox setup") : TEXT("Back to team builder")), ESandboxButtonKind::Normal);
}

bool USandboxMatchMenuWidget::IsSandbox() const
{
    return Controller.IsValid() && Controller->IsSandboxTest();
}

void USandboxMatchMenuWidget::ShowControls(bool bShow)
{
    if (bShow)
    {
        const bool bGamepad = Controller.IsValid() && Controller->IsUsingGamepad();
        const auto Fill = [](TConstArrayView<FControlLine> Lines, UTextBlock& Keys, UTextBlock& Actions)
        {
            FString Left, Right;
            for (const FControlLine& Line : Lines)
            {
                const TCHAR* Break = Left.IsEmpty() ? TEXT("") : TEXT("\n");
                Left += FString(Break) + Line.Key;
                Right += FString(Break) + Line.Action;
            }
            Keys.SetText(FText::FromString(Left));
            Actions.SetText(FText::FromString(Right));
        };
        Fill(bGamepad ? MakeArrayView(PadYou) : MakeArrayView(KeysYou), *LeftKeysText, *LeftActionsText);
        Fill(bGamepad ? MakeArrayView(PadGroups) : MakeArrayView(KeysGroups), *RightKeysText, *RightActionsText);
        if (IsSandbox() && !bGamepad)
        {
            // Tab means something else here, and there are keys a match does not have.
            TArray<FControlLine> Lines(MakeArrayView(KeysYou));
            for (FControlLine& Line : Lines)
            {
                if (FCString::Strcmp(Line.Key, TEXT("Tab")) == 0) { Line.Action = TEXT("Release or take the unit"); }
            }
            Lines.Append({ { TEXT("Enter"), TEXT("Start the fight") }, { TEXT("G"), TEXT("Show hidden enemies") }, { TEXT("R"), TEXT("Restart the test") } });
            Fill(Lines, *LeftKeysText, *LeftActionsText);
        }
        ControlsNoteText->SetText(Words(bGamepad
            ? TEXT("Hold RT, X or D-pad up and aim to set which way the groups face.")
            : TEXT("Hold right click, E, C or V and drag to set which way the groups face.")));
    }
    MenuPanel->SetVisibility(bShow ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    ControlsPanel->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    (bShow ? ControlsBackButton : ControlsButton)->Focus();
}

void USandboxMatchMenuWidget::AskToLeave(bool bExit)
{
    Ask(bExit ? EAsk::Exit : EAsk::Leave, bExit ? ExitButton : BuilderButton);
}

void USandboxMatchMenuWidget::AskToGiveUp()
{
    // Restarting a test loses nothing, so it does not ask.
    if (IsSandbox())
    {
        Controller->CloseMatchMenu();
        Controller->RestartSandboxTest();
        return;
    }
    Ask(EAsk::GiveUp, GiveUpButton);
}

void USandboxMatchMenuWidget::Ask(EAsk What, USandboxButtonWidget* From)
{
    Asked = What;
    Opener = From;
    MenuPanel->SetIsEnabled(false);   // keeps focus and clicks inside the popup
    if (What == EAsk::Exit) { Popup->Open(Words(TEXT("Quit game?")), Words(TEXT("The match ends and you return to the desktop.")), Words(TEXT("Cancel")), Words(TEXT("Quit game"))); }
    else if (What == EAsk::GiveUp) { Popup->Open(Words(TEXT("Give up?")), Words(TEXT("The enemy wins this match.")), Words(TEXT("Cancel")), Words(TEXT("Give up"))); }
    else if (IsSandbox()) { Popup->Open(Words(TEXT("Leave the test?")), Words(TEXT("The test ends. Your picks are kept.")), Words(TEXT("Cancel")), Words(TEXT("Leave test"))); }
    else { Popup->Open(Words(TEXT("Leave the match?")), Words(TEXT("The match ends. Your team is kept in the team builder.")), Words(TEXT("Cancel")), Words(TEXT("Leave match"))); }
}

void USandboxMatchMenuWidget::Confirmed()
{
    if (Asked == EAsk::Exit) { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); }
    else if (!Controller.IsValid()) { return; }
    else if (Asked == EAsk::GiveUp) { Controller->GiveUp(); }
    else if (IsSandbox()) { Controller->EnterSandboxSetup(); }
    else { Controller->ReturnToTeamBuilder(); }
}

void USandboxMatchMenuWidget::HandleBack()
{
    if (Popup->IsOpen()) { Popup->Close(); }
    else if (ControlsPanel->GetVisibility() != ESlateVisibility::Collapsed) { ShowControls(false); }
    else if (Controller.IsValid()) { Controller->CloseMatchMenu(); }
}

FReply USandboxMatchMenuWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    // The controller button that opened the menu closes it, from anywhere in it.
    if (Event.GetKey() == EKeys::Gamepad_Special_Right)
    {
        if (!Event.IsRepeat() && Controller.IsValid()) { Controller->CloseMatchMenu(); }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

USandboxButtonWidget* USandboxMatchMenuWidget::DefaultFocus() const
{
    return Popup->IsOpen() ? Popup->CancelButton.Get()
        : ControlsPanel->GetVisibility() != ESlateVisibility::Collapsed ? ControlsBackButton.Get() : ResumeButton.Get();
}

bool USandboxArrangeWidget::IsComplete() const
{
    return EnemyText && Whole(StartButton) && Whole(BackButton);
}

bool USandboxArrangeWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    StartButton->Setup(Words(TEXT("Start")), ESandboxButtonKind::Primary);
    BackButton->Setup(Words(TEXT("Back")), ESandboxButtonKind::Normal);
    StartButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->BeginMatch(); }
    });
    BackButton->OnPressed.BindWeakLambda(this, [this]() { HandleBack(); });
    return bFirst;
}

void USandboxArrangeWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->LeaveArranging(); }
}

void USandboxArrangeWidget::SetController(ASandboxController* InController)
{
    Controller = InController;
    if (!Controller.IsValid() || !EnemyText) { return; }
    const ESandboxArmy Army = Controller->GetEnemyArmy();
    const TCHAR* Name = Army == ESandboxArmy::Elves ? TEXT("Elves")
        : Army == ESandboxArmy::OrcsAndGoblins ? TEXT("Orcs & Goblins") : TEXT("Dwarves");
    EnemyText->SetText(FText::FromString(FString::Printf(TEXT("Enemy: %s"), Name)));
}

bool USandboxResultWidget::IsComplete() const
{
    return HeadingText && Whole(RematchButton) && Whole(MainMenuButton);
}

bool USandboxResultWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    RematchButton->Setup(Words(TEXT("Rematch")), ESandboxButtonKind::Primary);
    MainMenuButton->Setup(Words(TEXT("Main menu")), ESandboxButtonKind::Normal);
    RematchButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->Rematch(); }
    });
    MainMenuButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->EnterMainMenu(); }
    });
    return bFirst;
}

void USandboxResultWidget::SetController(ASandboxController* InController)
{
    Controller = InController;
    if (!Controller.IsValid() || !HeadingText) { return; }
    const EArmyOutcome Outcome = Controller->GetOutcome();
    HeadingText->SetText(Words(Outcome == EArmyOutcome::FirstWins ? TEXT("Victory")
        : Outcome == EArmyOutcome::SecondWins ? TEXT("Defeat") : TEXT("Draw")));
}

USandboxButtonWidget* USandboxResultWidget::DefaultFocus() const
{
    return RematchButton.Get();
}
