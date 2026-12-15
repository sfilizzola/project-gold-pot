#include "SandboxDummy.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ASandboxDummy::ASandboxDummy()
{
    PrimaryActorTick.bCanEverTick = true;
    GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
    GetCharacterMovement()->MaxWalkSpeed = 450.f;

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

    auto AddPart = [this](const FString& Name, USceneComponent* Parent, UStaticMesh* Mesh,
        const FVector& Position, const FVector& Scale, bool bJoint)
    {
        UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(FName(*Name));
        Part->SetupAttachment(Parent);
        Part->SetStaticMesh(Mesh);
        Part->SetRelativeLocation(Position);
        Part->SetRelativeScale3D(Scale);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetGenerateOverlapEvents(false);
        if (bJoint) { JointParts.Add(Part); }
        else { ShellParts.Add(Part); }
        return Part;
    };
    auto AddPivot = [this](const FString& Name, USceneComponent* Parent, const FVector& Position)
    {
        USceneComponent* Pivot = CreateDefaultSubobject<USceneComponent>(FName(*Name));
        Pivot->SetupAttachment(Parent);
        Pivot->SetRelativeLocation(Position);
        return Pivot;
    };

    // Engine shapes are 100 cm across. The dummy faces local +X.
    AddPart(TEXT("Pelvis"), GetCapsuleComponent(), Cube.Object, FVector(0, 0, -18), FVector(.30, .43, .22), false);
    AddPart(TEXT("Torso"), GetCapsuleComponent(), Cylinder.Object, FVector(0, 0, 21), FVector(.34, .52, .64), false);
    AddPart(TEXT("Neck"), GetCapsuleComponent(), Cylinder.Object, FVector(0, 0, 55), FVector(.13, .13, .12), true);
    AddPart(TEXT("Head"), GetCapsuleComponent(), Sphere.Object, FVector(0, 0, 75), FVector(.38), false);
    AddPart(TEXT("FacePlate"), GetCapsuleComponent(), Cube.Object, FVector(17, 0, 76), FVector(.08, .27, .11), true);

    for (int32 Side = 0; Side < 2; ++Side)
    {
        const FString Suffix = FString::FromInt(Side);
        const float Sign = Side == 0 ? -1.f : 1.f;
        USceneComponent* Hip = AddPivot(TEXT("Hip") + Suffix, GetCapsuleComponent(), FVector(0, Sign * 12, -21));
        HipPivots.Add(Hip);
        AddPart(TEXT("HipJoint") + Suffix, Hip, Sphere.Object, FVector::ZeroVector, FVector(.17), true);
        AddPart(TEXT("Thigh") + Suffix, Hip, Cylinder.Object, FVector(0, 0, -17), FVector(.19, .19, .31), false);

        USceneComponent* Knee = AddPivot(TEXT("Knee") + Suffix, Hip, FVector(0, 0, -34));
        KneePivots.Add(Knee);
        AddPart(TEXT("KneeJoint") + Suffix, Knee, Sphere.Object, FVector::ZeroVector, FVector(.15), true);
        AddPart(TEXT("Shin") + Suffix, Knee, Cylinder.Object, FVector(0, 0, -16), FVector(.15, .15, .29), false);

        USceneComponent* Ankle = AddPivot(TEXT("Ankle") + Suffix, Knee, FVector(0, 0, -32));
        AnklePivots.Add(Ankle);
        AddPart(TEXT("AnkleJoint") + Suffix, Ankle, Sphere.Object, FVector::ZeroVector, FVector(.12), true);
        AddPart(TEXT("Foot") + Suffix, Ankle, Cube.Object, FVector(6, 0, -3), FVector(.25, .15, .12), false);

        USceneComponent* Shoulder = AddPivot(TEXT("Shoulder") + Suffix, GetCapsuleComponent(), FVector(0, Sign * 28, 43));
        ShoulderPivots.Add(Shoulder);
        AddPart(TEXT("ShoulderJoint") + Suffix, Shoulder, Sphere.Object, FVector::ZeroVector, FVector(.17), true);
        AddPart(TEXT("UpperArm") + Suffix, Shoulder, Cylinder.Object, FVector(0, 0, -15), FVector(.15, .15, .26), false);

        USceneComponent* Elbow = AddPivot(TEXT("Elbow") + Suffix, Shoulder, FVector(0, 0, -30));
        ElbowPivots.Add(Elbow);
        AddPart(TEXT("ElbowJoint") + Suffix, Elbow, Sphere.Object, FVector::ZeroVector, FVector(.13), true);
        AddPart(TEXT("Forearm") + Suffix, Elbow, Cylinder.Object, FVector(0, 0, -13), FVector(.13, .13, .23), false);
        AddPart(TEXT("Hand") + Suffix, Elbow, Sphere.Object, FVector(0, 0, -27), FVector(.13, .11, .16), false);
    }

    CameraArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetCapsuleComponent());
    CameraArm->SetRelativeLocation(FVector(0, 0, 60));
    CameraArm->TargetArmLength = 400.f;
    CameraArm->bUsePawnControlRotation = true;
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
}

