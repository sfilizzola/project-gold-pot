#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishAttackComponent.generated.h"

class ASkirmishCharacter;

// What a unit attacks without being given a target.
enum class EFireRule : uint8
{
    None,      // nothing
    FromSpot,  // what it can reach from where it stands: ranged units do not move, melee units step out and come back
    Seek       // walks to the enemy
};

// What one character does to fight: whom it takes on, getting to where it can, and going back.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishAttackComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    bool bAiming = false;   // this tick the body is turned on a target

    // EngageCm: Seek only, how near an enemy must be to be taken on (0 = any distance).
    void SetFireRule(EFireRule Rule, float EngageCm = 0.f);
    EFireRule GetFireRule() const { return FireRule; }
    // From now until the fire rule is set again, the rule takes on Target and nobody else (nullptr: nobody, and a unit
    // away from its spot goes back). With bGroupCanStrike some member of the Group can already strike, so there is no
    // walking nearer. bMayLeavePost: under FromSpot it may leave its spot for the target.
    void SetGroupTarget(ASkirmishCharacter* Target, bool bGroupCanStrike, bool bMayLeavePost);
    bool FollowsGroupTarget() const { return bUseGroupTarget; }
    // FromSpot: measured from Centre and taking on only what is within Cm of it; Cm 0 never leaves its spot. Unset
    // Centre lifts it.
    void SetLeash(TOptional<FVector> Centre, float Cm = 0.f) { LeashCentre = Centre; LeashCm = Cm; }
    // A priority attack: it beats the fire rule until the target is gone or cannot be attacked. nullptr clears.
    void SetPriorityTarget(ASkirmishCharacter* Target);
    // Ordered to take someone on, though perhaps no longer alive to be taken on.
    bool HasPriority() const { return bHasPriority; }
    // The target of the order while it lives, else nullptr.
    ASkirmishCharacter* GetPriorityTarget() const;
    // Without authority: whom the host has it on, for whoever shows it. Changes nothing else.
    void MirrorPriorityTarget(ASkirmishCharacter* Target) { PriorityTarget = Target; bHasPriority = Target != nullptr; }
    bool CanAttack() const;
    // The enemy closest to this character (by distance to its surface), or nullptr when none is left.
    ASkirmishCharacter* FindClosestEnemy() const;
    // The closest enemy it can see whose surface is within WithinCm, or nullptr.
    ASkirmishCharacter* FindSeenEnemy(float WithinCm) const;
    // The enemy in view whose centre is nearest From, at any distance and whether or not there is a clear line to it.
    ASkirmishCharacter* NearestFoeInView(const FVector& From) const;
    // True if a shot from this character's upper body would reach the block: nothing but characters, enemies and shots between.
    bool CanSee(const ASkirmishCharacter* Enemy) const;
    // One step of the fire rule or priority attack: pick the closest enemy it can see within reach (else the closest),
    // then shoot it (ranged), hit it (melee, when adjacent) or walk until it can. Nothing is attacked without sight.
    // bMayMove is false for a unit that must keep the pace of others, which holds fire while blocked: a group member
    // under Seek or a priority attack, and under FromSpot one that is marching with its group.
    // Returns true when the attack has the body: walking, or holding a spot.
    bool TickAttack(float DeltaSeconds, bool bMayMove);
    // The last enemy it struck or swung at, while that lives, and when (game seconds).
    ASkirmishCharacter* GetAttackedEnemy() const;
    double GetAttackedAt() const { return AttackedAt; }
    void NoteAttack(ASkirmishCharacter* Enemy);
    // The enemy the attack is on now, and the vantage searches made so far (tests read these).
    const ASkirmishCharacter* GetAttackTarget() const { return AttackTarget.Get(); }
    // It found no way to attack that enemy and is standing until something changes.
    bool HasGivenUp() const { return bGaveUp; }
    int32 GetVantageSearches() const { return VantageSearches; }
    // Forgets the spot it left to fight.
    void DropPost();
    // It left that spot, so it is on its feet.
    bool HasLeftPost() const { return bLeftPost; }
    // A new move order beats whatever else had the body.
    void LetGo();

private:
    ASkirmishCharacter& Self() const;
    // Nothing in the way of a projectile-sized sweep from Eye to Spot, a block's centre now or later.
    // MarginCm widens the sweep, to ask for room past a corner.
    bool IsSightClear(const FVector& Eye, const FVector& Spot, const FCollisionQueryParams& Params, float MarginCm = 0.f) const;
    // The closest visible enemy within reach (bOutSeen true), else the closest one. Only those in reach are traced.
    // WithinCm > 0 leaves out enemies whose surface is farther than that from From.
    ASkirmishCharacter* FindTarget(bool& bOutSeen, const FVector& From, float WithinCm) const;
    float AttackReachCm() const;
    // The nearest spot this unit can get to from which it would see Target within reach.
    bool FindVantage(const ASkirmishCharacter& Target, FVector& OutSpot) const;
    // Where to walk to attack Target. On a generated map its centre is inside an obstacle, so this is a spot next to it,
    // on the side this unit is on if one can stand there. On the flat arena it is the centre.
    FVector ApproachPoint(const ASkirmishCharacter& Target) const;
    void ResetApproach();
    // FromSpot: where the unit stood and faced when it took an enemy on, kept until it is back there.
    void TakePost();
    // Walks back to the post and turns as before. Returns false once there, or with no post.
    bool ReturnToPost(float DeltaSeconds);

    EFireRule FireRule = EFireRule::None;
    float EngageCm = 0.f;
    TOptional<FVector> LeashCentre;
    float LeashCm = 0.f;
    bool bLeftPost = false;   // walked away, so it is on its feet
    // See SetGroupTarget.
    bool bUseGroupTarget = false;
    TWeakObjectPtr<ASkirmishCharacter> GroupTarget;
    bool bGroupCanStrike = false;
    bool bMayLeavePost = false;
    TWeakObjectPtr<ASkirmishCharacter> PriorityTarget;
    bool bHasPriority = false;
    TWeakObjectPtr<ASkirmishCharacter> AttackedEnemy;
    double AttackedAt = 0.0;
    // The walk up to a target: when it gets nowhere, the unit heads for a vantage spot instead.
    TWeakObjectPtr<ASkirmishCharacter> AttackTarget;
    bool bApproaching = false;
    bool bHasVantage = false;
    FVector Vantage = FVector::ZeroVector;
    TArray<FVector> FailedVantages;
    FVector StuckFrom = FVector::ZeroVector;
    float StuckSeconds = 0.f;
    // After a search finds nowhere to go the unit stands, until it or the target has moved or a long wait is over.
    bool bGaveUp = false;
    float GaveUpSeconds = 0.f;
    FVector GaveUpAt = FVector::ZeroVector;
    FVector GaveUpTargetAt = FVector::ZeroVector;
    int32 VantageSearches = 0;
};
