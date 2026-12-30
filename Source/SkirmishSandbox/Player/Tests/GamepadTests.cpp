#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishTestWorld.h"

#define PAD_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Player.Gamepad." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    bool SpawnFour(FSkirmishTestWorld& Skirmish)
    {
        if (!Skirmish.IsReady()) { return false; }
        SpawnCodes(Skirmish, TEXT("C1,M1,M1,M1"));
        Skirmish.Tick(30);
        return Skirmish.Controller->GetSelection()->GetGroupCount() == 4;
    }

    // Unit stick towards wheel entry Index.
    void PointStick(ASkirmishController* C, int32 Index)
    {
        const float Angle = 2.f * PI * Index / USkirmishGamepadComponent::WheelEntries;
        C->GetGamepad()->AimWheel(FMath::Sin(Angle), FMath::Cos(Angle));
    }

    void Press(ASkirmishController* C, FKey Key)
    {
        C->GetGamepad()->HandleGamepadKey(Key, true);
        C->GetGamepad()->HandleGamepadKey(Key, false);
    }
}

PAD_TEST(FGamepadWheelTest, "WheelSelectsRecipientsAndOwnsInput")
bool FGamepadWheelTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnFour(Skirmish))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Press(C, EKeys::Gamepad_LeftThumbstick);
    TestTrue(TEXT("open"), C->GetGamepad()->IsWheelOpen());
    PointStick(C, 1);
    TestEqual(TEXT("slot 2 lit"), C->GetGamepad()->GetWheelHighlight(), 1);
    C->GetGamepad()->AimWheel(0.f, 0.f);
    TestEqual(TEXT("letting go keeps it"), C->GetGamepad()->GetWheelHighlight(), 1);
    // The two axes arrive one after the other, yaw then pitch: releasing a diagonal must not pass through a
    // neighbouring entry. Stick up reaches LookPitchRate as a positive value: the viewport negates the right stick's
    // Y and the mapping negates it back.
    C->GetView()->LookYawRate(0.64f);
    C->GetView()->LookPitchRate(0.77f);
    TestEqual(TEXT("stick at slot 2"), C->GetGamepad()->GetWheelHighlight(), 1);
    C->GetView()->LookYawRate(0.f);
    C->GetView()->LookPitchRate(0.f);
    TestEqual(TEXT("a released diagonal keeps it"), C->GetGamepad()->GetWheelHighlight(), 1);
    Press(C, EKeys::Gamepad_FaceButton_Bottom);
    PointStick(C, 2);
    Press(C, EKeys::Gamepad_FaceButton_Bottom);
    TestTrue(TEXT("two recipients"), C->GetSelection()->GetRecipients() == TArray<int32>({ 1, 2 }));
    TestTrue(TEXT("X does nothing under the wheel"), C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_FaceButton_Left, true));
    TestFalse(TEXT("the Menu button still works"), C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_Special_Right, true));
    TestFalse(TEXT("releases get through"), C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_FaceButton_Left, false));

    const FVector Own = C->GetPawn()->GetActorLocation();
    const float Yaw = C->GetControlRotation().Yaw;
    for (int32 i = 0; i < 30; ++i) { C->MoveForward(1.f); C->GetView()->LookYawRate(1.f); Skirmish.Tick(1); }
    TestTrue(TEXT("no walking under the wheel"), FVector::Dist2D(Own, C->GetPawn()->GetActorLocation()) < 5.0);
    TestEqual(TEXT("no turning under the wheel"), C->GetControlRotation().Yaw, static_cast<double>(Yaw), 0.1);

    PointStick(C, USkirmishGamepadComponent::WheelAll);
    Press(C, EKeys::Gamepad_FaceButton_Bottom);
    TestEqual(TEXT("All"), C->GetSelection()->GetRecipients().Num(), 3);
    Press(C, EKeys::Gamepad_FaceButton_Right);
    TestFalse(TEXT("B closes"), C->GetGamepad()->IsWheelOpen());
    TestEqual(TEXT("and keeps the recipients"), C->GetSelection()->GetRecipients().Num(), 3);
    TestFalse(TEXT("buttons are free again"), C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_FaceButton_Left, true));

    C->GetSelection()->ClickRecipient(INDEX_NONE, false);
    Press(C, EKeys::Gamepad_DPad_Right);
    TestEqual(TEXT("D-pad right selects all others"), C->GetSelection()->GetRecipients().Num(), 3);
    return true;
}

