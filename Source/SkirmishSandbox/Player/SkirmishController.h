#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyTeam.h"
#include "GameFramework/PlayerController.h"
#include "Orders/GroupCommandComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Player/SkirmishMenu.h"
#include "Movement/SkirmishPlacement.h"
#include "Match/SkirmishMatchComponent.h"
#include "Movement/SkirmishDeploy.h"
#include "Sandbox/SandboxUnitTest.h"
#include "SkirmishController.generated.h"

// What an aim ray found, and so what a context order there would do.
enum class ESkirmishAim : uint8 { None, Ground, Friendly, Enemy };

// The verb of an order placed with press, drag and release. Smart picks by what was aimed at.
enum class EOrderVerb : uint8 { Smart, AttackMove, Defend, Scout };

class USkirmishBattleComponent;
class USkirmishSightComponent;
struct FSkirmishAim
{
    ESkirmishAim Kind = ESkirmishAim::None;
    FVector Point = FVector::ZeroVector;
    int32 Group = INDEX_NONE;              // Friendly
    TWeakObjectPtr<ASkirmishCharacter> Enemy;   // Enemy
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishController : public APlayerController
{
    GENERATED_BODY()

public:
    ASkirmishController();
    // The two sides, their fighting and how it ends. Every order goes through its commands.
    USkirmishMatchComponent* GetMatch() const { return Match; }
    class USandboxPostsComponent* GetPosts() const { return Posts; }
    // Has the Controlled group strike this enemy. False, changing nothing, if it cannot be picked.
    bool PickEnemy(const ASkirmishCharacter* Enemy);
    void SetSquad(const TArray<ASkirmishCharacter*>& InSquad);
    // The hit points the group started with, so losses show on its bar.
    int32 GetActiveSlot() const { return ActiveSlot; }
    const TArray<TObjectPtr<ASkirmishCharacter>>& GetSquad() const { return Squad; }
    // Controls the group the character at this squad index belongs to (the player never controls a member:
    // the group's anchor is possessed and the rest follow it in formation).
    void SelectSlot(int32 Slot);
    // Controls group number Group (0-based, in team order).
    void SelectGroup(int32 Group);
    // Next living group in team order (wraps).
    void SelectNext();
    // Previous living group (wraps). The controller's left and right bumpers cycle like a carousel.
    void SelectPrevious();
    // The Commander's group has no number; the others are 1-7 in team order. Numbers stay put when groups are lost.
    // INDEX_NONE for a number nobody has.
    int32 GroupForNumber(int32 Number) const;
    // 0 for the Commander's group, INDEX_NONE for a group that does not exist.
    int32 NumberForGroup(int32 Group) const;
    // As the screen names a group: its number, or C for the Commander.
    FString GroupLabel(int32 Group) const;
    // An enemy Group was seen for the first time, spotted by that Group of ours (INDEX_NONE if none spotted it).
    void NoteEnemySighted(int32 Spotter);
    // A number key at Now (game seconds): 0 selects every group, 1-7 that group alone, or with bShift adds or removes
    // it. The same number twice within DoubleTapSeconds takes control of the group.
    void TapNumber(int32 Number, bool bShift, double Now);
    // Tab: back to the Commander. With none left, control stays where it is and a notice says so.
    void TakeCommander();
    static constexpr double DoubleTapSeconds = 0.3;
    // Groups are the command selections. A group's anchor is its first living character.
    int32 GetGroupCount() const { return Commands->GetRoster()->GetGroupCount(); }
    int32 GetActiveGroup() const;
    // The group of the living Commander, INDEX_NONE without one.
    int32 GetCommanderGroup() const { return Commands->GetRoster()->GetCommanderGroup(); }
    int32 GroupIndexOf(const ASkirmishCharacter* Who) const { return Commands->GetRoster()->GroupIndexOf(Who); }
    ASkirmishCharacter* GetGroupAnchor(int32 Group) const { return Commands->GetRoster()->GetAnchor(Group); }
    TArray<ASkirmishCharacter*> GetGroupMembers(int32 Group) const { return Commands->GetRoster()->GetMembers(Group); }
    bool IsFollowing() const;
    // X: the recipients defend where each stands.
    void StopSelected();
    // F: the recipients follow the Commander, who is never stopped or redirected by it.
    void FollowCommander();
    // H: the recipients, else the controlled group. If any of them fires at will, all hold; else all fire.
    void ToggleHoldFire();
    // The command group is the set of groups that orders reach. It never holds the controlled group or the Commander.
    // It starts empty (orders reach nobody until groups are selected) and is cleared whenever the player switches group.
    bool IsCommandTarget(int32 Group) const;
    bool IsInCommandGroup(int32 Group) const { return Group >= 0 && Group < 32 && (CommandMask & (1u << Group)) != 0; }
    void ToggleCommandGroup(int32 Group);
    // Selects every group except the controlled one and the Commander (0, the pad and launch flags).
    void SelectAllForCommand();
    // The selected groups that are still alive: who the next order reaches.
    TArray<int32> GetRecipients() const;
    // Tactical click on a group (INDEX_NONE: empty ground). Replaces the recipients, or with bModify toggles that one.
    void ClickRecipient(int32 Group, bool bModify);
    // Box selection: replaces the recipients, or with bModify adds to them.
    void BoxRecipients(TConstArrayView<int32> Groups, bool bModify);
    // The groups that may be selected with a member inside the screen box, each once.
    TArray<int32> GroupsInBox(const FBox2D& Box, TFunctionRef<bool(const FVector&, FVector2D&)> ToScreen) const;
    // Esc: drops a gesture in progress, else clears the recipients, else opens the match menu.
    void CancelPressed();
    // What the ray finds first: a friendly group, an enemy a friendly unit can see, or ground.
    FSkirmishAim ResolveAim(const FVector& Start, const FVector& Direction) const;
    // The ray orders are aimed with: through the cursor in tactical view, else through the crosshair.
    bool GetAimRay(FVector& Start, FVector& Direction) const;
    // A smart order: move, priority attack or follow, by what was aimed at. False if nobody was given an order.
    bool OrderContext(const FSkirmishAim& Aim);
    // What OrderContext would do, for the HUD. bValid is false when nobody would get an order.
    FString DescribeOrder(const FSkirmishAim& Aim, bool& bValid, EOrderVerb Verb = EOrderVerb::Smart) const;
    // The line beside the pointer: what the order aimed or held now would do, or why it cannot. Empty with no recipients.
    FString OrderPrompt(bool& bValid) const;
    // The group this one was told to follow by name, or INDEX_NONE (the Commander, whom groups follow unnamed).
    int32 GetFollowLeader(int32 Group) const;
    // A short message about what just happened or could not be done; empty after a moment.
    FString GetNotice() const;
    // The box being dragged in tactical view, in viewport pixels.
    bool GetSelectionBox(FBox2D& OutBox) const;
    // The left button: in tactical view it selects.
    void SelectPressed();
    void SelectReleased();
    // An order key, mouse button or pad button going down and up: press, drag and release on what the key's ray finds.
    // Only the release of the key that began the gesture ends it.
    void PressOrder(FKey Key, EOrderVerb Verb);
    void ReleaseOrder(FKey Key);
    // Sends the command group (minus the controlled character) to a point, spread in a small ring so they do not stack.
    // Returns how many characters got the order.
    // Yaw is the facing dragged out; without one each group faces the way it walks. Nobody moves unless all fit.
    // Kind is any order that goes to a place: Move, AttackMove, Scout or Defend.
    int32 OrderMoveTo(const FVector& Goal, TOptional<float> Yaw = TOptional<float>(), EGroupOrder Kind = EGroupOrder::Move);
    // An order pressed on what was aimed at; on ground it anchors a destination that a drag then faces. Only a smart
    // order is about an enemy or a group aimed at: the other verbs take the ground where it stands. Ignored while
    // another order is held.
    void BeginOrder(const FSkirmishAim& Aim, EOrderVerb Verb = EOrderVerb::Smart);
    // Where the pointer is on the destination's plane while the button is held.
    void DragOrder(const FVector& Pointer);
    // Release: gives the order and clears the selection. False if there was none to give or it was refused.
    bool EndOrder();
    bool IsPlacing() const { return bOrdering && PressAim.Kind == ESkirmishAim::Ground; }
    // What the held order button went down on, else nullptr.
    const FSkirmishAim* GetPressAim() const { return bOrdering ? &PressAim : nullptr; }
    EOrderVerb GetPressVerb() const { return PressVerb; }
    // The keys only a controller has: wheel, context order, recentre, select all, and B dropping a gesture.
    // True if the key is used up. While the wheel is open every other controller button is used up too.
    bool HandleGamepadKey(const FKey& Key, bool bPressed);
    // Which device spoke last; prompts and the tactical aim follow it.
    void NoteInput(const FKey& Key, EInputEvent Event, float Amount);
    bool IsUsingGamepad() const { return bUsingGamepad; }
    // The cursor's position, where the mouse is not captured and so reports no movement of its own.
    void NoteCursor(const FVector2D& Position);
    TOptional<float> GetDragYaw() const { return DragYaw; }
    // Where a gamepad aims in tactical view, as a share of the screen's height on its centre line.
    float GetPadAimHeight() const { return PadAimHeight; }
    // The multi-select wheel: slots 1-8 clockwise from the top, then All.
    bool IsWheelOpen() const { return bWheel; }
    void ToggleWheel();
    void AimWheel(float X, float Y);   // stick, Y up
    void ConfirmWheel();
    int32 GetWheelHighlight() const { return WheelHighlight; }
    static constexpr int32 WheelEntries = 9;
    static constexpr int32 WheelAll = 8;
    // The key hints and the "select first" hint for the device in use.
    static FString ControlHints(bool bGamepad, bool bSandbox = false);
    FString SelectHint() const;
    // Gamepad right stick: a deflection (-1..1) turned into a turn rate, so look speed is frame-rate independent.
    void LookYawRate(float Value);
    void LookPitchRate(float Value);
    void MoveForward(float Value);
    void MoveRight(float Value);
    // Where the recipients would stand, planned again only when something it depends on has changed.
    const FPlacement& PreviewPlacement(const FVector& Destination, TOptional<float> Yaw);
    int32 GetPlacementPlans() const { return PlacementPlans; }
    // What to draw now: the placement being dragged, else the one under the pointer. nullptr for none.
    const FPlacement* GetPreview() const { return bHasPreview ? &Preview : nullptr; }
    // Keeps the drag and the preview up with the pointer; PlayerTick does this each frame.
    void UpdateOrderPreview();
    // Team builder: before a match the player picks a team within the points budget, then starts the match.
    // The squad is empty and nobody is possessed while the builder is open.
    bool HasMenuScreen() const { return MenuScreen != nullptr; }
    bool IsInTeamBuilder() const { return CurrentStep == ESkirmishStep::Builder; }
    // Arranging (SkirmishArrange.cpp): both Teams are on the field and nothing runs until BeginMatch.
    bool IsArranging() const { return CurrentStep == ESkirmishStep::Arrange; }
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
    // Menus before the builder (SkirmishMenu.cpp). Match input is ignored outside a match.
    ESkirmishStep GetStep() const { return CurrentStep; }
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
    bool IsControlReleased() const { return IsSandboxTest() && bSandboxReleased; }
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
    bool IsMatchMenuOpen() const { return bMatchMenu; }
    // Frames the controlled group by its expected formation (see SkirmishCamera.h): a lone body over the shoulder, a
    // formation centred below the crosshair. Also runs the switch transition, recentring and wall avoidance.
    void UpdateGroupCamera(float DeltaTime);
    void StartJump();
    void StopJump();
    void StartCrouch();
    void StopCrouch();
    // One notch per step: positive is farther, negative closer. Stays within the framing's limits.
    void ZoomCamera(int32 Steps);
    void ZoomIn() { ZoomCamera(-1); }
    void ZoomOut() { ZoomCamera(1); }
    // Turns the view back behind the controlled group at the default pitch.
    void RecenterCamera();
    // Tactical view: a higher camera over the same group with a cursor, while play goes on. Q at Now (game seconds): a
    // tap switches between the views, holding it for TacticalTapSeconds or longer only peeks.
    void TacticalPressed(double Now);
    void TacticalReleased(double Now);
    static constexpr double TacticalTapSeconds = 0.25;
    bool IsTacticalView() const { return bTactical; }
    // Middle mouse: recentres. In tactical view a drag orbits instead, and only a click recentres.
    void MiddlePressed();
    void MiddleReleased();
    // Losing the window releases every key; a drag in progress is discarded, not taken as a click.
    virtual void FlushPressedKeys() override;
    // Mouse look (the deltas of the mouse axes).
    void LookYaw(float Value);
    void LookPitch(float Value);
    // Call once a frame before input: drops mouse look just after the window captures the mouse.
    void TickMouseSettle(float DeltaTime, bool bCaptured);
    // Hands control on when members of the controlled group, or whole groups, are gone.
    void HandleLosses();
    bool IsCameraBlending() const;
    int32 GetCameraCutCount() const { return CameraCuts; }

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
    UPROPERTY()
    TArray<TObjectPtr<ASkirmishCharacter>> Squad;
    int32 ActiveSlot = INDEX_NONE;
    bool IsInActiveGroup(const ASkirmishCharacter* Who) const;
    void PossessSlot(int32 Slot);
    uint32 CommandMask = 0;
    // Selects these groups, which ends a notice that asked for that.
    void SetSelection(uint32 Mask);
    bool bOrdering = false;
    FSkirmishAim PressAim;
    EOrderVerb PressVerb = EOrderVerb::Smart;
    FKey HeldOrderKey;
    TOptional<FVector> DragFrom;   // where the pointer was on the destination's plane when the button went down
    TOptional<float> DragYaw;
    FPlacement Preview;
    bool bHasPreview = false;
    uint32 PreviewKey = 0;
    int32 PlacementPlans = 0;
    FPlacement PlanOrder(const FVector& Destination, TOptional<float> Yaw) const;
    void GatherPlacement(TArray<FPlacementGroup>& OutGroups, FPlacementWorld& OutWorld) const;
    bool bSelecting = false;
    // What the ray hits past friends, enemies nobody sees left out.
    bool TraceAim(const FVector& Start, const FVector& Direction, FHitResult& Hit) const;
    FVector2D LeftPressedAt = FVector2D::ZeroVector;
    FVector2D LeftReleasedAt = FVector2D::ZeroVector;
    FVector2D RightPressedAt = FVector2D::ZeroVector;
    FVector2D SelectStart = FVector2D::ZeroVector;
    FString Notice;
    double NoticeUntil = 0.0;
    bool BoxTo(const FVector2D& End, FBox2D& OutBox) const;
    void Notify(const TCHAR* Text);
    bool bNoticeAsksToSelect = false;
    void NotifySelectFirst();
    // After an order to groups that held fire: names those it set free, if any.
    void NotifyReleased(const TArray<int32>& Held);
    bool HasSight(const ASkirmishCharacter& Enemy) const;
    // The recipients that may follow Leader: not itself, and no cycle of named leaders.
    TArray<int32> FollowersFor(int32 Leader) const;
    bool OrderFollow(int32 Leader);
    bool OrderPriorityAttack(ASkirmishCharacter* Enemy);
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
    bool bSandboxReleased = false;
    // The Group moved by hand, INDEX_NONE while the sandbox has let it go.
    int32 HandGroup() const { return IsControlReleased() ? INDEX_NONE : GetActiveGroup(); }
    // The Group that takes no orders, being the Commander's; a released Commander takes them.
    int32 ShieldedGroup() const { return IsControlReleased() ? INDEX_NONE : UnnumberedGroup(); }
    bool bSandboxOver = false;          // and the player was told
    void FieldSandboxTest();
    void SpawnSandboxFight();
    FArmyTeam Team;
    ESkirmishStep CurrentStep = ESkirmishStep::Match;
    bool bMatchMenu = false;
    // In a match with nothing over it: the player's keys act on the match.
    bool IsPlaying() const { return CurrentStep == ESkirmishStep::Match && !bMatchMenu; }
    // Orders are given while playing, and held while arranging.
    bool IsOrdering() const { return IsPlaying() || IsArranging(); }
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
    // The end of a box or a click of the left button.
    void FinishSelection();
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
        else if (IsArranging()) { BeginMatch(); }
        else { BuilderStart(); }
    }
    // The group being controlled, kept so control can pass on when its members are gone.
    int32 ActiveGroupNumber = INDEX_NONE;
    int32 FindLivingGroup(int32 From, int32 Step) const;
    // The Commander's group, remembered from the start so that numbers stay put once it has fallen.
    int32 SpawnCommander = INDEX_NONE;
    bool bCommanderLost = false;   // and the player was told
    void OnScoutSighting(int32 Group);
    int32 UnnumberedGroup() const;
    // The last plain number tapped and when, for the double tap.
    int32 LastTap = INDEX_NONE;
    double LastTapAt = 0.0;

