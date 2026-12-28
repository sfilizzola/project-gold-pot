#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyTeam.h"
#include "GameFramework/PlayerController.h"
#include "Orders/GroupCommandComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishMenu.h"
#include "Movement/SkirmishPlacement.h"
#include "Match/SkirmishMatchComponent.h"
#include "Movement/SkirmishDeploy.h"
#include "Sandbox/SandboxUnitTest.h"
#include "SkirmishController.generated.h"

class USkirmishBattleComponent;
class USkirmishGamepadComponent;
class USkirmishViewComponent;
class USkirmishSightComponent;
class USkirmishNoticeComponent;
class USkirmishAlertComponent;
class USkirmishSelectionComponent;

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishController : public APlayerController
{
    GENERATED_BODY()

public:
    ASkirmishController();
    USkirmishFlowComponent* GetFlow() const { return Flow; }
    USkirmishViewComponent* GetView() const { return View; }
    USkirmishGamepadComponent* GetGamepad() const { return Gamepad; }
    USkirmishSelectionComponent* GetSelection() const { return Selection; }
    USkirmishNoticeComponent* GetNotices() const { return Notices; }
    USkirmishAlertComponent* GetAlerts() const { return Alerts; }
    USkirmishOrderInputComponent* GetOrderInput() const { return OrderInput; }
    class USkirmishArrangeComponent* GetArrange() const { return Arranger; }
    class USkirmishTeamBuilderComponent* GetBuilder() const { return Builder; }
    class USandboxTestComponent* GetSandbox() const { return Sandbox; }
    class USkirmishScreenComponent* GetScreens() const { return Screens; }
    // The two sides, their fighting and how it ends. Every order goes through its commands.
    USkirmishMatchComponent* GetMatch() const { return Match; }
    class USandboxPostsComponent* GetPosts() const { return Posts; }
    void KeysPressed();
    // Esc: drops a gesture in progress, else clears the recipients, else opens the match menu.
    void CancelPressed();
    void MoveForward(float Value);
    void MoveRight(float Value);
    // Takes the figures just put on the field as the squad.
    void TakeSides(const TArray<ASkirmishCharacter*>& InSquad, const FArmyTeam* Picked);
    void GamepadMenuPressed();
    void StartJump();
    void StopJump();
    void StartCrouch();
    void StopCrouch();
    // Losing the window releases every key; a drag in progress is discarded, not taken as a click.
    virtual void FlushPressedKeys() override;

protected:
    virtual void PostInitializeComponents() override;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void SetupInputComponent() override;
    virtual void PlayerTick(float DeltaTime) override;
    // With the -SandboxLogInput launch flag, logs every gamepad key and axis event that reaches the game (debugging aid).
    virtual bool InputKey(const FInputKeyEventArgs& Params) override;

private:
    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> Commands;
    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> EnemyCommands;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishBattleComponent> Battle;

    UPROPERTY()
    TObjectPtr<USkirmishSightComponent> Sight;
    UPROPERTY()
    TObjectPtr<USkirmishMatchComponent> Match;
    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> Roster;
    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> EnemyRoster;
    UPROPERTY()
    TObjectPtr<class USandboxPostsComponent> Posts;
    // Enter: ends a sandbox hold, begins the match from arranging, or starts it from the builder.
    void BuilderStartPressed();

    void NumberKey(int32 Number);

    UPROPERTY()
    TObjectPtr<USkirmishFlowComponent> Flow;
    UPROPERTY()
    TObjectPtr<USkirmishViewComponent> View;
    UPROPERTY()
    TObjectPtr<USkirmishGamepadComponent> Gamepad;
    UPROPERTY()
    TObjectPtr<USkirmishSelectionComponent> Selection;
    UPROPERTY()
    TObjectPtr<USkirmishNoticeComponent> Notices;

    UPROPERTY()
    TObjectPtr<USkirmishAlertComponent> Alerts;
    UPROPERTY()
    TObjectPtr<USkirmishOrderInputComponent> OrderInput;
    UPROPERTY()
    TObjectPtr<class USkirmishArrangeComponent> Arranger;
    UPROPERTY()
    TObjectPtr<class USkirmishTeamBuilderComponent> Builder;
    UPROPERTY()
    TObjectPtr<class USandboxTestComponent> Sandbox;
    UPROPERTY()
    TObjectPtr<class USkirmishScreenComponent> Screens;
};
