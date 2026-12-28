#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SpringArmComponent.h"
#include "SkirmishCameraRigComponent.generated.h"

class UCameraComponent;

// The third-person camera arm of a character, and how it is framed.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishCameraRigComponent : public USpringArmComponent
{
    GENERATED_BODY()

public:
    USkirmishCameraRigComponent();
    // The camera at the end of the arm.
    UPROPERTY()
    TObjectPtr<UCameraComponent> Camera;
    // ArmLength is the camera distance (cm); FocusOffset moves the point the camera orbits (world cm); SocketOffset moves
    // the camera across its own view. bLag lets the camera trail the group.
    void SetCameraFraming(float ArmLength, const FVector& FocusOffset, const FVector& SocketOffset, bool bLag, float FieldOfView);
    // The point the camera orbits before the focus offset.
    FVector GetCameraPivot() const { return GetComponentLocation(); }
    float GetCameraArmLength() const { return TargetArmLength; }
    // The focus offset the camera has now.
    FVector GetCameraFocusOffset() const { return TargetOffset; }
};
