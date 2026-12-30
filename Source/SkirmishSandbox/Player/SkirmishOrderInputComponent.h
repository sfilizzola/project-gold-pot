#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineBaseTypes.h"
#include "InputCoreTypes.h"
#include "Movement/SkirmishPlacement.h"
#include "Orders/GroupOrders.h"
#include "SkirmishOrderInputComponent.generated.h"

class ASkirmishCharacter;
class USkirmishFlowComponent;
class USkirmishGamepadComponent;
class USkirmishMatchComponent;
class USkirmishNoticeComponent;
class USkirmishSelectionComponent;
class USkirmishViewComponent;

// What an aim ray found, and so what a context order there would do.
enum class ESkirmishAim : uint8 { None, Ground, Friendly, Enemy };

// The verb of an order placed with press, drag and release. Smart picks by what was aimed at.
enum class EOrderVerb : uint8 { Smart, Move, AttackMove, Scout };

struct FSkirmishAim
{
    ESkirmishAim Kind = ESkirmishAim::None;
    FVector Point = FVector::ZeroVector;
    int32 Group = INDEX_NONE;              // Friendly
    TWeakObjectPtr<ASkirmishCharacter> Enemy;   // Enemy
};

// Turns what the player points at and presses into orders: aim, selection box, press-drag-release and the preview of
// where the Groups would stand. It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishOrderInputComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Without recipients, the orders below reach the Controlled group (EffectiveRecipients).
    // C, X, F and H are ignored while an order is held, and put away one that waits.
    // X: the recipients defend where each stands; the Controlled group is back in hand.
    void StopSelected();
    // C: the recipients go after the nearest enemy the team sees.
    void ChargeSelected();
    // F: the recipients follow the Commander, who is never stopped or redirected by it.
    void FollowCommander();
    // H: the recipients, else the controlled group. If any of them fires at will, all hold; else all fire.
    void ToggleHoldFire();
    // What the ray finds first: a friendly group, an enemy a friendly unit can see, or ground.
    FSkirmishAim ResolveAim(const FVector& Start, const FVector& Direction) const;
    // What the ray hits past friends, enemies nobody sees left out.
    bool TraceAim(const FVector& Start, const FVector& Direction, FHitResult& Hit) const;
    // The ray orders are aimed with: through the cursor in tactical view, else through the crosshair.
    bool GetAimRay(FVector& Start, FVector& Direction) const;
    // A smart order: move, priority attack or follow, by what was aimed at. False if nobody was given an order.
    bool OrderContext(const FSkirmishAim& Aim);
    // What OrderContext would do, for the HUD. bValid is false when nobody would get an order.
    FString DescribeOrder(const FSkirmishAim& Aim, bool& bValid, EOrderVerb Verb = EOrderVerb::Smart) const;
    // The line beside the pointer: what the order aimed, armed or held now would do, or why it cannot. Without
    // recipients it is empty unless an order is armed or held for the Controlled group.
    FString OrderPrompt(bool& bValid) const;
    // The group this one was told to follow by name, or INDEX_NONE (the Commander, whom groups follow unnamed).
    int32 GetFollowLeader(int32 Group) const;
    // The box being dragged in tactical view, in viewport pixels.
    bool GetSelectionBox(FBox2D& OutBox) const;
    // The left button: it places an armed order; else in tactical view it selects.
    void SelectPressed();
    void SelectReleased();
    // A mouse or pad button going down and up: press, drag and release on what the button's ray finds. Only the release
    // of the one that began the gesture ends it. Pressed while an order is armed, the right button only disarms.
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
    TOptional<float> GetDragYaw() const { return DragYaw; }
    // Where the recipients would stand, planned again only when something it depends on has changed.
    const FPlacement& PreviewPlacement(const FVector& Destination, TOptional<float> Yaw);
    int32 GetPlacementPlans() const { return PlacementPlans; }
    // What to draw now: the placement being dragged, else the one under the pointer. nullptr for none.
    const FPlacement* GetPreview() const { return bHasPreview ? &Preview : nullptr; }
    void DropPreview() { bHasPreview = false; }
    // Keeps the drag and the preview up with the pointer; PlayerTick does this each frame.
    bool WantsPreview() const;
    void UpdateOrderPreview();

    // Where a mouse button went down or up: by the time the binding runs, the cursor may have moved on.
    void NoteButton(const FKey& Key, EInputEvent Event);
    // A box or a placed order is being dragged.
    bool IsGesturing() const { return bOrdering || bSelecting; }
    // Drops a box or a placed order without giving it. An armed order stays armed.
    void DropGestures() { bSelecting = false; bOrdering = false; HeldOrderKey = FKey(); }
    // T, E or V: the first press leaves the order waiting for the left button to place. The same key again places it
    // as the button would (press, drag, release); another switches. Ignored while an order is held.
    void ArmOrder(FKey Key, EOrderVerb Verb);
    void Disarm() { ArmedVerb.Reset(); bArmedForRecipients = false; }
    bool IsArmed() const { return ArmedVerb.IsSet(); }
    TOptional<EOrderVerb> GetArmedVerb() const { return ArmedVerb; }
    // Drops the gestures and disarms.
    void DropAll() { DropGestures(); Disarm(); }
    // Who the next order reaches: the recipients, else in a match the Controlled group. Nobody while arranging
    // without recipients.
    TArray<int32> EffectiveRecipients() const;
    // A selection box from where the left button went down.
    void StartBox() { bSelecting = true; SelectStart = LeftPressedAt; }
    // The end of a box or a click of the left button.
    void FinishSelection();

private:
    bool IssueNonPlacement(int32 Group, const FGroupOrder& Order);
    APlayerController& PC() const;
    class USkirmishArrangeComponent& Arranger() const;
    USkirmishFlowComponent& Flow() const;
    USkirmishGamepadComponent& Gamepad() const;
    USkirmishMatchComponent& Match() const;
    USkirmishNoticeComponent& Notices() const;
    USkirmishSelectionComponent& Selection() const;
    USkirmishViewComponent& View() const;
    bool BoxTo(const FVector2D& End, FBox2D& OutBox) const;
    bool HasSight(const ASkirmishCharacter& Enemy) const;
    // The recipients that may follow Leader: not itself, and no cycle of named leaders.
    TArray<int32> FollowersFor(int32 Leader) const;
    bool OrderFollow(int32 Leader);
    bool OrderPriorityAttack(ASkirmishCharacter* Enemy);
    FPlacement PlanOrder(const FVector& Destination, TOptional<float> Yaw) const;
    void GatherPlacement(TArray<FPlacementGroup>& OutGroups, FPlacementWorld& OutWorld) const;

    bool bOrdering = false;
    bool bPressedOnPad = false;       // the device holding the order button
    FSkirmishAim PressAim;
    EOrderVerb PressVerb = EOrderVerb::Smart;
    bool bForRecipients = false;   // whether there were any when the order button went down
    TOptional<EOrderVerb> ArmedVerb;
    bool bArmedForRecipients = false;   // armed with recipients: losing them puts the verb away
    FKey HeldOrderKey;
    TOptional<FVector> DragFrom;   // where the pointer was on the destination's plane when the button went down
    TOptional<float> DragYaw;
    FPlacement Preview;
    bool bHasPreview = false;
    uint32 PreviewKey = 0;
    int32 PlacementPlans = 0;
    bool bSelecting = false;
    FVector2D LeftPressedAt = FVector2D::ZeroVector;
    FVector2D LeftReleasedAt = FVector2D::ZeroVector;
    FVector2D RightPressedAt = FVector2D::ZeroVector;
    FVector2D SelectStart = FVector2D::ZeroVector;
};
