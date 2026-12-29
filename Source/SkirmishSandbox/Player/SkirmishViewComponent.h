#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishViewComponent.generated.h"

class ACameraActor;
class ASkirmishCharacter;
class USkirmishFlowComponent;
class USkirmishGamepadComponent;

// What the player sees and how they look about: the group camera, tactical view, the cursor and mouse look.
// It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishViewComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Tactical view came up or went down: a gesture under way no longer means anything.
    FSimpleMulticastDelegate OnTacticalChanged;
    // A zoom step while arranging, which is the overview's to take.
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnOverviewZoom, int32);
    FOnOverviewZoom OnOverviewZoom;

    // Frames the controlled group by its expected formation (see SkirmishCamera.h): a lone body over the shoulder, a
    // formation centred below the crosshair. Also runs the switch transition, recentring and wall avoidance.
    void UpdateGroupCamera(float DeltaTime);
    // Near and unobstructed, the camera travels to the new group; otherwise it cuts, so that no terrain flies past.
    void StartSwitchCamera(const ASkirmishCharacter& Anchor);
    bool IsCameraBlending() const { return bBlending; }
    int32 GetCameraCutCount() const { return CameraCuts; }
    // One notch per step: positive is farther, negative closer. Stays within the framing's limits.
    void ZoomCamera(int32 Steps);
    void ZoomIn() { ZoomCamera(-1); }
    void ZoomOut() { ZoomCamera(1); }
    // Turns the view back behind the controlled group at the default pitch.
    void RecenterCamera();
    void StopRecentering() { bRecentering = false; }
    // Every match starts in a fresh action view.
    void Reset();
    // Sets the pitch the action view frames the controlled group at.
    void FaceAction();
    // Keeps the last view when there is nobody left to control.
    void HoldView();

    // Tactical view: a higher camera over the same group with a cursor, while play goes on. Q at Now (game seconds): a
    // tap switches between the views, holding it for TacticalTapSeconds or longer only peeks.
    void TacticalPressed(double Now);
    void TacticalReleased(double Now);
    void TacticalKeyDown();
    void TacticalKeyUp();
    static constexpr double TacticalTapSeconds = 0.25;
    bool IsTacticalView() const { return bTactical; }
    void EnterTacticalView();
    void ExitTacticalView();
    // Drops a peek still being held.
    void EndPeek() { if (TacticalPressedAt.IsSet()) { ExitTacticalView(); } }
    // Back to a plain action view, for a new match or no match.
    void ResetViewMode();
    void SetCursorMode(bool bCursor);

    // Middle mouse: recentres. In tactical view a drag orbits instead, and only a click recentres.
    void MiddlePressed();
    void MiddleReleased();
    // A drag in progress is discarded, not taken as a click.
    void DropMiddle() { bMiddleDown = false; }
    bool IsMiddleDown() const { return bMiddleDown; }
    bool IsOrbiting() const { return bMiddleDown && bMiddleDragged; }
    // Mouse look (the deltas of the mouse axes).
    void LookYaw(float Value);
    void LookPitch(float Value);
    // Gamepad right stick: a deflection (-1..1) turned into a turn rate, so look speed is frame-rate independent.
    void LookYawRate(float Value);
    void LookPitchRate(float Value);
    // Call once a frame before input: drops mouse look just after the window captures the mouse.
    void TickMouseSettle(float DeltaTime, bool bCaptured);
    void SettleMouse();
    bool IsMouseSettling() const { return MouseSettleSeconds > 0.f || MouseSettleFrames > 0; }

private:
    APlayerController& PC() const;
    // The figure the player leads. A guest picks it before the host has handed it over.
    class ASkirmishCharacter* Led() const;
    USkirmishFlowComponent& Flow() const;
    USkirmishGamepadComponent& Gamepad() const;
    // Opens the forest canopy only around living friendly Groups and seen enemy Groups on Cell_Forest.
    void UpdateForestReveal() const;
    // Takes a mouse delta in tactical view. True if it should turn the camera.
    bool OrbitTravel(float Value);

    // "Shown" values ease toward the framing; "From" values are what a near switch starts at.
    float CameraZoom = 0.f;
    float ShownDistance = 0.f;
    FVector ShownSocket = FVector::ZeroVector;
    FVector ShownFocus = FVector::ZeroVector;
    float ShownReach = 1.f;   // share of the distance a wall allows
    bool bSnapCamera = true;
    float BlendElapsed = 0.f;
    bool bBlending = false;
    FVector FromPivot = FVector::ZeroVector;
    float FromDistance = 0.f;
    FVector FromSocket = FVector::ZeroVector;
    bool bHasCamera = false;   // the three "Last" values are on screen
    FVector LastPivot = FVector::ZeroVector;
    float LastDistance = 0.f;
    FVector LastSocket = FVector::ZeroVector;
    int32 CameraCuts = 0;
    bool bRecentering = false;
    float RecenterElapsed = 0.f;
    float RecenterYaw = 0.f;
    float RecenterFromTactical = 0.f;
    float RecenterFromAction = 0.f;
    FRotator RecenterFrom = FRotator::ZeroRotator;
    UPROPERTY()
    TObjectPtr<ACameraActor> HoldCamera;

    // ViewBlend runs from 0 (action) to 1 (tactical). While it is above 0 the pitch belongs to the view: a blend of the
    // action pitch kept from entry and the tactical pitch.
    bool bTactical = false;
    TOptional<double> TacticalPressedAt;   // when the press that raised the view began, until its release
    float ViewBlend = 0.f;
    bool bViewOwnsPitch = false;
    float ActionPitch = 0.f;   // control pitch, negative is down
    float TacticalPitch = 0.f;
    float TacticalZoom = 0.f;
    float ShownTactical = 0.f;   // tactical distance, easing toward its zoom
    bool bMiddleDown = false;
    bool bMiddleDragged = false;
    float MiddleTravel = 0.f;

    bool bMouseCaptured = false;
    float MouseSettleSeconds = 0.f;
    int32 MouseSettleFrames = 0;
};
