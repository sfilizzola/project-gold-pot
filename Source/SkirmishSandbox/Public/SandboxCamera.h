#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SandboxCamera.generated.h"

// One kind of action-view framing: a lone character, or a formation.
USTRUCT()
struct FSandboxCameraShotRules
{
    GENERATED_BODY()

    // Distance from the focus, cm. A formation adds its expected radius to Distance.
    UPROPERTY(EditAnywhere, Category = "Camera") float Distance = 0.f;
    UPROPERTY(EditAnywhere, Category = "Camera") float MinDistance = 0.f;
    UPROPERTY(EditAnywhere, Category = "Camera") float MaxDistance = 0.f;
    // Default downward pitch, degrees.
    UPROPERTY(EditAnywhere, Category = "Camera") float PitchDeg = 0.f;
    // Camera moved right of the focus, so the body sits left of the crosshair. cm for a Medium.
    UPROPERTY(EditAnywhere, Category = "Camera") float ShoulderCm = 0.f;
    // Camera raised by this share of the distance, so the focus sits below the crosshair.
    UPROPERTY(EditAnywhere, Category = "Camera") float Lift = 0.f;
};

USTRUCT()
struct FSandboxCameraRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Framing") FSandboxCameraShotRules Lone{ 420.f, 350.f, 500.f, 15.f, 60.f, 0.18f };
    UPROPERTY(EditAnywhere, Category = "Framing") FSandboxCameraShotRules Formation{ 650.f, 600.f, 900.f, 24.f, 0.f, 0.18f };
    // Tactical view: centred, the same for every group.
    UPROPERTY(EditAnywhere, Category = "Tactical") FSandboxCameraShotRules Tactical{ 1500.f, 1200.f, 1800.f, 52.f, 0.f, 0.f };
    UPROPERTY(EditAnywhere, Category = "Tactical") float TacticalMinPitchDeg = 45.f;
    UPROPERTY(EditAnywhere, Category = "Tactical") float TacticalMaxPitchDeg = 60.f;
    UPROPERTY(EditAnywhere, Category = "Tactical") float TacticalSeconds = 0.3f;
    // Off: hold Q. On: Q switches between the views.
    UPROPERTY(EditAnywhere, Category = "Tactical") bool bTacticalViewToggle = false;
    // Mouse travel (axis units) that turns a middle click into an orbit drag.
    UPROPERTY(EditAnywhere, Category = "Tactical") float OrbitDragThreshold = 0.35f;
    // Horizontal field of view, degrees at 16:9.
    UPROPERTY(EditAnywhere, Category = "Framing") float FieldOfViewDeg = 90.f;
    // One notch of the wheel, as a share of the way from the default distance to a limit.
    UPROPERTY(EditAnywhere, Category = "Framing") float ZoomStep = 0.25f;
    // How far past its formation spot a member may still pull the focus, cm.
    UPROPERTY(EditAnywhere, Category = "Smoothing") float StragglerSlackCm = 150.f;
    // Interpolation speed of distance and focus as the group changes shape.
    UPROPERTY(EditAnywhere, Category = "Smoothing") float FramingSpeed = 4.f;
    // Interpolation speed back out once a wall or tree is clear. Coming in is immediate.
    UPROPERTY(EditAnywhere, Category = "Smoothing") float RestoreSpeed = 4.f;
    UPROPERTY(EditAnywhere, Category = "Switching") float SwitchBlendSeconds = 0.3f;
    // A switch farther than this, or with something in between, cuts instead of travelling.
    UPROPERTY(EditAnywhere, Category = "Switching") float NearSwitchCm = 1500.f;
    UPROPERTY(EditAnywhere, Category = "Switching") float CutFadeSeconds = 0.2f;
    UPROPERTY(EditAnywhere, Category = "Switching") float RecenterSeconds = 0.3f;
    // Mouse look is ignored this long after the window captures the mouse: the first delta is the cursor being moved.
    UPROPERTY(EditAnywhere, Category = "Input") float MouseSettleSeconds = 0.2f;
    // Controller: right stick turn rates, and how far the stick must go to point at a wheel entry.
    UPROPERTY(Config, EditAnywhere, Category = "Controller") float GamepadYawDegreesPerSecond = 140.f;
    UPROPERTY(Config, EditAnywhere, Category = "Controller") float GamepadPitchDegreesPerSecond = 100.f;
    // How fast the right stick moves the tactical aim, in screen heights.
    UPROPERTY(Config, EditAnywhere, Category = "Controller") float GamepadAimScreensPerSecond = 0.6f;
    UPROPERTY(Config, EditAnywhere, Category = "Controller") float WheelStickThreshold = 0.5f;
};

// Editable under Project Settings > Game > Skirmish Camera, saved to Config/DefaultGame.ini.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Skirmish Camera"))
class SKIRMISHSANDBOX_API USandboxCameraSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    USandboxCameraSettings() { CategoryName = TEXT("Game"); }

    UPROPERTY(EditAnywhere, Config, Category = "Camera", meta = (ShowOnlyInnerProperties))
    FSandboxCameraRules Rules;

    static const FSandboxCameraRules& GetRules() { return GetDefault<USandboxCameraSettings>()->Rules; }
};

struct FSandboxCameraFraming
{
    float Distance = 0.f;
    float PitchDeg = 0.f;
    FVector SocketOffset = FVector::ZeroVector;
};

// Framing for a group of this many living members of this body scale. It comes from the expected formation, never
// from where members actually are. Zoom is -1 (closest) to 1 (farthest), 0 the default.
SKIRMISHSANDBOX_API FSandboxCameraFraming SandboxCameraFraming(const FSandboxCameraRules& Rules, int32 Members, float Scale, float Zoom);

// Tactical distance for a zoom of -1 (closest) to 1 (farthest).
SKIRMISHSANDBOX_API float SandboxTacticalDistance(const FSandboxCameraRules& Rules, float Zoom);

// Where the camera looks, relative to the anchor (XY only). Members is in formation order with the anchor first. A
// member counts no farther from the anchor than its formation spot plus the slack.
SKIRMISHSANDBOX_API FVector SandboxCameraFocus(const FSandboxCameraRules& Rules, const TArray<FVector>& Members, float Scale);
