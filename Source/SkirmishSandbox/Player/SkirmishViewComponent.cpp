#include "Player/SkirmishViewComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/SkirmishCharacter.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Math/RotationMatrix.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishMatchComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Player/SkirmishCamera.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Widgets/SViewport.h"

// AddYawInput/AddPitchInput multiply by the legacy input scale (2.5), so divide it out to get a clean degrees-per-second rate.
namespace { constexpr float LegacyInputScale = 2.5f; }

APlayerController& USkirmishViewComponent::PC() const { return *CastChecked<APlayerController>(GetOwner()); }
USkirmishFlowComponent& USkirmishViewComponent::Flow() const { return *GetOwner()->FindComponentByClass<USkirmishFlowComponent>(); }
USkirmishGamepadComponent& USkirmishViewComponent::Gamepad() const { return *GetOwner()->FindComponentByClass<USkirmishGamepadComponent>(); }

ASkirmishCharacter* USkirmishViewComponent::Led() const
{
    if (PC().HasAuthority()) { return Cast<ASkirmishCharacter>(PC().GetPawn()); }
    const USkirmishSelectionComponent& Selection = *GetOwner()->FindComponentByClass<USkirmishSelectionComponent>();
    return Selection.GetGroupAnchor(Selection.GetActiveGroup());
}

void USkirmishViewComponent::Reset()
{
    CameraZoom = 0.f;
    bHasCamera = false;
    bRecentering = false;
    bBlending = false;
    bSnapCamera = true;
    ResetViewMode();
    SettleMouse();
    if (AGeneratedMap* Map = AGeneratedMap::Find(GetWorld())) { Map->SetForestRevealSpots({}); }
}

void USkirmishViewComponent::FaceAction()
{
    const ASkirmishCharacter* Anchor = Led();
    if (!Anchor) { return; }
    const USkirmishRosterComponent* Roster = USkirmishMatchComponent::Find(GetWorld())->GetCommands()->GetRoster();
    const FSkirmishCameraFraming Framing = SkirmishCameraFraming(USkirmishCameraSettings::GetRules(),
        Roster->GetMembers(Roster->GroupIndexOf(Anchor)).Num(), Anchor->GetBodyScale(), CameraZoom);
    PC().SetControlRotation(FRotator(-Framing.PitchDeg, PC().GetControlRotation().Yaw, 0.f));
}

void USkirmishViewComponent::SettleMouse()
{
    MouseSettleSeconds = USkirmishCameraSettings::GetRules().MouseSettleSeconds;
    MouseSettleFrames = 2;   // a long first frame must not use up the whole wait
}

void USkirmishViewComponent::TickMouseSettle(float DeltaTime, bool bCaptured)
{
    if (bCaptured && !bMouseCaptured) { SettleMouse(); }
    else
    {
        MouseSettleSeconds = FMath::Max(0.f, MouseSettleSeconds - DeltaTime);
        MouseSettleFrames = FMath::Max(0, MouseSettleFrames - 1);
    }
    bMouseCaptured = bCaptured;
}

