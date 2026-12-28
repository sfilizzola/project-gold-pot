#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "InputCoreTypes.h"
#include "Engine/EngineBaseTypes.h"
#include "SkirmishGamepadComponent.generated.h"

class USkirmishFlowComponent;
class USkirmishViewComponent;

// What only a controller needs: which device the player is using, its own keys and the multi-select wheel.
// It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishGamepadComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // The wheel opened: a gesture under way is dropped.
    FSimpleMulticastDelegate OnWheelOpened;
    // B with a gesture under way: the controller drops it as Esc does.
    FSimpleDelegate OnCancel;

    // Which device spoke last; prompts and the tactical aim follow it.
    void NoteInput(const FKey& Key, EInputEvent Event, float Amount);
    bool IsUsingGamepad() const { return bUsingGamepad; }
    // The cursor's position, where the mouse is not captured and so reports no movement of its own. Once a frame.
    void NoteCursor(const FVector2D& Position);
    // After the cursor mode changes the position may jump, so it is not read for a moment.
    void ForgetCursor();
    void TickCursorQuiet(float DeltaTime) { CursorQuietSeconds = FMath::Max(0.f, CursorQuietSeconds - DeltaTime); }
    bool IsCursorQuiet() const { return CursorQuietSeconds > 0.f; }
    // The keys only a controller has: wheel, context order, recentre, select all, and B dropping a gesture.
    // True if the key is used up. While the wheel is open every other controller button is used up too.
    bool HandleGamepadKey(const FKey& Key, bool bPressed);
    // Where a gamepad aims in tactical view, as a share of the screen's height on its centre line.
    float GetPadAimHeight() const { return PadAimHeight; }
    void MovePadAim(float Screens) { PadAimHeight = FMath::Clamp(PadAimHeight + Screens, 0.1f, 0.9f); }
    void ResetPadAim() { PadAimHeight = PadAimStart; }
    // The multi-select wheel: slots 1-8 clockwise from the top, then All.
    bool IsWheelOpen() const { return bWheel; }
    void ToggleWheel();
    void CloseWheel() { bWheel = false; }
    void AimWheel(float X, float Y);   // stick, Y up
    // Under the wheel the right stick points at its entries: X first, then Y, which aims it.
    void StickWheelX(float X) { WheelStick.X = X; }
    void StickWheelY(float Y) { WheelStick.Y = Y; AimWheel(WheelStick.X, WheelStick.Y); }
    void ConfirmWheel();
    int32 GetWheelHighlight() const { return WheelHighlight; }
    static constexpr int32 WheelEntries = 9;
    static constexpr int32 WheelAll = 8;
    // The key hints for the device in use, and the "select first" hint.
    static FString ControlHints(bool bGamepad, bool bSandbox = false);
    FString SelectHint() const;

private:
    USkirmishFlowComponent& Flow() const;
    USkirmishViewComponent& View() const;

    bool bUsingGamepad = false;
    TOptional<FVector2D> RestingCursor;
    float CursorQuietSeconds = 0.f;
    static constexpr float PadAimStart = 0.3f;   // ahead of the group, which sits at the centre
    float PadAimHeight = PadAimStart;
    bool bWheel = false;
    int32 WheelHighlight = INDEX_NONE;
    FVector2D WheelStick = FVector2D::ZeroVector;
};
