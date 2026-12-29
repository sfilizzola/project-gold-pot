#include "UI/SkirmishMenuWidgets.h"
#include "Match/SkirmishMatchComponent.h"
#include "Army/ArmyRules.h"
#include "Sandbox/SandboxTestComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "UI/SkirmishMenuStyle.h"
#include "GameFramework/PlayerController.h"
#include "Army/ArmyRulesSettings.h"
#include "UI/SkirmishHudWidgets.h"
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
        return FSlateRoundedBoxBrush(Fill, 0.f, Edge, SkirmishMenuStyle::Px(2.f));
    }

    FText Words(const TCHAR* Text) { return FText::FromString(Text); }

    bool Whole(const USkirmishButtonWidget* Button) { return Button && Button->IsComplete(); }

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
        { TEXT("H"), TEXT("Hold fire on or off") },
        { TEXT("Z"), TEXT("Look at the latest alert") },
        { TEXT("K"), TEXT("Show or hide the keys") } };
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

bool USkirmishButtonWidget::IsComplete() const
{
    return Button && Label && FocusRing && Mark && Icon;
}

bool USkirmishPopupWidget::IsComplete() const
{
    return Heading && Message && Whole(CancelButton) && Whole(ConfirmButton);
}

bool USkirmishMainMenuWidget::IsComplete() const
{
    return TitleText && Whole(NewGameButton) && Whole(SandboxButton) && Whole(SettingsButton) && Whole(ExitButton) && Popup && Popup->IsComplete();
}

bool USkirmishNewGameWidget::IsComplete() const
{
    return HeadingText && ArmyText && SeedText && ReasonText && Minimap && Whole(DwarfButton) && Whole(OrcButton)
        && Whole(ElfButton) && Whole(RegenerateButton) && Whole(BackButton) && Whole(ContinueButton);
}

bool USkirmishButtonWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && Button)
    {
        Button->OnClicked.AddDynamic(this, &USkirmishButtonWidget::Clicked);
        if (FocusRing) { FocusRing->SetVisibility(ESlateVisibility::Hidden); }
        if (Mark) { Mark->SetVisibility(ESlateVisibility::Collapsed); }
        if (Icon) { Icon->SetVisibility(ESlateVisibility::Collapsed); }
    }
    return bFirst;
}

void USkirmishButtonWidget::Setup(const FText& Text, ESkirmishButtonKind Kind)
{
    using namespace SkirmishMenuStyle;
    const FLinearColor Fill = Kind == ESkirmishButtonKind::Primary ? Enamel() : Kind == ESkirmishButtonKind::Danger ? Danger() : Raised();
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

void USkirmishButtonWidget::SetSelected(bool bSelected)
{
    Mark->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void USkirmishButtonWidget::SetIcon(UTexture2D* Texture)
{
    if (!Texture) { return; }   // the label stays
    FSlateBrush Brush;
    Brush.SetResourceObject(Texture);
    Brush.ImageSize = FVector2D(SkirmishMenuStyle::Px(32.f));
    Icon->SetBrush(Brush);
    Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
    Label->SetVisibility(ESlateVisibility::Collapsed);
}

void USkirmishButtonWidget::Focus()
{
    if (GetOwningLocalPlayer()) { Button->SetFocus(); }   // only a screen has focus to give
}

void USkirmishButtonWidget::NativeOnAddedToFocusPath(const FFocusEvent& Event)
{
    Super::NativeOnAddedToFocusPath(Event);
    if (FocusRing) { FocusRing->SetVisibility(ESlateVisibility::HitTestInvisible); }
}

void USkirmishButtonWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& Event)
{
    Super::NativeOnRemovedFromFocusPath(Event);
    if (FocusRing) { FocusRing->SetVisibility(ESlateVisibility::Hidden); }
}

void USkirmishButtonWidget::Clicked()
{
    OnPressed.ExecuteIfBound();
}

bool USkirmishPopupWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && CancelButton && ConfirmButton)
    {
        CancelButton->OnPressed.BindUObject(this, &USkirmishPopupWidget::Close);
        ConfirmButton->OnPressed.BindWeakLambda(this, [this]() { OnConfirm.ExecuteIfBound(); });
        SetVisibility(ESlateVisibility::Collapsed);
    }
    return bFirst;
}

