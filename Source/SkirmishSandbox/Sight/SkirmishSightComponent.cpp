#include "Sight/SkirmishSightComponent.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Army/ArmyRulesSettings.h"
#include "Map/GeneratedMap.h"
#include "Orders/GroupCommandComponent.h"
#include "Player/SkirmishController.h"
#include "Characters/SkirmishCharacter.h"
#include "Engine/World.h"

namespace
{
    constexpr float RefreshSeconds = 0.1f;

    // Scouting: lines traced a frame, and cells passed over for each line allowed, so a frame's work has a limit.
    constexpr int32 ScoutTraces = 256;
    constexpr int32 ScoutCellsPerTrace = 8;
    // The cells are walked in steps of this prime, so the ground clears evenly and not in stripes.
    constexpr int32 ScoutStride = 3701;
    // The figure imagined on a cell.
    constexpr double ScoutBodyCm = 90.0;
    constexpr double ScoutRadiusCm = 40.0;
    // A line that ends this near the middle of a blocked cell has hit what stands there.
    constexpr double ScoutFaceCm = 400.0;

    // One figure looks for its Group.
    struct FScoutEye
    {
        const ASkirmishCharacter* Viewer;
        FArmyStats Stats;
        FVector At;
        double FeetZ;
        double RadiusCm;
    };

    // Whether any living Group of Viewers spots any of these figures. With By, every Group that does is listed.
    bool AnySpots(UWorld* World, const UGroupCommandComponent& Viewers, const TArray<ASkirmishCharacter*>& Targets,
        const TArray<FSkirmishPine>& Pines, const FArmyRules& Rules, TArray<int32>* By = nullptr)
    {
        bool bAny = false;
        for (int32 Group = 0; Group < Viewers.GetGroupCount(); ++Group)
        {
            const FArmyUnitType* Unit = Viewers.GetUnit(Group);
            if (!Unit || Viewers.GetHealth(Group) <= 0) { continue; }
            // Farther than this it spots nothing whatever the ground, so nothing need be traced.
            const double MostCm = SkirmishSpotCm(Unit->Stats, false, true, Rules.Sight);
            bool bThis = false;
            for (const ASkirmishCharacter* Viewer : Viewers.GetMembers(Group))
            {
                for (const ASkirmishCharacter* Target : Targets)
                {
                    FSkirmishSightContext Context;
                    Context.DistanceCm = FMath::Max(0.0, FVector::Dist2D(Viewer->GetActorLocation(), Target->GetActorLocation())
                        - SkirmishBodyRadiusCm(*Viewer) - SkirmishBodyRadiusCm(*Target));
                    Context.bContact = Context.DistanceCm <= Rules.Field.ContactCm;
                    if (!Context.bContact)
                    {
                        if (Context.DistanceCm > MostCm) { continue; }
                        Context.bObserverHigher = SkirmishFeetZ(*Viewer) - SkirmishFeetZ(*Target) >= Rules.Field.HigherGroundCm;
                        Context.bTrees = SkirmishInTrees(Pines, Viewer->GetActorLocation(), Target->GetActorLocation(), Rules.Field.TreeNearCm);
                        Context.bBlocked = SkirmishShotBlocked(World, *Viewer, *Target);
                    }
                    if (SkirmishSpots(Unit->Stats, Context, Rules.Sight)) { bThis = true; break; }
                }
                if (bThis) { break; }
            }
            if (!bThis) { continue; }
            if (!By) { return true; }
            By->Add(Group);
            bAny = true;
        }
        return bAny;
    }
}

void USkirmishSightComponent::SetSides(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy)
{
    Sides[0] = Player;
    Sides[1] = Enemy;
    Watched[0].Reset();
    Watched[1].Reset();
    Quiet = FSkirmishQuietClock();
    bBlowLanded = false;
    SinceRefresh = 0.f;
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    Scouted.Reset(Map ? Map->GetPlan().SizeCm : 0.f);
    ScoutCursor = 0;
    Refresh(0.f);
}

USkirmishSightComponent::FWatched& USkirmishSightComponent::WatchedOf(int32 Side, int32 Group)
{
    if (Watched[Side].Num() <= Group) { Watched[Side].SetNum(Group + 1); }
    return Watched[Side][Group];
}

