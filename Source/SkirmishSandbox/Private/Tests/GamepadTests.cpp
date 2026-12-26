#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SkirmishTeam.h"

#define PAD_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Gamepad." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    bool SpawnFour(FSandboxTestWorld& Sandbox)
    {
        if (!Sandbox.IsReady()) { return false; }
        FSkirmishTeam Team;
        FSkirmishTeam::Parse(TEXT("C1,M1,M1,M1"), FSkirmishRules(), Team);
        Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
        Sandbox.Tick(30);
        return Sandbox.Controller->GetGroupCount() == 4;
    }

    // Unit stick towards wheel entry Index.
    void Point(ASandboxController* C, int32 Index)
    {
        const float Angle = 2.f * PI * Index / ASandboxController::WheelEntries;
        C->AimWheel(FMath::Sin(Angle), FMath::Cos(Angle));
    }

    void Press(ASandboxController* C, FKey Key)
    {
        C->HandleGamepadKey(Key, true);
        C->HandleGamepadKey(Key, false);
    }
}

PAD_TEST(FGamepadWheelTest, "WheelSelectsRecipientsAndOwnsInput")
bool FGamepadWheelTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnFour(Sandbox))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Press(C, EKeys::Gamepad_LeftThumbstick);
    TestTrue(TEXT("open"), C->IsWheelOpen());
    Point(C, 1);
    TestEqual(TEXT("slot 2 lit"), C->GetWheelHighlight(), 1);
    C->AimWheel(0.f, 0.f);
    TestEqual(TEXT("letting go keeps it"), C->GetWheelHighlight(), 1);
    // The two axes arrive one after the other, yaw then pitch: releasing a diagonal must not pass through a
    // neighbouring entry. Stick up reaches LookPitchRate as a positive value: the viewport negates the right stick's
    // Y and the mapping negates it back.
    C->LookYawRate(0.64f);
    C->LookPitchRate(0.77f);
    TestEqual(TEXT("stick at slot 2"), C->GetWheelHighlight(), 1);
    C->LookYawRate(0.f);
    C->LookPitchRate(0.f);
    TestEqual(TEXT("a released diagonal keeps it"), C->GetWheelHighlight(), 1);
    Press(C, EKeys::Gamepad_FaceButton_Bottom);
    Point(C, 2);
    Press(C, EKeys::Gamepad_FaceButton_Bottom);
    TestTrue(TEXT("two recipients"), C->GetRecipients() == TArray<int32>({ 1, 2 }));
    TestTrue(TEXT("X does nothing under the wheel"), C->HandleGamepadKey(EKeys::Gamepad_FaceButton_Left, true));
    TestFalse(TEXT("the Menu button still works"), C->HandleGamepadKey(EKeys::Gamepad_Special_Right, true));
    TestFalse(TEXT("releases get through"), C->HandleGamepadKey(EKeys::Gamepad_FaceButton_Left, false));

    const FVector Own = C->GetPawn()->GetActorLocation();
    const float Yaw = C->GetControlRotation().Yaw;
    for (int32 i = 0; i < 30; ++i) { C->MoveForward(1.f); C->LookYawRate(1.f); Sandbox.Tick(1); }
    TestTrue(TEXT("no walking under the wheel"), FVector::Dist2D(Own, C->GetPawn()->GetActorLocation()) < 5.0);
    TestEqual(TEXT("no turning under the wheel"), C->GetControlRotation().Yaw, static_cast<double>(Yaw), 0.1);

    Point(C, ASandboxController::WheelAll);
    Press(C, EKeys::Gamepad_FaceButton_Bottom);
    TestEqual(TEXT("All"), C->GetRecipients().Num(), 3);
    Press(C, EKeys::Gamepad_FaceButton_Right);
    TestFalse(TEXT("B closes"), C->IsWheelOpen());
    TestEqual(TEXT("and keeps the recipients"), C->GetRecipients().Num(), 3);
    TestFalse(TEXT("buttons are free again"), C->HandleGamepadKey(EKeys::Gamepad_FaceButton_Left, true));

    C->ClickRecipient(INDEX_NONE, false);
    Press(C, EKeys::Gamepad_DPad_Right);
    TestEqual(TEXT("D-pad right selects all others"), C->GetRecipients().Num(), 3);
    return true;
}