void USkirmishViewComponent::UpdateGroupCamera(float DeltaTime)
{
    if (Flow().GetStep() != ESkirmishStep::Match)
    {
        if (AGeneratedMap* Map = AGeneratedMap::Find(GetWorld())) { Map->SetForestRevealSpots({}); }
        return;
    }
    ASkirmishCharacter* Anchor = Led();
    UWorld* World = GetWorld();
    if (!Anchor || !World) { return; }
    const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
    const USkirmishRosterComponent* Roster = USkirmishMatchComponent::Find(GetWorld())->GetCommands()->GetRoster();
    const TArray<ASkirmishCharacter*> Members = Roster->GetMembers(Roster->GroupIndexOf(Anchor));
    TArray<FVector> Locations;
    for (const ASkirmishCharacter* Member : Members) { Locations.Add(Member->GetActorLocation()); }
    const FSkirmishCameraFraming Framing = SkirmishCameraFraming(Rules, Members.Num(), Anchor->GetBodyScale(), CameraZoom);
    const FVector Focus = SkirmishCameraFocus(Rules, Locations, Anchor->GetBodyScale());

    if (bRecentering)
    {
        RecenterElapsed += DeltaTime;
        const float Alpha = FMath::Clamp(RecenterElapsed / FMath::Max(Rules.RecenterSeconds, KINDA_SMALL_NUMBER), 0.f, 1.f);
        const float Eased = FMath::SmoothStep(0.f, 1.f, Alpha);
        const FRotator Behind(bTactical ? -Rules.Tactical.PitchDeg : -Framing.PitchDeg, RecenterYaw, 0.f);
        PC().SetControlRotation(FMath::Lerp(RecenterFrom, Behind, Eased));
        // Its own value, not the camera's: half way up the camera is between the two views.
        if (bTactical) { TacticalPitch = FMath::Lerp(RecenterFromTactical, -Rules.Tactical.PitchDeg, Eased); }
        else if (bViewOwnsPitch) { ActionPitch = FMath::Lerp(RecenterFromAction, -Framing.PitchDeg, Eased); }
        bRecentering = Alpha < 1.f;
    }

    const float Step = DeltaTime / FMath::Max(Rules.TacticalSeconds, KINDA_SMALL_NUMBER);
    ViewBlend = FMath::Clamp(ViewBlend + (bTactical ? Step : -Step), 0.f, 1.f);
    const float Raised = FMath::SmoothStep(0.f, 1.f, ViewBlend);
    if (bViewOwnsPitch)
    {
        FRotator View = PC().GetControlRotation();
        View.Pitch = FMath::Lerp(ActionPitch, TacticalPitch, Raised);
        PC().SetControlRotation(View);
        bViewOwnsPitch = bTactical || ViewBlend > 0.f || bRecentering;   // handed back once down and still
    }
    const float TacticalTarget = SkirmishTacticalDistance(Rules, TacticalZoom);
    ShownTactical = bSnapCamera ? TacticalTarget : FMath::FInterpTo(ShownTactical, TacticalTarget, DeltaTime, Rules.FramingSpeed);

    const bool bSnap = bSnapCamera;
    bSnapCamera = false;
    if (bSnap)
    {
        ShownDistance = Framing.Distance;
        ShownSocket = Framing.SocketOffset;
        ShownFocus = Focus;
        ShownReach = 1.f;
    }
    else
    {
        ShownDistance = FMath::FInterpTo(ShownDistance, Framing.Distance, DeltaTime, Rules.FramingSpeed);
        ShownSocket = FMath::VInterpTo(ShownSocket, Framing.SocketOffset, DeltaTime, Rules.FramingSpeed);
        ShownFocus = FMath::VInterpTo(ShownFocus, Focus, DeltaTime, Rules.FramingSpeed);
    }

    float Blend = 1.f;
    if (bBlending)
    {
        BlendElapsed += DeltaTime;
        const float Alpha = FMath::Clamp(BlendElapsed / FMath::Max(Rules.SwitchBlendSeconds, KINDA_SMALL_NUMBER), 0.f, 1.f);
        Blend = FMath::SmoothStep(0.f, 1.f, Alpha);
        bBlending = Alpha < 1.f;
    }
    const FVector Pivot = Anchor->GetCameraRig()->GetCameraPivot();
    // Tactical view is centred and higher; the focus is the same in both.
    const float Distance = FMath::Lerp(FromDistance, FMath::Lerp(ShownDistance, ShownTactical, Raised), Blend);
    const FVector Socket = FMath::Lerp(FromSocket, FMath::Lerp(ShownSocket, FVector::ZeroVector, Raised), Blend);
    FVector Offset = FMath::Lerp(FromPivot - Pivot, ShownFocus, Blend);

    // Walls, trees and terrain come before the preferred framing. Characters do not block the camera channel.
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(SkirmishCamera), false, Anchor);
    const FCollisionShape Probe = FCollisionShape::MakeSphere(12.f);
    FHitResult Hit;
    // The focus itself stays on this side of anything between it and the anchor.
    if (World->SweepSingleByChannel(Hit, Pivot, Pivot + Offset, FQuat::Identity, ECC_Camera, Probe, Params))
    {
        // Short of the contact: a camera sweep that starts touching would pull the camera all the way in.
        Offset = Offset.GetSafeNormal() * FMath::Max(0.f, Hit.Distance - 2.f);
    }
    const FRotator View = PC().GetControlRotation();
    const FVector Origin = Pivot + Offset;
    const FVector Eye = Origin - View.Vector() * Distance + FRotationMatrix(View).TransformVector(Socket);
    const float Allowed = World->SweepSingleByChannel(Hit, Origin, Eye, FQuat::Identity, ECC_Camera, Probe, Params) ? Hit.Time : 1.f;
    // In at once, out smoothly.
    ShownReach = Allowed < ShownReach ? Allowed : FMath::FInterpTo(ShownReach, Allowed, DeltaTime, Rules.RestoreSpeed);

    // The arm's own lag would fight the switch transition, and would drag a cut across the map.
    Anchor->GetCameraRig()->SetCameraFraming(Distance * ShownReach, Offset, Socket * ShownReach, !bSnap && !bBlending, Rules.FieldOfViewDeg);
    bHasCamera = true;
    LastPivot = Origin;
    LastDistance = Distance;
    LastSocket = Socket;
    UpdateForestReveal();
}