void USkirmishPopupWidget::Open(const FText& HeadingText, const FText& MessageText, const FText& Cancel, const FText& Confirm)
{
    Heading->SetText(HeadingText);
    Message->SetText(MessageText);
    CancelButton->Setup(Cancel, ESkirmishButtonKind::Normal);
    if (!Confirm.IsEmpty()) { ConfirmButton->Setup(Confirm, ESkirmishButtonKind::Danger); }
    ConfirmButton->SetVisibility(Confirm.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    SetVisibility(ESlateVisibility::Visible);
    CancelButton->Focus();
}

void USkirmishPopupWidget::Close()
{
    if (!IsOpen()) { return; }
    SetVisibility(ESlateVisibility::Collapsed);
    OnClosed.ExecuteIfBound();
}

void USkirmishScreenWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    // A click on the scenery takes focus away, which would leave a controller with nothing to act on.
    if (DefaultFocus() && !HasFocusedDescendants() && !HasKeyboardFocus()) { DefaultFocus()->Focus(); }
}

FReply USkirmishScreenWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    if (Event.GetKey() == EKeys::Escape || Event.GetKey() == EKeys::Gamepad_FaceButton_Right)
    {
        // One press, one step back: the Esc that opened a menu may still be down.
        if (!Event.IsRepeat()) { HandleBack(); }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

bool USkirmishMainMenuWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && IsComplete())
    {
        TitleText->SetText(Words(SkirmishMenuStyle::GameTitle));
        NewGameButton->Setup(Words(TEXT("New game")), ESkirmishButtonKind::Primary);
        SandboxButton->Setup(Words(TEXT("Sandbox")), ESkirmishButtonKind::Normal);
        SandboxButton->OnPressed.BindWeakLambda(this, [this]()
        {
            if (APlayerController* Controller = GetOwningPlayer()) { Controller->FindComponentByClass<USandboxTestComponent>()->EnterSandboxSetup(); }
        });
        SettingsButton->Setup(Words(TEXT("Settings")), ESkirmishButtonKind::Normal);
        ExitButton->Setup(Words(TEXT("Exit")), ESkirmishButtonKind::Normal);
        NewGameButton->OnPressed.BindWeakLambda(this, [this]()
        {
            if (APlayerController* Controller = GetOwningPlayer()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->EnterNewGame(); }
        });
        SettingsButton->OnPressed.BindUObject(this, &USkirmishMainMenuWidget::OpenSettings);
        ExitButton->OnPressed.BindUObject(this, &USkirmishMainMenuWidget::AskToQuit);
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

void USkirmishMainMenuWidget::OpenSettings()
{
    Opener = SettingsButton;
    SetMenuEnabled(false);
    Popup->Open(Words(TEXT("Settings")), Words(TEXT("There are no settings yet.")), Words(TEXT("Back")), FText::GetEmpty());
}

void USkirmishMainMenuWidget::AskToQuit()
{
    Opener = ExitButton;
    SetMenuEnabled(false);
    Popup->Open(Words(TEXT("Quit game?")), Words(TEXT("Return to the desktop?")), Words(TEXT("Cancel")), Words(TEXT("Quit game")));
}

void USkirmishMainMenuWidget::Tell(const FString& Text)
{
    Opener = NewGameButton;
    SetMenuEnabled(false);
    Popup->Open(Words(TEXT("Two-player match")), FText::FromString(Text), Words(TEXT("Back")), FText::GetEmpty());
}

// The buttons share a column; switching it off keeps focus and clicks inside the popup.
void USkirmishMainMenuWidget::SetMenuEnabled(bool bEnabled)
{
    if (UPanelWidget* Column = NewGameButton->GetParent()) { Column->SetIsEnabled(bEnabled); }
}

void USkirmishMainMenuWidget::HandleBack()
{
    Popup->Close();   // on the main menu itself there is nothing to go back to
}

USkirmishButtonWidget* USkirmishMainMenuWidget::DefaultFocus() const
{
    return Popup->IsOpen() ? Popup->CancelButton.Get() : NewGameButton.Get();
}

bool USkirmishNewGameWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(Words(TEXT("New game")));
    ArmyText->SetText(Words(TEXT("Army")));
    DwarfButton->Setup(Words(ArmyDisplayName(ESkirmishArmy::Dwarves)), ESkirmishButtonKind::Normal);
    OrcButton->Setup(Words(ArmyDisplayName(ESkirmishArmy::OrcsAndGoblins)), ESkirmishButtonKind::Normal);
    ElfButton->Setup(Words(ArmyDisplayName(ESkirmishArmy::Elves)), ESkirmishButtonKind::Normal);
    // An Army with nothing to field is not on the menu.
    const FArmyList* Elves = UArmyRulesSettings::GetRules().FindList(ESkirmishArmy::Elves);
    if (!Elves || Elves->Offered().IsEmpty()) { ElfButton->SetVisibility(ESlateVisibility::Collapsed); }
    RegenerateButton->Setup(Words(TEXT("New map")), ESkirmishButtonKind::Normal);
    RegenerateButton->SetIcon(LoadObject<UTexture2D>(nullptr, TEXT("/Game/UI/Icons/T_Icon_Regenerate.T_Icon_Regenerate"), nullptr, LOAD_NoWarn | LOAD_Quiet));
    BackButton->Setup(Words(TEXT("Back")), ESkirmishButtonKind::Normal);
    ContinueButton->Setup(Words(TEXT("Continue")), ESkirmishButtonKind::Primary);
    DwarfButton->OnPressed.BindUObject(this, &USkirmishNewGameWidget::Choose, ESkirmishArmy::Dwarves);
    OrcButton->OnPressed.BindUObject(this, &USkirmishNewGameWidget::Choose, ESkirmishArmy::OrcsAndGoblins);
    ElfButton->OnPressed.BindUObject(this, &USkirmishNewGameWidget::Choose, ESkirmishArmy::Elves);
    RegenerateButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->RegenerateMap(); Refresh(); }
    });
    BackButton->OnPressed.BindUObject(this, &USkirmishNewGameWidget::HandleBack);
    ContinueButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->ContinueToBuilder(); }
    });
    return bFirst;
}

void USkirmishNewGameWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    Refresh();
}

void USkirmishNewGameWidget::Refresh()
{
    if (!Controller.IsValid()) { return; }
    const ESkirmishArmy Army = Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->GetArmy();
    DwarfButton->SetSelected(Army == ESkirmishArmy::Dwarves);
    OrcButton->SetSelected(Army == ESkirmishArmy::OrcsAndGoblins);
    ElfButton->SetSelected(Army == ESkirmishArmy::Elves);

    const int32 Seed = Controller->FindComponentByClass<USkirmishFlowComponent>()->GetPreviewSeed();
    const ESlateVisibility MapShown = Seed != 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
    Minimap->SetVisibility(MapShown);
    SeedText->SetVisibility(MapShown);
    SeedText->SetText(Words(*FString::Printf(TEXT("Map seed %d"), Seed)));
    if (Seed != 0) { Minimap->ShowMapOnly(USkirmishMatchComponent::Find(GetWorld())->GetLocalSide() == 1); }

    const bool bCan = Controller->FindComponentByClass<USkirmishFlowComponent>()->CanRegenerate();
    RegenerateButton->Button->SetIsEnabled(bCan);
    ReasonText->SetVisibility(bCan ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
    ReasonText->SetText(Words(Controller->FindComponentByClass<USkirmishFlowComponent>()->IsTwoPlayer() ? TEXT("The same map for both players") : Seed != 0 ? TEXT("Seed fixed by launch option") : TEXT("No map in the flat arena")));
}

void USkirmishNewGameWidget::Choose(ESkirmishArmy Army)
{
    if (!Controller.IsValid()) { return; }
    Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->SetArmy(Army);
    Refresh();
}

void USkirmishNewGameWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->MenuBack(); }
}

USkirmishButtonWidget* USkirmishNewGameWidget::DefaultFocus() const
{
    return ContinueButton;
}

bool USkirmishMatchMenuWidget::IsComplete() const
{
    return MenuPanel && HeadingText && NoteText && Whole(ResumeButton) && Whole(ControlsButton) && Whole(GiveUpButton) && Whole(BuilderButton) && Whole(ExitButton)
        && ControlsPanel && ControlsHeadingText && LeftKeysText && LeftActionsText && RightKeysText && RightActionsText && ControlsNoteText
        && Whole(ControlsBackButton) && Popup && Popup->IsComplete();
}

