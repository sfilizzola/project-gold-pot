#include "Match/SkirmishOpponentComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Engine/World.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Match/SkirmishMarch.h"
#include "Match/SkirmishMatchComponent.h"
#include "Orders/GroupCommandComponent.h"

namespace
{
    constexpr float ThinkSeconds = 0.5f;
    constexpr double TroubleSeconds = 3.0;
    // As near as this to the fight: the Commander joins it, and a Group in trouble holds the opponent to it.
    constexpr double NearCm = 3000.0;
    // A goal that moved less than this is the same goal.
    constexpr double SameGoalCm = 500.0;
    // The point partway across counts as passed this near.
    constexpr double PassedCm = 1000.0;
    constexpr float RoomCm = 100.f;

    bool InTrouble(const USkirmishRosterComponent& Roster, int32 Group, double Now)
    {
        if (Roster.At(Group).bReached || Roster.GetSecondsSinceHurt(Group) < TroubleSeconds) { return true; }
        for (const ASkirmishCharacter* Member : Roster.GetMembers(Group))
        {
            const double At = Member->GetAttack()->GetAttackedAt();
            if (At > 0.0 && Now - At < TroubleSeconds) { return true; }
        }
        return false;
    }

    const ASkirmishCharacter* Nearest(TConstArrayView<const ASkirmishCharacter*> Seen, const FVector& From)
    {
        const ASkirmishCharacter* Best = nullptr;
        for (const ASkirmishCharacter* Foe : Seen)
        {
            if (!Best || FVector::DistSquared2D(Foe->GetActorLocation(), From) < FVector::DistSquared2D(Best->GetActorLocation(), From)) { Best = Foe; }
        }
        return Best;
    }
}

void USkirmishOpponentComponent::Reset()
{
    Waited = ThinkSeconds;   // decides at the first frame
    Goal = FVector::ZeroVector;
    Fight.Reset();
    Starter = INDEX_NONE;
    bPassedMiddle = false;
}

void USkirmishOpponentComponent::Think(USkirmishMatchComponent& Match, int32 Side, float DeltaSeconds)
{
    Waited += DeltaSeconds;
    if (Waited < ThinkSeconds) { return; }
    Waited = FMath::Fmod(Waited, ThinkSeconds);
    Decide(Match, Side);
}

void USkirmishOpponentComponent::Give(UGroupCommandComponent& Commands, int32 Group, EGroupOrder Kind, const FVector& At, int32 Leader)
{
    const FGroupOrder& Now = Commands.GetOrder(Group);
    if (Kind == EGroupOrder::Follow)
    {
        if (Now.Kind == Kind && Now.Leader == Leader) { return; }
    }
    // Defend on the goal is an attack-move that got there.
    else if ((Now.Kind == Kind || Now.Kind == EGroupOrder::Defend) && FVector::Dist2D(Now.Goal, At) <= SameGoalCm) { return; }
    FGroupOrder Order;
    Order.Kind = Kind;
    Order.Goal = At;
    Order.Leader = Leader;
    Commands.Issue(Group, Order);
}

FVector USkirmishOpponentComponent::RouteGoal(int32 Side, const FVector& From)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    // The flat arena has no Start areas: the other side's line.
    if (!Map) { return FVector(Side == 0 ? 1000.0 : -1000.0, 0.0, From.Z); }
    const FMapPlan& Plan = Map->GetPlan();
    const auto Ground = [Map, Side](const FVector2D& P) { return Map->GroundPoint(Map->GetPathfinder(Side).NearestOpen(P, RoomCm)); };
    // One of three routes, by the map's seed.
    const int32 Lane = static_cast<int32>(static_cast<uint32>(Plan.Seed) % 3) - 1;
    const FVector Middle = Ground(FVector2D(0.0, Lane * 0.3 * Plan.SizeCm));
    bPassedMiddle |= FVector::Dist2D(From, Middle) <= PassedCm;
    return bPassedMiddle ? Ground(Plan.StartZones[1 - Side].GetCenter()) : Middle;
}