PAD_TEST(FGamepadCancelTest, "BCancelsPlacementFirstAndDevicesHandOver")
bool FGamepadCancelTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnFour(Sandbox))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->SelectAllForCommand();
    FSandboxAim Ground;
    Ground.Kind = ESandboxAim::Ground;
    C->BeginOrder(Ground);
    TestTrue(TEXT("B is used up by the gesture"), C->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true));
    TestFalse(TEXT("placement dropped"), C->IsPlacing());
    TestEqual(TEXT("recipients kept"), C->GetRecipients().Num(), 3);
    TestFalse(TEXT("B then crouches as usual"), C->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true));

    TestFalse(TEXT("keyboard first"), C->IsUsingGamepad());
    C->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.1f);
    TestFalse(TEXT("a drifting stick is not a player"), C->IsUsingGamepad());
    C->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    TestTrue(TEXT("controller"), C->IsUsingGamepad());
    TestTrue(TEXT("its hint"), C->SelectHint().Contains(TEXT("L3")));
    TestTrue(TEXT("its hints"), ASandboxController::ControlHints(true).Contains(TEXT("LT")));
    C->ToggleWheel();
    C->NoteInput(EKeys::R, IE_Pressed, 1.f);
    TestFalse(TEXT("keyboard takes over"), C->IsUsingGamepad());
    TestFalse(TEXT("and closes the wheel"), C->IsWheelOpen());
    TestTrue(TEXT("keyboard hint"), C->SelectHint().Contains(TEXT("Shift")));
    TestTrue(TEXT("keyboard hints"), ASandboxController::ControlHints(false).Contains(TEXT("Q tactical view")));

    // In tactical view the right stick's up and down moves the aim, since the screen centre is always the own group.
    C->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    C->TacticalPressed(0.0);
    Sandbox.Tick(30);
    const float Start = C->GetPadAimHeight();
    TestTrue(TEXT("starts above the group"), Start < 0.45f);
    const float Pitch = FRotator::NormalizeAxis(C->GetControlRotation().Pitch);
    for (int32 i = 0; i < 10; ++i) { C->LookPitchRate(1.f); Sandbox.Tick(1); }   // stick up
    TestTrue(TEXT("stick up moves the aim up"), C->GetPadAimHeight() < Start);
    for (int32 i = 0; i < 300; ++i) { C->LookPitchRate(-1.f); Sandbox.Tick(1); }
    TestEqual(TEXT("it stays on screen"), C->GetPadAimHeight(), 0.9f, 0.001f);
    for (int32 i = 0; i < 300; ++i) { C->LookPitchRate(1.f); Sandbox.Tick(1); }
    TestEqual(TEXT("at both ends"), C->GetPadAimHeight(), 0.1f, 0.001f);
    TestEqual(TEXT("without tilting the view"), static_cast<float>(FRotator::NormalizeAxis(C->GetControlRotation().Pitch)), Pitch, 0.1f);
    C->TacticalReleased(1.0);
    C->TacticalPressed(0.0);
    TestEqual(TEXT("a new look starts afresh"), C->GetPadAimHeight(), Start, 0.001f);
    return true;
}

PAD_TEST(FPadHandOverTest, "MouseCursorWheelAndHeldOrders")
bool FPadHandOverTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    FSkirmishTeam Team;
    FSkirmishTeam::Parse(TEXT("C1,M1"), FSkirmishRules(), Team);
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
    ASandboxController* C = Sandbox.Controller;

    // In the tactical view and the builder the mouse is not captured, so only its cursor shows that it moved.
    C->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    C->NoteCursor(FVector2D(100, 100));
    C->NoteCursor(FVector2D(101, 100));
    TestTrue(TEXT("a resting mouse changes nothing"), C->IsUsingGamepad());
    C->NoteCursor(FVector2D(160, 140));
    TestFalse(TEXT("moving it takes over"), C->IsUsingGamepad());

    // A held order keeps the facing from the device that pressed it.
    C->ClickRecipient(1, false);
    FSandboxAim Ground;
    Ground.Kind = ESandboxAim::Ground;
    Ground.Point = FVector(0, 500, 0);
    C->BeginOrder(Ground);
    C->DragOrder(Ground.Point + FVector(300, 0, 0));
    C->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    C->DragOrder(Ground.Point + FVector(0, 300, 0));
    TestEqual(TEXT("the other device does not turn it"), C->GetDragYaw().Get(-999.f), 0.f, 1.f);
    C->EndOrder();

    // An open wheel can be closed with nobody left.
    C->ToggleWheel();
    TestTrue(TEXT("wheel open"), C->IsWheelOpen());
    C->UnPossess();
    C->ToggleWheel();
    TestFalse(TEXT("closes without a pawn"), C->IsWheelOpen());

    C->CurrentMouseCursor = EMouseCursor::None;   // as a tick on the controller leaves it
    C->EnterTeamBuilder();
    TestEqual(TEXT("the builder shows a cursor"), static_cast<int32>(C->CurrentMouseCursor.GetValue()), static_cast<int32>(EMouseCursor::Default));
    return true;
}

#endif