void USkirmishViewComponent::UpdateForestReveal() const
{
    AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return; }
    const USkirmishMatchComponent* Match = USkirmishMatchComponent::Find(GetWorld());
    if (!Match) { Map->SetForestRevealSpots({}); return; }
    const FMapPlan& Plan = Map->GetPlan();
    TArray<FVector> Spots;
    auto CollectSide = [&](const UGroupCommandComponent* Side, bool bRequireSeen)
    {
        const USkirmishRosterComponent* SideRoster = Side ? Side->GetRoster() : nullptr;
        if (!SideRoster) { return; }
        for (int32 Group = 0; Group < SideRoster->GetGroupCount(); ++Group)
        {
            FVector Sum = FVector::ZeroVector;
            int32 Count = 0;
            for (const ASkirmishCharacter* Member : SideRoster->GetMembers(Group))
            {
                if (!IsValid(Member) || Member->IsDead()) { continue; }
                if (bRequireSeen && !Member->IsSeen()) { continue; }
                const FVector At = Member->GetActorLocation();
                if ((Plan.FlagsAt(FVector2D(At.X, At.Y)) & Cell_Forest) == 0) { continue; }
                Sum += At;
                ++Count;
            }
            if (Count > 0) { Spots.Add(Sum / static_cast<double>(Count)); }
        }
    };
    CollectSide(Match->GetCommands(), false);
    CollectSide(Match->GetEnemyCommands(), true);
    Map->SetForestRevealSpots(Spots);
}

// Near and unobstructed, the camera travels to the new group; otherwise it cuts, so that no terrain flies past.
void USkirmishViewComponent::StartSwitchCamera(const ASkirmishCharacter& Anchor)
{
    bSnapCamera = true;
    bBlending = false;
    if (!bHasCamera || !GetWorld()) { return; }
    const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
    const FVector To = Anchor.GetCameraRig()->GetCameraPivot();
    FHitResult Hit;
    const bool bNear = FVector::Dist(LastPivot, To) <= Rules.NearSwitchCm
        && !GetWorld()->LineTraceSingleByChannel(Hit, LastPivot, To, ECC_Camera, FCollisionQueryParams(SCENE_QUERY_STAT(SkirmishSwitch), false));
    if (bNear)
    {
        bBlending = true;
        BlendElapsed = 0.f;
        FromPivot = LastPivot;
        FromDistance = LastDistance;
        FromSocket = LastSocket;
        return;
    }
    ++CameraCuts;
    if (PC().PlayerCameraManager) { PC().PlayerCameraManager->StartCameraFade(0.7f, 0.f, Rules.CutFadeSeconds, FLinearColor::Black); }
}

void USkirmishViewComponent::ZoomCamera(int32 Steps)
{
    if (Flow().IsArranging())
    {
        OnOverviewZoom.Broadcast(Steps);
        return;
    }
    float& Zoom = bTactical ? TacticalZoom : CameraZoom;
    Zoom = FMath::Clamp(Zoom + Steps * USkirmishCameraSettings::GetRules().ZoomStep, -1.f, 1.f);
}