void ASandboxDummy::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Speed = GetVelocity().Size2D();
    const float TargetBlend = FMath::Clamp(Speed / 450.f, 0.f, 1.f);
    WalkBlend = FMath::FInterpTo(WalkBlend, TargetBlend, DeltaSeconds, 10.f);
    WalkPhase = FMath::Fmod(WalkPhase + DeltaSeconds * 9.f * TargetBlend, 2.f * PI);

    for (int32 Side = 0; Side < 2; ++Side)
    {
        const float Wave = FMath::Sin(WalkPhase + Side * PI);
        const float HipPitch = 32.f * Wave * WalkBlend;
        const float KneePitch = -38.f * FMath::Max(0.f, Wave) * WalkBlend;
        HipPivots[Side]->SetRelativeRotation(FRotator(HipPitch, 0, 0));
        KneePivots[Side]->SetRelativeRotation(FRotator(KneePitch, 0, 0));
        AnklePivots[Side]->SetRelativeRotation(FRotator(-(HipPitch + KneePitch), 0, 0));
        ShoulderPivots[Side]->SetRelativeRotation(FRotator(-HipPitch, 0, Side == 0 ? 5.f : -5.f));
        ElbowPivots[Side]->SetRelativeRotation(FRotator(10.f + 8.f * WalkBlend, 0, 0));
    }
}

void ASandboxDummy::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    ApplySlotColor();
}

void ASandboxDummy::SetSlot(int32 InSlot)
{
    Slot = InSlot;
    ApplySlotColor();
#if WITH_EDITOR
    SetActorLabel(FString::Printf(TEXT("Dummy %d"), Slot + 1));
#endif
}

void ASandboxDummy::ApplySlotColor()
{
    const int32 InSlot = Slot;
    static const FLinearColor Colors[] = {
        FLinearColor(.8f, .52f, .12f), FLinearColor(.85f, .22f, .08f),
        FLinearColor(.12f, .55f, .35f), FLinearColor(.12f, .4f, .85f)
    };
    static UMaterialInterface* ShapeMaterial = LoadObject<UMaterialInterface>(
        nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    if (ShapeMaterial && InSlot >= 0 && InSlot < UE_ARRAY_COUNT(Colors))
    {
        UMaterialInstanceDynamic* ShellMaterial = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
        ShellMaterial->SetVectorParameterValue(TEXT("Color"), Colors[InSlot]);
        UMaterialInstanceDynamic* JointMaterial = UMaterialInstanceDynamic::Create(ShapeMaterial, this);
        JointMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(.035f, .035f, .035f));
        for (UStaticMeshComponent* Part : ShellParts) { Part->SetMaterial(0, ShellMaterial); }
        for (UStaticMeshComponent* Part : JointParts) { Part->SetMaterial(0, JointMaterial); }
    }
}
