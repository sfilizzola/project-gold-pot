#include "SandboxController.h"
#include "ArmySightComponent.h"
#include "GeneratedMap.h"
#include "MapPath.h"
#include "SandboxGameMode.h"
#include "SkirmishFormation.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

FArmyFootprint ASandboxController::FootprintOf(int32 Group) const
{
    FArmyFootprint Out;
    const TArray<ASandboxDummy*> Members = GetGroupMembers(Group);
    if (Members.Num() == 0) { return Out; }
    Out.Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Members[0]->GetBodyScale());
    Out.BodyRadiusCm = Members[0]->GetCapsuleComponent()->GetScaledCapsuleRadius();
    return Out;
}

TArray<FArmySpot> ASandboxController::ArrangedSpots() const
{
    TArray<FArmySpot> Spots;
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        const ASandboxDummy* Anchor = GetGroupAnchor(Group);
        if (Anchor) { Spots.Add({ FVector2D(Anchor->GetActorLocation()), FootprintOf(Group).RadiusCm() }); }
    }
    return Spots;
}

void ASandboxController::PlaceArranged(int32 Group, const FVector2D& Anchor, float Yaw)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const TArray<ASandboxDummy*> Members = GetGroupMembers(Group);
    if (!Map || Members.Num() == 0) { return; }
    const FVector From = Members[0]->GetActorLocation();
    const FArmyFootprint Footprint = FootprintOf(Group);
    for (int32 i = 0; i < Members.Num() && i < Footprint.Offsets.Num(); ++i)
    {
        const float Above = Members[i]->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;
        Members[i]->SetActorLocationAndRotation(Map->GroundPoint(Anchor + Footprint.Offsets[i].GetRotated(Yaw)) + FVector(0.f, 0.f, Above),
            FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
        Members[i]->GetCharacterMovement()->StopMovementImmediately();
    }
    // The controlled figure faces as the view does.
    if (Group == GetActiveGroup())
    {
        FRotator View = GetControlRotation();
        View.Yaw = Yaw;
        SetControlRotation(View);
    }
    Commands->Relocated(Group, From);
}

EArmyDrop ASandboxController::MoveArranged(int32 Group, const FVector2D& To)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const ASandboxDummy* Anchor = GetGroupAnchor(Group);
    if (!IsArranging() || !Map || !Anchor) { return EArmyDrop::Outside; }
    TArray<FArmySpot> Spots = ArrangedSpots();
    Spots[Group].Position = To;
    const float Yaw = Anchor->GetActorRotation().Yaw;
    const FMapPathfinder& Paths = Map->GetPathfinder();
    const EArmyDrop Drop = ArmyCheckDrop(Map->GetPlan().StartZones[0], Spots, Group, FootprintOf(Group), Yaw,
        [&Paths](const FVector2D& P, float Radius) { return Paths.NearestOpen(P, Radius).Equals(P, 1.0); });
    switch (Drop)
    {
    case EArmyDrop::Ok: PlaceArranged(Group, To, Yaw); break;
    case EArmyDrop::Outside: Notify(TEXT("Stay inside your start area")); break;
    case EArmyDrop::Overlaps: Notify(TEXT("Too close to another group")); break;
    case EArmyDrop::Blocked: Notify(TEXT("No room to stand there")); break;
    }
    return Drop;
}

bool ASandboxController::TurnArranged(int32 Group, float Yaw)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const ASandboxDummy* Anchor = GetGroupAnchor(Group);
    if (!IsArranging() || !Map || !Anchor) { return false; }
    const FVector2D At(Anchor->GetActorLocation());
    const FMapPathfinder& Paths = Map->GetPathfinder();
    const FArmyFootprint Footprint = FootprintOf(Group);
    for (const FVector2D& Offset : Footprint.Offsets)
    {
        const FVector2D P = At + Offset.GetRotated(Yaw);
        if (!Paths.NearestOpen(P, Footprint.BodyRadiusCm).Equals(P, 1.0))
        {
            Notify(TEXT("No room to face that way"));
            return false;
        }
    }
    PlaceArranged(Group, At, Yaw);
    return true;
}

void ASandboxController::KeepLayout()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return; }
    const FVector2D Middle = Map->GetPlan().StartZones[0].GetCenter();
    Layout.Reset();
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        const ASandboxDummy* Anchor = GetGroupAnchor(Group);
        if (!Anchor) { return; }
        Layout.Add({ FVector2D(Anchor->GetActorLocation()) - Middle, static_cast<float>(Anchor->GetActorRotation().Yaw) });
    }
    LayoutTeam = Team;
}

void ASandboxController::ApplyLayout()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map || Layout.Num() != GetGroupCount() || LayoutTeam.Army != Team.Army || LayoutTeam.Units != Team.Units) { return; }
    const FBox2D Zone = Map->GetPlan().StartZones[0];
    TArray<FArmyFootprint> Footprints;
    TArray<FVector2D> Wanted;
    for (int32 Group = 0; Group < Layout.Num(); ++Group)
    {
        FArmyFootprint Footprint = FootprintOf(Group);
        for (FVector2D& Offset : Footprint.Offsets) { Offset = Offset.GetRotated(Layout[Group].Yaw); }
        Footprints.Add(Footprint);
        Wanted.Add(Zone.GetCenter() + Layout[Group].Offset);
    }
    const FMapPathfinder& Paths = Map->GetPathfinder();
    // Water was the player's choice where it was, so it is not avoided again.
    const TArray<FVector2D> Spots = ArmyStartLayout(Zone, Footprints, Wanted,
        [&Paths](const FVector2D& P, float Radius) { return Paths.NearestOpen(P, Radius).Equals(P, 1.0); },
        [](const FVector2D&) { return false; });
    for (int32 Group = 0; Group < Spots.Num(); ++Group) { PlaceArranged(Group, Spots[Group], Layout[Group].Yaw); }
}

void ASandboxController::BeginMatch()
{
    if (!IsArranging()) { return; }
    KeepLayout();
    bOrdering = false;
    bHasPreview = false;
    CommandMask = 0;
    CurrentStep = ESandboxStep::Match;
    ShowScreen();
    Commands->Release();
    EnemyCommands->Release();
    // Sight starts now, from nothing.
    Sight->SetSides(Commands, EnemyCommands);
}

void ASandboxController::LeaveArranging()
{
    if (!IsArranging()) { return; }
    KeepLayout();
    KeptEnemy = CurrentEnemy;
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (Map && Mode) { Mode->SetNextSeed(Map->GetPlan().Seed); }
    EnterTeamBuilder();
}
