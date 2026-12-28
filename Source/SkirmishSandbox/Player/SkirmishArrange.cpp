#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishCamera.h"
#include "Player/SkirmishController.h"
#include "Sight/SkirmishSightComponent.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Match/SkirmishFieldComponent.h"
#include "Movement/SkirmishFormation.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    // A press moved less than this on the ground was a click.
    constexpr double ClickCm = 100.0;
    // Room round the start area, for the cards and the screen's own panel; the view looks a little ahead of the
    // area's middle, which puts the area between that panel above and the command bar below.
    constexpr double ViewMargin = 1.6;
    constexpr double ViewLeadCm = 200.0;
    constexpr double PanCmPerSecond = 2000.0;
}

FSkirmishFootprint ASkirmishController::FootprintOf(int32 Group) const
{
    FSkirmishFootprint Out;
    const TArray<ASkirmishCharacter*> Members = Selection->GetGroupMembers(Group);
    if (Members.Num() == 0) { return Out; }
    Out.Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Members[0]->GetBodyScale());
    Out.BodyRadiusCm = Members[0]->GetCapsuleComponent()->GetScaledCapsuleRadius();
    return Out;
}

TArray<FSkirmishSpot> ASkirmishController::ArrangedSpots() const
{
    TArray<FSkirmishSpot> Spots;
    for (int32 Group = 0; Group < Selection->GetGroupCount(); ++Group)
    {
        const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Group);
        if (Anchor) { Spots.Add({ FVector2D(Anchor->GetActorLocation()), FootprintOf(Group).RadiusCm() }); }
    }
    return Spots;
}

void ASkirmishController::PlaceArranged(int32 Group, const FVector2D& Anchor, float Yaw)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const TArray<ASkirmishCharacter*> Members = Selection->GetGroupMembers(Group);
    if (!Map || Members.Num() == 0) { return; }
    const FVector From = Members[0]->GetActorLocation();
    const FSkirmishFootprint Footprint = FootprintOf(Group);
    for (int32 i = 0; i < Members.Num() && i < Footprint.Offsets.Num(); ++i)
    {
        const float Above = Members[i]->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;
        Members[i]->SetActorLocationAndRotation(Map->GroundPoint(Anchor + Footprint.Offsets[i].GetRotated(Yaw)) + FVector(0.f, 0.f, Above),
            FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
        Members[i]->GetCharacterMovement()->StopMovementImmediately();
    }
    // The controlled figure faces as the view does.
    if (Group == Selection->GetActiveGroup())
    {
        FRotator Rotation = GetControlRotation();
        Rotation.Yaw = Yaw;
        SetControlRotation(Rotation);
    }
    Commands->Relocated(Group, From);
}

ESkirmishDrop ASkirmishController::CheckArranged(int32 Group, const FVector2D& To) const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Group);
    if (!Flow->IsArranging() || !Map || !Anchor) { return ESkirmishDrop::Outside; }
    TArray<FSkirmishSpot> Spots = ArrangedSpots();
    Spots[Group].Position = To;
    const FMapPathfinder& Paths = Map->GetPathfinder();
    return SkirmishCheckDrop(Map->GetPlan().StartZones[0], Spots, Group, FootprintOf(Group), Anchor->GetActorRotation().Yaw,
        [&Paths](const FVector2D& P, float Radius) { return Paths.NearestOpen(P, Radius).Equals(P, 1.0); });
}

ESkirmishDrop ASkirmishController::MoveArranged(int32 Group, const FVector2D& To)
{
    const ESkirmishDrop Drop = CheckArranged(Group, To);
    switch (Drop)
    {
    case ESkirmishDrop::Ok:
        if (const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Group)) { PlaceArranged(Group, To, Anchor->GetActorRotation().Yaw); }
        break;
    case ESkirmishDrop::Outside: Notices->Notify(TEXT("Stay inside your start area")); break;
    case ESkirmishDrop::Overlaps: Notices->Notify(TEXT("Too close to another group")); break;
    case ESkirmishDrop::Blocked: Notices->Notify(TEXT("No room to stand there")); break;
    }
    return Drop;
}