PAD_TEST(FGamepadCancelTest, "BCancelsPlacementFirstAndDevicesHandOver")
bool FGamepadCancelTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnFour(Skirmish))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->SelectAllForCommand();
    FSkirmishAim Ground;
    Ground.Kind = ESkirmishAim::Ground;
    C->GetOrderInput()->BeginOrder(Ground);
    TestTrue(TEXT("B is used up by the gesture"), C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true));
    TestFalse(TEXT("placement dropped"), C->GetOrderInput()->IsPlacing());
    TestEqual(TEXT("recipients kept"), C->GetSelection()->GetRecipients().Num(), 3);
    TestFalse(TEXT("B then crouches as usual"), C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true));
    C->GetOrderInput()->ArmOrder(EKeys::V, EOrderVerb::Scout);
    TestTrue(TEXT("B is used up by an armed order"), C->GetGamepad()->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true));
    TestFalse(TEXT("disarmed with nothing held"), C->GetOrderInput()->IsArmed());
    TestEqual(TEXT("and the recipients are still kept"), C->GetSelection()->GetRecipients().Num(), 3);

    TestFalse(TEXT("keyboard first"), C->GetGamepad()->IsUsingGamepad());
    C->GetGamepad()->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.1f);
    TestFalse(TEXT("a drifting stick is not a player"), C->GetGamepad()->IsUsingGamepad());
    C->GetGamepad()->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    TestTrue(TEXT("controller"), C->GetGamepad()->IsUsingGamepad());
    TestTrue(TEXT("its hint"), C->GetGamepad()->SelectHint().Contains(TEXT("L3")));
    TestTrue(TEXT("its hints"), USkirmishGamepadComponent::ControlHints(true).Contains(TEXT("LT")));
    C->GetGamepad()->ToggleWheel();
    C->GetGamepad()->NoteInput(EKeys::R, IE_Pressed, 1.f);
    TestFalse(TEXT("keyboard takes over"), C->GetGamepad()->IsUsingGamepad());
    TestFalse(TEXT("and closes the wheel"), C->GetGamepad()->IsWheelOpen());
    TestTrue(TEXT("keyboard hint"), C->GetGamepad()->SelectHint().Contains(TEXT("Shift")));
    TestTrue(TEXT("keyboard hints"), USkirmishGamepadComponent::ControlHints(false).Contains(TEXT("Q tactical view")));

    // In tactical view the right stick's up and down moves the aim, since the screen centre is always the own group.
    C->GetGamepad()->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    C->GetView()->TacticalPressed(0.0);
    Skirmish.Tick(30);
    const float Start = C->GetGamepad()->GetPadAimHeight();
    TestTrue(TEXT("starts above the group"), Start < 0.45f);
    const float Pitch = FRotator::NormalizeAxis(C->GetControlRotation().Pitch);
    for (int32 i = 0; i < 10; ++i) { C->GetView()->LookPitchRate(1.f); Skirmish.Tick(1); }   // stick up
    TestTrue(TEXT("stick up moves the aim up"), C->GetGamepad()->GetPadAimHeight() < Start);
    for (int32 i = 0; i < 300; ++i) { C->GetView()->LookPitchRate(-1.f); Skirmish.Tick(1); }
    TestEqual(TEXT("it stays on screen"), C->GetGamepad()->GetPadAimHeight(), 0.9f, 0.001f);
    for (int32 i = 0; i < 300; ++i) { C->GetView()->LookPitchRate(1.f); Skirmish.Tick(1); }
    TestEqual(TEXT("at both ends"), C->GetGamepad()->GetPadAimHeight(), 0.1f, 0.001f);
    TestEqual(TEXT("without tilting the view"), static_cast<float>(FRotator::NormalizeAxis(C->GetControlRotation().Pitch)), Pitch, 0.1f);
    C->GetView()->TacticalReleased(1.0);
    C->GetView()->TacticalPressed(0.0);
    TestEqual(TEXT("a new look starts afresh"), C->GetGamepad()->GetPadAimHeight(), Start, 0.001f);
    return true;
}

