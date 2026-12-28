#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SandboxCamera.h"
#include "SandboxProjectile.h"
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

    bool SpawnTeamInto(FSandboxTestWorld& Sandbox, const TCHAR* Text)
    {
        if (!Sandbox.IsReady()) { return false; }
        SpawnCodes(Sandbox, Text);
        Sandbox.bFight = false;
        Sandbox.Tick(60);
        const bool bCommander = FCString::Strchr(Text, TEXT('C')) != nullptr;
        return Sandbox.Controller->GetGroupCount() == TeamFrom(Text).NumGroups() - (bCommander ? 0 : 1);
    }

    float ArmOf(const ASandboxController* Controller)
    {
        return CastChecked<ASandboxDummy>(Controller->GetPawn())->GetCameraArmLength();
    }

    void MoveGroup(ASandboxController* Controller, int32 Group, const FVector2D& To)
    {
        const FVector Delta = FVector(To.X, To.Y, 0.f) - FVector(1.f, 1.f, 0.f) * Controller->GetGroupAnchor(Group)->GetActorLocation();
        for (ASandboxDummy* Member : Controller->GetGroupMembers(Group)) { Member->SetActorLocation(Member->GetActorLocation() + Delta); }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraFramingTest, "SkirmishSandbox.Player.Camera.FramingStaysInDesignRanges", CameraTestFlags)
bool FSandboxCameraFramingTest::RunTest(const FString&)
{
    const FSandboxCameraRules Rules;
    for (const float Scale : { 0.5f, 1.f, 1.5f })
    {
        for (const float Zoom : { -5.f, -1.f, 0.f, 1.f, 5.f })
        {
            const FSandboxCameraFraming Lone = SandboxCameraFraming(Rules, 1, Scale, Zoom);
            TestTrue(FString::Printf(TEXT("lone %.1f zoom %.0f distance %.0f in 350-500"), Scale, Zoom, Lone.Distance), Lone.Distance >= 350.f && Lone.Distance <= 500.f);
            TestTrue(TEXT("lone pitch 12-18"), Lone.PitchDeg >= 12.f && Lone.PitchDeg <= 18.f);
            TestTrue(TEXT("a lone body is shoulder framed"), Lone.SocketOffset.Y > 0.f);
            for (const int32 Members : { 2, 3, 4 })
            {
                const FSandboxCameraFraming Group = SandboxCameraFraming(Rules, Members, Scale, Zoom);
                TestTrue(FString::Printf(TEXT("group of %d zoom %.0f distance %.0f in 600-900"), Members, Zoom, Group.Distance), Group.Distance >= 600.f && Group.Distance <= 900.f);
                TestTrue(TEXT("group pitch 20-28"), Group.PitchDeg >= 20.f && Group.PitchDeg <= 28.f);
                TestEqual(TEXT("a group is centred"), Group.SocketOffset.Y, 0.0);
                TestTrue(TEXT("the group sits below the crosshair"), Group.SocketOffset.Z > 0.15 * Group.Distance);
            }
        }
    }
    TestTrue(TEXT("zoom in is closer"), SandboxCameraFraming(Rules, 3, 1.f, -1.f).Distance < SandboxCameraFraming(Rules, 3, 1.f, 0.f).Distance);
    TestTrue(TEXT("zoom out is farther"), SandboxCameraFraming(Rules, 3, 1.f, 1.f).Distance > SandboxCameraFraming(Rules, 3, 1.f, 0.f).Distance);
    TestTrue(TEXT("a wider formation sits farther"), SandboxCameraFraming(Rules, 3, 1.f, 0.f).Distance > SandboxCameraFraming(Rules, 4, 0.5f, 0.f).Distance);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraStragglerTest, "SkirmishSandbox.Player.Camera.StragglerCannotDragTheCamera", CameraTestFlags)
bool FSandboxCameraStragglerTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("M1")))) { return false; }
    const float Before = ArmOf(Sandbox.Controller);
    const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(0);
    Members[2]->SetActorLocation(Members[0]->GetActorLocation() + FVector(0.f, 8000.f, 0.f));
    Sandbox.Controller->UpdateGroupCamera(10.f);
    const FVector Offset = Members[0]->GetCameraFocusOffset();
    TestTrue(FString::Printf(TEXT("focus stays by the anchor (%.0f cm)"), Offset.Size2D()), Offset.Size2D() < 350.0);
    TestEqual(TEXT("distance unchanged"), ArmOf(Sandbox.Controller), Before, 1.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraZoomTest, "SkirmishSandbox.Player.Camera.ZoomStaysBounded", CameraTestFlags)
bool FSandboxCameraZoomTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("M1")))) { return false; }
    const float Default = ArmOf(Sandbox.Controller);
    for (int32 i = 0; i < 20; ++i) { Sandbox.Controller->ZoomCamera(1); }
    Sandbox.Tick(240);
    TestEqual(TEXT("farthest formation distance"), ArmOf(Sandbox.Controller), 900.f, 2.f);
    Sandbox.Controller->ZoomCamera(-1);
    Sandbox.Tick(240);
    TestTrue(TEXT("one notch back in has an effect at once"), ArmOf(Sandbox.Controller) < 890.f);
    for (int32 i = 0; i < 20; ++i) { Sandbox.Controller->ZoomCamera(-1); }
    Sandbox.Tick(240);
    TestEqual(TEXT("closest formation distance"), ArmOf(Sandbox.Controller), 600.f, 2.f);
    TestTrue(TEXT("the default lies between"), Default > 600.f && Default < 900.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraPitchTest, "SkirmishSandbox.Player.Camera.MatchStartsAtActionPitchAndRecenters", CameraTestFlags)
bool FSandboxCameraPitchTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("M1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    TestEqual(TEXT("formation pitch at match start"), FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch), -24.0, 0.1);

    Controller->SetControlRotation(FRotator(-60.f, 130.f, 0.f));
    Controller->RecenterCamera();
    Sandbox.Tick(60);
    TestEqual(TEXT("recentred pitch"), FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch), -24.0, 0.5);
    TestEqual(TEXT("recentred behind the group"), FMath::FindDeltaAngleDegrees(Controller->GetControlRotation().Yaw, Controller->GetPawn()->GetActorRotation().Yaw), 0.0, 0.5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraMouseTest, "SkirmishSandbox.Player.Camera.IgnoresTheMouseJumpOnCapture", CameraTestFlags)
bool FSandboxCameraMouseTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    const auto Look = [Controller]()
    {
        Controller->RotationInput = FRotator::ZeroRotator;
        Controller->LookPitch(13.f);
        Controller->LookYaw(54.f);
        return !Controller->RotationInput.IsNearlyZero();
    };
    Controller->TickMouseSettle(0.016f, true);
    TestFalse(TEXT("the first delta after capture is dropped"), Look());
    for (int32 i = 0; i < 30; ++i) { Controller->TickMouseSettle(0.016f, true); }
    TestTrue(TEXT("the mouse looks once settled"), Look());
    Controller->TickMouseSettle(0.016f, false);
    Controller->TickMouseSettle(0.016f, true);
    TestFalse(TEXT("capturing again settles again"), Look());
    // A long first frame must not use up the whole wait.
    Controller->TickMouseSettle(0.016f, false);
    Controller->TickMouseSettle(5.f, true);
    TestFalse(TEXT("still settling on the frame after a hitch"), Look());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraWallTest, "SkirmishSandbox.Player.Camera.WallPushesTheCameraIn", CameraTestFlags)
