#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Player/SkirmishCamera.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishMatchComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Characters/SkirmishProjectile.h"
#include "Components/SphereComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/InputSettings.h"

namespace
{
    constexpr EAutomationTestFlags CameraTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

    bool SpawnTeamInto(FSkirmishTestWorld& Skirmish, const TCHAR* Text)
    {
        if (!Skirmish.IsReady()) { return false; }
        SpawnCodes(Skirmish, Text);
        Skirmish.bFight = false;
        Skirmish.Tick(60);
        return Skirmish.Controller->GetSelection()->GetGroupCount() == ExpectedGroups(Text);
    }

    float ArmOf(const ASkirmishController* Controller)
    {
        return CastChecked<ASkirmishCharacter>(Controller->GetPawn())->GetCameraRig()->GetCameraArmLength();
    }

}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraFramingTest, "SkirmishSandbox.Player.Camera.FramingStaysInDesignRanges", CameraTestFlags)
bool FSkirmishCameraFramingTest::RunTest(const FString&)
{
    const FSkirmishCameraRules Rules;
    for (const float Scale : { 0.5f, 1.f, 1.5f })
    {
        for (const float Zoom : { -5.f, -1.f, 0.f, 1.f, 5.f })
        {
            const FSkirmishCameraFraming Lone = SkirmishCameraFraming(Rules, 1, Scale, Zoom);
            TestTrue(FString::Printf(TEXT("lone %.1f zoom %.0f distance %.0f in 350-500"), Scale, Zoom, Lone.Distance), Lone.Distance >= 350.f && Lone.Distance <= 500.f);
            TestTrue(TEXT("lone pitch 12-18"), Lone.PitchDeg >= 12.f && Lone.PitchDeg <= 18.f);
            TestTrue(TEXT("a lone body is shoulder framed"), Lone.SocketOffset.Y > 0.f);
            for (const int32 Members : { 2, 3, 4 })
            {
                const FSkirmishCameraFraming Group = SkirmishCameraFraming(Rules, Members, Scale, Zoom);
                TestTrue(FString::Printf(TEXT("group of %d zoom %.0f distance %.0f in 600-900"), Members, Zoom, Group.Distance), Group.Distance >= 600.f && Group.Distance <= 900.f);
                TestTrue(TEXT("group pitch 20-28"), Group.PitchDeg >= 20.f && Group.PitchDeg <= 28.f);
                TestEqual(TEXT("a group is centred"), Group.SocketOffset.Y, 0.0);
                TestTrue(TEXT("the group sits below the crosshair"), Group.SocketOffset.Z > 0.15 * Group.Distance);
            }
        }
    }
    TestTrue(TEXT("zoom in is closer"), SkirmishCameraFraming(Rules, 3, 1.f, -1.f).Distance < SkirmishCameraFraming(Rules, 3, 1.f, 0.f).Distance);
    TestTrue(TEXT("zoom out is farther"), SkirmishCameraFraming(Rules, 3, 1.f, 1.f).Distance > SkirmishCameraFraming(Rules, 3, 1.f, 0.f).Distance);
    TestTrue(TEXT("a wider formation sits farther"), SkirmishCameraFraming(Rules, 3, 1.f, 0.f).Distance > SkirmishCameraFraming(Rules, 4, 0.5f, 0.f).Distance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraStragglerTest, "SkirmishSandbox.Player.Camera.StragglerCannotDragTheCamera", CameraTestFlags)
bool FSkirmishCameraStragglerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("M1")))) { return false; }
    const float Before = ArmOf(Skirmish.Controller);
    const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(0);
    Members[2]->SetActorLocation(Members[0]->GetActorLocation() + FVector(0.f, 8000.f, 0.f));
    Skirmish.Controller->GetView()->UpdateGroupCamera(10.f);
    const FVector Offset = Members[0]->GetCameraRig()->GetCameraFocusOffset();
    TestTrue(FString::Printf(TEXT("focus stays by the anchor (%.0f cm)"), Offset.Size2D()), Offset.Size2D() < 350.0);
    TestEqual(TEXT("distance unchanged"), ArmOf(Skirmish.Controller), Before, 1.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraZoomTest, "SkirmishSandbox.Player.Camera.ZoomStaysBounded", CameraTestFlags)
bool FSkirmishCameraZoomTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("M1")))) { return false; }
    const float Default = ArmOf(Skirmish.Controller);
    for (int32 i = 0; i < 20; ++i) { Skirmish.Controller->GetView()->ZoomCamera(1); }
    Skirmish.Tick(240);
    TestEqual(TEXT("farthest formation distance"), ArmOf(Skirmish.Controller), 900.f, 2.f);
    Skirmish.Controller->GetView()->ZoomCamera(-1);
    Skirmish.Tick(240);
    TestTrue(TEXT("one notch back in has an effect at once"), ArmOf(Skirmish.Controller) < 890.f);
    for (int32 i = 0; i < 20; ++i) { Skirmish.Controller->GetView()->ZoomCamera(-1); }
    Skirmish.Tick(240);
    TestEqual(TEXT("closest formation distance"), ArmOf(Skirmish.Controller), 600.f, 2.f);
    TestTrue(TEXT("the default lies between"), Default > 600.f && Default < 900.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraPitchTest, "SkirmishSandbox.Player.Camera.MatchStartsAtActionPitchAndRecenters", CameraTestFlags)
bool FSkirmishCameraPitchTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("M1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    TestEqual(TEXT("formation pitch at match start"), FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch), -24.0, 0.1);

    Controller->SetControlRotation(FRotator(-60.f, 130.f, 0.f));
    Controller->GetView()->RecenterCamera();
    Skirmish.Tick(60);
    TestEqual(TEXT("recentred pitch"), FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch), -24.0, 0.5);
    TestEqual(TEXT("recentred behind the group"), FMath::FindDeltaAngleDegrees(Controller->GetControlRotation().Yaw, Controller->GetPawn()->GetActorRotation().Yaw), 0.0, 0.5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraMouseTest, "SkirmishSandbox.Player.Camera.IgnoresTheMouseJumpOnCapture", CameraTestFlags)
bool FSkirmishCameraMouseTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    const auto Look = [Controller]()
    {
        Controller->RotationInput = FRotator::ZeroRotator;
        Controller->GetView()->LookPitch(13.f);
        Controller->GetView()->LookYaw(54.f);
        return !Controller->RotationInput.IsNearlyZero();
    };
    Controller->GetView()->TickMouseSettle(0.016f, true);
    TestFalse(TEXT("the first delta after capture is dropped"), Look());
    for (int32 i = 0; i < 30; ++i) { Controller->GetView()->TickMouseSettle(0.016f, true); }
    TestTrue(TEXT("the mouse looks once settled"), Look());
    Controller->GetView()->TickMouseSettle(0.016f, false);
    Controller->GetView()->TickMouseSettle(0.016f, true);
    TestFalse(TEXT("capturing again settles again"), Look());
    // A long first frame must not use up the whole wait.
    Controller->GetView()->TickMouseSettle(0.016f, false);
    Controller->GetView()->TickMouseSettle(5.f, true);
    TestFalse(TEXT("still settling on the frame after a hitch"), Look());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraWallTest, "SkirmishSandbox.Player.Camera.WallPushesTheCameraIn", CameraTestFlags)
bool FSkirmishCameraWallTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1")))) { return false; }
    const float Open = ArmOf(Skirmish.Controller);
    // A tall wall 1.5 m behind the Commander (the arena's own walls are low enough to look over).
    AStaticMeshActor* Wall = Skirmish.World->SpawnActor<AStaticMeshActor>();
    Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->SetActorScale3D(FVector(0.5f, 6.f, 10.f));
    Wall->SetActorLocation(FVector(-175.f, 0.f, 500.f));
    MoveGroupTo(Skirmish.Controller->GetMatch()->GetCommands(), 0, FVector2D(0.f, 0.f));
    Skirmish.Controller->SetControlRotation(FRotator(-15.f, 0.f, 0.f));
    Skirmish.Controller->GetView()->UpdateGroupCamera(0.016f);
    const float Pushed = ArmOf(Skirmish.Controller);
    TestTrue(FString::Printf(TEXT("pushed in (%.0f from %.0f)"), Pushed, Open), Pushed < 200.f);
    MoveGroupTo(Skirmish.Controller->GetMatch()->GetCommands(), 0, FVector2D(1000.f, 0.f));
    Skirmish.Controller->GetView()->UpdateGroupCamera(0.016f);
    TestTrue(TEXT("eases back out rather than jumping"), ArmOf(Skirmish.Controller) < Open - 50.f);
    Skirmish.Tick(240);
    TestEqual(TEXT("restored when clear"), ArmOf(Skirmish.Controller), Open, 2.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraBodiesTest, "SkirmishSandbox.Player.Camera.CharactersDoNotBlockTheCamera", CameraTestFlags)
bool FSkirmishCameraBodiesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    // A follower walking behind the controlled body must not yank the camera in.
    for (const ASkirmishCharacter* Character : Skirmish.Controller->GetSelection()->GetSquad())
    {
        TestEqual(TEXT("capsule ignores the camera"), static_cast<int32>(Character->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera)), static_cast<int32>(ECR_Ignore));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraShotsTest, "SkirmishSandbox.Player.Camera.ShotsDoNotBlockTheCamera", CameraTestFlags)
