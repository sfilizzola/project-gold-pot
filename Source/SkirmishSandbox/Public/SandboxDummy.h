#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GroupOrders.h"
#include "SandboxAnimInstance.h"
#include "SkirmishRules.h"
#include "SandboxDummy.generated.h"

class ASandboxEnemy;
class UAnimSequence;
class UCameraComponent;
class USpringArmComponent;

// What a unit attacks without being given a target.
enum class EFireRule : uint8
{
    None,      // nothing
    FromSpot,  // what it can reach from where it stands: ranged units do not move, melee units step out and come back
    Seek       // walks to the enemy
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxDummy : public ACharacter
{
    GENERATED_BODY()

public:
    ASandboxDummy();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    void SetSlot(int32 InSlot);
    // Gives this dummy a size: the body scale (S half, M normal, L 50% larger), the walk speed and the other stats.
    // Without a call a dummy is a Medium with the default rules.
    void ApplySize(ESkirmishSize InSize, const FSkirmishCharacterStats& InStats);
    ESkirmishSize GetSize() const { return SizeClass; }
    const FSkirmishCharacterStats& GetStats() const { return Stats; }
    int32 GetHitPoints() const { return HitPoints; }
    // Removes Damage hit points; the unit is destroyed at 0. Returns the damage actually dealt.
    int32 ApplyHit(int32 Damage);
    // Game seconds since the last hit, very large if never hit.
    float GetSecondsSinceHit() const;
    // The team's Commander, which the HUD gives its own portrait.
    void SetCommander(bool bInCommander) { bCommander = bInCommander; }
    bool IsCommander() const { return bCommander; }
    // Relative standing height drives formation spacing and camera framing. The imported mesh stays at native scale.
    float GetBodyScale() const { return BodyScale; }
    float StandingScale(ESkirmishSize InSize) const;
    float ScaleForSize(ESkirmishSize InSize) const;
    static const TCHAR* SizeLetter(ESkirmishSize InSize);
    // Makes this dummy walk after Target, holding Offset (cm, in Target's facing frame). Pass nullptr to stop.
    void SetFollowTarget(ASandboxDummy* Target, const FVector2D& Offset = FVector2D::ZeroVector);
    bool IsFollowing() const { return FollowTarget != nullptr; }
    const FVector2D& GetFollowOffset() const { return FollowOffset; }
    // Group cohesion: a member never walks faster than the slowest member of its group (cm/s, 0 = no cap), so the
    // group moves as one body. Followers may exceed it briefly (up to 30%) to catch up with their formation spot.
    void SetGroupSpeedCap(float CmPerSecond);
    // The ground's share of its own speed this unit gets (1 = normal). Tick reads it from the generated map.
    void SetTerrainFactor(float Factor);
    float GetTerrainFactor() const { return TerrainFactor; }
    int32 GetSlot() const { return Slot; }
    // Which group (command selection) this character belongs to. Dummies without one are a group of their own.
    // The player controls the group's anchor; the other members follow it in formation.
    void SetGroupId(int32 InGroupId) { GroupId = InGroupId; }
    int32 GetGroupId() const { return GroupId >= 0 ? GroupId : Slot; }
    // Eight colours, repeating for larger squads.
    static FLinearColor SlotColor(int32 InSlot);
    // How the unit carries itself while its group is on this order: a defender crouches, except on the move or when
    // fighting away from its spot.
    void SetOrderPosture(EGroupOrder Order) { Posture = Order; }
    // The way the formation is laid while the unit is turned to shoot: round where it faced before, or where it walks.
    TOptional<float> GetFormationYaw() const { return AimedFromYaw; }
    // EngageCm: Seek only, how near an enemy must be to be taken on (0 = any distance).
    void SetFireRule(EFireRule Rule, float EngageCm = 0.f);
    EFireRule GetFireRule() const { return FireRule; }
    // A move order beats the fire rule until the dummy arrives (or the order is cleared). Goal is a world location; Z is ignored.
    // ArrivalYaw is the way to face on arrival; the formation turns with it.
    void SetMoveOrder(const FVector& Goal, TOptional<float> ArrivalYaw = TOptional<float>());
    // The facing of an order that has arrived, held until something else moves the unit.
    TOptional<float> GetFacingYaw() const { return FacingYaw; }
    void ClearFacing() { FacingYaw.Reset(); OrderYaw.Reset(); }
    // Turns to face Yaw and holds it, as on arrival. Unset faces nowhere in particular.
    void HoldFacing(TOptional<float> Yaw) { FacingYaw = Yaw; }
    void ClearMoveOrder();
    bool HasMoveOrder() const { return bHasMoveOrder; }
    const FVector& GetMoveGoal() const { return MoveGoal; }
    // A priority attack: it beats the fire rule until the target is gone or cannot be attacked. nullptr clears.
    void SetPriorityTarget(ASandboxEnemy* Target);
    // The target of the order while it lives, else nullptr.
    ASandboxEnemy* GetPriorityTarget() const;
    bool CanAttack() const { return Stats.bRangedEnabled || Stats.bMeleeEnabled; }
    // How far this body keeps from blockers when it finds its own way.
    float PathClearance() const;
    // Where to walk now to get to Goal: the next waypoint round the generated map's blockers, or Goal itself with no
    // map or a clear line. A goal nobody can stand on is replaced by the nearest open spot. Enemy blocks are gone round
    // like anything else; only to Beside, the one being attacked, does the unit walk right up.
    FVector SteerPoint(const FVector& Goal, float DeltaSeconds, const ASandboxEnemy* Beside = nullptr);
    // The corners still ahead on the way to its move order's goal, the goal left out. Empty when it walks straight there.
    TArray<FVector2D> GetRouteCorners() const;
    // Path searches made so far, and the spot a follower on a generated map is walking to (tests read these).
    int32 GetPathSearches() const { return PathSearches; }
    FVector2D GetFollowSpot() const { return FollowSpot; }
    // The enemy block closest to this dummy (by distance to its surface), or nullptr when none is left.
    ASandboxEnemy* FindClosestEnemy() const;
    // The closest enemy it can see whose surface is within WithinCm, or nullptr.
    ASandboxEnemy* FindSeenEnemy(float WithinCm) const;
    // True if a shot from this dummy's upper body would reach the block: nothing but dummies, enemies and shots between.
    bool CanSee(const ASandboxEnemy* Enemy) const;
    // One step of the fire rule or priority attack: pick the closest enemy it can see within reach (else the closest),
    // then shoot it (ranged), hit it (melee, when adjacent) or walk until it can. Nothing is attacked without sight.
    // bMayMove is false for a unit that must keep the pace of others, which holds fire while blocked: a group member
    // under Seek or a priority attack, and under FromSpot one that is marching with its group.
    // Returns true when the attack has the body: walking, or holding a spot.
    bool TickAttack(float DeltaSeconds, bool bMayMove);
    // Fires one projectile to meet the enemy where it will be and restarts the attack timer.
    void FireAt(ASandboxEnemy* Target);
    // One attack by hand, whatever the fire rule: a ranged unit fires at Point, or to meet the enemy standing on that
    // line, as far as its range; a melee unit swings at the enemy in front of it within reach, or at nothing. False
    // while the attack timer runs.
    bool AttackToward(const FVector& Point);
    // The last enemy it attacked, by hand or on its own, while that lives, and when (game seconds).
    ASandboxEnemy* GetAttackedEnemy() const;
    double GetAttackedAt() const { return AttackedAt; }
    // The same for attacks by hand alone.
    ASandboxEnemy* GetHandAttackedEnemy() const;
    double GetHandAttackedAt() const { return HandAttackedAt; }
    void NoteAttack(ASandboxEnemy* Enemy, bool bByHand);
    // The enemy the attack is on now, and the vantage searches made so far (tests read these).
    const ASandboxEnemy* GetAttackTarget() const { return AttackTarget.Get(); }
    // It found no way to attack that enemy and is standing until something changes.
    bool HasGivenUp() const { return bGaveUp; }
    int32 GetVantageSearches() const { return VantageSearches; }
    float GetAttackCooldown() const { return AttackCooldown; }
    // Name of the animation playing now (Idle, Walk, Defend, Shoot, Melee), for the state dump.
    FString GetAnimName() const;
    // How far from its spot a melee unit goes for an enemy under FromSpot (cm, to the enemy's surface).
    static constexpr float DefendReachCm = 300.f;
    // What the legs do: moving (jog or walk), else guarding (defending, not player controlled), else idle.
    ESandboxGait GetGait() const;
    // Lands the melee swing under way, once: no damage if this unit or the target is dead or the target is out of reach.
    void Strike();
    // Small and Medium jog; Large walks.
    bool UsesJog() const { return SizeClass != ESkirmishSize::Large; }
    // How fast a moving clip plays so that a planted foot holds its place at this ground speed.
    static float GaitPlayRate(float SpeedCmPerSecond, float BodyScale, bool bJog);
    // Ground speed (cm/s) each moving clip covers at body scale 1 and rate 1: CLIPSPEED in scripts/measure_stickman_anims.py.
    static constexpr float WalkClipSpeed = 129.f;
    static constexpr float JogClipSpeed = 333.f;

    // Third-person framing: ArmLength is the camera distance (cm); FocusOffset moves the point the camera orbits (world
    // cm); SocketOffset moves the camera across its own view. bLag lets the camera trail the group.
    void SetCameraFraming(float ArmLength, const FVector& FocusOffset, const FVector& SocketOffset, bool bLag, float FieldOfView);
    // The point the camera orbits before the focus offset.
    FVector GetCameraPivot() const;
    float GetCameraArmLength() const;
    // The focus offset the camera has now.
    FVector GetCameraFocusOffset() const;

protected:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USpringArmComponent> CameraArm;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> FollowCamera;

private:
    // Which squad slot (0-based) this character fills. Set it on dummies placed in a level; it also picks the color.
    UPROPERTY(EditAnywhere, meta = (ClampMin = 0))
    int32 Slot = 0;

    int32 GroupId = -1;

    ESkirmishSize SizeClass = ESkirmishSize::Medium;
    FSkirmishCharacterStats Stats;
    int32 HitPoints = 0;
    TOptional<double> LastHitTime;   // game seconds
    bool bCommander = false;
    float BodyScale = 1.f;

    void ApplySlotColor();

protected:
    // Only the placeholder mesh needs size scaling, slot tint and a compressed crouch pose.
    bool bStickman = true;

    // The animation blueprint blends the legs by gait and layers attacks over the upper body.
    UPROPERTY()
    TSubclassOf<UAnimInstance> AnimClass;

    // The idle pose of dummies placed in the editor, and the one-shot attacks (scripts/create_stickman_anims.py).
    UPROPERTY()
    TObjectPtr<UAnimSequence> IdleAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> MeleeAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> ShootAnim;

private:
    void PlayAttackAnim(UAnimSequence* Anim, float Rate = 1.f);
    TObjectPtr<UAnimSequence> CurrentAttack;
    float AttackAnimRemaining = 0.f;
    // The target of the melee swing under way; the strike notify lands the blow.
    TWeakObjectPtr<ASandboxEnemy> PendingStrike;

    // Starts a melee swing whose blow lands on Target, or on nobody.
    void Swing(ASandboxEnemy* Target, bool bByHand);
    class ASandboxProjectile* Shoot(const FVector& Direction, double AheadCm);
    TWeakObjectPtr<ASandboxEnemy> AttackedEnemy;
    double AttackedAt = 0.0;
    TWeakObjectPtr<ASandboxEnemy> HandAttackedEnemy;
    double HandAttackedAt = 0.0;
    // After an attack by hand the body is turned that way for a while, even on the move.
    float HandAimYaw = 0.f;
    float HandAimSeconds = 0.f;
    void TickHandAim(float DeltaSeconds);

    bool bWalking = false;
    float AttackCooldown = 0.f;
    EGroupOrder Posture = EGroupOrder::Defend;
    void RefreshPosture();
    bool IsGuarding() const { return Posture == EGroupOrder::Defend && FireRule != EFireRule::Seek && !bHasPriority; }
    EFireRule FireRule = EFireRule::None;
    float EngageCm = 0.f;
    bool bHasMoveOrder = false;
    TOptional<float> OrderYaw;    // wanted on arrival
    TOptional<float> FacingYaw;   // arrived
    void TurnToFacing(float DeltaSeconds);
    bool bAiming = false;   // this tick the body is turned on a target
    TOptional<float> AimedFromYaw;
    TWeakObjectPtr<ASandboxEnemy> PriorityTarget;
    bool bHasPriority = false;
    bool IsFormationMember() const;
    // Where this follower belongs. bHeld is a defending member's spot: round where its anchor stands or stood, facing as
    // ordered, however the anchor turns to shoot.
    FVector FormationSpot(bool bHeld);
    // FromSpot: where the unit stood and faced when it took an enemy on, kept until it is back there.
    TOptional<FVector> Post;
    float PostYaw = 0.f;
    bool bLeftPost = false;   // walked away, so it is on its feet
    void TakePost();
    void DropPost() { Post.Reset(); bLeftPost = false; }
    // Walks back to the post and turns as before. Returns false once there, or with no post.
    bool ReturnToPost(float DeltaSeconds);
    FVector MoveGoal = FVector::ZeroVector;

    UPROPERTY()
    TObjectPtr<ASandboxDummy> FollowTarget;
    FVector2D FollowOffset = FVector2D::ZeroVector;
    float GroupSpeedCap = 0.f;
    float SpeedBoost = 1.f;
    float TerrainFactor = 1.f;
    void ApplyWalkSpeed();

    // Where shots and sight start: the upper body.
    FVector EyeLocation() const;
    // Sight ignores this dummy and every enemy block (dummy capsules and projectiles ignore the channel anyway).
    FCollisionQueryParams SightParams() const;
    // Nothing in the way of a projectile-sized sweep from Eye to Spot, a block's centre now or later.
    // MarginCm widens the sweep, to ask for room past a corner.
    bool IsSightClear(const FVector& Eye, const FVector& Spot, const FCollisionQueryParams& Params, float MarginCm = 0.f) const;
    // Where a shot fired now meets the block's centre if it keeps going as it does.
    FVector LeadPoint(const ASandboxEnemy& Target) const;
    // How far from the eye a shot at Target starts: ahead of the body but short of the block.
    float MuzzleAheadCm(const ASandboxEnemy& Target) const;
    // The closest visible enemy within reach (bOutSeen true), else the closest one. Only those in reach are traced.
    // WithinCm > 0 leaves out enemies whose surface is farther than that from From.
    ASandboxEnemy* FindTarget(bool& bOutSeen, const FVector& From, float WithinCm) const;
    float AttackReachCm() const;
    // The nearest spot this unit can get to from which it would see Target within reach.
    bool FindVantage(const ASandboxEnemy& Target, FVector& OutSpot) const;
    // Where to walk to attack Target. On a generated map its centre is inside an obstacle, so this is a spot next to it,
    // on the side this unit is on if one can stand there. On the flat arena it is the centre.
    FVector ApproachPoint(const ASandboxEnemy& Target) const;
    void ResetApproach();
    // The walk up to a target: when it gets nowhere, the unit heads for a vantage spot instead.
    TWeakObjectPtr<ASandboxEnemy> AttackTarget;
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
    FVector2D ResolveFollowSpot(const class FMapPathfinder& Paths, const FVector2D& Wanted);
    // A move order held up by a friend walks round it: Aside is where it is stepping to now. False if no friend is in
    // the way along Direction, or it has stepped aside too often without getting nearer the goal.
    bool StepAside(const FVector& Direction, double LeftCm);
    TOptional<FVector2D> Aside;
    float AsideSeconds = 0.f;
    int32 StepsAside = 0;
    double AsideLeftCm = 0.0;   // how far the goal was when the steps were last counted afresh
    // One that gets nowhere for any other reason is given up.
    FVector2D ProgressFrom = FVector2D::ZeroVector;
    float ProgressSeconds = 0.f;
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxBerserker : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxBerserker();
};
