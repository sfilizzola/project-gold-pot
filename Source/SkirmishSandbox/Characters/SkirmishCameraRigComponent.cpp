#include "Characters/SkirmishCameraRigComponent.h"
#include "Camera/CameraComponent.h"

USkirmishCameraRigComponent::USkirmishCameraRigComponent()
{
    TargetArmLength = 400.f;
    bUsePawnControlRotation = true;
    // A little lag makes the camera trail the group, so it moves like a body rather than a rail.
    bEnableCameraLag = true;
    CameraLagSpeed = 7.f;
    CameraLagMaxDistance = 250.f;
    bDoCollisionTest = true;
    ProbeSize = 12.f;
}

void USkirmishCameraRigComponent::SetCameraFraming(float ArmLength, const FVector& FocusOffset, const FVector& SocketOffset, bool bLag, float FieldOfView)
{
    TargetArmLength = ArmLength;
    TargetOffset = FocusOffset;
    this->SocketOffset = SocketOffset;
    bEnableCameraLag = bLag;
    if (Camera) { Camera->SetFieldOfView(FieldOfView); }
}
