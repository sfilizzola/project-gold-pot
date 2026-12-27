#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SandboxMenuWidgets.generated.h"

class ASandboxController;
class UButton;
class USandboxMinimapWidget;
class UTexture2D;
enum class ESandboxArmy : uint8;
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
    // A picture instead of the label.
    void SetIcon(UTexture2D* Texture);
    void Focus();
    // Every bound widget is there.
    bool IsComplete() const;

    FSimpleDelegate OnPressed;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> Button;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> Label;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> FocusRing;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Mark;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Icon;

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
    bool IsComplete() const;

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
    // False when part of the screen failed to load, which makes it unusable.
    virtual bool IsComplete() const { return true; }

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
    virtual bool IsComplete() const override;
    void OpenSettings();
    void AskToQuit();

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> NewGameButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> SandboxButton;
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

// Army and map, before the team builder.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxNewGameWidget : public USandboxScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    // The controller it acts on; also redraws the screen from it.
    void SetController(ASandboxController* InController);
    void Refresh();

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ArmyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> DwarfButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> OrcButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ElfButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxMinimapWidget> Minimap;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SeedText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> RegenerateButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ReasonText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ContinueButton;

protected:
    virtual USandboxButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<ASandboxController> Controller;
    void Choose(ESandboxArmy Army);
};

// Over a running match: resume, the controls, or leave it. Both ways out ask first.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxMatchMenuWidget : public USandboxScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    void SetController(ASandboxController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MenuPanel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ResumeButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ControlsButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> GiveUpButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> BuilderButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ExitButton;
    // The controls, one line per key in two pairs of columns. They take the place of the buttons.
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ControlsPanel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ControlsHeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeftKeysText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeftActionsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RightKeysText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RightActionsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ControlsNoteText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ControlsBackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxPopupWidget> Popup;

protected:
    virtual USandboxButtonWidget* DefaultFocus() const override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    TWeakObjectPtr<ASandboxController> Controller;
    TWeakObjectPtr<USandboxButtonWidget> Opener;   // of the popup, to return focus to
    // What the popup asks about.
    enum class EAsk : uint8 { Leave, GiveUp, Exit };
    // In the sandbox the menu restarts the test and leads back to its setup.
    bool IsSandbox() const;
    EAsk Asked = EAsk::Leave;
    void ShowControls(bool bShow);
    void AskToLeave(bool bExit);
    void AskToGiveUp();
    void Ask(EAsk What, USandboxButtonWidget* From);
    void Confirmed();
};

// Over the top-down view before a match: the enemy's Army, START and Back. It takes no focus, so the order keys
// reach the game.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxArrangeWidget : public USandboxScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    virtual void HandleBack() override;
    // The controller it acts on; also names the enemy from it.
    void SetController(ASandboxController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EnemyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> StartButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> BackButton;

private:
    TWeakObjectPtr<ASandboxController> Controller;
};

// Over a finished match: who won, another go, or the main menu.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxResultWidget : public USandboxScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    // The controller it acts on; also names the result from it.
    void SetController(ASandboxController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> RematchButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> MainMenuButton;

protected:
    virtual USandboxButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<ASandboxController> Controller;
};
