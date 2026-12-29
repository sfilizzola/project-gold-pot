#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishMoveComponent.generated.h"

class ACharacter;
class FMapPathfinder;

// How a character gets about: move orders, following in formation, finding its way and stepping past friends.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishMoveComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USkirmishMoveComponent();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    // Told to it by whoever owns the body, as it changes.
    int32 Side = 0;
    int32 GroupId = 0;
    bool bIgnoresSlow = false;  // slow ground, but not water
    bool bReleased = false;     // possessed, but left to act on its own
    bool bTrailing = false;     // on an order to follow: it keeps after its leader
    bool bSeen = true;          // by the other side
    TOptional<FVector> Post;    // the spot it took an enemy on from, kept until it is back there
    float PostYaw = 0.f;
    TOptional<float> AimedYaw;  // where it faced, or walks, while turned to shoot: the formation is laid by it
    // A new move order: whatever else had the body lets go.
    FSimpleDelegate OnOrdered;

    bool IsHandDriven() const;
    // Its own speed on flat ground, cm/s.
    void SetSpeed(float CmPerSecond);
    float GetSpeed() const { return Speed; }
    // The ground's share of its own speed this unit gets (1 = normal).
    void SetTerrainFactor(float Factor);
    float GetTerrainFactor() const { return TerrainFactor; }
    // Group cohesion: a member never walks faster than the slowest member of its group (cm/s, 0 = no cap), so the
    // group moves as one body. Followers may exceed it briefly (up to 30%) to catch up with their formation spot.
    void SetGroupSpeedCap(float CmPerSecond);
    void EndCatchUp();

    // Walk after Target, holding Offset (cm, in Target's facing frame). Pass nullptr to stop.
    void SetFollowTarget(USkirmishMoveComponent* Target, const FVector2D& Offset = FVector2D::ZeroVector);
    USkirmishMoveComponent* GetFollowTarget() const { return FollowTarget; }
    bool IsFollowing() const { return FollowTarget != nullptr; }
    bool IsFormationMember() const { return FollowTarget && FollowTarget->GroupId == GroupId; }
    const FVector2D& GetFollowOffset() const { return FollowOffset; }
    // Where this follower belongs. bHeld is a defending member's spot: round where its anchor stands or stood, facing as
    // ordered, however the anchor turns to shoot.
    FVector FormationSpot(bool bHeld);

    // A move order lasts until the character arrives (or is cleared). Goal is a world location; Z is ignored.
    // ArrivalYaw is the way to face on arrival; the formation turns with it.
    void SetMoveOrder(const FVector& Goal, TOptional<float> ArrivalYaw = TOptional<float>());
    void ClearMoveOrder() { bHasMoveOrder = false; }
    bool HasMoveOrder() const { return bHasMoveOrder; }
    const FVector& GetMoveGoal() const { return MoveGoal; }
    // The facing of an order that has arrived, held until something else moves the unit.
    TOptional<float> GetFacingYaw() const { return FacingYaw; }
    void ClearFacing() { FacingYaw.Reset(); OrderYaw.Reset(); }
    // Turns to face Yaw and holds it, as on arrival. Unset faces nowhere in particular.
    void HoldFacing(TOptional<float> Yaw) { FacingYaw = Yaw; }

    // How far this body keeps from blockers when it finds its own way.
    float PathClearance() const;
    // Where to walk now to get to Goal: the next waypoint round the generated map's blockers, or Goal itself with no
    // map or a clear line. A goal nobody can stand on is replaced by the nearest open spot. Only to Beside, the one
    // being attacked, does the unit walk right up.
    FVector SteerPoint(const FVector& Goal, float DeltaSeconds, const ACharacter* Beside = nullptr);
    // Searches for a path afresh at the next step.
    void Repath() { RepathIn = 0.f; }
    // The corners still ahead on the way to its move order's goal, the goal left out. Empty when it walks straight there.
    TArray<FVector2D> GetRouteCorners() const;
    // Without authority: whether the host has it under a move order, and the corners still ahead. It walks nothing.
    void MirrorRoute(bool bOrdered, const TArray<FVector2D>& Corners)
    {
        bHasMoveOrder = bOrdered;
        bOnPath = Corners.Num() > 0;
        Path = Corners;
        Path.AddZeroed();   // the goal's place, which GetRouteCorners leaves out
    }
    // Path searches made so far, and the spot a follower on a generated map is walking to (tests read these).
    int32 GetPathSearches() const { return PathSearches; }
    FVector2D GetFollowSpot() const { return FollowSpot; }

    // One step of the move order. False when there is none.
    bool TickOrderedMove(float DeltaSeconds);
    // One step after the follow target, to HeldSpot if set, else to its formation spot.
    void TickFollow(float DeltaSeconds, TOptional<FVector> HeldSpot, bool bHeld);
    // Standing where an order put it: the anchor turns to the ordered way, and members settled beside it turn with it.
    void TurnToFacing(float DeltaSeconds);

private:
    ACharacter* Body() const;
    FVector Location() const;
    void ApplyWalkSpeed();
    FVector2D ResolveFollowSpot(const FMapPathfinder& Paths, const FVector2D& Wanted);
    // A move order held up by a friend walks round it: Aside is where it is stepping to now. False if no friend is in
    // the way along Direction, or it has stepped aside too often without getting nearer the goal.
    bool StepAside(const FVector& Direction, double LeftCm);

    float Speed = 450.f;
    // Replicated: the guest's lead figure must be capped as the host caps it.
    UPROPERTY(ReplicatedUsing = OnRep_GroupSpeedCap) float GroupSpeedCap = 0.f;
    UFUNCTION() void OnRep_GroupSpeedCap() { ApplyWalkSpeed(); }
    float SpeedBoost = 1.f;
    float TerrainFactor = 1.f;

    UPROPERTY()
    TObjectPtr<USkirmishMoveComponent> FollowTarget;
    FVector2D FollowOffset = FVector2D::ZeroVector;

    bool bHasMoveOrder = false;
    FVector MoveGoal = FVector::ZeroVector;
    TOptional<float> OrderYaw;    // wanted on arrival
    TOptional<float> FacingYaw;   // arrived

    TArray<FVector2D> Path;
    bool bOnPath = false;   // walking it, not straight to the goal
    FVector2D PathGoal = FVector2D::ZeroVector;
    uint32 PathSerial = 0;
    float RepathIn = 0.f;
    int32 PathSearches = 0;
    // The open spot this follower is walking to, seen by the others so that no two pick the same.
    FVector2D FollowSpot = FVector2D::ZeroVector;
    bool bHasFollowSpot = false;
    bool bFollowSpotMoved = false;
    TOptional<FVector2D> Aside;
    float AsideSeconds = 0.f;
    int32 StepsAside = 0;
    double AsideLeftCm = 0.0;   // how far the goal was when the steps were last counted afresh
    // One that gets nowhere for any other reason is given up.
    FVector2D ProgressFrom = FVector2D::ZeroVector;
    float ProgressSeconds = 0.f;
};
