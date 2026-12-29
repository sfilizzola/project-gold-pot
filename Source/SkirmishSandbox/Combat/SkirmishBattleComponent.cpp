#include "Combat/SkirmishBattleComponent.h"
#include "Combat/SkirmishCombat.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Army/ArmyRulesSettings.h"
#include "Map/GeneratedMap.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

FVector SkirmishGroupCentre(TConstArrayView<ASkirmishCharacter*> Members)
{
    FVector Centre = FVector::ZeroVector;
    for (const ASkirmishCharacter* Member : Members) { Centre += Member->GetActorLocation() / Members.Num(); }
    return Centre;
}

FVector2D SkirmishGroupFacing(const ASkirmishCharacter& Anchor, bool& bOutMoving)
{
    constexpr double StandingCmPerSecond = 10.0;
    const FVector2D Velocity(Anchor.GetVelocity());
    bOutMoving = Velocity.Size() > StandingCmPerSecond;
    return bOutMoving ? Velocity.GetSafeNormal() : FVector2D(Anchor.GetActorForwardVector()).GetSafeNormal();
}

namespace
{
    // Faster than this it is on the move.

    struct FStanding
    {
        int32 Side = 0;
        int32 Group = 0;
        TArray<ASkirmishCharacter*> Members;
        FVector Centre = FVector::ZeroVector;
        FVector2D Facing = FVector2D(1, 0);
        bool bMoving = false;
    };

    struct FReach
    {
        double GapCm = TNumericLimits<double>::Max();
        const ASkirmishCharacter* Mine = nullptr;
        ASkirmishCharacter* Theirs = nullptr;
    };

    // The two nearest figures of two Groups, and the ground between their edges.
    FReach Between(const FStanding& A, const FStanding& B)
    {
        FReach Best;
        for (const ASkirmishCharacter* Mine : A.Members)
        {
            for (ASkirmishCharacter* Theirs : B.Members)
            {
                const double Gap = SkirmishGapCm(*Mine, *Theirs);
                if (Gap < Best.GapCm) { Best = { Gap, Mine, Theirs }; }
            }
        }
        return Best;
    }

    TArray<FStanding> Gather(USkirmishRosterComponent* const (&Sides)[2])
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
                Standing.Centre = SkirmishGroupCentre(Standing.Members);
                Standing.Facing = SkirmishGroupFacing(*Standing.Members[0], Standing.bMoving);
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
        for (const ASkirmishCharacter* Mine : A.Members)
        {
            for (ASkirmishCharacter* Theirs : B.Members)
            {
                const double Gap = SkirmishGapCm(*Mine, *Theirs);
                if (Gap <= WithinCm) { Pairs.Add({ Gap, Mine, Theirs }); }
            }
        }
        Pairs.Sort([](const FReach& X, const FReach& Y) { return X.GapCm < Y.GapCm; });
        for (const FReach& Pair : Pairs)
        {
            if (!SkirmishShotBlocked(World, *Pair.Mine, *Pair.Theirs)) { return Pair; }
        }
        return FReach();
    }
}

void USkirmishBattleComponent::SetSides(USkirmishRosterComponent* Player, USkirmishRosterComponent* Enemy)
{
    Sides[0] = Player;
    Sides[1] = Enemy;
    Reset();
}

void USkirmishBattleComponent::Reset()
{
    Fights[0].Reset();
    Fights[1].Reset();
    Clock = 0.0;
    LastStep = 0;
}

USkirmishBattleComponent::FGroupFight& USkirmishBattleComponent::FightOf(int32 Side, int32 Group)
{
    if (Fights[Side].Num() <= Group) { Fights[Side].SetNum(Group + 1); }
    return Fights[Side][Group];
}

void USkirmishBattleComponent::Pick(int32 Side, int32 Group, int32 EnemyGroup)
{
    if (Group < 0) { return; }
    FightOf(Side, Group).Pick = EnemyGroup;
    if (!Send) { return; }
    FSkirmishRequest Request;
    Request.Kind = static_cast<uint8>(ESkirmishRequest::Pick);
    Request.Group = Group;
    Request.EnemyGroup = EnemyGroup;
    Send(Request);
}

int32 USkirmishBattleComponent::GetPick(int32 Side, int32 Group) const
{
    return Fights[Side].IsValidIndex(Group) ? Fights[Side][Group].Pick : INDEX_NONE;
}

void USkirmishBattleComponent::Mirror(int32 Side, int32 Group, int32 InPick, const FSkirmishBattleRecord& Record)
{
    FGroupFight& Fight = FightOf(Side, Group);
    Fight.Pick = InPick;
    Fight.Record = Record;
}

