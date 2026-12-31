#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishScreenComponent.generated.h"

class USkirmishPopupWidget;
class USkirmishScreenWidget;

// Shows the menu widget of the current step over the game. It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishScreenComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // The step or the match menu changed: shows the widget that goes with it, if there is a screen to show it on.
    void ShowScreen();
    // An invite arrived while in a two-player match, or failed to resolve.
    void ShowInviteAsk();
    void ShowInviteNote(const FString& Why);
    bool HasMenuScreen() const { return MenuScreen != nullptr; }
    // For -SandboxMenu=Main|NewGame|Settings|Quit|HostWait|Join|JoinLocal|Ended|VersusBuilder|VersusArrange|VersusResult and more: opens that screen so it can be captured.
    void OpenMenuForShot(const FString& Name);

private:
    APlayerController& PC() const;
    USkirmishPopupWidget* OpenOverlayPopup();
    void CloseOverlayPopup();

    UPROPERTY(Transient)
    TObjectPtr<USkirmishScreenWidget> MenuScreen;
    UPROPERTY(Transient)
    TObjectPtr<USkirmishPopupWidget> InvitePopup;
};
