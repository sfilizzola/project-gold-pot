#include "Combat/ArmyBattleComponent.h"
#include "Combat/ArmyCombat.h"
#include "Combat/ArmyFieldQueries.h"
#include "Sight/ArmySightComponent.h"
#include "Player/SandboxController.h"
#include "Army/ArmyRulesSettings.h"
#include "Sight/ArmySight.h"
#include "Map/GeneratedMap.h"
#include "Orders/GroupCommandComponent.h"
#include "Characters/SandboxDummy.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    // Faster than this it is on the move.
    constexpr double StandingCmPerSecond = 10.0;

    struct FStanding
    {
        int32 Side = 0;
        int32 Group = 0;
        TArray<ASandboxDummy*> Members;
        FVector Centre = FVector::ZeroVector;
        FVector2D Facing = FVector2D(1, 0);
        bool bMoving = false;
    };

    struct FReach
    {
        double GapCm = TNumericLimits<double>::Max();
        const ASandboxDummy* Mine = nullptr;
        ASandboxDummy* Theirs = nullptr;
    };

    // The two nearest figures of two Groups, and the ground between their edges.
    FReach Between(const FStanding& A, const FStanding& B)
    {
        FReach Best;
        for (const ASandboxDummy* Mine : A.Members)
        {
            for (ASandboxDummy* Theirs : B.Members)
            {
                const double Gap = FMath::Max(0.0, FVector::Dist2D(Mine->GetActorLocation(), Theirs->GetActorLocation()) - ArmyBodyRadiusCm(*Mine) - ArmyBodyRadiusCm(*Theirs));
                if (Gap < Best.GapCm) { Best = { Gap, Mine, Theirs }; }
            }
        }
        return Best;
    }

    TArray<FStanding> Gather(UGroupCommandComponent* const (&Sides)[2])
    {
        TArray<FStanding> Out;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            for (int32 Group = 0; Sides[Side] && Group < Sides[Side]->GetGroupCount(); ++Group)
            {
                FStanding Standing;
                Standing.Side = Side;
                Standing.Group = Group;
                Standing.Members = Sides[Side]->GetMembers(Group);
                if (Standing.Members.Num() == 0 || Sides[Side]->GetHealth(Group) <= 0) { continue; }
                for (const ASandboxDummy* Member : Standing.Members) { Standing.Centre += Member->GetActorLocation() / Standing.Members.Num(); }
                const ASandboxDummy* Anchor = Standing.Members[0];
                const FVector2D Velocity(Anchor->GetVelocity());
                Standing.bMoving = Velocity.Size() > StandingCmPerSecond;
                Standing.Facing = Standing.bMoving ? Velocity.GetSafeNormal() : FVector2D(Anchor->GetActorForwardVector()).GetSafeNormal();
                Out.Add(MoveTemp(Standing));
            }
        }
        return Out;
    }
}

namespace
{
    // The nearest two figures within WithinCm with nothing solid between them; neither set if there are none.
    FReach ClearBetween(UWorld* World, const FStanding& A, const FStanding& B, double WithinCm)
    {
        TArray<FReach, TInlineAllocator<16>> Pairs;
        for (const ASandboxDummy* Mine : A.Members)
        {
            for (ASandboxDummy* Theirs : B.Members)
            {
                const double Gap = FMath::Max(0.0, FVector::Dist2D(Mine->GetActorLocation(), Theirs->GetActorLocation()) - ArmyBodyRadiusCm(*Mine) - ArmyBodyRadiusCm(*Theirs));
                if (Gap <= WithinCm) { Pairs.Add({ Gap, Mine, Theirs }); }
            }
        }
        Pairs.Sort([](const FReach& X, const FReach& Y) { return X.GapCm < Y.GapCm; });
        for (const FReach& Pair : Pairs)
        {
            if (!ArmyShotBlocked(World, *Pair.Mine, *Pair.Theirs)) { return Pair; }
        }
        return FReach();
    }
}

void UArmyBattleComponent::SetSides(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy)
{
    Sides[0] = Player;
    Sides[1] = Enemy;
    Reset();
}

void UArmyBattleComponent::Reset()
{
    Fights[0].Reset();
    Fights[1].Reset();
    Clock = 0.0;
}

UArmyBattleComponent::FGroupFight& UArmyBattleComponent::FightOf(int32 Side, int32 Group)
{
    if (Fights[Side].Num() <= Group) { Fights[Side].SetNum(Group + 1); }
    return Fights[Side][Group];
}

void UArmyBattleComponent::Pick(int32 PlayerGroup, int32 EnemyGroup)
{
    if (PlayerGroup >= 0) { FightOf(0, PlayerGroup).Pick = EnemyGroup; }
}

int32 UArmyBattleComponent::GetPick(int32 PlayerGroup) const
{
    return Fights[0].IsValidIndex(PlayerGroup) ? Fights[0][PlayerGroup].Pick : INDEX_NONE;
}