bool FSandboxCameraWallTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1")))) { return false; }
    const float Open = ArmOf(Sandbox.Controller);
    // A tall wall 1.5 m behind the Commander (the arena's own walls are low enough to look over).
    AStaticMeshActor* Wall = Sandbox.World->SpawnActor<AStaticMeshActor>();
    Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->SetActorScale3D(FVector(0.5f, 6.f, 10.f));
    Wall->SetActorLocation(FVector(-175.f, 0.f, 500.f));
    MoveGroup(Sandbox.Controller, 0, FVector2D(0.f, 0.f));
    Sandbox.Controller->SetControlRotation(FRotator(-15.f, 0.f, 0.f));
    Sandbox.Controller->UpdateGroupCamera(0.016f);
    const float Pushed = ArmOf(Sandbox.Controller);
    TestTrue(FString::Printf(TEXT("pushed in (%.0f from %.0f)"), Pushed, Open), Pushed < 200.f);
    MoveGroup(Sandbox.Controller, 0, FVector2D(1000.f, 0.f));
    Sandbox.Controller->UpdateGroupCamera(0.016f);
    TestTrue(TEXT("eases back out rather than jumping"), ArmOf(Sandbox.Controller) < Open - 50.f);
    Sandbox.Tick(240);
    TestEqual(TEXT("restored when clear"), ArmOf(Sandbox.Controller), Open, 2.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraBodiesTest, "SkirmishSandbox.Player.Camera.CharactersDoNotBlockTheCamera", CameraTestFlags)
bool FSandboxCameraBodiesTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    // A follower walking behind the controlled body must not yank the camera in.
    for (const ASandboxDummy* Dummy : Sandbox.Controller->GetSquad())
    {
        TestEqual(TEXT("capsule ignores the camera"), static_cast<int32>(Dummy->GetCapsuleComponent()->GetCollisionResponseToChannel(ECC_Camera)), static_cast<int32>(ECR_Ignore));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraShotsTest, "SkirmishSandbox.Player.Camera.ShotsDoNotBlockTheCamera", CameraTestFlags)
bool FSandboxCameraShotsTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    // Followers shooting from behind the controlled group must not pump the camera.
    const ASandboxProjectile* Shot = Sandbox.World->SpawnActor<ASandboxProjectile>();
    if (!TestNotNull(TEXT("a shot"), Shot)) { return false; }
    TArray<UPrimitiveComponent*> Parts;
    Shot->GetComponents(Parts);
    for (const UPrimitiveComponent* Part : Parts)
    {
        TestTrue(TEXT("a shot is only a picture"), Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraClampedTest, "SkirmishSandbox.Player.Camera.FocusAgainstAWallKeepsItsDistance", CameraTestFlags)
bool FSandboxCameraClampedTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("M1")))) { return false; }
    MoveGroup(Sandbox.Controller, 0, FVector2D(0.f, 0.f));
    // A wall between the anchor and the members behind it stops the focus. Looking into that wall, the camera
    // is on the anchor's side with open ground behind it.
    AStaticMeshActor* Wall = Sandbox.World->SpawnActor<AStaticMeshActor>();
    Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->SetActorScale3D(FVector(0.2f, 6.f, 10.f));
    Wall->SetActorLocation(FVector(-90.f, 0.f, 500.f));
    Sandbox.Controller->SetControlRotation(FRotator(-24.f, 180.f, 0.f));
    for (int32 i = 0; i < 5; ++i) { Sandbox.Controller->UpdateGroupCamera(0.5f); }
    TestTrue(TEXT("the focus is stopped short"), Sandbox.Controller->GetGroupAnchor(0)->GetCameraFocusOffset().X > -80.0);
    TestTrue(FString::Printf(TEXT("the camera keeps its distance (%.0f)"), ArmOf(Sandbox.Controller)), ArmOf(Sandbox.Controller) > 600.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxCameraRecenterMovingTest, "SkirmishSandbox.Player.Camera.RecenterKeepsTheFacingItStartedWith", CameraTestFlags)
bool FSandboxCameraRecenterMovingTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    APawn* Body = Controller->GetPawn();
    Body->SetActorRotation(FRotator(0.f, 90.f, 0.f));
    Controller->SetControlRotation(FRotator(-15.f, 0.f, 0.f));
    Controller->RecenterCamera();
    Controller->UpdateGroupCamera(0.1f);
    // Strafing turns the body with the view; chasing it would swing the camera round.
    Body->SetActorRotation(FRotator(0.f, 180.f, 0.f));
    Controller->UpdateGroupCamera(1.f);
    TestEqual(TEXT("behind where the group faced when asked"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.5);
    return true;
}

namespace
{
    double PitchOf(const ASandboxController* Controller) { return FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch); }

    // Feeds mouse movement and says whether it turned the view.
    bool Turns(ASandboxController* Controller, float Yaw, float Pitch)
    {
        Controller->RotationInput = FRotator::ZeroRotator;
        Controller->LookYaw(Yaw);
        Controller->LookPitch(Pitch);
        return !Controller->RotationInput.IsNearlyZero();
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTacticalEnterExitTest, "SkirmishSandbox.Player.Tactical.EnterAndExitRestoreTheActionView", CameraTestFlags)
bool FSandboxTacticalEnterExitTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("M1,L1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    Controller->ZoomCamera(-1);
    Controller->SetControlRotation(FRotator(-18.f, 0.f, 0.f));
    Sandbox.Tick(120);
    const float ActionArm = ArmOf(Controller);
    APawn* Pawn = Controller->GetPawn();

    // A live order keeps running through the transitions.
    Controller->ToggleCommandGroup(1);
    Controller->OrderMoveTo(FVector(1200.f, 600.f, 0.f));
    const FVector Start = Controller->GetGroupAnchor(1)->GetActorLocation();

    for (int32 Round = 0; Round < 3; ++Round)
    {
        Controller->TacticalPressed(0.0);
        TestTrue(TEXT("tactical"), Controller->IsTacticalView());
        TestTrue(TEXT("with a cursor"), Controller->bShowMouseCursor);
        Sandbox.Tick(8);
        TestTrue(TEXT("on the way up, not jumped"), ArmOf(Controller) > ActionArm + 50.f && ArmOf(Controller) < 1400.f);
        Sandbox.Tick(120);
        TestEqual(TEXT("15 m up"), ArmOf(Controller), 1500.f, 5.f);
        TestEqual(TEXT("steeper"), PitchOf(Controller), -52.0, 0.1);
        TestEqual(TEXT("centred"), CastChecked<ASandboxDummy>(Pawn)->FindComponentByClass<USpringArmComponent>()->SocketOffset.Size(), 0.0, 1.0);
        TestTrue(TEXT("same pawn"), Controller->GetPawn() == Pawn);
        TestEqual(TEXT("time runs as before"), Sandbox.World->GetWorldSettings()->GetEffectiveTimeDilation(), 1.f, 0.001f);

        Controller->TacticalReleased(1.0);
        TestFalse(TEXT("back in action view"), Controller->IsTacticalView());
        TestFalse(TEXT("cursor gone"), Controller->bShowMouseCursor);
        Sandbox.Tick(120);
        TestEqual(TEXT("action distance restored"), ArmOf(Controller), ActionArm, 2.f);
        TestEqual(TEXT("action pitch restored"), PitchOf(Controller), -18.0, 0.1);
    }
    TestTrue(TEXT("the ordered group kept walking"), FVector::Dist2D(Start, Controller->GetGroupAnchor(1)->GetActorLocation()) > 300.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTacticalReversalTest, "SkirmishSandbox.Player.Tactical.ReversalKeepsActionPitchAndHeading", CameraTestFlags)
bool FSandboxTacticalReversalTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    Controller->SetControlRotation(FRotator(-14.f, 0.f, 0.f));
    Controller->TacticalPressed(0.0);
    Sandbox.Tick(8);
    Controller->TacticalReleased(1.0);
    Sandbox.Tick(4);
    Controller->TacticalPressed(0.0);   // back again while half way down
    Controller->SetControlRotation(FRotator(Controller->GetControlRotation().Pitch, 70.f, 0.f));   // a deliberate turn
    Sandbox.Tick(8);
    Controller->TacticalReleased(1.0);
    Sandbox.Tick(60);
    TestEqual(TEXT("the pitch from before the first entry"), PitchOf(Controller), -14.0, 0.1);
    TestEqual(TEXT("the heading is kept"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 70.0, 0.1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTacticalTapTest, "SkirmishSandbox.Player.Tactical.TapOrHold", CameraTestFlags)
bool FSandboxTacticalTapTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    for (int32 Round = 0; Round < 2; ++Round)
    {
        const double At = 10.0 * Round;
        Controller->TacticalPressed(At);
        TestTrue(TEXT("up at once"), Controller->IsTacticalView());
        Controller->TacticalReleased(At + 0.1);
        TestTrue(TEXT("a tap stays up"), Controller->IsTacticalView());
        Controller->TacticalPressed(At + 3.0);
        Controller->TacticalReleased(At + 3.1);
        TestFalse(TEXT("the next tap leaves"), Controller->IsTacticalView());
        TestFalse(TEXT("without a cursor"), Controller->bShowMouseCursor);

        Controller->TacticalPressed(At + 5.0);
        TestTrue(TEXT("up while held"), Controller->IsTacticalView());
        Controller->TacticalReleased(At + 5.5);
        TestFalse(TEXT("a hold leaves on release"), Controller->IsTacticalView());
    }

    // Long presses on a view that is up already leave it too, and do not bring it back.
    Controller->TacticalPressed(30.0);
    Controller->TacticalReleased(30.1);
    Controller->TacticalPressed(31.0);
    Controller->TacticalReleased(32.0);
    TestFalse(TEXT("a long second press leaves"), Controller->IsTacticalView());
    Controller->TacticalReleased(33.0);
    TestFalse(TEXT("a stray release does nothing"), Controller->IsTacticalView());
    Controller->TacticalPressed(40.0);
    Controller->TacticalReleased(40.1);
    Controller->TacticalReleased(41.0);
    TestTrue(TEXT("nor to a view that stays"), Controller->IsTacticalView());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTacticalMouseTest, "SkirmishSandbox.Player.Tactical.MouseMovesTheCursorUnlessDragging", CameraTestFlags)
bool FSandboxTacticalMouseTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    const auto Settle = [Controller]() { for (int32 i = 0; i < 30; ++i) { Controller->TickMouseSettle(0.016f, false); } };
    Settle();
    Controller->TacticalPressed(0.0);
    Sandbox.Tick(60);
    TestFalse(TEXT("plain movement does not look"), Turns(Controller, 5.f, 5.f));
    Sandbox.Tick(2);
    TestEqual(TEXT("nor tilt"), PitchOf(Controller), -52.0, 0.1);

    Controller->MiddlePressed();
    Settle();
    TestTrue(TEXT("a drag orbits"), Turns(Controller, 3.f, 0.f));
    Turns(Controller, 0.f, 100.f);
    Sandbox.Tick(2);
    TestEqual(TEXT("steepest"), PitchOf(Controller), -60.0, 0.1);
    Turns(Controller, 0.f, -100.f);
    Sandbox.Tick(2);
    TestEqual(TEXT("flattest"), PitchOf(Controller), -45.0, 0.1);
    Controller->SetControlRotation(FRotator(-45.f, 90.f, 0.f));
    Controller->MiddleReleased();
    Sandbox.Tick(60);
    TestEqual(TEXT("releasing a drag does not recentre"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.1);

    // A click, with the little jitter a hand has, recentres.
    const double Behind = Controller->GetPawn()->GetActorRotation().Yaw;
    Controller->MiddlePressed();
    Settle();
    TestFalse(TEXT("jitter does not orbit"), Turns(Controller, 0.07f, 0.07f));
    Controller->MiddleReleased();
    Sandbox.Tick(60);
    TestEqual(TEXT("recentred behind the group"), FMath::FindDeltaAngleDegrees(Controller->GetControlRotation().Yaw, Behind), 0.0, 0.5);
    TestEqual(TEXT("at the tactical pitch"), PitchOf(Controller), -52.0, 0.5);

    // Losing the window mid-press is not a click.
    Controller->SetControlRotation(FRotator(-52.f, 90.f, 0.f));
    Controller->MiddlePressed();
    Controller->FlushPressedKeys();
    Controller->MiddleReleased();
    Sandbox.Tick(60);
    TestEqual(TEXT("discarded"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.1);

    // Neither is leaving the view mid-press.
    Controller->MiddlePressed();
    Controller->TacticalReleased(1.0);
    Controller->MiddleReleased();
    Sandbox.Tick(60);
    TestEqual(TEXT("discarded on exit"), FRotator::NormalizeAxis(Controller->GetControlRotation().Yaw), 90.0, 0.1);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTacticalZoomTest, "SkirmishSandbox.Player.Tactical.EachViewKeepsItsZoom", CameraTestFlags)
bool FSandboxTacticalZoomTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("M1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    const float Action = ArmOf(Controller);
    Controller->TacticalPressed(0.0);
    for (int32 i = 0; i < 20; ++i) { Controller->ZoomCamera(1); }
    Sandbox.Tick(240);
    TestEqual(TEXT("farthest tactical"), ArmOf(Controller), 1800.f, 3.f);
    for (int32 i = 0; i < 20; ++i) { Controller->ZoomCamera(-1); }
    Sandbox.Tick(240);
    TestEqual(TEXT("closest tactical"), ArmOf(Controller), 1200.f, 3.f);
    Controller->TacticalReleased(1.0);
    Sandbox.Tick(240);
    TestEqual(TEXT("action zoom untouched"), ArmOf(Controller), Action, 2.f);
    Controller->TacticalPressed(0.0);
    Sandbox.Tick(240);
    TestEqual(TEXT("tactical zoom remembered"), ArmOf(Controller), 1200.f, 3.f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTacticalRecenterTest, "SkirmishSandbox.Player.Tactical.RecenterAcrossAModeChange", CameraTestFlags)
bool FSandboxTacticalRecenterTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;

    // Recentre while still rising, then let go before it ends: the next entry is still at a tactical pitch.
    Controller->TacticalPressed(0.0);
    Sandbox.Tick(4);
    Controller->MiddlePressed();
    Controller->MiddleReleased();
    Sandbox.Tick(3);
    Controller->TacticalReleased(1.0);
    Sandbox.Tick(60);
    Controller->TacticalPressed(0.0);
    Sandbox.Tick(60);
    TestEqual(TEXT("tactical pitch kept"), PitchOf(Controller), -52.0, 0.1);

    // Recentre just after letting go: the pitch comes down without a jump.
    Controller->TacticalReleased(1.0);
    Sandbox.Tick(6);
    Controller->MiddlePressed();
    double Last = PitchOf(Controller), Worst = 0.0;
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Sandbox.Tick(1);
        Worst = FMath::Max(Worst, FMath::Abs(PitchOf(Controller) - Last));
        Last = PitchOf(Controller);
    }
    TestTrue(FString::Printf(TEXT("no jump (largest step %.1f degrees)"), Worst), Worst < 5.0);
    TestEqual(TEXT("at the action pitch"), PitchOf(Controller), -15.0, 0.5);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxTacticalModesTest, "SkirmishSandbox.Player.Tactical.SwitchingLossesAndBuilder", CameraTestFlags)
bool FSandboxTacticalModesTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    Controller->TacticalPressed(0.0);
    Sandbox.Tick(60);
    Controller->SelectGroup(1);
    Sandbox.Tick(60);
    TestTrue(TEXT("still tactical after a switch"), Controller->IsTacticalView());
    TestEqual(TEXT("over the new group"), ArmOf(Controller), 1500.f, 5.f);
    TestEqual(TEXT("same pitch"), PitchOf(Controller), -52.0, 0.1);

    for (ASandboxDummy* Member : Controller->GetGroupMembers(1)) { Member->Destroy(); }
    Sandbox.Tick(60);
    TestTrue(TEXT("still tactical after losing a group"), Controller->IsTacticalView());

    Controller->ReturnToTeamBuilder();
    TestFalse(TEXT("the builder is not tactical"), Controller->IsTacticalView());
    TestTrue(TEXT("builder cursor"), Controller->bShowMouseCursor);
    Controller->TacticalReleased(1.0);
    TestTrue(TEXT("releasing Q keeps the builder cursor"), Controller->bShowMouseCursor);
    Controller->TacticalPressed(0.0);
    TestFalse(TEXT("no tactical view in the builder"), Controller->IsTacticalView());
    Controller->TacticalReleased(1.0);
    TestTrue(TEXT("the builder still takes input"), Controller->BuilderStart());
    Controller->BeginMatch();
    Sandbox.Tick(60);
    TestFalse(TEXT("a match starts in action view"), Controller->IsTacticalView());
    TestFalse(TEXT("without a cursor"), Controller->bShowMouseCursor);
    TestEqual(TEXT("at the action pitch"), PitchOf(Controller), -15.0, 0.1);

    Controller->TacticalPressed(0.0);
    for (ASandboxDummy* Dummy : TArray<TObjectPtr<ASandboxDummy>>(Controller->GetSquad())) { if (IsValid(Dummy)) { Dummy->Destroy(); } }
    Sandbox.Tick(5);
    TestFalse(TEXT("nobody left: no tactical view"), Controller->IsTacticalView());
    TestFalse(TEXT("nor cursor"), Controller->bShowMouseCursor);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSwitchCameraTest, "SkirmishSandbox.Player.Switch.NearBlendsFarCuts", CameraTestFlags)
bool FSandboxSwitchCameraTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1,L1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    MoveGroup(Controller, 0, FVector2D(0.f, -300.f));
    MoveGroup(Controller, 1, FVector2D(0.f, 300.f));
    DefendAll(Controller);
    Sandbox.Tick(60);
    Controller->SetControlRotation(FRotator(-15.f, 40.f, 0.f));
    const int32 Cuts = Controller->GetCameraCutCount();

    Controller->ToggleCommandGroup(1);
    Controller->SelectGroup(1);
    Controller->UpdateGroupCamera(0.016f);
    TestTrue(TEXT("a near switch travels"), Controller->IsCameraBlending());
    TestEqual(TEXT("without a cut"), Controller->GetCameraCutCount(), Cuts);
    ASandboxDummy* Now = Controller->GetGroupAnchor(1);
    TestTrue(TEXT("and starts near the old focus"), Now->GetCameraFocusOffset().Y < -400.0);
    TestEqual(TEXT("view yaw kept"), Controller->GetControlRotation().Yaw, 40.0, 0.01);
    TestEqual(TEXT("recipients cleared"), Controller->IsInCommandGroup(1), false);
    Sandbox.Tick(30);
    TestFalse(TEXT("the blend ends within half a second"), Controller->IsCameraBlending());
    TestEqual(TEXT("on the new group"), Now->GetCameraFocusOffset().Size2D(), 0.0, 1.0);

    MoveGroup(Controller, 0, FVector2D(0.f, 1900.f));
    MoveGroup(Controller, 1, FVector2D(0.f, -1900.f));
    Sandbox.Tick(30);
    Controller->SelectGroup(0);
    Controller->UpdateGroupCamera(0.016f);
    TestFalse(TEXT("a distant switch does not travel"), Controller->IsCameraBlending());
    TestEqual(TEXT("it cuts"), Controller->GetCameraCutCount(), Cuts + 1);
    TestEqual(TEXT("straight to the new group"), Controller->GetGroupAnchor(0)->GetCameraFocusOffset().Size2D(), 0.0, 1.0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSwitchCycleTest, "SkirmishSandbox.Player.Switch.CycleSkipsEmptySlots", CameraTestFlags)
bool FSandboxSwitchCycleTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1,M1,L1,S1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    for (ASandboxDummy* Member : Controller->GetGroupMembers(1)) { Member->Destroy(); }
    for (ASandboxDummy* Member : Controller->GetGroupMembers(3)) { Member->Destroy(); }
    Sandbox.Tick(1);
    for (const int32 Expected : { 2, 0, 2 })
    {
        Controller->SelectNext();
        TestEqual(TEXT("next living group"), Controller->GetActiveGroup(), Expected);
    }
    for (const int32 Expected : { 0, 2, 0 })
    {
        Controller->SelectPrevious();
        TestEqual(TEXT("previous living group"), Controller->GetActiveGroup(), Expected);
    }
    Controller->SelectGroup(1);
    TestEqual(TEXT("an empty slot cannot be taken"), Controller->GetActiveGroup(), 0);

    // Tab is bound in code, which reads Shift itself, so that Shift + Tab cannot also count as Tab.
    for (const FInputActionKeyMapping& Mapping : GetDefault<UInputSettings>()->GetActionMappings())
    {
        TestFalse(FString::Printf(TEXT("Tab is not also mapped to %s"), *Mapping.ActionName.ToString()), Mapping.Key == EKeys::Tab);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSwitchLossTest, "SkirmishSandbox.Player.Switch.LossesHandControlOn", CameraTestFlags)
