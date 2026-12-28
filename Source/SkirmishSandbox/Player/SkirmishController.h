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
    USkirmishOrderInputComponent* GetOrderInput() const { return OrderInput; }
    class USkirmishArrangeComponent* GetArrange() const { return Arranger; }
    class USkirmishTeamBuilderComponent* GetBuilder() const { return Builder; }
    // The two sides, their fighting and how it ends. Every order goes through its commands.
    USkirmishMatchComponent* GetMatch() const { return Match; }
    class USandboxPostsComponent* GetPosts() const { return Posts; }
    // Esc: drops a gesture in progress, else clears the recipients, else opens the match menu.
    void CancelPressed();
    void MoveForward(float Value);
    void MoveRight(float Value);
    // Team builder: before a match the player picks a team within the points budget, then starts the match.
    // The squad is empty and nobody is possessed while the builder is open.
    bool HasMenuScreen() const { return MenuScreen != nullptr; }
    // The unit sandbox (SandboxUnitTestController.cpp). Rolls a fight from the picks and fields it, held.
    void StartSandboxTest(const FSandboxTestSetup& Setup);
    // The same fight again, held, with the unit where it stood when the last one began.
    void RestartSandboxTest();
    // Ends the hold: Enter.
    void BeginSandboxFight();
    // Forgets the sandbox fight; the picks are kept.
    void EndSandboxTest();
    bool IsSandboxTest() const { return SandboxFight.IsSet(); }
    // Sandbox only: leaves the unit to act on its own, or takes it back.
    void ToggleSandboxControl();
    // G in the sandbox: draws Hidden enemies faded. Off when a fight starts or restarts.
    void NoteBlow(const struct FSkirmishBlowReport& Report);
    // The last lines of the sandbox combat log, and the time since Enter; it stops when a side is gone.
    const TArray<FString>& GetCombatLog() const { return CombatLog; }
    float GetFightSeconds() const;
    void ToggleShowHidden();
    bool IsShowingHidden() const { return bShowHidden; }
    bool IsSandboxHeld() const { return Match->bHeld; }
    const FSandboxTestSetup& GetSandboxSetup() const { return SandboxSetup; }
    void SetSandboxSetup(const FSandboxTestSetup& Setup) { SandboxSetup = Setup; }
    // The screen where the sandbox fight is picked.
    void EnterSandboxSetup();
    // For -SandboxMenu=Main|NewGame|Settings|Quit: opens that screen so it can be captured.
    void OpenMenuForShot(const FString& Name);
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
    // A side is gone.
    void OnMatchOver(ESkirmishOutcome Result);
    FSandboxTestSetup SandboxSetup;
    // Where each of your figures stood, so that R puts them back as you placed them.
    TArray<FTransform> SandboxPlaces;
    void KeepSandboxPlaces();
    TOptional<FSandboxTestFight> SandboxFight;
    TOptional<FVector2D> SandboxSpot;   // where the unit stood when the fight last began
    TArray<FString> CombatLog;
    TOptional<double> FightStart, FightEnd;
    void ResetCombatLog();
    bool bShowHidden = false;
    void SetShowHidden(bool bShow);
    bool bSandboxOver = false;          // and the player was told
    void FieldSandboxTest();
    void SpawnSandboxFight();
    // The menu widget of the current step, if it has one and there is a screen to show it on.
    UPROPERTY(Transient)
    TObjectPtr<class USkirmishScreenWidget> MenuScreen;
    void ShowScreen();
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
    TObjectPtr<USkirmishOrderInputComponent> OrderInput;
    UPROPERTY()
    TObjectPtr<class USkirmishArrangeComponent> Arranger;
    UPROPERTY()
    TObjectPtr<class USkirmishTeamBuilderComponent> Builder;
};