void USkirmishSightComponent::NoteAttack(int32 Side, int32 Group)
{
    if ((Side == 0 || Side == 1) && Group >= 0) { WatchedOf(Side, Group).bAttacked = true; }
}

void USkirmishSightComponent::Advance(float DeltaSeconds)
{
    // Placing a unit in the sandbox is like arranging: the fight, and the scouting, start later.
    const ASkirmishController* Controller = Cast<ASkirmishController>(GetOwner());
    if (!bRevealAll && !(Controller && Controller->IsSandboxHeld())) { ScoutGround(ScoutTraces); }
    SinceRefresh += DeltaSeconds;
    if (SinceRefresh < RefreshSeconds) { return; }
    Refresh(SinceRefresh);
    SinceRefresh = 0.f;
}

void USkirmishSightComponent::Refresh(float DeltaSeconds)
{
    UWorld* World = GetWorld();
    if (!World || !Sides[0] || !Sides[1]) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    Quiet.Update(DeltaSeconds, bBlowLanded);
    bBlowLanded = false;
    const bool bEveryone = bRevealAll || (!bNoQuietReveal && Quiet.IsRevealing(Rules.Match));
    const TArray<FSkirmishPine> Pines = SkirmishGatherPines(World);
    bool bEnemiesChanged = false;
    // An enemy Group come into view for the first time, and who spotted it: one notice however many there are.
    bool bNewEnemy = false;
    int32 NewSpotter = INDEX_NONE;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        for (int32 Group = 0; Group < Sides[Side]->GetGroupCount(); ++Group)
        {
            FWatched& Watch = WatchedOf(Side, Group);
            const TArray<ASkirmishCharacter*> Members = Sides[Side]->GetMembers(Group);
            // Wiped out: no marker is left.
            if (Members.Num() == 0)
            {
                Watch = FWatched();
                continue;
            }
            // Who saw it first matters only as it comes into view.
            TArray<int32> First;
            const bool bSpotted = bEveryone || AnySpots(World, *Sides[1 - Side], Members, Pines, Rules,
                Watch.Knowledge.bVisible ? nullptr : &First);
            const FVector At = Members[0]->GetActorLocation();
            Watch.Knowledge.Update(DeltaSeconds, bSpotted, Watch.bAttacked, FVector2D(At), Rules.Sight);
            Watch.bAttacked = false;
            for (const int32 By : First) { Sides[1 - Side]->NoteSpotted(By, At); }
            if (Side == 1 && Watch.Knowledge.bVisible && !Watch.bEverSeen)
            {
                Watch.bEverSeen = true;
                bNewEnemy = true;
                if (NewSpotter == INDEX_NONE && First.Num() > 0) { NewSpotter = First[0]; }
            }
            for (ASkirmishCharacter* Member : Members)
            {
                bEnemiesChanged |= Side == 1 && Member->IsSeen() != Watch.Knowledge.bVisible;
                Member->SetSeen(Watch.Knowledge.bVisible);
            }
        }
    }
    // With everyone shown there is nothing to report.
    ASkirmishController* Controller = Cast<ASkirmishController>(GetOwner());
    if (bNewEnemy && !bRevealAll && Controller) { Controller->NoteEnemySighted(NewSpotter); }
    // A hidden enemy takes no room on the player's paths, which would give it away.
    if (bEnemiesChanged) { AGeneratedMap::UpdateBlocks(World); }
}