bool ASkirmishController::CanFace(int32 Group, float Yaw) const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Group);
    if (!Flow->IsArranging() || !Map || !Anchor) { return false; }
    const FVector2D At(Anchor->GetActorLocation());
    const FMapPathfinder& Paths = Map->GetPathfinder();
    const FSkirmishFootprint Footprint = FootprintOf(Group);
    for (const FVector2D& Offset : Footprint.Offsets)
    {
        const FVector2D P = At + Offset.GetRotated(Yaw);
        if (!Paths.NearestOpen(P, Footprint.BodyRadiusCm).Equals(P, 1.0)) { return false; }
    }
    return true;
}

bool ASkirmishController::TurnArranged(int32 Group, float Yaw)
{
    const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Group);
    if (!CanFace(Group, Yaw))
    {
        Notices->Notify(TEXT("No room to face that way"));
        return false;
    }
    PlaceArranged(Group, FVector2D(Anchor->GetActorLocation()), Yaw);
    return true;
}

int32 ASkirmishController::ArrangedUnder(const FVector& Ground) const
{
    const TArray<FSkirmishSpot> Spots = ArrangedSpots();
    int32 Found = INDEX_NONE;
    double Nearest = TNumericLimits<double>::Max();
    for (int32 Group = 0; Group < Spots.Num(); ++Group)
    {
        const double Away = FVector2D::Distance(Spots[Group].Position, FVector2D(Ground));
        if (Away <= Spots[Group].RadiusCm && Away < Nearest)
        {
            Found = Group;
            Nearest = Away;
        }
    }
    return Found;
}

void ASkirmishController::ArrangePress(bool bRight, const FVector& Ground)
{
    // One gesture at a time, an order key held among them.
    if (!Flow->IsArranging() || Gesture.IsSet() || OrderInput->IsGesturing()) { return; }
    FArrangeGesture Press;
    Press.bRight = bRight;
    Press.From = Ground;
    Press.Group = ArrangedUnder(Ground);
    if (const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Press.Group))
    {
        Press.Spot = FVector2D(Anchor->GetActorLocation());
        Press.Yaw = static_cast<float>(Anchor->GetActorRotation().Yaw);
    }
    Gesture = Press;
    if (Press.Group != INDEX_NONE) { return; }
    if (bRight)
    {
        OrderInput->BeginOrder(OrderInput->ResolveAim(Ground + FVector(0.0, 0.0, 3000.0), -FVector::UpVector), EOrderVerb::Smart);
    }
    else
    {
        OrderInput->StartBox();
    }
}

void ASkirmishController::ArrangeDrag(const FVector& Ground)
{
    if (!Gesture.IsSet()) { return; }
    FArrangeGesture& Press = Gesture.GetValue();
    if (Press.Group == INDEX_NONE)
    {
        if (Press.bRight) { OrderInput->DragOrder(Ground); }
        return;
    }
    const FVector2D Way = FVector2D(Ground - Press.From);
    if (!Press.bDragged && Way.Size() < ClickCm) { return; }
    Press.bDragged = true;
    // The Group follows the pointer wherever it may; the release settles it.
    if (Press.bRight)
    {
        Press.ToYaw = Way.Size() < ClickCm ? Press.Yaw : static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
        Press.bRefused = !CanFace(Press.Group, Press.ToYaw);
        if (!Press.bRefused) { PlaceArranged(Press.Group, Press.Spot, Press.ToYaw); }
        return;
    }
    Press.ToSpot = Press.Spot + Way;
    const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Press.Group);
    Press.bRefused = CheckArranged(Press.Group, Press.ToSpot) != ESkirmishDrop::Ok;
    if (!Press.bRefused && Anchor) { PlaceArranged(Press.Group, Press.ToSpot, Press.Yaw); }
}

