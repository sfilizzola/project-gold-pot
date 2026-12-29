#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SkirmishMenuWidgets.generated.h"

class APlayerController;
class UButton;
class USkirmishMinimapWidget;
class UTexture2D;
enum class ESkirmishArmy : uint8;
class UImage;
class UTextBlock;

// Base classes of the menu WBP_* assets. C++ holds behaviour and button states; the assets hold layout.

enum class ESkirmishButtonKind : uint8 { Normal, Primary, Danger };

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishButtonWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    void Setup(const FText& Text, ESkirmishButtonKind Kind);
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
class SKIRMISHSANDBOX_API USkirmishPopupWidget : public UUserWidget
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
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> CancelButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ConfirmButton;
};

// A screen: keeps something focused, and Esc or controller B goes back.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishScreenWidget : public UUserWidget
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
    virtual USkirmishButtonWidget* DefaultFocus() const { return nullptr; }
};

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishMainMenuWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    void OpenSettings();
    void AskToQuit();
    // Something to read before going on, such as why a two-player match ended.
    void Tell(const FString& Text);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> NewGameButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> SandboxButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> SettingsButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ExitButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishPopupWidget> Popup;

protected:
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    // The button that opened the popup, to return focus to.
    TWeakObjectPtr<USkirmishButtonWidget> Opener;
    void SetMenuEnabled(bool bEnabled);
};

// Army and map, before the team builder.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishNewGameWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    // The controller it acts on; also redraws the screen from it.
    void SetController(APlayerController* InController);
    void Refresh();

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ArmyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> DwarfButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> OrcButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ElfButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishMinimapWidget> Minimap;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SeedText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> RegenerateButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ReasonText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ContinueButton;

protected:
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<APlayerController> Controller;
    void Choose(ESkirmishArmy Army);
};

// Over a running match: resume, the controls, or leave it. Both ways out ask first.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishMatchMenuWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    void SetController(APlayerController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> MenuPanel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ResumeButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ControlsButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> GiveUpButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> BuilderButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ExitButton;
    // The controls, one line per key in two pairs of columns. They take the place of the buttons.
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> ControlsPanel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ControlsHeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeftKeysText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LeftActionsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RightKeysText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> RightActionsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ControlsNoteText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ControlsBackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishPopupWidget> Popup;

protected:
    virtual USkirmishButtonWidget* DefaultFocus() const override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;

private:
    TWeakObjectPtr<APlayerController> Controller;
    TWeakObjectPtr<USkirmishButtonWidget> Opener;   // of the popup, to return focus to
    // What the popup asks about.
    enum class EAsk : uint8 { Leave, GiveUp, Exit };
    // In the sandbox the menu restarts the test and leads back to its setup.
    bool IsSandbox() const;
    EAsk Asked = EAsk::Leave;
    void ShowControls(bool bShow);
    void AskToLeave(bool bExit);
    void AskToGiveUp();
    void Ask(EAsk What, USkirmishButtonWidget* From);
    void Confirmed();
};

// Over the top-down view before a match: the enemy's Army, START and Back. It takes no focus, so the order keys
// reach the game.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishArrangeWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    virtual void HandleBack() override;
    // The controller it acts on; also names the enemy from it.
    void SetController(APlayerController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EnemyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> StartButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> BackButton;

private:
    TWeakObjectPtr<APlayerController> Controller;
};

// Over a finished match: who won, another go, or the main menu.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishResultWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    // The controller it acts on; also names the result from it.
    void SetController(APlayerController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> RematchButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> MainMenuButton;

protected:
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<APlayerController> Controller;
};
