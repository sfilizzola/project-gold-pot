#include "UI/SandboxMenuWidgets.h"
#include "UI/SandboxMenuStyle.h"
#include "SandboxController.h"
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
}

bool USandboxButtonWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && Button)
    {
        Button->OnClicked.AddDynamic(this, &USandboxButtonWidget::Clicked);
        if (FocusRing) { FocusRing->SetVisibility(ESlateVisibility::Hidden); }
        if (Mark) { Mark->SetVisibility(ESlateVisibility::Collapsed); }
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
        HandleBack();
        return FReply::Handled();
    }
    return Super::NativeOnKeyDown(Geometry, Event);
}

bool USandboxMainMenuWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (bFirst && NewGameButton && SettingsButton && ExitButton && Popup && TitleText)
    {
        TitleText->SetText(Words(SandboxMenuStyle::GameTitle));
        NewGameButton->Setup(Words(TEXT("New game")), ESandboxButtonKind::Primary);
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