FSkirmishBattleRecord USkirmishBattleComponent::GetRecord(int32 Side, int32 Group) const
{
    return Side >= 0 && Side < 2 && Fights[Side].IsValidIndex(Group) ? Fights[Side][Group].Record : FSkirmishBattleRecord();
}

int32 USkirmishBattleComponent::GetTarget(int32 Side, int32 Group) const
{
    return (Side == 0 || Side == 1) && Fights[Side].IsValidIndex(Group) ? Fights[Side][Group].Last : INDEX_NONE;
}

void USkirmishBattleComponent::TellReached()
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

void USkirmishBattleComponent::Advance(float DeltaSeconds)
{
    if (!Sides[0] || !Sides[1]) { return; }
    TellReached();
    Clock += DeltaSeconds;
    // The tolerance keeps sixty frames of a sixtieth from falling short of a second.
    const int64 Now = FMath::FloorToInt64(Clock / ArmyStepSeconds + 1e-4);
    // shortcut: after a hitch the missed steps are dropped. Nobody strikes twice in one frame.
    constexpr int64 MaxSteps = 5;
    if (Now - LastStep > MaxSteps) { LastStep = Now - 1; }
    while (LastStep < Now) { ResolveStep(++LastStep, Now); }
}

void USkirmishBattleComponent::Resolve() { ResolveStep({}); }

