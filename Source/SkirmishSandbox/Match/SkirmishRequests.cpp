#include "Match/SkirmishRequests.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Match/SkirmishMatchComponent.h"
#include "Movement/SkirmishFormation.h"
#include "Orders/GroupCommandComponent.h"

namespace
{
    // A Group that is on the field with health left. Any index may be asked.
    bool IsStanding(const USkirmishRosterComponent& Roster, int32 Group)
    {
        return Roster.GetAnchor(Group) && Roster.GetHealth(Group) > 0;
    }

    bool ApplyOrder(const USkirmishMatchComponent& Match, int32 Side, const FSkirmishRequest& Request, bool bArranging)
    {
        if (Request.Order > static_cast<uint8>(EGroupOrder::Attack) || Request.Goal.ContainsNaN()
            || (Request.bHasYaw && !FMath::IsFinite(Request.Yaw))) { return false; }
        // Arranging, the controlled Group is placed by hand.
        if (bArranging && Request.Group == Match.GetSideCommands(Side)->GetControlled()) { return false; }
        FGroupOrder Order;
        Order.Kind = static_cast<EGroupOrder>(Request.Order);
        Order.Goal = Request.Goal;
        if (Order.Kind != EGroupOrder::Follow && Order.Kind != EGroupOrder::AttackTarget)
        {
            // With no map there is no edge to clamp to, so no goal is taken.
            const AGeneratedMap* Map = AGeneratedMap::Find(Match.GetWorld());
            if (!Map) { return false; }
            const double Edge = Map->GetPlan().SizeCm * 0.5;
            Order.Goal = Map->GroundPoint(FVector2D(FMath::Clamp(Request.Goal.X, -Edge, Edge), FMath::Clamp(Request.Goal.Y, -Edge, Edge)));
        }
        if (Request.bHasYaw) { Order.Yaw = FRotator::NormalizeAxis(Request.Yaw); }
        if (Order.Kind == EGroupOrder::Follow) { Order.Leader = Request.Leader; }
        if (Order.Kind == EGroupOrder::AttackTarget)
        {
            // Issue refuses a dead one.
            ASkirmishCharacter* Target = Request.Target.Get();
            // GroupIndexOf goes by Group id alone, which both sides use: check the side first.
            if (!IsValid(Target) || Target->GetSide() == Side || !Target->IsSeen()
                || Match.GetSideCommands(1 - Side)->GetRoster()->GroupIndexOf(Target) == INDEX_NONE) { return false; }
            Order.Target = Target;
        }
        return Match.GetSideCommands(Side)->Issue(Request.Group, Order, Request.bExplicit);
    }

    // X and movement input are about the controlled Group alone.
    bool ApplyTakeover(const USkirmishMatchComponent& Match, int32 Side, const FSkirmishRequest& Request, bool bArranging)
    {
        UGroupCommandComponent& Commands = *Match.GetSideCommands(Side);
        if (bArranging || Request.Group != Commands.GetControlled()) { return false; }
        if (Request.Kind == static_cast<uint8>(ESkirmishRequest::TakeHand)) { Commands.TakeControlledInHand(); }
        else { Commands.NotifyControlledMove(Match.GetWorld()->GetTimeSeconds()); }
        return true;
    }

    bool ApplyPick(const USkirmishMatchComponent& Match, int32 Side, const FSkirmishRequest& Request)
    {
        if (Request.EnemyGroup != INDEX_NONE)
        {
            const USkirmishRosterComponent& Enemy = *Match.GetSideCommands(1 - Side)->GetRoster();
            if (!IsStanding(Enemy, Request.EnemyGroup)
                || !Enemy.GetMembers(Request.EnemyGroup).ContainsByPredicate([](const ASkirmishCharacter* Figure) { return Figure->IsSeen(); })) { return false; }
        }
        Match.GetBattle()->Pick(Side, Request.Group, Request.EnemyGroup);
        return true;
    }