void USkirmishViewComponent::TacticalKeyDown() { TacticalPressed(GetWorld()->GetTimeSeconds()); }
void USkirmishViewComponent::TacticalKeyUp() { TacticalReleased(GetWorld()->GetTimeSeconds()); }

void USkirmishViewComponent::TacticalPressed(double Now)
{
    if (bTactical) { ExitTacticalView(); }
    else
    {
        EnterTacticalView();
        if (bTactical) { TacticalPressedAt = Now; }
    }
}

void USkirmishViewComponent::TacticalReleased(double Now)
{
    // Only the press that raised the view can turn out to be a peek.
    const bool bPeek = TacticalPressedAt.IsSet() && Now - TacticalPressedAt.GetValue() >= TacticalTapSeconds;
    TacticalPressedAt.Reset();
    if (bPeek) { ExitTacticalView(); }
}

void USkirmishViewComponent::EnterTacticalView()
{
    if (bTactical || !Flow().IsPlaying() || !Led()) { return; }
    // Turning back half way down keeps the pitch from before the first entry.
    if (!bViewOwnsPitch) { ActionPitch = FRotator::NormalizeAxis(PC().GetControlRotation().Pitch); }
    bTactical = true;
    bViewOwnsPitch = true;
    bRecentering = false;
    bMiddleDown = false;
    OnTacticalChanged.Broadcast();
    Gamepad().ResetPadAim();
    SetCursorMode(true);
}

void USkirmishViewComponent::ExitTacticalView()
{
    TacticalPressedAt.Reset();
    if (!bTactical) { return; }
    bTactical = false;
    bRecentering = false;
    bMiddleDown = false;   // a drag in progress is discarded
    OnTacticalChanged.Broadcast();
    SetCursorMode(false);
}

void USkirmishViewComponent::ResetViewMode()
{
    ExitTacticalView();
    ViewBlend = 0.f;
    bViewOwnsPitch = false;
    bMiddleDown = false;
    TacticalZoom = 0.f;
    TacticalPitch = -USkirmishCameraSettings::GetRules().Tactical.PitchDeg;
}

void USkirmishViewComponent::SetCursorMode(bool bCursor)
{
    if (Flow().IsMatchMenuOpen()) { return; }   // the menu has the cursor and the input; closing it sets what the view needs
    PC().bShowMouseCursor = bCursor;
    if (!bCursor)
    {
        PC().SetInputMode(FInputModeGameOnly());
        return;
    }
    // Game input stays live (WASD and the order keys); the cursor hides only while a button drags.
    // The cursor stays visible while the left button drags a box; InputKey hides it for a middle drag.
    FInputModeGameAndUI Mode;
    Mode.SetHideCursorDuringCapture(false);
    // Unlike GameOnly this mode leaves the focus alone, which a menu just closed took with it.
    const ULocalPlayer* Local = PC().GetLocalPlayer();
    if (Local && Local->ViewportClient) { Mode.SetWidgetToFocus(Local->ViewportClient->GetGameViewportWidget()); }
    PC().SetInputMode(Mode);
    Gamepad().ForgetCursor();
    int32 Width = 0, Height = 0;
    PC().GetViewportSize(Width, Height);
    if (Width > 0 && Height > 0 && !Gamepad().IsUsingGamepad()) { PC().SetMouseLocation(Width / 2, Height / 2); }
}

void USkirmishViewComponent::MiddlePressed()
{
    if (Flow().IsArranging()) { return; }
    if (!bTactical)
    {
        RecenterCamera();
        return;
    }
    bMiddleDown = true;
    bMiddleDragged = false;
    MiddleTravel = 0.f;
    MouseSettleFrames = FMath::Max(MouseSettleFrames, 1);   // the capture's first delta is not a drag
    // A second press within the double-click time arrives without the viewport capturing, and uncaptured movement
    // gives no deltas. Only while the button is still down, or nothing would release the capture.
    ULocalPlayer* Local = PC().GetLocalPlayer();
    const TSharedPtr<SViewport> Widget = Local && Local->ViewportClient ? Local->ViewportClient->GetGameViewportWidget() : nullptr;
    if (Widget && !Widget->HasMouseCapture() && PC().IsInputKeyDown(EKeys::MiddleMouseButton))
    {
        Local->GetSlateOperations().CaptureMouse(Widget.ToSharedRef());
    }
}

