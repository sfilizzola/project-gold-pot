#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SandboxMenuWidgets.generated.h"

class UButton;
class UImage;
class UTextBlock;

// Base classes of the menu WBP_* assets. C++ holds behaviour and button states; the assets hold layout.

enum class ESandboxButtonKind : uint8 { Normal, Primary, Danger };

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxButtonWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    void Setup(const FText& Text, ESandboxButtonKind Kind);
    // The diamond beside the label, independent of focus.
    void SetSelected(bool bSelected);
    void Focus();

    FSimpleDelegate OnPressed;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> FocusRing;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Mark;

protected:
    virtual void NativeOnAddedToFocusPath(const FFocusEvent& Event) override;
    virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& Event) override;

private:
    UFUNCTION()
    void Clicked();
};

// One question over a dimmed screen: Cancel, and optionally a named action.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxPopupWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    // An empty Confirm hides the second button.
    void Open(const FText& HeadingText, const FText& MessageText, const FText& Cancel, const FText& Confirm);
    void Close();
    bool IsOpen() const { return GetVisibility() != ESlateVisibility::Collapsed; }

    FSimpleDelegate OnConfirm;
    FSimpleDelegate OnClosed;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Heading;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Message;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> CancelButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ConfirmButton;
};

// A screen: keeps something focused, and Esc or controller B goes back.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxScreenWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual void HandleBack() {}

protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    // Where focus goes when nothing on the screen has it.
    virtual USandboxButtonWidget* DefaultFocus() const { return nullptr; }
};

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxMainMenuWidget : public USandboxScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    void OpenSettings();
    void AskToQuit();

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> NewGameButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> SettingsButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ExitButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxPopupWidget> Popup;

protected:
    virtual USandboxButtonWidget* DefaultFocus() const override;

private:
    // The button that opened the popup, to return focus to.
    TWeakObjectPtr<USandboxButtonWidget> Opener;
    void SetMenuEnabled(bool bEnabled);
};