    bool ApplyPlace(const USkirmishMatchComponent& Match, int32 Side, const FSkirmishRequest& Request)
    {
        if (Request.Goal.ContainsNaN() || (Request.bHasYaw && !FMath::IsFinite(Request.Yaw))) { return false; }
        const ASkirmishCharacter* Anchor = Match.GetSideCommands(Side)->GetRoster()->GetAnchor(Request.Group);
        const float Yaw = Request.bHasYaw ? FRotator::NormalizeAxis(Request.Yaw) : static_cast<float>(Anchor->GetActorRotation().Yaw);
        const FVector2D To(Request.Goal);
        return SkirmishCheckPlace(Match, Side, Request.Group, To, Yaw) == ESkirmishDrop::Ok
            && SkirmishPlaceGroup(Match, Side, Request.Group, To, Yaw);
    }
}

bool SkirmishApplyRequest(USkirmishMatchComponent& Match, int32 Side, const FSkirmishRequest& Request, bool bArranging)
{
    if ((Side != 0 && Side != 1) || !IsStanding(*Match.GetSideCommands(Side)->GetRoster(), Request.Group)) { return false; }
    switch (static_cast<ESkirmishRequest>(Request.Kind))
    {
    case ESkirmishRequest::Order: return ApplyOrder(Match, Side, Request, bArranging);
    case ESkirmishRequest::TakeHand:
    case ESkirmishRequest::MoveInput: return ApplyTakeover(Match, Side, Request, bArranging);
    case ESkirmishRequest::HoldFire: Match.GetSideCommands(Side)->SetHoldFire(Request.Group, Request.bOn); return true;
    case ESkirmishRequest::Pick: return ApplyPick(Match, Side, Request);
    case ESkirmishRequest::Place: return bArranging && ApplyPlace(Match, Side, Request);
    default: return false;
    }
}

FSkirmishFootprint SkirmishFootprintOf(const USkirmishRosterComponent& Roster, int32 Group)
{
    FSkirmishFootprint Out;
    const TArray<ASkirmishCharacter*> Members = Roster.GetMembers(Group);
    if (Members.Num() == 0) { return Out; }
    Out.Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Members[0]->GetBodyScale());
    Out.BodyRadiusCm = Members[0]->GetCapsuleComponent()->GetScaledCapsuleRadius();
    return Out;
}

TArray<FSkirmishSpot> SkirmishArrangedSpots(const USkirmishRosterComponent& Roster)
{
    TArray<FSkirmishSpot> Spots;
    for (int32 Group = 0; Group < Roster.GetGroupCount(); ++Group)
    {
        const ASkirmishCharacter* Anchor = Roster.GetAnchor(Group);
        Spots.Add(Anchor ? FSkirmishSpot{ FVector2D(Anchor->GetActorLocation()), SkirmishFootprintOf(Roster, Group).RadiusCm() }
            : FSkirmishSpot{ FVector2D(1.e12, 1.e12), 0.0 });
    }
    return Spots;
}

ESkirmishDrop SkirmishCheckPlace(const USkirmishMatchComponent& Match, int32 Side, int32 Group, const FVector2D& To, float Yaw)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(Match.GetWorld());
    const USkirmishRosterComponent& Roster = *Match.GetSideCommands(Side)->GetRoster();
    if (!Map || !Roster.GetAnchor(Group)) { return ESkirmishDrop::Outside; }
    TArray<FSkirmishSpot> Spots = SkirmishArrangedSpots(Roster);
    Spots[Group].Position = To;
    const FMapPathfinder& Paths = Map->GetPathfinder(Side);
    return SkirmishCheckDrop(Map->GetPlan().StartZones[Side], Spots, Group, SkirmishFootprintOf(Roster, Group), Yaw,
        [&Paths](const FVector2D& P, float Radius) { return Paths.IsOpen(P, Radius, nullptr, 1.0); });
}

bool SkirmishCanFace(const USkirmishMatchComponent& Match, int32 Side, int32 Group, float Yaw)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(Match.GetWorld());
    const USkirmishRosterComponent& Roster = *Match.GetSideCommands(Side)->GetRoster();
    const ASkirmishCharacter* Anchor = Roster.GetAnchor(Group);
    if (!Map || !Anchor) { return false; }
    const FVector2D At(Anchor->GetActorLocation());
    const FMapPathfinder& Paths = Map->GetPathfinder(Side);
    const FSkirmishFootprint Footprint = SkirmishFootprintOf(Roster, Group);
    for (const FVector2D& Offset : Footprint.Offsets)
    {
        if (!Paths.IsOpen(At + Offset.GetRotated(Yaw), Footprint.BodyRadiusCm, nullptr, 1.0)) { return false; }
    }
    return true;
}