void USkirmishViewComponent::MiddleReleased()
{
    if (!bMiddleDown) { return; }
    bMiddleDown = false;
    if (!bMiddleDragged) { RecenterCamera(); }
}

bool USkirmishViewComponent::OrbitTravel(float Value)
{
    if (!bMiddleDown) { return false; }   // the mouse is moving the cursor
    MiddleTravel += FMath::Abs(Value);
    bMiddleDragged |= MiddleTravel > USkirmishCameraSettings::GetRules().OrbitDragThreshold;
    return bMiddleDragged;
}

void USkirmishViewComponent::RecenterCamera()
{
    if (!Flow().IsPlaying() || !Led()) { return; }
    bRecentering = true;
    RecenterElapsed = 0.f;
    RecenterFrom = PC().GetControlRotation();
    RecenterFromTactical = TacticalPitch;
    RecenterFromAction = ActionPitch;
    RecenterYaw = Led()->GetActorRotation().Yaw;   // once: moving turns the body with the view
}

void USkirmishViewComponent::HoldView()
{
    UWorld* World = GetWorld();
    if (!World || !PC().PlayerCameraManager) { return; }
    if (!HoldCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        HoldCamera = World->SpawnActor<ACameraActor>(Params);
        if (HoldCamera) { HoldCamera->GetCameraComponent()->SetConstraintAspectRatio(false); }
    }
    if (!HoldCamera) { return; }
    HoldCamera->SetActorLocationAndRotation(PC().PlayerCameraManager->GetCameraLocation(), PC().PlayerCameraManager->GetCameraRotation());
    PC().SetViewTarget(HoldCamera);
}

void USkirmishViewComponent::LookYaw(float Value)
{
    if (Value == 0.f || Flow().IsMatchMenuOpen() || Flow().IsArranging() || IsMouseSettling() || (bTactical && !OrbitTravel(Value))) { return; }
    bRecentering = false;
    PC().AddYawInput(Value);
}
void USkirmishViewComponent::LookPitch(float Value)
{
    if (Value == 0.f || Flow().IsMatchMenuOpen() || Flow().IsArranging() || IsMouseSettling() || (bTactical && !OrbitTravel(Value))) { return; }
    bRecentering = false;
    if (bTactical)
    {
        // The same degrees per mouse unit as looking, held between the tactical limits.
        const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
        TacticalPitch = FMath::Clamp(TacticalPitch - Value * 2.5f, -Rules.TacticalMaxPitchDeg, -Rules.TacticalMinPitchDeg);
        return;
    }
    PC().AddPitchInput(Value);
}


void USkirmishViewComponent::LookYawRate(float Value)
{
    if (Gamepad().IsWheelOpen())
    {
        Gamepad().StickWheelX(Value);   // aimed once the pitch axis, bound after this one, has its value too
        return;
    }
    if (Value == 0.f || Flow().IsMatchMenuOpen() || Flow().IsArranging() || !GetWorld()) { return; }
    bRecentering = false;
    PC().AddYawInput(Value * USkirmishCameraSettings::GetRules().GamepadYawDegreesPerSecond * GetWorld()->GetDeltaSeconds() / LegacyInputScale);
}

void USkirmishViewComponent::LookPitchRate(float Value)
{
    if (Gamepad().IsWheelOpen())
    {
        Gamepad().StickWheelY(Value);   // up is positive here: the viewport negates the right stick's Y, the mapping negates it back
        return;
    }
    if (Value == 0.f || Flow().IsMatchMenuOpen() || Flow().IsArranging() || !GetWorld()) { return; }
    bRecentering = false;
    const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
    const float Degrees = Value * Rules.GamepadPitchDegreesPerSecond * GetWorld()->GetDeltaSeconds();
    // In tactical view the stick moves the aim instead: the screen centre is always the own group.
    if (bTactical) { Gamepad().MovePadAim(-Value * Rules.GamepadAimScreensPerSecond * GetWorld()->GetDeltaSeconds()); }
    else { PC().AddPitchInput(Degrees / LegacyInputScale); }
}