bool FSandboxSwitchLossTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team spawned"), SpawnTeamInto(Sandbox, TEXT("C1,M1,L1,M1")))) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    Controller->SelectGroup(1);
    Controller->ToggleCommandGroup(2);
    Controller->ToggleCommandGroup(3);
    Controller->StopSelected();
    // Every order clears the selection; choose them again for what follows.
    Controller->ToggleCommandGroup(2);
    Controller->ToggleCommandGroup(3);

    // The anchor falls: the same group goes on under its next member.
    const TArray<ASandboxDummy*> Members = Controller->GetGroupMembers(1);
    Members[0]->Destroy();
    Sandbox.Tick(5);
    TestEqual(TEXT("same group"), Controller->GetActiveGroup(), 1);
    TestTrue(TEXT("next member possessed"), Controller->GetPawn() == Members[1]);
    TestTrue(TEXT("recipients kept"), Controller->IsInCommandGroup(2) && Controller->IsInCommandGroup(3));

    // A recipient group dies: it drops out of the recipients.
    for (ASandboxDummy* Member : Controller->GetGroupMembers(2)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestFalse(TEXT("a dead group is no recipient"), Controller->IsInCommandGroup(2));

    // The controlled group dies: the Commander takes over and the recipients are cleared.
    for (ASandboxDummy* Member : Controller->GetGroupMembers(1)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestEqual(TEXT("back to the Commander"), Controller->GetActiveGroup(), 0);
    TestTrue(TEXT("its anchor possessed"), Controller->GetPawn() == Controller->GetGroupAnchor(0));
    TestFalse(TEXT("recipients cleared"), Controller->IsInCommandGroup(3));

    // The Commander dies under control: the next living group.
    for (ASandboxDummy* Member : Controller->GetGroupMembers(0)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestEqual(TEXT("next living group"), Controller->GetActiveGroup(), 3);

    // Nobody left: no control, no recipients, no crash.
    for (ASandboxDummy* Member : Controller->GetGroupMembers(3)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestEqual(TEXT("no controlled group"), Controller->GetActiveGroup(), static_cast<int32>(INDEX_NONE));
    TestNull(TEXT("nothing possessed"), Controller->GetPawn());
    Controller->SelectNext();
    Controller->SelectPrevious();
    Controller->StopSelected();
    Controller->OrderMoveTo(FVector::ZeroVector);
    Controller->RecenterCamera();
    Sandbox.Tick(5);
    return true;
}

#endif