void USkirmishOpponentComponent::Decide(USkirmishMatchComponent& Match, int32 Side)
{
    UGroupCommandComponent& Commands = *Match.GetSideCommands(Side);
    const USkirmishRosterComponent& Roster = *Commands.GetRoster();
    const double Now = GetWorld()->GetTimeSeconds();

    TArray<FArmyUnitType> Units;
    TArray<bool> Alive;
    TArray<int32> Troubled;
    for (int32 Group = 0; Group < Roster.GetGroupCount(); ++Group)
    {
        Units.Add(*Roster.GetUnit(Group));
        Alive.Add(Roster.GetAnchor(Group) != nullptr);
        if (Alive[Group] && InTrouble(Roster, Group, Now)) { Troubled.Add(Group); }
    }
    const FSkirmishMarch March = SkirmishOrderOfMarch(Units, Alive);
    if (March.Lead == INDEX_NONE) { return; }
    const FVector LeadAt = Roster.GetAnchor(March.Lead)->GetActorLocation();

    TArray<const ASkirmishCharacter*> Seen;
    const USkirmishRosterComponent& Foes = *Match.GetSideCommands(1 - Side)->GetRoster();
    for (int32 Group = 0; Group < Foes.GetGroupCount(); ++Group)
    {
        for (const ASkirmishCharacter* Foe : Foes.GetMembers(Group))
        {
            if (Foe->IsSeen()) { Seen.Add(Foe); }
        }
    }

    if (Troubled.Num() > 0)
    {
        // The first fight holds while something is still happening there.
        const auto NearFight = [this](const FVector& At) { return FVector::Dist2D(At, *Fight) <= NearCm; };
        const bool bHold = Fight.IsSet()
            && (Troubled.Contains(Starter) || Troubled.ContainsByPredicate([&](int32 Group) { return NearFight(Roster.GetAnchor(Group)->GetActorLocation()); }))
            && (Seen.Num() == 0 || Seen.ContainsByPredicate([&](const ASkirmishCharacter* Foe) { return NearFight(Foe->GetActorLocation()); }));
        if (!bHold)
        {
            Starter = Troubled[0];
            const FVector At = Roster.GetAnchor(Starter)->GetActorLocation();
            const ASkirmishCharacter* Foe = Nearest(Seen, At);
            Fight = Foe ? Foe->GetActorLocation() : At;
        }
        Goal = *Fight;
        for (const int32 Group : March.Ordered())
        {
            // The Commander comes behind the leader until it is close.
            const bool bBehind = Group == March.Commander && FVector::Dist2D(Roster.GetAnchor(Group)->GetActorLocation(), Goal) > NearCm;
            if (bBehind) { Give(Commands, Group, EGroupOrder::Follow, Goal, March.Lead); }
            else { Give(Commands, Group, EGroupOrder::AttackMove, Goal); }
        }
        return;
    }

    Fight.Reset();
    const ASkirmishCharacter* Foe = Nearest(Seen, LeadAt);
    Goal = Foe ? Foe->GetActorLocation() : RouteGoal(Side, LeadAt);
    // The leader first, so that nobody is refused for following a follower.
    Give(Commands, March.Lead, EGroupOrder::AttackMove, Goal);
    if (March.Commander != INDEX_NONE) { Give(Commands, March.Commander, EGroupOrder::Follow, Goal, March.Lead); }
    for (const int32 Group : March.Melee) { Give(Commands, Group, EGroupOrder::Follow, Goal, March.Lead); }
    const int32 Ahead = March.Commander != INDEX_NONE ? March.Commander : March.Lead;
    for (const int32 Group : March.Shooters)
    {
        if (Group != March.Lead) { Give(Commands, Group, EGroupOrder::Follow, Goal, Ahead); }
    }
}
