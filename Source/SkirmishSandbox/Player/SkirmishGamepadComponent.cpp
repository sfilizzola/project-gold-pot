// What only a controller needs: its own keys, the multi-select wheel, and knowing which device the player is using.
#include "Player/SkirmishGamepadComponent.h"
#include "GameFramework/PlayerController.h"
#include "Player/SkirmishCamera.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"

namespace
{
    // A stick or trigger short of this may only be drifting.
    constexpr float DeviceAxisThreshold = 0.3f;
    // Cursor travel, in pixels, that means a hand is on the mouse.
    constexpr double CursorMoved = 4.0;
}

USkirmishFlowComponent& USkirmishGamepadComponent::Flow() const { return *GetOwner()->FindComponentByClass<USkirmishFlowComponent>(); }
USkirmishViewComponent& USkirmishGamepadComponent::View() const { return *GetOwner()->FindComponentByClass<USkirmishViewComponent>(); }

void USkirmishGamepadComponent::NoteInput(const FKey& Key, EInputEvent Event, float Amount)
{
    const bool bPress = Event == IE_Pressed || Event == IE_DoubleClick;
    if (Key.IsGamepadKey())
    {
        if (bPress || (Event == IE_Axis && FMath::Abs(Amount) > DeviceAxisThreshold)) { bUsingGamepad = true; }
        return;
    }
    // The window moving or capturing the cursor also reports mouse movement.
    if (bPress || (Event == IE_Axis && FMath::Abs(Amount) > 1.f && !View().IsMouseSettling()))
    {
        bUsingGamepad = false;
        bWheel = false;
    }
}

void USkirmishGamepadComponent::NoteCursor(const FVector2D& Position)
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

void USkirmishGamepadComponent::ForgetCursor()
{
    RestingCursor.Reset();
    CursorQuietSeconds = USkirmishCameraSettings::GetRules().MouseSettleSeconds;
}

bool USkirmishGamepadComponent::HandleGamepadKey(const FKey& Key, bool bPressed)
{
    AActor& Player = *GetOwner();
    if (Flow().GetStep() == ESkirmishStep::Builder && bPressed && Key == EKeys::Gamepad_FaceButton_Right)
    {
        Player.FindComponentByClass<USkirmishFlowComponent>()->MenuBack();
        return true;
    }
    if (Flow().GetStep() != ESkirmishStep::Match) { return false; }
    if (!bPressed)
    {
        // Releases always get through, so that nothing stays held.
        if (Key == EKeys::Gamepad_RightTrigger) { Player.FindComponentByClass<USkirmishOrderInputComponent>()->ReleaseOrder(Key); }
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
    if (Key == EKeys::Gamepad_RightTrigger) { Player.FindComponentByClass<USkirmishOrderInputComponent>()->PressOrder(Key, EOrderVerb::Smart); }
    else if (Key == EKeys::Gamepad_RightThumbstick) { View().RecenterCamera(); }
    else if (Key == EKeys::Gamepad_DPad_Right) { Player.FindComponentByClass<USkirmishSelectionComponent>()->SelectAllForCommand(); }
    else if (Key == EKeys::Gamepad_FaceButton_Right)
    {
        const USkirmishOrderInputComponent& Orders = *Player.FindComponentByClass<USkirmishOrderInputComponent>();
        if (!Orders.IsGesturing() && !Orders.IsArmed()) { return false; }
        OnCancel.ExecuteIfBound();
    }
    else { return false; }
    return true;
}

void USkirmishGamepadComponent::ToggleWheel()
{
    if (bWheel)
    {
        bWheel = false;
        return;
    }
    // A guest has no pawn while its controlled Group carries out an Order, and still commands.
    const APlayerController& Player = *CastChecked<APlayerController>(GetOwner());
    if (!Flow().IsPlaying() || (Player.HasAuthority() && !Player.GetPawn())) { return; }
    bWheel = true;
    WheelHighlight = INDEX_NONE;
    WheelStick = FVector2D::ZeroVector;
    OnWheelOpened.Broadcast();
}

void USkirmishGamepadComponent::AimWheel(float X, float Y)
{
    // Letting go of the stick keeps what was pointed at.
    if (!bWheel || FVector2D(X, Y).Size() < USkirmishCameraSettings::GetRules().WheelStickThreshold) { return; }
    const float Clockwise = FMath::Fmod(FMath::Atan2(X, Y) + 2.f * PI, 2.f * PI);
    WheelHighlight = FMath::RoundToInt32(Clockwise / (2.f * PI / WheelEntries)) % WheelEntries;
}

void USkirmishGamepadComponent::ConfirmWheel()
{
    if (!bWheel || WheelHighlight == INDEX_NONE) { return; }
    AActor& Player = *GetOwner();
    if (WheelHighlight == WheelAll) { Player.FindComponentByClass<USkirmishSelectionComponent>()->SelectAllForCommand(); }
    else { Player.FindComponentByClass<USkirmishSelectionComponent>()->ToggleCommandGroup(WheelHighlight); }
}

FString USkirmishGamepadComponent::ControlHints(bool bGamepad, bool bSandbox)
{
    if (bSandbox)
    {
        // Its own keys are on the keyboard whatever else is in the hand; Tab does not take a Commander here.
        FString Hints = ControlHints(bGamepad);
        Hints.ReplaceInline(TEXT("   Tab Commander"), TEXT(""));
        return Hints + (bGamepad ? TEXT("\nMenu button start   Tab release / take   G show hidden   R restart")
            : TEXT("\nEnter start   Tab release / take   G show hidden   R restart"))
            + TEXT("   Range circles: U mine   I enemies   O all   P off");
    }
    if (bGamepad)
    {
        return TEXT("LB / RB group   LT tactical view (hold to peek)   RS click recentre   Menu button opens the menu\n")
            TEXT("L3 select wheel   D-pad right all groups   RT / X move / attack / follow   D-pad up attack-move (hold and aim to face)\n")
            TEXT("D-pad left stop / in hand   Y follow me   B cancel");
    }
    return TEXT("1-7 select (twice to control)   Shift+1-7 add / remove   0 all groups   Esc cancel / clear / menu\n")
        TEXT("Right click move / attack / follow (hold and drag to face)   Left click place a waiting order\n")
        TEXT("T move   E attack-move   V scout (same key or click to place)   C charge   X stop / in hand\n")
        TEXT("F follow me   H hold fire on / off   Tab Commander   Z look at alert   K keys on / off\n")
        TEXT("Q tactical view (hold to peek; click or drag to select)   Wheel zoom   Middle click recentre");
}

FString USkirmishGamepadComponent::SelectHint() const
{
    return bUsingGamepad ? TEXT("Select a group first: L3 wheel or D-pad right") : TEXT("Select a group first: 1-7, Shift+1-7 or 0");
}