bool FSkirmishCameraShotsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    // Followers shooting from behind the controlled group must not pump the camera.
    const ASkirmishProjectile* Shot = Skirmish.World->SpawnActor<ASkirmishProjectile>();
    if (!TestNotNull(TEXT("a shot"), Shot)) { return false; }
    TArray<UPrimitiveComponent*> Parts;
    Shot->GetComponents(Parts);
    for (const UPrimitiveComponent* Part : Parts)
    {
        TestTrue(TEXT("a shot is only a picture"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraClampedTest, "SkirmishSandbox.Player.Camera.FocusAgainstAWallKeepsItsDistance", CameraTestFlags)
bool FSkirmishCameraClampedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("M1")))) { return false; }
    MoveGroupTo(Skirmish.Controller->GetMatch()->GetCommands(), 0, FVector2D(0.f, 0.f));
    // A wall between the anchor and the members behind it stops the focus. Looking into that wall, the camera
    // is on the anchor's side with open ground behind it.
    AStaticMeshActor* Wall = Skirmish.World->SpawnActor<AStaticMeshActor>();
    Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->SetActorScale3D(FVector(0.2f, 6.f, 10.f));
    Wall->SetActorLocation(FVector(-90.f, 0.f, 500.f));
    Skirmish.Controller->SetControlRotation(FRotator(-24.f, 180.f, 0.f));
    for (int32 i = 0; i < 5; ++i) { Skirmish.Controller->GetView()->UpdateGroupCamera(0.5f); }
    TestTrue(TEXT("the focus is stopped short"), Skirmish.Controller->GetSelection()->GetGroupAnchor(0)->GetCameraRig()->GetCameraFocusOffset().X > -80.0);
    TestTrue(FString::Printf(TEXT("the camera keeps its distance (%.0f)"), ArmOf(Skirmish.Controller)), ArmOf(Skirmish.Controller) > 600.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCameraRecenterMovingTest, "SkirmishSandbox.Player.Camera.RecenterKeepsTheFacingItStartedWith", CameraTestFlags)
bool FSkirmishCameraRecenterMovingTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    APawn* Body = Controller->GetPawn();
    Body->SetActorRotation(FRotator(0.f, 90.f, 0.f));
    Controller->SetControlRotation(FRotator(-15.f, 0.f, 0.f));
    Controller->GetView()->RecenterCamera();
    Controller->GetView()->UpdateGroupCamera(0.1f);
    // Strafing turns the body with the view; chasing it would swing the camera round.
    Body->SetActorRotation(FRotator(0.f, 180.f, 0.f));
    Controller->GetView()->UpdateGroupCamera(1.f);
    TestEqual(TEXT("behind where the group faced when asked"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.5);
    return true;
}

