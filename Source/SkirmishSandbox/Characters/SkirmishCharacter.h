#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Orders/GroupOrders.h"
#include "Characters/SkirmishAnimInstance.h"
#include "Army/ArmyRules.h"
#include "Map/MapBlocker.h"
#include "Movement/SkirmishMoveComponent.h"
#include "SkirmishCharacter.generated.h"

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

// How a figure moves and how near it must get, taken from its Group's Unit type.
struct FSkirmishReach
{
    float SpeedCmPerSecond = 450.f;
    bool bShoots = false;
    // Ranged at least its Melee: ordered to attack, it stays at range. Else it walks in.
    bool bPrefersShooting = false;
    float RangeCm = 0.f;
    float MeleeCm = 150.f;
    // How far it spots an enemy in the open: a melee figure goes for any it can see this near.
    float SightCm = 0.f;
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishCharacter : public ACharacter, public IMapBlocker
{
    GENERATED_BODY()

public:
    ASkirmishCharacter();
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
    void SetSlot(int32 InSlot);
    // Gives this figure its Group's Unit type: how it looks, moves and reaches. Health belongs to the Group.
    // Without a call a figure is basic Orc Archers.
    void ApplyUnit(const FArmyUnitType& InUnit, const FArmyRules& Rules);
    const FArmyUnitType& GetUnit() const { return Unit; }
    const FSkirmishReach& GetReach() const { return Reach; }
    // 0 the player's Team, 1 the enemy's.
    void SetSide(int32 InSide);
    // Sandbox: possessed for the camera, but left to act on its own.
    void SetReleased(bool bInReleased) { Mover->bReleased = bInReleased; }
    bool IsHandDriven() const { return Mover->IsHandDriven(); }
    USkirmishMoveComponent* GetMover() const { return Mover; }
    // Sandbox: draw it faded while it is Hidden. Changes only the look: it stays Hidden.
    void SetGhost(bool bInGhost);
    int32 GetSide() const { return Side; }
    bool IsHostileTo(const ASkirmishCharacter& Other) const { return Side != Other.Side; }
    bool IsDead() const { return bFallen || IsActorBeingDestroyed(); }
    // Takes the figure off the field.
    void Fall();
    virtual void Destroyed() override;
    virtual TOptional<FMapFootprint> MapBlock() const override;
    // Horizontal distance (cm) from a point to this body's surface (0 when inside it).
    float DistanceToSurface2D(const FVector& From) const;
    // The team's Commander, which the HUD gives its own portrait.
    bool IsCommander() const { return Unit.Role == EArmyRole::Commander; }
    // Relative standing height drives formation spacing and camera framing. The imported mesh stays at native scale.
    float GetBodyScale() const { return BodyScale; }
    float StandingScale(EArmyRole Role) const;
    float ScaleForRole(EArmyRole Role) const;
    int32 GetSlot() const { return Slot; }
    // Which group (command selection) this character belongs to. Characters without one are a group of their own.
    // The player controls the group's anchor; the other members follow it in formation.
    void SetGroupId(int32 InGroupId) { GroupId = InGroupId; Mover->GroupId = GetGroupId(); }
    int32 GetGroupId() const { return GroupId >= 0 ? GroupId : Slot; }
    // Eight colours, repeating for larger squads.
    static FLinearColor SlotColor(int32 InSlot);
    // How the unit carries itself while its group is on this order: a defender crouches, except on the move or when
    // fighting away from its spot.
    void SetOrderPosture(EGroupOrder Order) { Posture = Order; Mover->bTrailing = Order == EGroupOrder::Follow; }
    // EngageCm: Seek only, how near an enemy must be to be taken on (0 = any distance).
    void SetFireRule(EFireRule Rule, float EngageCm = 0.f);
    EFireRule GetFireRule() const { return FireRule; }
    // FromSpot: measured from Centre and taking on only what is within Cm of it; Cm 0 never leaves its spot. Unset
    // Centre lifts it.
    void SetLeash(TOptional<FVector> Centre, float Cm = 0.f) { LeashCentre = Centre; LeashCm = Cm; }
    // A priority attack: it beats the fire rule until the target is gone or cannot be attacked. nullptr clears.
    void SetPriorityTarget(ASkirmishCharacter* Target);
    // The target of the order while it lives, else nullptr.
    ASkirmishCharacter* GetPriorityTarget() const;
    bool CanAttack() const { return Reach.MeleeCm > 0.f || Reach.bShoots; }
    // The enemy closest to this character (by distance to its surface), or nullptr when none is left.
    ASkirmishCharacter* FindClosestEnemy() const;
    // The closest enemy it can see whose surface is within WithinCm, or nullptr.
    ASkirmishCharacter* FindSeenEnemy(float WithinCm) const;
    // Whether the other Team sees it, as USkirmishSightComponent last found; and where it was when that Team last did.
    bool IsSeen() const { return bSeenByFoe; }
    void SetSeen(bool bSeen);
    FVector GetLastSeen() const { return LastSeenByFoe; }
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
    // Start this figure’s attack when its Group strikes.
    void Strikes(ASkirmishCharacter& Target, bool bMelee, float ShotCmPerSecond);
    // Called after the montage advances, before the new pose is evaluated.
    void UpdateThrow(UAnimInstance& Instance);
    // Name of the animation playing now for the state dump.
    FString GetAnimName() const;
    // What the legs do: moving (jog or walk), else guarding (defending, not player controlled), else idle.
    ESkirmishGait GetGait() const;
    // The swing clip's blow frame. Damage is dealt by the battle, not by the animation.
    void Strike() {}
    // The play rate of this body's moving clip at this ground speed.
    float GaitRate(float SpeedCmPerSecond) const;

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
    bool bSeenByFoe = true;
    FVector LastSeenByFoe = FVector::ZeroVector;
    // Which squad slot (0-based) this character fills. Set it on characters placed in a level; it also picks the minimap and HUD color.
    UPROPERTY(EditAnywhere, meta = (ClampMin = 0))
    int32 Slot = 0;

    int32 GroupId = -1;

    UPROPERTY()
    FArmyUnitType Unit;
    FSkirmishReach Reach;
    bool bFallen = false;
    bool bGhost = false;
    bool bFaded = false;
    UPROPERTY() TObjectPtr<UMaterialInterface> GhostMaterial;
    void ApplyVisibility();
    float BodyScale = 1.f;


protected:
    // Only the stand-in body (a unit with no model of its own) needs size scaling and a compressed crouch pose.
    bool bPlaceholder = true;

    // Ground speed (cm/s) the run clip covers at rate 1.
    float RunClipSpeed = 0.f;

    // Gives the body an army model from /Game/Characters/Armies at its native size, with the clips and ABP_<Model>
    // beside it. Call from a constructor. RunSpeed is from the model's review in SourceArt/Armies.
    void Dress(const TCHAR* Army, const TCHAR* Model, float HalfHeight, float Radius, float RunSpeed,
        const TCHAR* Melee, const TCHAR* Shoot);

    void EquipThrow(const TCHAR* MeshPath, FName Bone, int32 ReleaseFrame, int32 RearmFrame, bool bSpin);

    // The animation blueprint blends the legs by gait and layers attacks over the upper body.
    UPROPERTY()
    TSubclassOf<UAnimInstance> AnimClass;

    // The idle pose of characters placed in the editor, and the one-shot attacks.
    UPROPERTY()
    TObjectPtr<UAnimSequence> IdleAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> MeleeAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> ShootAnim;

private:
    UPROPERTY()
    TObjectPtr<UStaticMesh> ThrownMesh;
    FName WeaponBone;
    float ReleaseTime = 0.f;
    float RearmTime = 0.f;
    bool bSpinWeapon = false;
    bool bWeaponHidden = false;
    TWeakObjectPtr<class UAnimMontage> ThrowMontage;
    FVector ShotTarget = FVector::ZeroVector;
    float PendingSpeed = 0.f;
    void ReleaseThrow();
    void SpawnShot(const FVector& From, float Speed);
    UAnimMontage* PlayAttackAnim(UAnimSequence* Anim, float Rate = 1.f);
    TObjectPtr<UAnimSequence> CurrentAttack;
    float AttackAnimRemaining = 0.f;
    TWeakObjectPtr<ASkirmishCharacter> AttackedEnemy;
    double AttackedAt = 0.0;
    int32 Side = 0;

    bool bWalking = false;
    EGroupOrder Posture = EGroupOrder::Defend;
    void RefreshPosture();
    bool IsGuarding() const { return Posture == EGroupOrder::Defend && FireRule != EFireRule::Seek && !bHasPriority; }
    EFireRule FireRule = EFireRule::None;
    float EngageCm = 0.f;
    TOptional<FVector> LeashCentre;
    float LeashCm = 0.f;
    bool bAiming = false;   // this tick the body is turned on a target
    TWeakObjectPtr<ASkirmishCharacter> PriorityTarget;
    bool bHasPriority = false;
    // FromSpot: where the unit stood and faced when it took an enemy on, kept until it is back there.
    bool bLeftPost = false;   // walked away, so it is on its feet
    void TakePost();
    void DropPost() { Mover->Post.Reset(); bLeftPost = false; }
    // Walks back to the post and turns as before. Returns false once there, or with no post.
    bool ReturnToPost(float DeltaSeconds);
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishMoveComponent> Mover;
    void LetGo();

    // Where shots and sight start: the upper body.
    FVector EyeLocation() const;
    // Sight ignores this character (bodies and projectiles ignore the channel anyway).
    FCollisionQueryParams SightParams() const;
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
