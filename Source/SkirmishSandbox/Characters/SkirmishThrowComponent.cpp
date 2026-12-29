#include "Characters/SkirmishThrowComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishProjectile.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "UObject/ConstructorHelpers.h"

void USkirmishThrowComponent::Equip(const TCHAR* MeshPath, FName Bone, int32 ReleaseFrame, int32 RearmFrame, bool bSpin, FName LaunchBone)
{
    ConstructorHelpers::FObjectFinder<UStaticMesh> Weapon(MeshPath);
    ThrownMesh = Weapon.Object;
    WeaponBone = Bone;
    ReleaseBone = LaunchBone;
    // Zero-based frames in the 30 fps Throw clips. Montage time accounts for attack speed.
    ReleaseTime = ReleaseFrame / 30.f;
    RearmTime = RearmFrame / 30.f;
    bSpinWeapon = bSpin;
}

void USkirmishThrowComponent::BeginPlay()
{
    Super::BeginPlay();
    if (!ThrownMesh) { return; }
    USkeletalMeshComponent* Mesh = CastChecked<ASkirmishCharacter>(GetOwner())->GetMesh();
    // A thrower behind the camera can send a weapon into view.
    Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    Mesh->RegisterOnBoneTransformsFinalizedDelegate(
        FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &USkirmishThrowComponent::ReleaseThrow));
}

void USkirmishThrowComponent::Begin(const FVector& At, UAnimMontage* Montage, bool bShotClip, float ShotCmPerSecond, const FVector& Eye)
{
    PendingSpeed = 0.f;
    ThrowMontage.Reset();
    ShotTarget = At;
    if (ThrownMesh && Montage && bShotClip)
    {
        ThrowMontage = Montage;
        PendingSpeed = ShotCmPerSecond > 0.f ? ShotCmPerSecond : 0.f;
        return;
    }
    if (ShotCmPerSecond > 0.f) { SpawnShot(Eye, ShotCmPerSecond); }
}

void USkirmishThrowComponent::UpdateThrow(UAnimInstance& Instance)
{
    if (!ThrownMesh) { return; }
    UAnimMontage* Montage = ThrowMontage.Get();
    const bool bPlaying = Montage && Instance.Montage_IsPlaying(Montage);
    const float Position = bPlaying ? Instance.Montage_GetPosition(Montage) : 0.f;
    // Hide the skinned weapon, including the Goblin preview's baked spear flight.
    const bool bHide = Position >= ReleaseTime && Position < RearmTime;
    if (bHide != bWeaponHidden)
    {
        bWeaponHidden = bHide;
        USkeletalMeshComponent* Mesh = CastChecked<ASkirmishCharacter>(GetOwner())->GetMesh();
        if (bHide) { Mesh->HideBoneByName(WeaponBone, PBO_None); }
        else { Mesh->UnHideBoneByName(WeaponBone); }
    }
    if (!bPlaying) { PendingSpeed = 0.f; }
}

void USkirmishThrowComponent::ReleaseThrow()
{
    const ASkirmishCharacter* Thrower = CastChecked<ASkirmishCharacter>(GetOwner());
    // Wait for this frame's hand transform. A pose can finalize more than once.
    if (!bWeaponHidden || PendingSpeed <= 0.f || Thrower->IsDead()) { return; }
    const float Speed = PendingSpeed;
    PendingSpeed = 0.f;
    if (const ASkirmishCharacter* Target = Thrower->GetAttack()->GetAttackedEnemy()) { ShotTarget = Target->GetActorLocation(); }
    SpawnShot(Thrower->GetMesh()->GetSocketLocation(ReleaseBone), Speed);
}

void USkirmishThrowComponent::SpawnShot(const FVector& From, float Speed)
{
    const FVector Flight = ShotTarget - From;
    if (Flight.IsNearlyZero()) { return; }
    FActorSpawnParameters Params;
    Params.Owner = GetOwner();
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (ASkirmishProjectile* Shot = GetWorld()->SpawnActor<ASkirmishProjectile>(From, Flight.Rotation(), Params))
    {
        Shot->Launch(Flight, Speed, ThrownMesh, bSpinWeapon);
    }
}