PAD_TEST(FPadHandOverTest, "MouseCursorWheelAndHeldOrders")
bool FPadHandOverTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    SpawnCodes(Skirmish, TEXT("C1,M1"));
    ASkirmishController* C = Skirmish.Controller;

    // In the tactical view and the builder the mouse is not captured, so only its cursor shows that it moved.
    C->GetGamepad()->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    C->GetGamepad()->NoteCursor(FVector2D(100, 100));
    C->GetGamepad()->NoteCursor(FVector2D(101, 100));
    TestTrue(TEXT("a resting mouse changes nothing"), C->GetGamepad()->IsUsingGamepad());
    C->GetGamepad()->NoteCursor(FVector2D(160, 140));
    TestFalse(TEXT("moving it takes over"), C->GetGamepad()->IsUsingGamepad());

    // A held order keeps the facing from the device that pressed it.
    C->GetSelection()->ClickRecipient(1, false);
    FSkirmishAim Ground;
    Ground.Kind = ESkirmishAim::Ground;
    Ground.Point = FVector(0, 500, 0);
    C->GetOrderInput()->BeginOrder(Ground);
    C->GetOrderInput()->DragOrder(Ground.Point + FVector(300, 0, 0));
    C->GetGamepad()->NoteInput(EKeys::Gamepad_LeftX, IE_Axis, 0.9f);
    C->GetOrderInput()->DragOrder(Ground.Point + FVector(0, 300, 0));
    TestEqual(TEXT("the other device does not turn it"), C->GetOrderInput()->GetDragYaw().Get(-999.f), 0.f, 1.f);
    C->GetOrderInput()->EndOrder();

    // An open wheel can be closed with nobody left.
    C->GetGamepad()->ToggleWheel();
    TestTrue(TEXT("wheel open"), C->GetGamepad()->IsWheelOpen());
    C->UnPossess();
    C->GetGamepad()->ToggleWheel();
    TestFalse(TEXT("closes without a pawn"), C->GetGamepad()->IsWheelOpen());

    C->CurrentMouseCursor = EMouseCursor::None;   // as a tick on the controller leaves it
    C->GetBuilder()->EnterTeamBuilder();
    TestEqual(TEXT("the builder shows a cursor"), static_cast<int32>(C->CurrentMouseCursor.GetValue()), static_cast<int32>(EMouseCursor::Default));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWheelDropsOrderTest, "SkirmishSandbox.Player.OpeningTheWheelDropsAnOrder",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FWheelDropsOrderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnFour(Skirmish))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->SelectAllForCommand();
    FSkirmishAim Ground;
    Ground.Kind = ESkirmishAim::Ground;
    C->GetOrderInput()->BeginOrder(Ground);
    TestTrue(TEXT("placing"), C->GetOrderInput()->IsPlacing());
    C->GetGamepad()->ToggleWheel();
    TestFalse(TEXT("placement dropped"), C->GetOrderInput()->IsPlacing());
    C->GetGamepad()->ToggleWheel();
    C->GetOrderInput()->ArmOrder(EKeys::V, EOrderVerb::Scout);
    TestTrue(TEXT("armed"), C->GetOrderInput()->IsArmed());
    C->GetGamepad()->ToggleWheel();
    TestFalse(TEXT("the wheel disarms"), C->GetOrderInput()->IsArmed());
    return true;
}

#endif