bool USkirmishMatchMenuWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(Words(TEXT("Menu")));
    NoteText->SetText(Words(TEXT("The battle goes on.")));
    ResumeButton->Setup(Words(TEXT("Resume")), ESkirmishButtonKind::Primary);
    ControlsButton->Setup(Words(TEXT("Controls")), ESkirmishButtonKind::Normal);
    GiveUpButton->Setup(Words(TEXT("Give up")), ESkirmishButtonKind::Normal);
    BuilderButton->Setup(Words(TEXT("Back to team builder")), ESkirmishButtonKind::Normal);
    ExitButton->Setup(Words(TEXT("Exit")), ESkirmishButtonKind::Normal);
    ControlsHeadingText->SetText(Words(TEXT("Controls")));
    ControlsBackButton->Setup(Words(TEXT("Back")), ESkirmishButtonKind::Normal);
    ControlsPanel->SetVisibility(ESlateVisibility::Collapsed);
    ResumeButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->CloseMatchMenu(); }
    });
    ControlsButton->OnPressed.BindUObject(this, &USkirmishMatchMenuWidget::ShowControls, true);
    ControlsBackButton->OnPressed.BindUObject(this, &USkirmishMatchMenuWidget::ShowControls, false);
    GiveUpButton->OnPressed.BindUObject(this, &USkirmishMatchMenuWidget::AskToGiveUp);
    BuilderButton->OnPressed.BindUObject(this, &USkirmishMatchMenuWidget::AskToLeave, false);
    ExitButton->OnPressed.BindUObject(this, &USkirmishMatchMenuWidget::AskToLeave, true);
    Popup->OnConfirm.BindUObject(this, &USkirmishMatchMenuWidget::Confirmed);
    Popup->OnClosed.BindWeakLambda(this, [this]()
    {
        MenuPanel->SetIsEnabled(true);
        if (Opener.IsValid()) { Opener->Focus(); }
    });
    return bFirst;
}

void USkirmishMatchMenuWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    const bool bSandbox = IsSandbox();
    NoteText->SetText(Words(bSandbox ? TEXT("The test goes on.") : TEXT("The battle goes on.")));
    GiveUpButton->Setup(Words(bSandbox ? TEXT("Restart test") : TEXT("Give up")), ESkirmishButtonKind::Normal);
    BuilderButton->Setup(Words(bSandbox ? TEXT("Back to sandbox setup") : TEXT("Back to team builder")), ESkirmishButtonKind::Normal);
    if (Controller.IsValid() && Controller->FindComponentByClass<USkirmishFlowComponent>()->IsTwoPlayer()) { BuilderButton->SetVisibility(ESlateVisibility::Collapsed); }
}

bool USkirmishMatchMenuWidget::IsSandbox() const
{
    return Controller.IsValid() && Controller->FindComponentByClass<USandboxTestComponent>()->IsSandboxTest();
}

void USkirmishMatchMenuWidget::ShowControls(bool bShow)
{
    if (bShow)
    {
        const bool bGamepad = Controller.IsValid() && Controller->FindComponentByClass<USkirmishGamepadComponent>()->IsUsingGamepad();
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

void USkirmishMatchMenuWidget::AskToLeave(bool bExit)
{
    Ask(bExit ? EAsk::Exit : EAsk::Leave, bExit ? ExitButton : BuilderButton);
}

void USkirmishMatchMenuWidget::AskToGiveUp()
{
    // Restarting a test loses nothing, so it does not ask.
    if (IsSandbox())
    {
        Controller->FindComponentByClass<USkirmishFlowComponent>()->CloseMatchMenu();
        Controller->FindComponentByClass<USandboxTestComponent>()->RestartSandboxTest();
        return;
    }
    Ask(EAsk::GiveUp, GiveUpButton);
}

void USkirmishMatchMenuWidget::Ask(EAsk What, USkirmishButtonWidget* From)
{
    Asked = What;
    Opener = From;
    MenuPanel->SetIsEnabled(false);   // keeps focus and clicks inside the popup
    if (What == EAsk::Exit) { Popup->Open(Words(TEXT("Quit game?")), Words(TEXT("The match ends and you return to the desktop.")), Words(TEXT("Cancel")), Words(TEXT("Quit game"))); }
    else if (What == EAsk::GiveUp) { Popup->Open(Words(TEXT("Give up?")), Words(TEXT("The enemy wins this match.")), Words(TEXT("Cancel")), Words(TEXT("Give up"))); }
    else if (IsSandbox()) { Popup->Open(Words(TEXT("Leave the test?")), Words(TEXT("The test ends. Your picks are kept.")), Words(TEXT("Cancel")), Words(TEXT("Leave test"))); }
    else { Popup->Open(Words(TEXT("Leave the match?")), Words(TEXT("The match ends. Your team is kept in the team builder.")), Words(TEXT("Cancel")), Words(TEXT("Leave match"))); }
}

void USkirmishMatchMenuWidget::Confirmed()
{
    if (Asked == EAsk::Exit) { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); }
    else if (!Controller.IsValid()) { return; }
    else if (Asked == EAsk::GiveUp) { Controller->FindComponentByClass<USkirmishFlowComponent>()->GiveUp(); }
    else if (IsSandbox()) { Controller->FindComponentByClass<USandboxTestComponent>()->EnterSandboxSetup(); }
    else { Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->ReturnToTeamBuilder(); }
}

void USkirmishMatchMenuWidget::HandleBack()
{
    if (Popup->IsOpen()) { Popup->Close(); }
    else if (ControlsPanel->GetVisibility() != ESlateVisibility::Collapsed) { ShowControls(false); }
    else if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->CloseMatchMenu(); }
}