void USkirmishBattleComponent::ResolveStep(TOptional<int64> Step, int64 FrameEnd)
{
    UWorld* World = GetWorld();
    if (!World || !Sides[0] || !Sides[1]) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    TArray<FStanding> All = Gather({ Sides[0].Get(), Sides[1].Get() });
    TArray<bool, TInlineAllocator<16>> Ready;
    for (const FStanding& Mine : All)
    {
        FGroupFight& Fight = FightOf(Mine.Side, Mine.Group);
        // On the move it strikes nothing and is no longer held by anyone; a passive Group never strikes.
        const bool bMay = !Mine.bMoving && !Sides[Mine.Side]->IsPassive(Mine.Group);
        if (!bMay) { Fight.Engagement = FSkirmishEngagement(); }
        Ready.Add(bMay && (!Step || Fight.ReadyAt <= *Step));
    }
    if (!Ready.Contains(true)) { return; }

    TArray<int32> Targets;
    TArray<FSkirmishBlowContext> Contexts;
    TArray<FReach> Reaches;
    Targets.Init(INDEX_NONE, All.Num());
    Contexts.SetNum(All.Num());
    Reaches.SetNum(All.Num());

    // Whom each Group strikes.
    for (int32 i = 0; i < All.Num(); ++i)
    {
        const FStanding& Mine = All[i];
        USkirmishRosterComponent& Commands = *Sides[Mine.Side];
        FGroupFight& Fight = FightOf(Mine.Side, Mine.Group);
        if (!Ready[i]) { continue; }
        const FArmyStats& Stats = Commands.GetUnit(Mine.Group)->Stats;
        const bool bShoots = !Commands.IsHoldingFire(Mine.Group) && Stats.Range > 0 && Stats.Ranged > 0;
        const double RangeCm = Mine.Members[0]->GetReach().RangeCm;

        TArray<FSkirmishCandidate> Candidates;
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
            FSkirmishCandidate Candidate;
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
        const ASkirmishCharacter* Sought = Commands.GetSoughtTarget(Mine.Group);
        const int32 SoughtGroup = Sought ? Sides[1 - Mine.Side]->GroupIndexOf(Sought) : INDEX_NONE;
        Fight.Engagement.Picked = SoughtGroup != INDEX_NONE ? SoughtGroup : Fight.Pick;
        const int32 Chosen = SkirmishChooseTarget(Fight.Engagement, Candidates);
        for (int32 k = 0; k < Candidates.Num(); ++k)
        {
            if (Candidates[k].Id != Chosen) { continue; }
            Targets[i] = Found[k].Key;
            if (Step) { Fight.ReadyAt = FMath::Max(*Step + Mine.Members[0]->GetReach().BlowSteps, FrameEnd + 1); }
            Reaches[i] = Found[k].Value;
            Contexts[i].bContact = Candidates[k].bContact;
            Contexts[i].bInRange = Candidates[k].bCanShoot;
        }
    }

    if (!Targets.ContainsByPredicate([](int32 Target) { return Target != INDEX_NONE; })) { return; }

    const TArray<FSkirmishPine> Pines = SkirmishGatherPines(World);
    // A Group turns to its first enemy; that is the front it presents.
    for (FStanding& Mine : All)
    {
        if (Mine.bMoving) { continue; }
        const int32 First = FightOf(Mine.Side, Mine.Group).Engagement.First;
        const FStanding* Faced = All.FindByPredicate([&](const FStanding& Other) { return Other.Side != Mine.Side && Other.Group == First; });
        if (Faced) { Mine.Facing = FVector2D(Faced->Centre - Mine.Centre).GetSafeNormal(); }
    }

    TArray<FSkirmishFighter> Fighters;
    TArray<FSkirmishBlow> Blows;
    for (const FStanding& Mine : All)
    {
        Fighters.Add({ Sides[Mine.Side]->GetUnit(Mine.Group)->Stats, Sides[Mine.Side]->GetHealth(Mine.Group) });
    }
    for (int32 i = 0; i < All.Num(); ++i)
    {
        if (Targets[i] == INDEX_NONE) { continue; }
        const FStanding& Target = All[Targets[i]];
        FSkirmishBlowContext& Context = Contexts[i];
        Context.Side = SkirmishSideOf(Target.Facing, FVector2D(All[i].Centre - Target.Centre));
        Context.bHigherGround = SkirmishFeetZ(*Reaches[i].Mine) - SkirmishFeetZ(*Reaches[i].Theirs) >= Rules.Field.HigherGroundCm;
        Context.bTargetInTrees = SkirmishInTrees(Pines, Reaches[i].Mine->GetActorLocation(), Reaches[i].Theirs->GetActorLocation(), Rules.Field.TreeNearCm);
        Blows.Add({ i, Targets[i], Context, SkirmishBonusFor(Rules, All[i].Members[0]->GetWho(), Target.Members[0]->GetWho(), Context.bContact) });
    }
    const TArray<FSkirmishFighter> Before = Fighters;
    SkirmishResolveBlows(Fighters, Blows, Rules.Combat);
    TArray<bool> Struck;
    Struck.SetNumZeroed(All.Num());
    const double Now = World->GetTimeSeconds();
    // The same test SkirmishResolveBlows makes: nobody strikes, or is struck, at no health.
    for (const FSkirmishBlow& Blow : Blows)
    {
        const FSkirmishFighter& Attacker = Before[Blow.Attacker];
        const FSkirmishFighter& Target = Before[Blow.Target];
        if (Attacker.Health <= 0 || Target.Health <= 0) { continue; }
        const int32 Damage = SkirmishBlowDamage(Attacker.Stats, Target.Stats, Blow.Context, Rules.Combat, Blow.Bonus);
        if (Damage <= 0) { continue; }
        FSkirmishBattleRecord& Dealt = FightOf(All[Blow.Attacker].Side, All[Blow.Attacker].Group).Record;
        Dealt.DealtAt = Now;
        Dealt.DealtTo = All[Blow.Target].Group;
        Dealt.Dealt = Blow.Context;
        FSkirmishBattleRecord& Taken = FightOf(All[Blow.Target].Side, All[Blow.Target].Group).Record;
        if (!Struck[Blow.Target] || Blow.Context.Side > Taken.Taken.Side) { Taken.Taken = Blow.Context; }
        Taken.TakenAt = Now;
        Struck[Blow.Target] = true;
        OnBlow.Broadcast({ All[Blow.Attacker].Side, All[Blow.Attacker].Group, All[Blow.Target].Group, Damage, Blow.Context });
    }
    TArray<FSkirmishStrike> Strikes;
    for (int32 i = 0; i < All.Num(); ++i)
    {
        if (Targets[i] != INDEX_NONE) { Strikes.Add({ All[i].Side, All[i].Group, All[Targets[i]].Group }); }
    }
    OnStruck.Broadcast(Strikes);

    // The strikes are seen before anyone falls to them.
    for (int32 i = 0; i < All.Num(); ++i)
    {
        if (Targets[i] == INDEX_NONE) { continue; }
        const FStanding& Target = All[Targets[i]];
        FightOf(All[i].Side, All[i].Group).Last = Target.Group;
        for (int32 Member = 0; Member < All[i].Members.Num(); ++Member)
        {
            ASkirmishCharacter* Striker = All[i].Members[Member];
            ASkirmishCharacter* At = Target.Members[Member % Target.Members.Num()];
            // Only a figure with a clear line throws.
            if (!Contexts[i].bContact && SkirmishShotBlocked(World, *Striker, *At)) { continue; }
            Striker->Strikes(*At, Contexts[i].bContact, Rules.Field.ProjectileCmPerSecond);
        }
    }
    for (int32 i = 0; i < All.Num(); ++i)
    {
        Sides[All[i].Side]->DamageGroup(All[i].Group, Sides[All[i].Side]->GetHealth(All[i].Group) - Fighters[i].Health);
    }
}