int32 USkirmishSightComponent::ScoutGround(int32 MaxTraces)
{
    UWorld* World = GetWorld();
    const AGeneratedMap* Map = AGeneratedMap::Find(World);
    const float SizeCm = Map ? Map->GetPlan().SizeCm : 0.f;
    if (SizeCm != Scouted.GetSizeCm())
    {
        Scouted.Reset(SizeCm);
        ScoutCursor = 0;
    }
    if (Scouted.Num() == 0 || !Sides[0]) { return 0; }

    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    TArray<FScoutEye> Eyes;
    for (int32 Group = 0; Group < Sides[0]->GetGroupCount(); ++Group)
    {
        const FArmyUnitType* Unit = Sides[0]->GetUnit(Group);
        const TArray<ASkirmishCharacter*> Members = Sides[0]->GetMembers(Group);
        if (!Unit || Members.Num() == 0 || Sides[0]->GetHealth(Group) <= 0) { continue; }
        const ASkirmishCharacter& Viewer = *Members[0];
        Eyes.Add({ &Viewer, Unit->Stats, Viewer.GetActorLocation(), SkirmishFeetZ(Viewer), SkirmishBodyRadiusCm(Viewer) });
    }
    if (Eyes.Num() == 0) { return 0; }

    int32 Traces = 0;
    TOptional<TArray<FSkirmishPine>> Pines;
    // The rules of AnySpots, for a figure standing on the cell. The line is traced last: it costs the most.
    const auto Sees = [&](const FScoutEye& Eye, const FVector& Feet)
    {
        FSkirmishSightContext Context;
        Context.DistanceCm = FMath::Max(0.0, FVector::Dist2D(Eye.At, Feet) - Eye.RadiusCm - ScoutRadiusCm);
        Context.bContact = Context.DistanceCm <= Rules.Field.ContactCm;
        if (Context.bContact) { return true; }
        Context.bObserverHigher = Eye.FeetZ - Feet.Z >= Rules.Field.HigherGroundCm;
        if (!SkirmishSpots(Eye.Stats, Context, Rules.Sight)) { return false; }
        // Near enough to be seen even among trees, there is no need to look for any.
        Context.bTrees = true;
        if (!SkirmishSpots(Eye.Stats, Context, Rules.Sight))
        {
            if (!Pines) { Pines = SkirmishGatherPines(World); }
            if (SkirmishInTrees(*Pines, Eye.At, Feet, Rules.Field.TreeNearCm)) { return false; }
        }
        ++Traces;
        FHitResult Hit;
        if (!SkirmishEyeBlocked(World, *Eye.Viewer, Feet + FVector(0, 0, ScoutBodyCm), Hit)) { return true; }
        // The near face of a wall or boulder is all anyone will see of it.
        return (Map->GetPlan().FlagsAt(FVector2D(Feet)) & Cell_Blocked) && FVector::Dist2D(Hit.ImpactPoint, Feet) <= ScoutFaceCm;
    };
    const int32 Cells = static_cast<int32>(FMath::Min<int64>(Scouted.Num(), int64(MaxTraces) * ScoutCellsPerTrace));
    for (int32 i = 0; i < Cells && MaxTraces - Traces >= Eyes.Num(); ++i)
    {
        const int32 Cell = ScoutCursor;
        ScoutCursor = (ScoutCursor + ScoutStride) % Scouted.Num();
        if (Scouted.IsCellSeen(Cell)) { continue; }
        const FVector Feet = Map->GroundPoint(Scouted.Centre(Cell));
        for (const FScoutEye& Eye : Eyes)
        {
            if (!Sees(Eye, Feet)) { continue; }
            Scouted.MarkSeen(Cell);
            break;
        }
    }
    return Traces;
}

TArray<FSkirmishMarker> USkirmishSightComponent::GetMarkers(int32 ViewerSide) const
{
    TArray<FSkirmishMarker> Markers;
    if (ViewerSide != 0 && ViewerSide != 1) { return Markers; }
    const int32 Side = 1 - ViewerSide;
    const float Seconds = UArmyRulesSettings::GetRules().Sight.MarkerSeconds;
    for (int32 Group = 0; Group < Watched[Side].Num(); ++Group)
    {
        const FSkirmishKnowledge& Knowledge = Watched[Side][Group].Knowledge;
        const ASkirmishCharacter* Anchor = Sides[Side] ? Sides[Side]->GetAnchor(Group) : nullptr;
        if (!Anchor || !Knowledge.HasMarker()) { continue; }
        // The height of the ground it stood on is near enough the one it stands on now.
        Markers.Add({ FVector(Knowledge.LastSeen.X, Knowledge.LastSeen.Y, Anchor->GetActorLocation().Z),
            Knowledge.MarkerLeft / FMath::Max(Seconds, KINDA_SMALL_NUMBER) });
    }
    return Markers;
}