int32 UArmyBattleComponent::GetTarget(int32 Side, int32 Group) const
{
    return (Side == 0 || Side == 1) && Fights[Side].IsValidIndex(Group) ? Fights[Side][Group].Last : INDEX_NONE;
}

void UArmyBattleComponent::TellReached()
{
    const double ContactCm = UArmyRulesSettings::GetRules().Field.ContactCm;
    const TArray<FStanding> All = Gather({ Sides[0].Get(), Sides[1].Get() });
    for (const FStanding& Mine : All)
    {
        const bool bReached = All.ContainsByPredicate([&](const FStanding& Other)
        {
            return Other.Side != Mine.Side && Between(Mine, Other).GapCm <= ContactCm;
        });
        Sides[Mine.Side]->SetReached(Mine.Group, bReached);
    }
}

void UArmyBattleComponent::Advance(float DeltaSeconds)
{
    if (!Sides[0] || !Sides[1]) { return; }
    TellReached();
    const double Every = UArmyRulesSettings::GetRules().Combat.SecondsPerBlow;
    Clock += DeltaSeconds;
    // The tolerance keeps sixty frames of a sixtieth from falling short of a second.
    if (Clock < Every - 1e-4) { return; }
    // A long frame still strikes once.
    Clock = FMath::Fmod(FMath::Max(0.0, Clock - Every), Every);
    Resolve();
}

