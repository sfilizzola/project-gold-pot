#include "Orders/GroupTargeting.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SkirmishCharacter.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Movement/SkirmishFormation.h"
#include "Engine/World.h"
#include "EngineUtils.h"

FGroupTargetPick SkirmishFindGroupTarget(TConstArrayView<ASkirmishCharacter*> Members, FGroupEngageQuery Query,
    const FVector& Post, float PostYaw, TConstArrayView<int32> SkippedGroups)
{
    if (Members.Num() == 0) { return {}; }
    const ASkirmishCharacter& Anchor = *Members[0];
    UWorld* World = Anchor.GetWorld();
    const FArmySightRules& Rules = UArmyRulesSettings::GetRules().Sight;
    Query.bShoots = Anchor.GetReach().bShoots;
    Query.SightCm = Anchor.GetReach().SightCm;
    Query.RangeCm = Anchor.GetReach().RangeCm;
    Query.GuardFraction = Rules.GuardZoneFraction;
    Query.BreakOffCm = Rules.EngageBreakOffCm;
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Anchor.GetBodyScale());
    for (int32 i = 0; i < Members.Num(); ++i)
    {
        const float Radius = SkirmishBodyRadiusCm(*Members[i]);
        Query.CurrentSpots.Add({ FVector2D(Members[i]->GetActorLocation()), Radius });
        Query.PostSpots.Add({ FVector2D(Post) + Offsets[i].GetRotated(PostYaw), Radius });
    }

    // The enemy Groups in the team's sight; Figures runs alongside.
    TArray<FGroupEngageEnemy> Enemies;
    TArray<TArray<ASkirmishCharacter*>> Figures;
    TSet<int32> InHand;   // those some member can hit from where it is
    for (TActorIterator<ASkirmishCharacter> It(World); It; ++It)
    {
        ASkirmishCharacter* Enemy = *It;
        if (!IsValid(Enemy) || Enemy->IsDead() || !Anchor.IsHostileTo(*Enemy) || !Enemy->IsSeen()) { continue; }
        const int32 Id = Enemy->GetGroupId();
        // One given up as unreachable stays out, unless it has reached a charge, which turns on it.
        if (SkippedGroups.Contains(Id) && !(Query.Order == EGroupOrder::Charge && Members.ContainsByPredicate([World, Enemy](const ASkirmishCharacter* Member)
            { return SkirmishGapCm(*Member, *Enemy) <= Member->GetReach().MeleeCm && !SkirmishShotBlocked(World, *Member, *Enemy); }))) { continue; }
        int32 At = Enemies.IndexOfByPredicate([Id](const FGroupEngageEnemy& Each) { return Each.Group == Id; });
        if (At == INDEX_NONE)
        {
            At = Enemies.AddDefaulted();
            Enemies[At].Group = Id;
            Figures.AddDefaulted();
        }
        Enemies[At].Figures.Add({ FVector2D(Enemy->GetActorLocation()), static_cast<float>(SkirmishBodyRadiusCm(*Enemy)) });
        Figures[At].Add(Enemy);
    }

    for (int32 i = 0; i < Enemies.Num(); ++i)
    {
        FGroupEngageEnemy& Group = Enemies[i];
        for (const ASkirmishCharacter* Enemy : Figures[i])
        {
            for (const ASkirmishCharacter* Member : Members) { Group.bContact |= SkirmishGapCm(*Member, *Enemy) <= Member->GetReach().MeleeCm; }
        }
        // One too far to be taken on costs no traces.
        if (!SkirmishEngageGapCm(Query, Group)) { continue; }
        for (const ASkirmishCharacter* Enemy : Figures[i])
        {
            for (const ASkirmishCharacter* Member : Members)
            {
                const double Gap = SkirmishGapCm(*Member, *Enemy);
                const bool bByHand = Gap <= Member->GetReach().MeleeCm;
                const bool bByShot = Member->GetReach().bShoots && Gap <= Member->GetReach().RangeCm;
                // Traced only while the answer can still change something.
                // A charge does not rank by line, so it traces only for one it can reach.
                const bool bNews = (!Group.bClearLine && Query.Order != EGroupOrder::Charge) || (bByHand && !InHand.Contains(Group.Group)) || ((bByHand || bByShot) && !Group.bCanStrikeNow);
                if (!bNews || SkirmishShotBlocked(World, *Member, *Enemy)) { continue; }
                Group.bClearLine = true;
                Group.bCanStrikeNow |= bByHand || bByShot;
                if (bByHand) { InHand.Add(Group.Group); }
            }
        }
    }

    bool bStrikesNow = false;
    const int32 Chosen = SkirmishChooseGroupTarget(Query, Enemies, bStrikesNow);
    const int32 At = Enemies.IndexOfByPredicate([Chosen](const FGroupEngageEnemy& Each) { return Each.Group == Chosen; });
    if (At == INDEX_NONE) { return {}; }
    FGroupTargetPick Pick;
    double Nearest = TNumericLimits<double>::Max();
    for (ASkirmishCharacter* Figure : Figures[At])
    {
        const double Distance = FVector::DistSquared2D(Figure->GetActorLocation(), Anchor.GetActorLocation());
        if (Distance < Nearest) { Nearest = Distance; Pick.Target = Figure; }
    }
    // Going at it, one that hits harder by hand is not in place until it can hit.
    Pick.bCanStrike = Query.Order != EGroupOrder::Defend && !Anchor.GetReach().bPrefersShooting ? InHand.Contains(Chosen) : bStrikesNow;
    return Pick;
}
