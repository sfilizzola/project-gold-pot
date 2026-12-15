#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "SkirmishRules.h"
#include "SandboxDummy.generated.h"

class UAnimSequence;
class UCameraComponent;
class USpringArmComponent;

// What a dummy does on its own while the player controls someone else.
UENUM()
enum class EDummyStance : uint8
{
    Idle,    // stand still
    Defend,  // hold position, crouched
    Attack,  // advance on threats (no enemies exist yet, so it holds position)
    Follow   // trail the dummy the player controls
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
    float GetBodyScale() const { return BodyScale; }
    static float ScaleForSize(ESkirmishSize InSize);
    static const TCHAR* SizeLetter(ESkirmishSize InSize);
    // Makes this dummy walk after Target, holding Offset (cm, in Target's facing frame). Pass nullptr to stop.
    void SetFollowTarget(ASandboxDummy* Target, const FVector2D& Offset = FVector2D::ZeroVector);
    bool IsFollowing() const { return FollowTarget != nullptr; }
    // Group cohesion: a member never walks faster than the slowest member of its group (cm/s, 0 = no cap), so the
    // group moves as one body. Followers may exceed it briefly (up to 30%) to catch up with their formation spot.
    void SetGroupSpeedCap(float CmPerSecond);
    int32 GetSlot() const { return Slot; }
    // Which group (command selection) this character belongs to. Dummies without one are a group of their own.
    // The player controls the group's anchor; the other members follow it in formation.
    void SetGroupId(int32 InGroupId) { GroupId = InGroupId; }
    int32 GetGroupId() const { return GroupId >= 0 ? GroupId : Slot; }
    // Eight colours, repeating for larger squads.
    static FLinearColor SlotColor(int32 InSlot);
    void SetStance(EDummyStance NewStance);
    EDummyStance GetStance() const { return Stance; }
    static const TCHAR* StanceName(EDummyStance InStance);
    // Crouches a Defend dummy and stands the rest up. Does nothing while the player controls this dummy.
    void RefreshPosture();
    // A move order beats the stance until the dummy arrives (or the order is cleared). Goal is a world location; Z is ignored.
    void SetMoveOrder(const FVector& Goal);
    void ClearMoveOrder();
    bool HasMoveOrder() const { return bHasMoveOrder; }
    const FVector& GetMoveGoal() const { return MoveGoal; }
    // Third-person framing: ArmLength is the camera distance (cm); FocusOffset moves the point the camera orbits (world cm).
    void SetCameraFraming(float ArmLength, const FVector& FocusOffset);
    float GetCameraArmLength() const;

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
    float BodyScale = 1.f;

    void ApplySlotColor();

    UPROPERTY()
    TObjectPtr<UAnimSequence> WalkAnim;

    UPROPERTY()
    TObjectPtr<UAnimSequence> IdleAnim;

    bool bWalking = false;
    EDummyStance Stance = EDummyStance::Idle;
    bool bHasMoveOrder = false;
    FVector MoveGoal = FVector::ZeroVector;

    UPROPERTY()
    TObjectPtr<ASandboxDummy> FollowTarget;
    FVector2D FollowOffset = FVector2D::ZeroVector;
    float GroupSpeedCap = 0.f;
    float SpeedBoost = 1.f;
    void ApplyWalkSpeed();
};