namespace
{
    double PitchOf(const ASkirmishController* Controller) { return FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch); }

    // Feeds mouse movement and says whether it turned the view.
    bool Turns(ASkirmishController* Controller, float Yaw, float Pitch)
    {
        Controller->RotationInput = FRotator::ZeroRotator;
        Controller->GetView()->LookYaw(Yaw);
        Controller->GetView()->LookPitch(Pitch);
        return !Controller->RotationInput.IsNearlyZero();
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishTacticalEnterExitTest, "SkirmishSandbox.Player.Tactical.EnterAndExitRestoreTheActionView", CameraTestFlags)
bool FSkirmishTacticalEnterExitTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("M1,L1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    Controller->GetView()->ZoomCamera(-1);
    Controller->SetControlRotation(FRotator(-18.f, 0.f, 0.f));
    Skirmish.Tick(120);
    const float ActionArm = ArmOf(Controller);
    APawn* Pawn = Controller->GetPawn();

    // A live order keeps running through the transitions.
    Controller->GetSelection()->ToggleCommandGroup(1);
    Controller->GetOrderInput()->OrderMoveTo(FVector(1200.f, 600.f, 0.f));
    const FVector Start = Controller->GetSelection()->GetGroupAnchor(1)->GetActorLocation();

    for (int32 Round = 0; Round < 3; ++Round)
    {
        Controller->GetView()->TacticalPressed(0.0);
        TestTrue(TEXT("tactical"), Controller->GetView()->IsTacticalView());
        TestTrue(TEXT("with a cursor"), Controller->bShowMouseCursor);
        Skirmish.Tick(8);
        TestTrue(TEXT("on the way up, not jumped"), ArmOf(Controller) > ActionArm + 50.f && ArmOf(Controller) < 1400.f);
        Skirmish.Tick(120);
        TestEqual(TEXT("15 m up"), ArmOf(Controller), 1500.f, 5.f);
        TestEqual(TEXT("steeper"), PitchOf(Controller), -52.0, 0.1);
        TestEqual(TEXT("centred"), CastChecked<ASkirmishCharacter>(Pawn)->FindComponentByClass<USpringArmComponent>()->SocketOffset.Size(), 0.0, 1.0);
        TestTrue(TEXT("same pawn"), Controller->GetPawn() == Pawn);
        TestEqual(TEXT("time runs as before"), Skirmish.World->GetWorldSettings()->GetEffectiveTimeDilation(), 1.f, 0.001f);

        Controller->GetView()->TacticalReleased(1.0);
        TestFalse(TEXT("back in action view"), Controller->GetView()->IsTacticalView());
        TestFalse(TEXT("cursor gone"), Controller->bShowMouseCursor);
        Skirmish.Tick(120);
        TestEqual(TEXT("action distance restored"), ArmOf(Controller), ActionArm, 2.f);
        TestEqual(TEXT("action pitch restored"), PitchOf(Controller), -18.0, 0.1);
    }
    TestTrue(TEXT("the ordered group kept walking"), FVector::Dist2D(Start, Controller->GetSelection()->GetGroupAnchor(1)->GetActorLocation()) > 300.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishTacticalReversalTest, "SkirmishSandbox.Player.Tactical.ReversalKeepsActionPitchAndHeading", CameraTestFlags)
bool FSkirmishTacticalReversalTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    Controller->SetControlRotation(FRotator(-14.f, 0.f, 0.f));
    Controller->GetView()->TacticalPressed(0.0);
    Skirmish.Tick(8);
    Controller->GetView()->TacticalReleased(1.0);
    Skirmish.Tick(4);
    Controller->GetView()->TacticalPressed(0.0);   // back again while half way down
    Controller->SetControlRotation(FRotator(Controller->GetControlRotation().Pitch, 70.f, 0.f));   // a deliberate turn
    Skirmish.Tick(8);
    Controller->GetView()->TacticalReleased(1.0);
    Skirmish.Tick(60);
    TestEqual(TEXT("the pitch from before the first entry"), PitchOf(Controller), -14.0, 0.1);
    TestEqual(TEXT("the heading is kept"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 70.0, 0.1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishTacticalTapTest, "SkirmishSandbox.Player.Tactical.TapOrHold", CameraTestFlags)
bool FSkirmishTacticalTapTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    for (int32 Round = 0; Round < 2; ++Round)
    {
        const double At = 10.0 * Round;
        Controller->GetView()->TacticalPressed(At);
        TestTrue(TEXT("up at once"), Controller->GetView()->IsTacticalView());
        Controller->GetView()->TacticalReleased(At + 0.1);
        TestTrue(TEXT("a tap stays up"), Controller->GetView()->IsTacticalView());
        Controller->GetView()->TacticalPressed(At + 3.0);
        Controller->GetView()->TacticalReleased(At + 3.1);
        TestFalse(TEXT("the next tap leaves"), Controller->GetView()->IsTacticalView());
        TestFalse(TEXT("without a cursor"), Controller->bShowMouseCursor);

        Controller->GetView()->TacticalPressed(At + 5.0);
        TestTrue(TEXT("up while held"), Controller->GetView()->IsTacticalView());
        Controller->GetView()->TacticalReleased(At + 5.5);
        TestFalse(TEXT("a hold leaves on release"), Controller->GetView()->IsTacticalView());
    }

    // Long presses on a view that is up already leave it too, and do not bring it back.
    Controller->GetView()->TacticalPressed(30.0);
    Controller->GetView()->TacticalReleased(30.1);
    Controller->GetView()->TacticalPressed(31.0);
    Controller->GetView()->TacticalReleased(32.0);
    TestFalse(TEXT("a long second press leaves"), Controller->GetView()->IsTacticalView());
    Controller->GetView()->TacticalReleased(33.0);
    TestFalse(TEXT("a stray release does nothing"), Controller->GetView()->IsTacticalView());
    Controller->GetView()->TacticalPressed(40.0);
    Controller->GetView()->TacticalReleased(40.1);
    Controller->GetView()->TacticalReleased(41.0);
    TestTrue(TEXT("nor to a view that stays"), Controller->GetView()->IsTacticalView());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishTacticalMouseTest, "SkirmishSandbox.Player.Tactical.MouseMovesTheCursorUnlessDragging", CameraTestFlags)
bool FSkirmishTacticalMouseTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    const auto Settle = [Controller]() { for (int32 i = 0; i < 30; ++i) { Controller->GetView()->TickMouseSettle(0.016f, false); } };
    Settle();
    Controller->GetView()->TacticalPressed(0.0);
    Skirmish.Tick(60);
    TestFalse(TEXT("plain movement does not look"), Turns(Controller, 5.f, 5.f));
    Skirmish.Tick(2);
    TestEqual(TEXT("nor tilt"), PitchOf(Controller), -52.0, 0.1);

    Controller->GetView()->MiddlePressed();
    Settle();
    TestTrue(TEXT("a drag orbits"), Turns(Controller, 3.f, 0.f));
    Turns(Controller, 0.f, 100.f);
    Skirmish.Tick(2);
    TestEqual(TEXT("steepest"), PitchOf(Controller), -60.0, 0.1);
    Turns(Controller, 0.f, -100.f);
    Skirmish.Tick(2);
    TestEqual(TEXT("flattest"), PitchOf(Controller), -45.0, 0.1);
    Controller->SetControlRotation(FRotator(-45.f, 90.f, 0.f));
    Controller->GetView()->MiddleReleased();
    Skirmish.Tick(60);
    TestEqual(TEXT("releasing a drag does not recentre"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.1);

    // A click, with the little jitter a hand has, recentres.
    const double Behind = Controller->GetPawn()->GetActorRotation().Yaw;
    Controller->GetView()->MiddlePressed();
    Settle();
    TestFalse(TEXT("jitter does not orbit"), Turns(Controller, 0.07f, 0.07f));
    Controller->GetView()->MiddleReleased();
    Skirmish.Tick(60);
    TestEqual(TEXT("recentred behind the group"), FMath::FindDeltaAngleDegrees(Controller->GetControlRotation().Yaw, Behind), 0.0, 0.5);
    TestEqual(TEXT("at the tactical pitch"), PitchOf(Controller), -52.0, 0.5);

    // Losing the window mid-press is not a click.
    Controller->SetControlRotation(FRotator(-52.f, 90.f, 0.f));
    Controller->GetView()->MiddlePressed();
    Controller->FlushPressedKeys();
    Controller->GetView()->MiddleReleased();
    Skirmish.Tick(60);
    TestEqual(TEXT("discarded"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.1);

    // Neither is leaving the view mid-press.
    Controller->GetView()->MiddlePressed();
    Controller->GetView()->TacticalReleased(1.0);
    Controller->GetView()->MiddleReleased();
    Skirmish.Tick(60);
    TestEqual(TEXT("discarded on exit"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishTacticalZoomTest, "SkirmishSandbox.Player.Tactical.EachViewKeepsItsZoom", CameraTestFlags)
bool FSkirmishTacticalZoomTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("M1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    const float Action = ArmOf(Controller);
    Controller->GetView()->TacticalPressed(0.0);
    for (int32 i = 0; i < 20; ++i) { Controller->GetView()->ZoomCamera(1); }
    Skirmish.Tick(240);
    TestEqual(TEXT("farthest tactical"), ArmOf(Controller), 1800.f, 3.f);
    for (int32 i = 0; i < 20; ++i) { Controller->GetView()->ZoomCamera(-1); }
    Skirmish.Tick(240);
    TestEqual(TEXT("closest tactical"), ArmOf(Controller), 1200.f, 3.f);
    Controller->GetView()->TacticalReleased(1.0);
    Skirmish.Tick(240);
    TestEqual(TEXT("action zoom untouched"), ArmOf(Controller), Action, 2.f);
    Controller->GetView()->TacticalPressed(0.0);
    Skirmish.Tick(240);
    TestEqual(TEXT("tactical zoom remembered"), ArmOf(Controller), 1200.f, 3.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishTacticalRecenterTest, "SkirmishSandbox.Player.Tactical.RecenterAcrossAModeChange", CameraTestFlags)
bool FSkirmishTacticalRecenterTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;

    // Recentre while still rising, then let go before it ends: the next entry is still at a tactical pitch.
    Controller->GetView()->TacticalPressed(0.0);
    Skirmish.Tick(4);
    Controller->GetView()->MiddlePressed();
    Controller->GetView()->MiddleReleased();
    Skirmish.Tick(3);
    Controller->GetView()->TacticalReleased(1.0);
    Skirmish.Tick(60);
    Controller->GetView()->TacticalPressed(0.0);
    Skirmish.Tick(60);
    TestEqual(TEXT("tactical pitch kept"), PitchOf(Controller), -52.0, 0.1);

    // Recentre just after letting go: the pitch comes down without a jump.
    Controller->GetView()->TacticalReleased(1.0);
    Skirmish.Tick(6);
    Controller->GetView()->MiddlePressed();
    double Last = PitchOf(Controller), Worst = 0.0;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Skirmish.Tick(1);
        Worst = FMath::Max(Worst, FMath::Abs(PitchOf(Controller) - Last));
        Last = PitchOf(Controller);
    }
    TestTrue(FString::Printf(TEXT("no jump (largest step %.1f degrees)"), Worst), Worst < 5.0);
    TestEqual(TEXT("at the action pitch"), PitchOf(Controller), -15.0, 0.5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishTacticalModesTest, "SkirmishSandbox.Player.Tactical.SwitchingLossesAndBuilder", CameraTestFlags)
bool FSkirmishTacticalModesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    Controller->GetView()->TacticalPressed(0.0);
    Skirmish.Tick(60);
    Controller->GetSelection()->SelectGroup(1);
    Skirmish.Tick(60);
    TestTrue(TEXT("still tactical after a switch"), Controller->GetView()->IsTacticalView());
    TestEqual(TEXT("over the new group"), ArmOf(Controller), 1500.f, 5.f);
    TestEqual(TEXT("same pitch"), PitchOf(Controller), -52.0, 0.1);

    for (ASkirmishCharacter* Member : Controller->GetSelection()->GetGroupMembers(1)) { Member->Destroy(); }
    Skirmish.Tick(60);
    TestTrue(TEXT("still tactical after losing a group"), Controller->GetView()->IsTacticalView());

    Controller->GetBuilder()->ReturnToTeamBuilder();
    TestFalse(TEXT("the builder is not tactical"), Controller->GetView()->IsTacticalView());
    TestTrue(TEXT("builder cursor"), Controller->bShowMouseCursor);
    Controller->GetView()->TacticalReleased(1.0);
    TestTrue(TEXT("releasing Q keeps the builder cursor"), Controller->bShowMouseCursor);
    Controller->GetView()->TacticalPressed(0.0);
    TestFalse(TEXT("no tactical view in the builder"), Controller->GetView()->IsTacticalView());
    Controller->GetView()->TacticalReleased(1.0);
    TestTrue(TEXT("the builder still takes input"), Controller->GetBuilder()->BuilderStart());
    Controller->GetArrange()->BeginMatch();
    Skirmish.Tick(60);
    TestFalse(TEXT("a match starts in action view"), Controller->GetView()->IsTacticalView());
    TestFalse(TEXT("without a cursor"), Controller->bShowMouseCursor);
    TestEqual(TEXT("at the action pitch"), PitchOf(Controller), -15.0, 0.1);

    Controller->GetView()->TacticalPressed(0.0);
    for (ASkirmishCharacter* Character : TArray<TObjectPtr<ASkirmishCharacter>>(Controller->GetSelection()->GetSquad())) { if (IsValid(Character)) { Character->Destroy(); } }
    Skirmish.Tick(5);
    TestFalse(TEXT("nobody left: no tactical view"), Controller->GetView()->IsTacticalView());
    TestFalse(TEXT("nor cursor"), Controller->bShowMouseCursor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishSwitchCameraTest, "SkirmishSandbox.Player.Switch.NearBlendsFarCuts", CameraTestFlags)
bool FSkirmishSwitchCameraTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1,L1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    MoveGroupTo(Controller->GetMatch()->GetCommands(), 0, FVector2D(0.f, -300.f));
    MoveGroupTo(Controller->GetMatch()->GetCommands(), 1, FVector2D(0.f, 300.f));
    DefendAll(Controller);
    Skirmish.Tick(60);
    Controller->SetControlRotation(FRotator(-15.f, 40.f, 0.f));
    const int32 Cuts = Controller->GetView()->GetCameraCutCount();

    Controller->GetSelection()->ToggleCommandGroup(1);
    Controller->GetSelection()->SelectGroup(1);
    Controller->GetView()->UpdateGroupCamera(0.016f);
    TestTrue(TEXT("a near switch travels"), Controller->GetView()->IsCameraBlending());
    TestEqual(TEXT("without a cut"), Controller->GetView()->GetCameraCutCount(), Cuts);
    ASkirmishCharacter* Now = Controller->GetSelection()->GetGroupAnchor(1);
    TestTrue(TEXT("and starts near the old focus"), Now->GetCameraRig()->GetCameraFocusOffset().Y < -400.0);
    TestEqual(TEXT("view yaw kept"), Controller->GetControlRotation().Yaw, 40.0, 0.01);
    TestEqual(TEXT("recipients cleared"), Controller->GetSelection()->IsInCommandGroup(1), false);
    Skirmish.Tick(30);
    TestFalse(TEXT("the blend ends within half a second"), Controller->GetView()->IsCameraBlending());
    TestEqual(TEXT("on the new group"), Now->GetCameraRig()->GetCameraFocusOffset().Size2D(), 0.0, 1.0);

    MoveGroupTo(Controller->GetMatch()->GetCommands(), 0, FVector2D(0.f, 1900.f));
    MoveGroupTo(Controller->GetMatch()->GetCommands(), 1, FVector2D(0.f, -1900.f));
    Skirmish.Tick(30);
    Controller->GetSelection()->SelectGroup(0);
    Controller->GetView()->UpdateGroupCamera(0.016f);
    TestFalse(TEXT("a distant switch does not travel"), Controller->GetView()->IsCameraBlending());
    TestEqual(TEXT("it cuts"), Controller->GetView()->GetCameraCutCount(), Cuts + 1);
    TestEqual(TEXT("straight to the new group"), Controller->GetSelection()->GetGroupAnchor(0)->GetCameraRig()->GetCameraFocusOffset().Size2D(), 0.0, 1.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishSwitchCycleTest, "SkirmishSandbox.Player.Switch.CycleSkipsEmptySlots", CameraTestFlags)
bool FSkirmishSwitchCycleTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1,M1,L1,S1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    for (ASkirmishCharacter* Member : Controller->GetSelection()->GetGroupMembers(1)) { Member->Destroy(); }
    for (ASkirmishCharacter* Member : Controller->GetSelection()->GetGroupMembers(3)) { Member->Destroy(); }
    Skirmish.Tick(1);
    for (const int32 Expected : { 2, 0, 2 })
    {
        Controller->GetSelection()->SelectNext();
        TestEqual(TEXT("next living group"), Controller->GetSelection()->GetActiveGroup(), Expected);
    }
    for (const int32 Expected : { 0, 2, 0 })
    {
        Controller->GetSelection()->SelectPrevious();
        TestEqual(TEXT("previous living group"), Controller->GetSelection()->GetActiveGroup(), Expected);
    }
    Controller->GetSelection()->SelectGroup(1);
    TestEqual(TEXT("an empty slot cannot be taken"), Controller->GetSelection()->GetActiveGroup(), 0);

    // Tab is bound in code, which reads Shift itself, so that Shift + Tab cannot also count as Tab.
    for (const FInputActionKeyMapping& Mapping : GetDefault<UInputSettings>()->GetActionMappings())
    {
        TestFalse(FString::Printf(TEXT("Tab is not also mapped to %s"), *Mapping.ActionName.ToString()), Mapping.Key == EKeys::Tab);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishSwitchLossTest, "SkirmishSandbox.Player.Switch.LossesHandControlOn", CameraTestFlags)
bool FSkirmishSwitchLossTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Skirmish, TEXT("C1,M1,L1,M1")))) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    Controller->GetSelection()->SelectGroup(1);
    Controller->GetSelection()->ToggleCommandGroup(2);
    Controller->GetSelection()->ToggleCommandGroup(3);
    Controller->GetOrderInput()->StopSelected();
    // Every order clears the selection; choose them again for what follows.
    Controller->GetSelection()->ToggleCommandGroup(2);
    Controller->GetSelection()->ToggleCommandGroup(3);

    // The anchor falls: the same group goes on under its next member.
    const TArray<ASkirmishCharacter*> Members = Controller->GetSelection()->GetGroupMembers(1);
    Members[0]->Destroy();
    Skirmish.Tick(5);
    TestEqual(TEXT("same group"), Controller->GetSelection()->GetActiveGroup(), 1);
    TestTrue(TEXT("next member possessed"), Controller->GetPawn() == Members[1]);
    TestTrue(TEXT("recipients kept"), Controller->GetSelection()->IsInCommandGroup(2) && Controller->GetSelection()->IsInCommandGroup(3));

    // A recipient group dies: it drops out of the recipients.
    for (ASkirmishCharacter* Member : Controller->GetSelection()->GetGroupMembers(2)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestFalse(TEXT("a dead group is no recipient"), Controller->GetSelection()->IsInCommandGroup(2));

    // The controlled group dies: the Commander takes over and the recipients are cleared.
    for (ASkirmishCharacter* Member : Controller->GetSelection()->GetGroupMembers(1)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestEqual(TEXT("back to the Commander"), Controller->GetSelection()->GetActiveGroup(), 0);
    TestTrue(TEXT("its anchor possessed"), Controller->GetPawn() == Controller->GetSelection()->GetGroupAnchor(0));
    TestFalse(TEXT("recipients cleared"), Controller->GetSelection()->IsInCommandGroup(3));

    // The Commander dies under control: the next living group.
    for (ASkirmishCharacter* Member : Controller->GetSelection()->GetGroupMembers(0)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestEqual(TEXT("next living group"), Controller->GetSelection()->GetActiveGroup(), 3);

    // Nobody left: no control, no recipients, no crash.
    for (ASkirmishCharacter* Member : Controller->GetSelection()->GetGroupMembers(3)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestEqual(TEXT("no controlled group"), Controller->GetSelection()->GetActiveGroup(), static_cast<int32>(INDEX_NONE));
    TestNull(TEXT("nothing possessed"), Controller->GetPawn());
    Controller->GetSelection()->SelectNext();
    Controller->GetSelection()->SelectPrevious();
    Controller->GetOrderInput()->StopSelected();
    Controller->GetOrderInput()->OrderMoveTo(FVector::ZeroVector);
    Controller->GetView()->RecenterCamera();
    Skirmish.Tick(5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishForestRevealTest, "SkirmishSandbox.Player.ForestRevealSpots", CameraTestFlags)
bool FSkirmishForestRevealTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }

    // A flat map with one forest patch around (850, -900).
    FMapPlan Plan;
    Plan.SizeCm = 5000.f;
    Plan.HeightCellCm = 200.f;
    Plan.FlagCellCm = 100.f;
    Plan.Heights.SetNumZeroed(Plan.HeightSide() * Plan.HeightSide());
    Plan.Flags.SetNumZeroed(Plan.FlagSide() * Plan.FlagSide());
    for (int32 X = 0; X < Plan.FlagSide(); ++X)
    {
        for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
        {
            if (FVector2D::Distance(Plan.CellCentre(X, Y), FVector2D(850, -900)) <= 400.0)
            {
                Plan.Flags[X * Plan.FlagSide() + Y] |= Cell_Forest | Cell_Slow;
            }
        }
    }
    Plan.Objects.Add({ EMapObjectKind::ForestTree, FVector2D(850, -900), 0.f, FVector(300, 300, 700) });
    Map->Build(Plan, FMapRules());

    Skirmish.bFight = false;
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(1000, 900));
    USkirmishMatchComponent* Match = USkirmishMatchComponent::Find(Skirmish.World);
    USkirmishViewComponent* View = Skirmish.Controller->GetView();
    if (!TestNotNull(TEXT("enemy"), Enemy) || !TestNotNull(TEXT("match"), Match) || !TestNotNull(TEXT("view"), View)) { return false; }

    const TArray<ASkirmishCharacter*> Mine = Match->GetCommands()->GetRoster()->GetMembers(0);
    if (!TestTrue(TEXT("friendlies spawned"), Mine.Num() > 0)) { return false; }
    auto PlaceGroup = [](const TArray<ASkirmishCharacter*>& Members, const FVector2D& At)
    {
        for (int32 i = 0; i < Members.Num(); ++i)
        {
            Members[i]->SetActorLocation(FVector(At.X + i * 40.0, At.Y, 98.0));
        }
    };

    PlaceGroup(Mine, FVector2D(-1000, 0));
    Enemy->SetActorLocation(FVector(1000.0, 900.0, 98.0));
    View->UpdateGroupCamera(1.f / 60.f);
    TestEqual(TEXT("no spots when everyone is outside forest"), Map->GetForestRevealSpots().Num(), 0);

    PlaceGroup(Mine, FVector2D(850, -900));
    View->UpdateGroupCamera(1.f / 60.f);
    if (TestEqual(TEXT("friendly Group in forest adds 1 spot"), Map->GetForestRevealSpots().Num(), 1))
    {
        TestTrue(TEXT("friendly spot near forest"), FVector2D::Distance(FVector2D(Map->GetForestRevealSpots()[0]), FVector2D(850, -900)) < 150.0);
    }

    // Hidden enemy in forest must NEVER leak a reveal spot.
    PlaceGroup(Mine, FVector2D(-1000, 0));
    Enemy->SetActorLocation(FVector(850.0, -900.0, 98.0));
    Enemy->SetSeen(false);
    View->UpdateGroupCamera(1.f / 60.f);
    TestEqual(TEXT("hidden enemy in forest adds 0 spots"), Map->GetForestRevealSpots().Num(), 0);

    // Seen enemy in forest DOES open the canopy around it.
    Enemy->SetSeen(true);
    View->UpdateGroupCamera(1.f / 60.f);
    if (TestEqual(TEXT("seen enemy in forest adds 1 spot"), Map->GetForestRevealSpots().Num(), 1))
    {
        TestTrue(TEXT("seen enemy spot near forest"), FVector2D::Distance(FVector2D(Map->GetForestRevealSpots()[0]), FVector2D(850, -900)) < 150.0);
    }

    // Reset clears stale reveal spots.
    View->Reset();
    TestEqual(TEXT("reset clears reveal spots"), Map->GetForestRevealSpots().Num(), 0);
    return true;
}

#endif