void ASkirmishController::ArrangeRelease()
{
    if (!Gesture.IsSet()) { return; }
    const FArrangeGesture Press = Gesture.GetValue();
    Gesture.Reset();
    if (Press.Group == INDEX_NONE)
    {
        if (Press.bRight) { OrderInput->EndOrder(); }
        else { OrderInput->FinishSelection(); }
        return;
    }
    if (!Press.bDragged)
    {
        if (Press.bRight)
        {
            OrderInput->BeginOrder(OrderInput->ResolveAim(Press.From + FVector(0.0, 0.0, 3000.0), -FVector::UpVector), EOrderVerb::Smart);
            OrderInput->EndOrder();
        }
        else { Selection->ClickRecipient(Press.Group, IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)); }
        return;
    }
    if (!Press.bRefused) { return; }
    // Back to where it was, and then the refusal is asked for again so that it is explained.
    PlaceArranged(Press.Group, Press.Spot, Press.Yaw);
    if (Press.bRight) { TurnArranged(Press.Group, Press.ToYaw); }
    else { MoveArranged(Press.Group, Press.ToSpot); }
}

void ASkirmishController::DropArrangeGesture(bool bRestore)
{
    if (!Gesture.IsSet()) { return; }
    const FArrangeGesture Press = Gesture.GetValue();
    Gesture.Reset();
    if (bRestore && Press.bDragged && Press.Group != INDEX_NONE) { PlaceArranged(Press.Group, Press.Spot, Press.Yaw); }
}

bool ASkirmishController::ArrangePoint(const FVector2D& Screen, FVector& Out) const
{
    FVector Start, Direction;
    return DeprojectScreenPositionToWorld(Screen.X, Screen.Y, Start, Direction) && ArrangeRayPoint(Start, Direction, Out);
}

bool ASkirmishController::ArrangeRayPoint(const FVector& Start, const FVector& Direction, FVector& Out) const
{
    // The trace passes through friendly bodies.
    if (!Gesture.IsSet())
    {
        const FSkirmishAim Aim = OrderInput->ResolveAim(Start, Direction);
        if (Aim.Kind == ESkirmishAim::Friendly)
        {
            Out = Aim.Point;
            return true;
        }
    }
    FHitResult Hit;
    if (!OrderInput->TraceAim(Start, Direction, Hit)) { return false; }
    Out = Hit.ImpactPoint;
    return true;
}

void ASkirmishController::ArrangeReleaseAt(const FVector2D& Screen)
{
    FVector Point;
    // Where the button came up, which this frame's drag has not seen yet.
    if (ArrangePoint(Screen, Point)) { ArrangeDrag(Point); }
    ArrangeRelease();
}

void ASkirmishController::ShowArrangeView()
{
    UWorld* World = GetWorld();
    if (!World) { return; }
    if (!ArrangeCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ArrangeCamera = World->SpawnActor<ACameraActor>(Params);
        if (ArrangeCamera) { ArrangeCamera->GetCameraComponent()->SetConstraintAspectRatio(false); }
    }
    if (!ArrangeCamera) { return; }
    ArrangePan = FVector2D::ZeroVector;
    ArrangeZoom = 0.f;
    PlaceArrangeCamera();
    SetViewTarget(ArrangeCamera);
}

void ASkirmishController::PlaceArrangeCamera()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map || !ArrangeCamera) { return; }
    const FBox2D Zone = Map->GetPlan().StartZones[0];
    const FVector2D Half = Zone.GetExtent();
    // A 90 degree view across a 16:9 screen: the depth of the area goes up the screen, the width across.
    const double Height = ViewMargin * FMath::Max(Half.Y, Half.X * 16.0 / 9.0) * (1.0 + 0.5 * ArrangeZoom);
    FVector At = Map->GroundPoint(Zone.GetCenter() + FVector2D(ViewLeadCm, 0.0) + ArrangePan);
    At.Z = Map->GroundPoint(Zone.GetCenter()).Z + Height;
    ArrangeCamera->SetActorLocationAndRotation(At, FRotator(-90.f, 0.f, 0.f));
}