bool SkirmishPlaceGroup(const USkirmishMatchComponent& Match, int32 Side, int32 Group, const FVector2D& Anchor, float Yaw)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(Match.GetWorld());
    UGroupCommandComponent& Commands = *Match.GetSideCommands(Side);
    const TArray<ASkirmishCharacter*> Members = Commands.GetRoster()->GetMembers(Group);
    if (!Map || Members.Num() == 0) { return false; }
    const FVector From = Members[0]->GetActorLocation();
    const FSkirmishFootprint Footprint = SkirmishFootprintOf(*Commands.GetRoster(), Group);
    for (int32 i = 0; i < Members.Num() && i < Footprint.Offsets.Num(); ++i)
    {
        const float Above = Members[i]->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;
        Members[i]->SetActorLocationAndRotation(Map->GroundPoint(Anchor + Footprint.Offsets[i].GetRotated(Yaw)) + FVector(0.f, 0.f, Above),
            FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
        Members[i]->GetCharacterMovement()->StopMovementImmediately();
    }
    Commands.Relocated(Group, From);
    return true;
}

FSkirmishLayout SkirmishLayoutOf(const USkirmishMatchComponent& Match, int32 Side, const FArmyTeam& Team)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(Match.GetWorld());
    if (!Map) { return {}; }
    const double Turn = Side == 0 ? 1.0 : -1.0;
    const USkirmishRosterComponent& Roster = *Match.GetSideCommands(Side)->GetRoster();
    FSkirmishLayout Layout;
    Layout.Team = Team;
    for (int32 Group = 0; Group < Roster.GetGroupCount(); ++Group)
    {
        const ASkirmishCharacter* Anchor = Roster.GetAnchor(Group);
        if (!Anchor) { return {}; }
        Layout.Groups.Add({ (FVector2D(Anchor->GetActorLocation()) - Map->GetPlan().StartZones[Side].GetCenter()) * Turn,
            static_cast<float>(Anchor->GetActorRotation().Yaw) - (Side == 0 ? 0.f : 180.f) });
    }
    return Layout;
}

void SkirmishApplyLayout(const USkirmishMatchComponent& Match, int32 Side, const FArmyTeam& Team, const FSkirmishLayout& Layout)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(Match.GetWorld());
    const USkirmishRosterComponent& Roster = *Match.GetSideCommands(Side)->GetRoster();
    if (!Map || Layout.Groups.Num() != Roster.GetGroupCount() || Layout.Team.Army != Team.Army || Layout.Team.Units != Team.Units) { return; }
    const FBox2D Zone = Map->GetPlan().StartZones[Side];
    const double Turn = Side == 0 ? 1.0 : -1.0;
    TArray<FSkirmishFootprint> Footprints;
    TArray<FVector2D> Wanted;
    TArray<float> Yaws;
    for (int32 Group = 0; Group < Layout.Groups.Num(); ++Group)
    {
        Yaws.Add(FRotator::NormalizeAxis(Layout.Groups[Group].Yaw + (Side == 0 ? 0.f : 180.f)));
        FSkirmishFootprint Footprint = SkirmishFootprintOf(Roster, Group);
        for (FVector2D& Offset : Footprint.Offsets) { Offset = Offset.GetRotated(Yaws[Group]); }
        Footprints.Add(Footprint);
        Wanted.Add(Zone.GetCenter() + Layout.Groups[Group].Offset * Turn);
    }
    const FMapPathfinder& Paths = Map->GetPathfinder(Side);
    // Water was the player's choice where it was, so it is not avoided again.
    const TArray<FVector2D> Spots = SkirmishStartLayout(Zone, Footprints, Wanted,
        [&Paths](const FVector2D& P, float Radius) { return Paths.IsOpen(P, Radius, nullptr, 1.0); },
        [](const FVector2D&) { return false; });
    for (int32 Group = 0; Group < Spots.Num(); ++Group) { SkirmishPlaceGroup(Match, Side, Group, Spots[Group], Yaws[Group]); }
}
