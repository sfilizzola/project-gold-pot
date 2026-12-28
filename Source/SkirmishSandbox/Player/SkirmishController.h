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
    // All that is known of the enemy before the match.
    ESkirmishArmy GetEnemyArmy() const { return CurrentEnemy.Army; }
    // The mouse while arranging, on the ground it points at. Left drags a Group; right drags its facing. A press
    // released where it went down is the usual click, and one on no Group is the usual gesture of its button.
    void ArrangePress(bool bRight, const FVector& Ground);
    void ArrangeDrag(const FVector& Ground);
    void ArrangeRelease();
    // Where a pointer ray points while arranging: a friendly figure, or the ground. During a drag bodies are
    // seen through, so that the dragged Group does not hide the ground it is being dragged over.
    bool ArrangeRayPoint(const FVector& Start, const FVector& Direction, FVector& Out) const;
    // Both refuse, changing nothing, a place where the Group may not stand; a notice says why.
    ESkirmishDrop MoveArranged(int32 Group, const FVector2D& To);
    bool TurnArranged(int32 Group, float Yaw);
    void BeginMatch();
    // Back to the builder. The same map and enemy come back with the next start.
    void LeaveArranging();
    // Builder and match spawning must expand a selection into the same number of characters.
    ESkirmishArmy GetArmy() const { return CurrentArmy; }
    // A Team belongs to one Army, so choosing another empties it.
    void SetArmy(ESkirmishArmy InArmy)
    {
        CurrentArmy = InArmy;
        if (Team.Army != InArmy) { Team.SetArmy(InArmy); }
    }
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
    void GiveUp();
    // From the result: the same Team again, a new enemy and a new map.
    void Rematch();
    void EnterMainMenu();
    void EnterNewGame();
    // For -SandboxMenu=Main|NewGame|Settings|Quit: opens that screen so it can be captured.
    void OpenMenuForShot(const FString& Name);
    // From New game to the team builder; the next match plays the map shown.
    void ContinueToBuilder();
    // Another map behind the New game screen. Nothing elsewhere, or when the seed is fixed.
    void RegenerateMap();
    bool CanRegenerate() const;
    // The seed of the generated map behind the screen, 0 when there is none.
    int32 GetPreviewSeed() const;
    // One screen back: New game to the main menu, the builder to New game. Elsewhere nothing.
    void MenuBack();
    const FArmyTeam& GetTeam() const { return Team; }
    void SetTeam(const FArmyTeam& InTeam);
    // Takes the figures just put on the field as the squad.
    void TakeSides(const TArray<ASkirmishCharacter*>& InSquad, const FArmyTeam* Picked);
    void EnterTeamBuilder();
    bool BuilderAdd(FName Unit);
    bool BuilderRemove(FName Unit);
    void BuilderRemoveLast();   // undo
    // Starts the match with the current team. False if the builder is closed or the team is invalid or has no Commander.
    bool BuilderStart();
    // Back from a match to the builder (keeps the team so it can be edited). Does nothing in the builder.
    void ReturnToTeamBuilder();
    void GamepadMenuPressed();
    // The menu over a match, which goes on behind it. It takes all input: whatever was held is let go.
    void OpenMatchMenu();
    void CloseMatchMenu();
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
    void ZoomArrange(int32 Steps);
    FSandboxTestSetup SandboxSetup;
    // The test course is the map in the world; the main menu wants a full one.
    bool bCourseShown = false;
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
    FArmyTeam Team;
    // Each Group's place in the start area and the way it faces, by Group, and the Team that was laid out so.
    struct FArrangedSpot
    {
        FVector2D Offset = FVector2D::ZeroVector;   // from the area's middle
        float Yaw = 0.f;
    };
    TArray<FArrangedSpot> Layout;
    FArmyTeam LayoutTeam;
    // Kept while the player is back in the builder.
    TOptional<FArmyTeam> KeptEnemy;
    FArmyTeam CurrentEnemy;
    // Why a Group may not stand at a spot, or face a way; says nothing to the player.
    ESkirmishDrop CheckArranged(int32 Group, const FVector2D& To) const;
    bool CanFace(int32 Group, float Yaw) const;
    // The top-down view: over the start area, panned by the movement keys and raised by the wheel.
    void ShowArrangeView();
    void PlaceArrangeCamera();
    void PanArrange(const FVector2D& Way);
    // The ground under a screen position, or the friendly figure there.
    bool ArrangePoint(const FVector2D& Screen, FVector& Out) const;
    void ArrangeReleaseAt(const FVector2D& Screen);
    int32 ArrangedUnder(const FVector& Ground) const;
    void DropArrangeGesture(bool bRestore);
    struct FArrangeGesture
    {
        bool bRight = false;
        bool bDragged = false;
        bool bRefused = false;
        int32 Group = INDEX_NONE;
        FVector From = FVector::ZeroVector;
        FVector2D Spot = FVector2D::ZeroVector;
        float Yaw = 0.f;
        FVector2D ToSpot = FVector2D::ZeroVector;
        float ToYaw = 0.f;
    };
    TOptional<FArrangeGesture> Gesture;
    FVector2D ArrangePan = FVector2D::ZeroVector;
    float ArrangeZoom = 0.f;
    UPROPERTY() TObjectPtr<class ACameraActor> ArrangeCamera;
    void KeepLayout();
    void ApplyLayout();
    FSkirmishFootprint FootprintOf(int32 Group) const;
    TArray<FSkirmishSpot> ArrangedSpots() const;
    void PlaceArranged(int32 Group, const FVector2D& Anchor, float Yaw);
    ESkirmishArmy CurrentArmy = ESkirmishArmy::Dwarves;
    void EndMatch(ESkirmishOutcome Result);
    // Takes the field with the current Team against a new enemy.
    bool StartMatch();
    // The menu widget of the current step, if it has one and there is a screen to show it on.
    UPROPERTY(Transient)
    TObjectPtr<class USkirmishScreenWidget> MenuScreen;
    void ShowScreen();
    // Clears the squad and view and looks at the map behind a menu or the builder.
    void LeaveMatch();
    void BuilderStartPressed()
    {
        if (IsSandboxHeld()) { BeginSandboxFight(); }
        else if (Flow->IsArranging()) { BeginMatch(); }
        else { BuilderStart(); }
    }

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
    // The arranging keys share the mouse with order input. Gone once arranging is its own component.
    friend class USkirmishOrderInputComponent;
};