void ASkirmishController::PanArrange(const FVector2D& Way)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map || Way.IsZero()) { return; }
    const FVector2D Middle = Map->GetPlan().StartZones[0].GetCenter() + FVector2D(ViewLeadCm, 0.0);
    const double Edge = Map->GetPlan().SizeCm * 0.5;
    const FVector2D To = Middle + ArrangePan + Way * PanCmPerSecond * GetWorld()->GetDeltaSeconds();
    ArrangePan = FVector2D(FMath::Clamp(To.X, -Edge, Edge), FMath::Clamp(To.Y, -Edge, Edge)) - Middle;
    PlaceArrangeCamera();
}

void ASkirmishController::KeepLayout()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return; }
    const FVector2D Middle = Map->GetPlan().StartZones[0].GetCenter();
    Layout.Reset();
    for (int32 Group = 0; Group < Selection->GetGroupCount(); ++Group)
    {
        const ASkirmishCharacter* Anchor = Selection->GetGroupAnchor(Group);
        if (!Anchor) { return; }
        Layout.Add({ FVector2D(Anchor->GetActorLocation()) - Middle, static_cast<float>(Anchor->GetActorRotation().Yaw) });
    }
    LayoutTeam = Team;
}

void ASkirmishController::ApplyLayout()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map || Layout.Num() != Selection->GetGroupCount() || LayoutTeam.Army != Team.Army || LayoutTeam.Units != Team.Units) { return; }
    const FBox2D Zone = Map->GetPlan().StartZones[0];
    TArray<FSkirmishFootprint> Footprints;
    TArray<FVector2D> Wanted;
    for (int32 Group = 0; Group < Layout.Num(); ++Group)
    {
        FSkirmishFootprint Footprint = FootprintOf(Group);
        for (FVector2D& Offset : Footprint.Offsets) { Offset = Offset.GetRotated(Layout[Group].Yaw); }
        Footprints.Add(Footprint);
        Wanted.Add(Zone.GetCenter() + Layout[Group].Offset);
    }
    const FMapPathfinder& Paths = Map->GetPathfinder();
    // Water was the player's choice where it was, so it is not avoided again.
    const TArray<FVector2D> Spots = SkirmishStartLayout(Zone, Footprints, Wanted,
        [&Paths](const FVector2D& P, float Radius) { return Paths.NearestOpen(P, Radius).Equals(P, 1.0); },
        [](const FVector2D&) { return false; });
    for (int32 Group = 0; Group < Spots.Num(); ++Group) { PlaceArranged(Group, Spots[Group], Layout[Group].Yaw); }
}

void ASkirmishController::BeginMatch()
{
    if (!Flow->IsArranging()) { return; }
    DropArrangeGesture(true);
    KeepLayout();
    OrderInput->DropGestures();
    OrderInput->DropPreview();
    Selection->ClearRecipients();
    Flow->Step = ESkirmishStep::Match;
    ShowScreen();
    Commands->Release();
    EnemyCommands->Release();
    // Sight starts now, from nothing.
    Sight->SetSides(Commands->GetRoster(), EnemyCommands->GetRoster());
    // The match is seen from the controlled figure, facing its way.
    View->SetCursorMode(false);
    if (APawn* Mine = GetPawn()) { SetViewTarget(Mine); }
}

void ASkirmishController::LeaveArranging()
{
    if (!Flow->IsArranging()) { return; }
    DropArrangeGesture(true);
    KeepLayout();
    KeptEnemy = CurrentEnemy;
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (Map && Field) { Field->SetNextSeed(Map->GetPlan().Seed); }
    EnterTeamBuilder();
}

void ASkirmishController::ZoomArrange(int32 Steps)
{
    ArrangeZoom = FMath::Clamp(ArrangeZoom + Steps * USkirmishCameraSettings::GetRules().ZoomStep, -1.f, 1.f);
    PlaceArrangeCamera();
}
