#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyTeam.h"
#include "Components/ActorComponent.h"
#include "Movement/SkirmishDeploy.h"
#include "SkirmishArrangeComponent.generated.h"

class USkirmishFlowComponent;
class USkirmishLinkComponent;
class USkirmishMatchComponent;
class USkirmishNoticeComponent;
class USkirmishOrderInputComponent;
class USkirmishSelectionComponent;
class USkirmishTeamBuilderComponent;
class USkirmishViewComponent;

// Arranging the Team in its start area before the match: the drags, the top-down view and the kept layout.
// It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishArrangeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Both Teams have just taken the field: the last layout comes back, seen from above.
    void Open();
    // The mouse while arranging, on the ground it points at. Left drags a Group; right drags its facing. A press
    // released where it went down is the usual click, and one on no Group is the usual gesture of its button.
    void ArrangePress(bool bRight, const FVector& Ground);
    void ArrangeDrag(const FVector& Ground);
    void ArrangeRelease();
    // The release of a button at this screen position.
    void ArrangeReleaseAt(const FVector2D& Screen);
    // Keeps a drag up with the pointer; once a frame.
    void Track();
    bool HasGesture() const { return Gesture.IsSet(); }
    bool IsRightGesture() const { return Gesture.IsSet() && Gesture->bRight; }
    // Drops a drag, putting the Group back with bRestore.
    void DropArrangeGesture(bool bRestore);
    void ForgetGesture() { Gesture.Reset(); }
    // The ground under a screen position, or the friendly figure there.
    bool ArrangePoint(const FVector2D& Screen, FVector& Out) const;
    // Where a pointer ray points while arranging: a friendly figure, or the ground. During a drag bodies are
    // seen through, so that the dragged Group does not hide the ground it is being dragged over.
    bool ArrangeRayPoint(const FVector& Start, const FVector& Direction, FVector& Out) const;
    // Both refuse, changing nothing, a place where the Group may not stand; a notice says why.
    ESkirmishDrop MoveArranged(int32 Group, const FVector2D& To);
    bool TurnArranged(int32 Group, float Yaw);
    // The top-down view: over the start area, panned by the movement keys and raised by the wheel.
    void PanArrange(const FVector2D& Way);
    void ZoomArrange(int32 Steps);
    // Enter: starts a solo match, or tells the other player this one is ready.
    void BeginMatch();
    // Back to the builder. The same map and enemy come back with the next start. Between two players, the match menu.
    void LeaveArranging();
    // Between two players the phase decides when: figures on the field, then the fight.
    void EnterArranging();
    void EnterMatch();
    // Puts the Group there, and turns the view with it if it is the controlled one. A guest is told by the host.
    void Settle(int32 Group, const FVector2D& Anchor, float Yaw);
    void ShowArrangeView();

private:
    APlayerController& PC() const;
    USkirmishFlowComponent& Flow() const;
    USkirmishLinkComponent& Link() const;
    USkirmishMatchComponent& Match() const;
    USkirmishNoticeComponent& Notices() const;
    USkirmishOrderInputComponent& OrderInput() const;
    USkirmishSelectionComponent& Selection() const;
    USkirmishTeamBuilderComponent& Builder() const;
    USkirmishViewComponent& View() const;

    // Why a Group may not stand at a spot, or face a way; says nothing to the player.
    ESkirmishDrop CheckArranged(int32 Group, const FVector2D& To) const;
    bool CanFace(int32 Group, float Yaw) const;
    void PlaceArrangeCamera();
    int32 ArrangedUnder(const FVector& Ground) const;
    void KeepLayout();
    void ApplyLayout();
    FSkirmishFootprint FootprintOf(int32 Group) const;
    TArray<FSkirmishSpot> ArrangedSpots() const;
    void PlaceArranged(int32 Group, const FVector2D& Anchor, float Yaw);

    // Each Group's place in the start area and the way it faces, by Group, and the Team that was laid out so.
    struct FArrangedSpot
    {
        FVector2D Offset = FVector2D::ZeroVector;   // from the area's middle
        float Yaw = 0.f;
    };
    TArray<FArrangedSpot> Layout;
    FArmyTeam LayoutTeam;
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
};