    // Action camera. "Shown" values ease toward the framing; "From" values are what a near switch starts at.
    float CameraZoom = 0.f;
    float ShownDistance = 0.f;
    FVector ShownSocket = FVector::ZeroVector;
    FVector ShownFocus = FVector::ZeroVector;
    float ShownReach = 1.f;   // share of the distance a wall allows
    bool bSnapCamera = true;
    float BlendElapsed = 0.f;
    bool bBlending = false;
    FVector FromPivot = FVector::ZeroVector;
    float FromDistance = 0.f;
    FVector FromSocket = FVector::ZeroVector;
    bool bHasCamera = false;   // the three "Last" values are on screen
    FVector LastPivot = FVector::ZeroVector;
    float LastDistance = 0.f;
    FVector LastSocket = FVector::ZeroVector;
    int32 CameraCuts = 0;
    bool bRecentering = false;
    float RecenterElapsed = 0.f;
    float RecenterYaw = 0.f;
    float RecenterFromTactical = 0.f;
    float RecenterFromAction = 0.f;
    FRotator RecenterFrom = FRotator::ZeroRotator;
    void StartSwitchCamera(const ASkirmishCharacter& Anchor);
    // Keeps the last view when there is nobody left to control.
    void HoldView();
    UPROPERTY()
    TObjectPtr<class ACameraActor> HoldCamera;

