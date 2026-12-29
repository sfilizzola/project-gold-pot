#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishScreenComponent.generated.h"

class USkirmishScreenWidget;

// Shows the menu widget of the current step over the game. It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishScreenComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // The step or the match menu changed: shows the widget that goes with it, if there is a screen to show it on.
    void ShowScreen();
    bool HasMenuScreen() const { return MenuScreen != nullptr; }
    // For -SandboxMenu=Main|NewGame|Settings|Quit|HostWait|Join|JoinLocal|Ended|VersusBuilder|VersusArrange|VersusResult and more: opens that screen so it can be captured.
    void OpenMenuForShot(const FString& Name);

private:
    APlayerController& PC() const;

    UPROPERTY(Transient)
    TObjectPtr<USkirmishScreenWidget> MenuScreen;
};
