#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Characters/SkirmishAnimInstance.h"
#include "Characters/SkirmishAttackComponent.h"
#include "Characters/SkirmishCameraRigComponent.h"
#include "Characters/SkirmishThrowComponent.h"
#include "Army/ArmySpecialRules.h"
#include "Map/MapBlocker.h"
#include "Movement/SkirmishMoveComponent.h"
#include "SkirmishCharacter.generated.h"

class UAnimSequence;
class UCameraComponent;

// How a unit carries itself: a defender crouches, except on the move or when fighting away from its spot; a follower
// keeps after its leader.
enum class ESkirmishPosture : uint8 { Guard, Ready, Trail };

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
    // Between its blows, in ArmyStepSeconds.
    int32 BlowSteps = 20;
    bool bIgnoresSlow = false;
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishCharacter : public ACharacter, public IMapBlocker
{
    GENERATED_BODY()

public:
    ASkirmishCharacter();
    virtual void BeginPlay() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    // With no controller, the local player watching it still turns its camera.
    virtual FRotator GetViewRotation() const override;
    // Its own side always gets it, the other only while it sees it; distance does not count.
    virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
    // What a guest's copy rebuilds itself from: the Unit type is looked up in this Army; SpawnIndex orders a Group.
    void SetNetIdentity(ESkirmishArmy InArmy, int32 InSpawnIndex);
    // Who it is to the special rules.
    FArmyWho GetWho() const { return { NetArmy, Unit.Role, Unit.Id, Help }; }
    // Which nearby rules help it now (bit = row in SpecialRules).
    void SetHelp(uint64 InHelp);
    int32 GetSpawnIndex() const { return SpawnIndex; }
    // Drawn on this machine. Not the actor's hidden flag, which would replicate.
    bool IsDrawn() const;
    // Its Group's pool, written by the roster.
    UPROPERTY(Replicated) int32 GroupHealth = 0;
    UPROPERTY(Replicated) int32 GroupMaxHealth = 0;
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
    USkirmishAttackComponent* GetAttack() const { return Attack; }
    USkirmishThrowComponent* GetThrow() const { return Throw; }
    USkirmishCameraRigComponent* GetCameraRig() const { return CameraArm; }
    // Where shots and sight start: the upper body.
    FVector GetEyeLocation() const;
    // Sight ignores this character (bodies and projectiles ignore the channel anyway).
    FCollisionQueryParams GetSightParams() const;
    // Moving faster than a shuffle, as of this tick.
    bool IsWalking() const { return bWalking; }
    // Sandbox: draw it faded while it is Hidden. Changes only the look: it stays Hidden.
    void SetGhost(bool bInGhost);
    // The side watching at this machine, whose own figures are always drawn.
    void SetViewerSide(int32 InSide);
    int32 GetSide() const { return Side; }
    bool IsHostileTo(const ASkirmishCharacter& Other) const { return Side != Other.Side; }
    bool IsDead() const { return bFallen || IsActorBeingDestroyed(); }
    // Takes the figure off the field.
    void Fall();
    virtual void Destroyed() override;
    virtual TOptional<FMapFootprint> MapBlock(int32 ForSide) const override;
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
    void SetPosture(ESkirmishPosture InPosture) { Posture = InPosture; Mover->bTrailing = InPosture == ESkirmishPosture::Trail; }
    // Whether the other Team sees it, as USkirmishSightComponent last found; and where it was when that Team last did.
    bool IsSeen() const { return bSeenByFoe; }
    void SetSeen(bool bSeen);
    FVector GetLastSeen() const { return LastSeenByFoe; }
    // Start this figure’s attack when its Group strikes.
    void Strikes(ASkirmishCharacter& Target, bool bMelee, float ShotCmPerSecond);
    // Strikes, on every machine that has this figure. Lost ones are not resent: it is only the look.
    UFUNCTION(NetMulticast, Unreliable)
    void MulticastStrikes(ASkirmishCharacter* Target, bool bMelee, float ShotCmPerSecond);
    // Name of the animation playing now for the state dump.
    FString GetAnimName() const;
    // What the legs do: moving (jog or walk), else guarding (defending, not player controlled), else idle.
    ESkirmishGait GetGait() const;
    // The swing clip's blow frame. Damage is dealt by the battle, not by the animation.
    void Strike() {}
    // The play rate of this body's moving clip at this ground speed.
    float GaitRate(float SpeedCmPerSecond) const;

protected:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishCameraRigComponent> CameraArm;

    UPROPERTY(VisibleAnywhere)
    TObjectPtr<UCameraComponent> FollowCamera;

private:
    bool bSeenByFoe = true;
    FVector LastSeenByFoe = FVector::ZeroVector;
    // Which squad slot (0-based) this character fills. Set it on characters placed in a level; it also picks the minimap and HUD color.
    UPROPERTY(Replicated, EditAnywhere, meta = (ClampMin = 0))
    int32 Slot = 0;

    UPROPERTY(Replicated) int32 GroupId = -1;
    UPROPERTY(Replicated) ESkirmishArmy NetArmy = ESkirmishArmy::OrcsAndGoblins;
    UPROPERTY(Replicated) FName UnitId;
    UPROPERTY(ReplicatedUsing = OnRep_Help) uint64 Help = 0;
    UFUNCTION() void OnRep_Help();
    UPROPERTY(Replicated) int32 SpawnIndex = 0;

    UPROPERTY()
    FArmyUnitType Unit;
    FSkirmishReach Reach;
    // After anything its numbers come from: its Unit type or its Army.
    void RefreshReach(const FArmyRules& Rules);
    bool bFallen = false;
    bool bGhost = false;
    bool bFaded = false;
    int32 ViewerSide = 0;
    UPROPERTY() TObjectPtr<UMaterialInterface> GhostMaterial;
    void ApplyVisibility();
    // Takes it off every machine that may no longer have it.
    void StopSendingToFoes();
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
    UAnimMontage* PlayAttackAnim(UAnimSequence* Anim, float Rate = 1.f);
    TObjectPtr<UAnimSequence> CurrentAttack;
    float AttackAnimRemaining = 0.f;
    UPROPERTY(Replicated) int32 Side = 0;

    bool bWalking = false;
    ESkirmishPosture Posture = ESkirmishPosture::Guard;
    void RefreshPosture();
    bool IsGuarding() const { return Posture == ESkirmishPosture::Guard && Attack->GetFireRule() != EFireRule::Seek && !Attack->HasPriority(); }
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishMoveComponent> Mover;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishAttackComponent> Attack;
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishThrowComponent> Throw;
};
