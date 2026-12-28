// What only a controller needs: its own keys, the multi-select wheel, and knowing which device the player is using.
#include "Player/SkirmishController.h"
#include "Player/SkirmishCamera.h"

namespace
{
    // A stick or trigger short of this may only be drifting.
    constexpr float DeviceAxisThreshold = 0.3f;
    // Cursor travel, in pixels, that means a hand is on the mouse.
    constexpr double CursorMoved = 4.0;
}

void ASkirmishController::NoteInput(const FKey& Key, EInputEvent Event, float Amount)
{
    const bool bPress = Event == IE_Pressed || Event == IE_DoubleClick;
    if (Key.IsGamepadKey())
    {
        if (bPress || (Event == IE_Axis && FMath::Abs(Amount) > DeviceAxisThreshold)) { bUsingGamepad = true; }
        return;
    }
    // The window moving or capturing the cursor also reports mouse movement.
    if (bPress || (Event == IE_Axis && FMath::Abs(Amount) > 1.f && !IsMouseSettling()))
    {
        bUsingGamepad = false;
        bWheel = false;
    }
}

void ASkirmishController::NoteCursor(const FVector2D& Position)
{
    if (!bUsingGamepad || !RestingCursor.IsSet())
    {
        RestingCursor = Position;
    }
    else if (FVector2D::Distance(Position, RestingCursor.GetValue()) > CursorMoved)
    {
        bUsingGamepad = false;
        bWheel = false;
        RestingCursor = Position;
    }
}

void ASkirmishController::ForgetCursor()
{
    RestingCursor.Reset();
    CursorQuietSeconds = USkirmishCameraSettings::GetRules().MouseSettleSeconds;
}

bool ASkirmishController::HandleGamepadKey(const FKey& Key, bool bPressed)
{
    if (CurrentStep == ESkirmishStep::Builder && bPressed && Key == EKeys::Gamepad_FaceButton_Right)
    {
        MenuBack();
        return true;
    }
    if (CurrentStep != ESkirmishStep::Match) { return false; }
    if (!bPressed)
    {
        // Releases always get through, so that nothing stays held.
        if (Key == EKeys::Gamepad_RightTrigger) { ReleaseOrder(Key); }
        return false;
    }
    if (Key == EKeys::Gamepad_LeftThumbstick)
    {
        ToggleWheel();
        return true;
    }
    if (bWheel)
    {
        if (Key == EKeys::Gamepad_Special_Right) { return false; }
        if (Key == EKeys::Gamepad_FaceButton_Bottom) { ConfirmWheel(); }
        else if (Key == EKeys::Gamepad_FaceButton_Right) { bWheel = false; }
        return true;
    }
    if (Key == EKeys::Gamepad_RightTrigger) { PressOrder(Key, EOrderVerb::Smart); }
    else if (Key == EKeys::Gamepad_RightThumbstick) { RecenterCamera(); }
    else if (Key == EKeys::Gamepad_DPad_Right) { SelectAllForCommand(); }
    else if (Key == EKeys::Gamepad_FaceButton_Right && (bOrdering || bSelecting)) { CancelPressed(); }
    else { return false; }
    return true;
}

void ASkirmishController::ToggleWheel()
{
    if (bWheel)
    {
        bWheel = false;
        return;
    }
    if (!IsPlaying() || !GetPawn()) { return; }
    bWheel = true;
    WheelHighlight = INDEX_NONE;
    WheelStick = FVector2D::ZeroVector;
    bOrdering = false;
    bSelecting = false;
}

void ASkirmishController::AimWheel(float X, float Y)
{
    // Letting go of the stick keeps what was pointed at.
    if (!bWheel || FVector2D(X, Y).Size() < USkirmishCameraSettings::GetRules().WheelStickThreshold) { return; }
    const float Clockwise = FMath::Fmod(FMath::Atan2(X, Y) + 2.f * PI, 2.f * PI);
    WheelHighlight = FMath::RoundToInt32(Clockwise / (2.f * PI / WheelEntries)) % WheelEntries;
}

void ASkirmishController::ConfirmWheel()
{
    if (!bWheel || WheelHighlight == INDEX_NONE) { return; }
    if (WheelHighlight == WheelAll) { SelectAllForCommand(); }
    else { ToggleCommandGroup(WheelHighlight); }
}

FString ASkirmishController::ControlHints(bool bGamepad, bool bSandbox)
{
    if (bSandbox)
    {
        // Its own keys are on the keyboard whatever else is in the hand; Tab does not take a Commander here.
        FString Hints = ControlHints(bGamepad);
        Hints.ReplaceInline(TEXT("   Tab Commander"), TEXT(""));
        return Hints + (bGamepad ? TEXT("\nMenu button start   Tab release / take   G show hidden   R restart")
            : TEXT("\nEnter start   Tab release / take   G show hidden   R restart"));
    }
    if (bGamepad)
    {
        return TEXT("LB / RB group   LT tactical view (hold to peek)   RS click recentre   Menu button opens the menu\n")
            TEXT("L3 select wheel   D-pad right all groups   RT / X move / attack / follow   D-pad up attack-move (hold and aim to face)\n")
            TEXT("D-pad left stop   Y follow me   B cancel");
    }
    return TEXT("1-7 select (twice to control)   Shift+1-7 add / remove   0 all groups   Esc cancel / clear / menu\n")
        TEXT("Right click move / attack / follow   E attack-move   C defend there   V scout   (hold and drag to face)\n")
        TEXT("X stop   F follow me   H hold fire on / off   Left click an enemy to target it   Tab Commander\n")
        TEXT("Q tactical view (hold to peek; click or drag to select)   Wheel zoom   Middle click recentre");
}

FString ASkirmishController::SelectHint() const
{
    return bUsingGamepad ? TEXT("Select a group first: L3 wheel or D-pad right") : TEXT("Select a group first: 1-7, Shift+1-7 or 0");
}
