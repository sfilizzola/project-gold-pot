#include "ArmySightComponent.h"
#include "ArmyFieldQueries.h"
#include "ArmyRulesSettings.h"
#include "GeneratedMap.h"
#include "GroupCommandComponent.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
#include "Engine/World.h"

namespace
{
    constexpr float RefreshSeconds = 0.1f;

    // Whether any living Group of Viewers spots any of these figures. With By, every Group that does is listed.
    bool AnySpots(UWorld* World, const UGroupCommandComponent& Viewers, const TArray<ASandboxDummy*>& Targets,
        const TArray<FArmyPine>& Pines, const FArmyRules& Rules, TArray<int32>* By = nullptr)
    {
        bool bAny = false;
        for (int32 Group = 0; Group < Viewers.GetGroupCount(); ++Group)
        {
            const FArmyUnitType* Unit = Viewers.GetUnit(Group);
            if (!Unit || Viewers.GetHealth(Group) <= 0) { continue; }
            // Farther than this it spots nothing whatever the ground, so nothing need be traced.
            const double MostCm = ArmySpotCm(Unit->Stats, false, true, Rules.Sight);
            bool bThis = false;
            for (const ASandboxDummy* Viewer : Viewers.GetMembers(Group))
            {
                for (const ASandboxDummy* Target : Targets)
                {
                    FArmySightContext Context;
                    Context.DistanceCm = FMath::Max(0.0, FVector::Dist2D(Viewer->GetActorLocation(), Target->GetActorLocation())
                        - ArmyBodyRadiusCm(*Viewer) - ArmyBodyRadiusCm(*Target));
                    Context.bContact = Context.DistanceCm <= Rules.Field.ContactCm;
                    if (!Context.bContact)
                    {
                        if (Context.DistanceCm > MostCm) { continue; }
                        Context.bObserverHigher = ArmyFeetZ(*Viewer) - ArmyFeetZ(*Target) >= Rules.Field.HigherGroundCm;
                        Context.bTrees = ArmyInTrees(Pines, Viewer->GetActorLocation(), Target->GetActorLocation(), Rules.Field.TreeNearCm);
                        Context.bBlocked = ArmyShotBlocked(World, *Viewer, *Target);
                    }
                    if (ArmySpots(Unit->Stats, Context, Rules.Sight)) { bThis = true; break; }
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

void UArmySightComponent::SetSides(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy)
{
    Sides[0] = Player;
    Sides[1] = Enemy;
    Watched[0].Reset();
    Watched[1].Reset();
    Quiet = FArmyQuietClock();
    bBlowLanded = false;
    SinceRefresh = 0.f;
    Refresh(0.f);
}

UArmySightComponent::FWatched& UArmySightComponent::WatchedOf(int32 Side, int32 Group)
{
    if (Watched[Side].Num() <= Group) { Watched[Side].SetNum(Group + 1); }
    return Watched[Side][Group];
}

void UArmySightComponent::NoteAttack(int32 Side, int32 Group)
{
    if ((Side == 0 || Side == 1) && Group >= 0) { WatchedOf(Side, Group).bAttacked = true; }
}

void UArmySightComponent::Advance(float DeltaSeconds)
{
    SinceRefresh += DeltaSeconds;
    if (SinceRefresh < RefreshSeconds) { return; }
    Refresh(SinceRefresh);
    SinceRefresh = 0.f;
}

void UArmySightComponent::Refresh(float DeltaSeconds)
{
    UWorld* World = GetWorld();
    if (!World || !Sides[0] || !Sides[1]) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    Quiet.Update(DeltaSeconds, bBlowLanded);
    bBlowLanded = false;
    const bool bEveryone = bRevealAll || (!bNoQuietReveal && Quiet.IsRevealing(Rules.Match));
    const TArray<FArmyPine> Pines = ArmyGatherPines(World);
    bool bEnemiesChanged = false;
    // An enemy Group come into view for the first time, and who spotted it: one notice however many there are.
    bool bNewEnemy = false;
    int32 NewSpotter = INDEX_NONE;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        for (int32 Group = 0; Group < Sides[Side]->GetGroupCount(); ++Group)
        {
            FWatched& Watch = WatchedOf(Side, Group);
            const TArray<ASandboxDummy*> Members = Sides[Side]->GetMembers(Group);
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
            for (ASandboxDummy* Member : Members)
            {
                bEnemiesChanged |= Side == 1 && Member->IsSeen() != Watch.Knowledge.bVisible;
                Member->SetSeen(Watch.Knowledge.bVisible);
            }
        }
    }
    // With everyone shown there is nothing to report.
    ASandboxController* Controller = Cast<ASandboxController>(GetOwner());
    if (bNewEnemy && !bRevealAll && Controller) { Controller->NoteEnemySighted(NewSpotter); }
    // A hidden enemy takes no room on the player's paths, which would give it away.
    if (bEnemiesChanged) { AGeneratedMap::UpdateBlocks(World); }
}

TArray<FArmyMarker> UArmySightComponent::GetMarkers(int32 ViewerSide) const
{
    TArray<FArmyMarker> Markers;
    if (ViewerSide != 0 && ViewerSide != 1) { return Markers; }
    const int32 Side = 1 - ViewerSide;
    const float Seconds = UArmyRulesSettings::GetRules().Sight.MarkerSeconds;
    for (int32 Group = 0; Group < Watched[Side].Num(); ++Group)
    {
        const FArmyKnowledge& Knowledge = Watched[Side][Group].Knowledge;
        const ASandboxDummy* Anchor = Sides[Side] ? Sides[Side]->GetAnchor(Group) : nullptr;
        if (!Anchor || !Knowledge.HasMarker()) { continue; }
        // The height of the ground it stood on is near enough the one it stands on now.
        Markers.Add({ FVector(Knowledge.LastSeen.X, Knowledge.LastSeen.Y, Anchor->GetActorLocation().Z),
            Knowledge.MarkerLeft / FMath::Max(Seconds, KINDA_SMALL_NUMBER) });
    }
    return Markers;
}