    // Tactical view. ViewBlend runs from 0 (action) to 1 (tactical). While it is above 0 the pitch belongs to the
    // view: a blend of the action pitch kept from entry and the tactical pitch.
    bool bTactical = false;
    TOptional<double> TacticalPressedAt;   // when the press that raised the view began, until its release
    void TacticalKeyDown();
    void TacticalKeyUp();
    float ViewBlend = 0.f;
    bool bViewOwnsPitch = false;
    float ActionPitch = 0.f;   // control pitch, negative is down
    float TacticalPitch = 0.f;
    float TacticalZoom = 0.f;
    float ShownTactical = 0.f;   // tactical distance, easing toward its zoom
    bool bMiddleDown = false;
    bool bMiddleDragged = false;
    float MiddleTravel = 0.f;
    void EnterTacticalView();
    void ExitTacticalView();
    // Back to a plain action view, for a new match or no match.
    void ResetViewMode();
    void SetCursorMode(bool bCursor);
    // Takes a mouse delta in tactical view. True if it should turn the camera.
    bool OrbitTravel(float Value);

    bool bMouseCaptured = false;
    float MouseSettleSeconds = 0.f;
    int32 MouseSettleFrames = 0;
    void SettleMouse();
    bool IsMouseSettling() const { return MouseSettleSeconds > 0.f || MouseSettleFrames > 0; }
    void NumberKey(int32 Number);

    bool bUsingGamepad = false;
    TOptional<FVector2D> RestingCursor;
    float CursorQuietSeconds = 0.f;   // after the cursor mode changes, the position may jump
    bool bPressedOnPad = false;       // the device holding the order button
    void ForgetCursor();
    static constexpr float PadAimStart = 0.3f;   // ahead of the group, which sits at the centre
    float PadAimHeight = PadAimStart;
    bool bWheel = false;
    int32 WheelHighlight = INDEX_NONE;
    FVector2D WheelStick = FVector2D::ZeroVector;
};