FReply USkirmishMatchMenuWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    // The controller button that opened the menu closes it, from anywhere in it.
    if (Event.GetKey() == EKeys::Gamepad_Special_Right)
    {
        if (!Event.IsRepeat() && Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->CloseMatchMenu(); }
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

USkirmishButtonWidget* USkirmishMatchMenuWidget::DefaultFocus() const
{
    return Popup->IsOpen() ? Popup->CancelButton.Get()
        : ControlsPanel->GetVisibility() != ESlateVisibility::Collapsed ? ControlsBackButton.Get() : ResumeButton.Get();
}

bool USkirmishArrangeWidget::IsComplete() const
{
    return EnemyText && Whole(StartButton) && Whole(BackButton);
}

bool USkirmishArrangeWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    StartButton->Setup(Words(TEXT("Start")), ESkirmishButtonKind::Primary);
    BackButton->Setup(Words(TEXT("Back")), ESkirmishButtonKind::Normal);
    StartButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishArrangeComponent>()->BeginMatch(); }
    });
    BackButton->OnPressed.BindWeakLambda(this, [this]() { HandleBack(); });
    return bFirst;
}

void USkirmishArrangeWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishArrangeComponent>()->LeaveArranging(); }
}

void USkirmishArrangeWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    if (!Controller.IsValid() || !EnemyText) { return; }
    const ESkirmishArmy Army = Controller->FindComponentByClass<USkirmishFlowComponent>()->GetEnemyArmy();
    EnemyText->SetText(FText::FromString(FString::Printf(TEXT("Enemy: %s"), ArmyDisplayName(Army))));
}

bool USkirmishResultWidget::IsComplete() const
{
    return HeadingText && Whole(RematchButton) && Whole(MainMenuButton);
}

bool USkirmishResultWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    RematchButton->Setup(Words(TEXT("Rematch")), ESkirmishButtonKind::Primary);
    MainMenuButton->Setup(Words(TEXT("Main menu")), ESkirmishButtonKind::Normal);
    RematchButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->Rematch(); }
    });
    MainMenuButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->EnterMainMenu(); }
    });
    return bFirst;
}

void USkirmishResultWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    if (!Controller.IsValid() || !HeadingText) { return; }
    const USkirmishMatchComponent& Match = *USkirmishMatchComponent::Find(Controller->GetWorld());
    const ESkirmishOutcome Outcome = SkirmishOutcomeFor(Match.GetOutcome(), Match.GetLocalSide());
    HeadingText->SetText(Words(Outcome == ESkirmishOutcome::FirstWins ? TEXT("Victory")
        : Outcome == ESkirmishOutcome::SecondWins ? TEXT("Defeat") : TEXT("Draw")));
    if (Controller->FindComponentByClass<USkirmishFlowComponent>()->IsTwoPlayer()) { RematchButton->SetVisibility(ESlateVisibility::Collapsed); }
}

USkirmishButtonWidget* USkirmishResultWidget::DefaultFocus() const
{
    return RematchButton->GetVisibility() == ESlateVisibility::Collapsed ? MainMenuButton.Get() : RematchButton.Get();
}