void UArmyBattleComponent::Resolve()
{
    UWorld* World = GetWorld();
    if (!World || !Sides[0] || !Sides[1]) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    TArray<FStanding> All = Gather({ Sides[0].Get(), Sides[1].Get() });
    const TArray<FArmyPine> Pines = ArmyGatherPines(World);

    TArray<int32> Targets;
    TArray<FArmyBlowContext> Contexts;
    TArray<FReach> Reaches;
    Targets.Init(INDEX_NONE, All.Num());
    Contexts.SetNum(All.Num());
    Reaches.SetNum(All.Num());

    // Whom each Group strikes.
    for (int32 i = 0; i < All.Num(); ++i)
    {
        const FStanding& Mine = All[i];
        UGroupCommandComponent& Commands = *Sides[Mine.Side];
        FGroupFight& Fight = FightOf(Mine.Side, Mine.Group);
        // On the move it strikes nothing and is no longer held by anyone; a passive Group never strikes.
        if (Mine.bMoving || Commands.IsPassive(Mine.Group))
        {
            Fight.Engagement = FArmyEngagement();
            continue;
        }
        const FArmyStats& Stats = Commands.GetUnit(Mine.Group)->Stats;
        const bool bShoots = !Commands.IsHoldingFire(Mine.Group) && Stats.Range > 0 && Stats.Ranged > 0;
        const double RangeCm = ArmyRangeCm(Stats, Rules.Sight);

        TArray<FArmyCandidate> Candidates;
        TArray<TPair<int32, FReach>, TInlineAllocator<16>> Found;
        for (int32 j = 0; j < All.Num(); ++j)
        {
            const FStanding& Other = All[j];
            if (Other.Side == Mine.Side || !Other.Members[0]->IsSeen()) { continue; }
            // Nothing is struck through something solid, however near.
            FReach Reach = ClearBetween(World, Mine, Other, Rules.Field.ContactCm);
            const bool bNear = Reach.Mine != nullptr;
            if (!bNear && bShoots) { Reach = ClearBetween(World, Mine, Other, RangeCm); }
            if (!Reach.Mine) { continue; }
            FArmyCandidate Candidate;
            Candidate.Id = Other.Group;
            Candidate.bContact = bNear;
            Candidate.bCanShoot = !bNear;
            const FVector2D Way = FVector2D(Other.Centre - Mine.Centre).GetSafeNormal();
            Candidate.AngleDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector2D::DotProduct(Mine.Facing, Way), -1.0, 1.0)));
            Candidate.DistanceCm = Reach.GapCm;
            Candidates.Add(Candidate);
            Found.Emplace(j, Reach);
        }

        // An order on an enemy outranks what was clicked earlier.
        const ASandboxDummy* Sought = Commands.GetSoughtTarget(Mine.Group);
        const int32 SoughtGroup = Sought ? Sides[1 - Mine.Side]->GroupIndexOf(Sought) : INDEX_NONE;
        Fight.Engagement.Picked = SoughtGroup != INDEX_NONE ? SoughtGroup : Fight.Pick;
        const int32 Chosen = ArmyChooseTarget(Fight.Engagement, Candidates);
        for (int32 k = 0; k < Candidates.Num(); ++k)
        {
            if (Candidates[k].Id != Chosen) { continue; }
            Targets[i] = Found[k].Key;
            Reaches[i] = Found[k].Value;
            Contexts[i].bContact = Candidates[k].bContact;
            Contexts[i].bInRange = Candidates[k].bCanShoot;
        }
    }

    // A Group turns to its first enemy; that is the front it presents.
    for (FStanding& Mine : All)
    {
        if (Mine.bMoving) { continue; }
        const int32 First = FightOf(Mine.Side, Mine.Group).Engagement.First;
        const FStanding* Faced = All.FindByPredicate([&](const FStanding& Other) { return Other.Side != Mine.Side && Other.Group == First; });
        if (Faced) { Mine.Facing = FVector2D(Faced->Centre - Mine.Centre).GetSafeNormal(); }
    }

    TArray<FArmyFighter> Fighters;
    TArray<FArmyBlow> Blows;
    for (const FStanding& Mine : All)
    {
        Fighters.Add({ Sides[Mine.Side]->GetUnit(Mine.Group)->Stats, Sides[Mine.Side]->GetHealth(Mine.Group) });
    }
    for (int32 i = 0; i < All.Num(); ++i)
    {
        if (Targets[i] == INDEX_NONE) { continue; }
        const FStanding& Target = All[Targets[i]];
        FArmyBlowContext& Context = Contexts[i];
        Context.Side = ArmySideOf(Target.Facing, FVector2D(All[i].Centre - Target.Centre));
        Context.bHigherGround = ArmyFeetZ(*Reaches[i].Mine) - ArmyFeetZ(*Reaches[i].Theirs) >= Rules.Field.HigherGroundCm;
        Context.bTargetInTrees = ArmyInTrees(Pines, Reaches[i].Mine->GetActorLocation(), Reaches[i].Theirs->GetActorLocation(), Rules.Field.TreeNearCm);
        Blows.Add({ i, Targets[i], Context });
    }
    const TArray<FArmyFighter> Before = Fighters;
    ArmyResolveBlows(Fighters, Blows, Rules.Combat);
    // The same test ArmyResolveBlows makes: nobody strikes, or is struck, at no health.
    for (const FArmyBlow& Blow : Blows)
    {
        const FArmyFighter& Attacker = Before[Blow.Attacker];
        const FArmyFighter& Target = Before[Blow.Target];
        if (Attacker.Health <= 0 || Target.Health <= 0) { continue; }
        const int32 Damage = ArmyBlowDamage(Attacker.Stats, Target.Stats, Blow.Context, Rules.Combat);
        if (Damage <= 0) { continue; }
        OnBlow.Broadcast({ All[Blow.Attacker].Side, All[Blow.Attacker].Group, All[Blow.Target].Group, Damage, Blow.Context });
    }
    // Whoever struck gave itself away.
    if (const ASandboxController* Controller = Cast<ASandboxController>(GetOwner()))
    {
        for (int32 i = 0; i < All.Num(); ++i)
        {
            if (Targets[i] != INDEX_NONE) { Controller->GetSight()->NoteAttack(All[i].Side, All[i].Group); }
        }
        // At once, so that whoever is hit can already see who did it.
        if (Blows.Num() > 0)
        {
            Controller->GetSight()->NoteBlow();
            Controller->GetSight()->Refresh(0.f);
        }
        // A scout that is hit reports whoever did it.
        for (int32 i = 0; i < All.Num(); ++i)
        {
            if (Targets[i] == INDEX_NONE) { continue; }
            const FStanding& Hit = All[Targets[i]];
            UGroupCommandComponent* Commands[] = { Controller->GetCommands(), Controller->GetEnemyCommands() };
            const ASandboxDummy* From = Commands[All[i].Side]->GetAnchor(All[i].Group);
            if (From) { Commands[Hit.Side]->NoteSpotted(Hit.Group, From->GetActorLocation()); }
        }
    }

    // The strikes are seen before anyone falls to them.
    for (int32 i = 0; i < All.Num(); ++i)
    {
        if (Targets[i] == INDEX_NONE) { continue; }
        const FStanding& Target = All[Targets[i]];
        FightOf(All[i].Side, All[i].Group).Last = Target.Group;
        for (int32 Member = 0; Member < All[i].Members.Num(); ++Member)
        {
            ASandboxDummy* Striker = All[i].Members[Member];
            ASandboxDummy* At = Target.Members[Member % Target.Members.Num()];
            // Only a figure with a clear line throws.
            if (!Contexts[i].bContact && ArmyShotBlocked(World, *Striker, *At)) { continue; }
            Striker->Strikes(*At, Contexts[i].bContact, Rules.Field.ProjectileCmPerSecond);
        }
    }
    for (int32 i = 0; i < All.Num(); ++i)
    {
        Sides[All[i].Side]->DamageGroup(All[i].Group, Sides[All[i].Side]->GetHealth(All[i].Group) - Fighters[i].Health);
    }
}
