#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"
#include "Components/ActorComponent.h"
#include "Orders/GroupOrders.h"
#include "Sandbox/SandboxUnitTest.h"
#include "GroupCommandComponent.generated.h"

class ASkirmishCharacter;

// Where a scout ran into the enemy.
struct FScoutSighting
{
    FVector At;
    double Time;        // game seconds
    int32 Group;        // the scout
    bool bEnemySeen;    // At is the enemy; else the scout, hit by something it did not see
};

// A scout has just reported: its group.
DECLARE_MULTICAST_DELEGATE_OneParam(FOnScoutSighting, int32);

// Holds one order per group and drives the groups' characters to carry it out. Whoever commands an army owns one and
// issues orders to it; nothing here knows whether that is a person.
UCLASS()
class SKIRMISHSANDBOX_API UGroupCommandComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // A new army, grouped by GroupId in first-seen order. The Commander's group defends where it stands and the others
    // follow it; with no Commander every group defends.
    // With bFollowCommander false every group starts on Defend.
    void SetCharacters(const TArray<ASkirmishCharacter*>& InCharacters, bool bFollowCommander = true);
    // Replaces the group's order. False, changing nothing, if the group is gone or controlled by hand, or if the order
    // cannot be carried out: a dead target, a unit that cannot attack, a leader that is gone or follows this group.
    // A Scout that runs into the enemy goes back to the order held before it, and to Defend if that one no longer can
    // be carried out. AttackMove and AttackTarget switch hold fire off; the other orders leave it as it is.
    bool Issue(int32 Group, const FGroupOrder& Order);
    // While held, orders are stored and nothing is carried out: nobody moves or fires.
    void Hold();
    // Carries the orders out. Groups on the Follow they started with wait for the Commander to move or fight.
    void Release();
    // A held Group was moved from there: a Defend on its own spot goes with it, facing as it now does.
    void Relocated(int32 Group, const FVector& From);
    // Keeps formations and moves orders on; call once a frame.
    void TickOrders(float DeltaSeconds);
    // Defend for a group that does not exist.
    const FGroupOrder& GetOrder(int32 Group) const;
    bool IsHoldingFire(int32 Group) const;
    // Game seconds since anyone in the group took damage, the fallen included; very large if nobody has.
    double GetSecondsSinceHurt(int32 Group) const;
    // The group somebody moves by hand, INDEX_NONE for none. It takes no orders, and its anchor goes only where it is
    // led. The one let go defends where it stands.
    // Call it again when the group's anchor changes.
    void SetControlled(int32 Group);
    // A group on hold fire never attacks on its own, whatever its order, until switched off or issued an attack order.
    void SetHoldFire(int32 Group, bool bHold);
    // False if Leader is gone, is Group itself, or follows it, directly or through others.
    bool CanFollow(int32 Group, int32 Leader) const;

    // The group of the living Commander, INDEX_NONE without one.
    const FArmyUnitType* GetUnit(int32 Group) const { return Groups.IsValidIndex(Group) ? &Groups[Group].Unit : nullptr; }
    int32 GetHealth(int32 Group) const { return Groups.IsValidIndex(Group) ? Groups[Group].Health : 0; }
    int32 GetMaxHealth(int32 Group) const { return Groups.IsValidIndex(Group) ? Groups[Group].MaxHealth : 0; }
    // Takes health from the Group's pool; figures fall as it drops, the one being led last.
    void DamageGroup(int32 Group, int32 Damage);
    int32 GetCommanderGroup() const;
    int32 GetControlled() const { return Controlled; }
    // An enemy is in contact with the Group, or none is. A Group following or on an attack-move stops while one is.
    void SetReached(int32 Group, bool bReached);
    // The enemy figure the Group is ordered onto, by its own order or with the Commander; nullptr for none.
    const ASkirmishCharacter* GetSoughtTarget(int32 Group) const;
    TConstArrayView<FScoutSighting> GetSightings() const { return Sightings; }
    FOnScoutSighting OnSighting;
    // The sight rules: this Group is first to see an enemy there.
    void NoteSpotted(int32 Group, const FVector& At);

    // Sandbox behaviour, forgotten by SetCharacters. A passive Group never strikes, shoots or turns to an enemy.
    void SetPassive(int32 Group, bool bPassive);
    bool IsPassive(int32 Group) const { return Groups.IsValidIndex(Group) && Groups[Group].bPassive; }
    // How the Group treats Spot: No never leaves it, Patrol walks to and fro beside it, Advance walks to Goal and
    // after whatever it sees.
    void SetPost(int32 Group, const FVector& Spot, ESandboxMove Move, const FVector& Goal);
    // Where an advancing Group is bound.
    FVector GetPostGoal(int32 Group) const { return Groups.IsValidIndex(Group) ? Groups[Group].Goal : FVector::ZeroVector; }
    static constexpr float PatrolCm = 500.f;
    static constexpr float StepOutCm = 800.f;

    int32 GetGroupCount() const { return Groups.Num(); }
    int32 GroupIndexOf(const ASkirmishCharacter* Character) const;
    // The living ones; the first is the group's anchor, which carries the order while the rest keep formation on it.
    TArray<ASkirmishCharacter*> GetMembers(int32 Group) const;
    ASkirmishCharacter* GetAnchor(int32 Group) const;

    // Groups following the Commander join its attack on an enemy this near it (cm, to the enemy's surface).
    static constexpr float BodyguardCm = 800.f;

private:
    struct FGroupState
    {
        int32 Id = 0;
        FGroupOrder Order;
        bool bHoldFire = false;
        TWeakObjectPtr<ASkirmishCharacter> Anchor;   // who carries the order
        bool bEngaged = false;                  // AttackMove: stopped to fight
        bool bReached = false;                  // an enemy is in contact
        double TurnedAsideCm = 0.0;             // AttackMove: how far from the goal it last stopped to fight
        // AttackMove: it fights only this near the goal. Giving up on an enemy brings it closer, so the group always
        // gets past one it cannot reach.
        double FightWithinCm = TNumericLimits<double>::Max();
        FGroupOrder Before;                     // Scout: the order to go back to
        TWeakObjectPtr<ASkirmishCharacter> Joined;        // Follow: the Commander's enemy it is attacking
        TWeakObjectPtr<ASkirmishCharacter> Unreachable;   // Follow: one it found no way to attack, left alone for a while
        double UnreachableUntil = 0.0;
        FArmyUnitType Unit;
        int32 Health = 0;                       // one pool for the whole Group
        int32 MaxHealth = 0;
        int32 Figures = 0;                      // how many it took the field with
        TOptional<double> HurtAt;               // game seconds
        int32 ScoutHealth = 0;                  // Scout: what the group had when sent; less means it was hit
        TOptional<FVector> Spotted;             // Scout: where it was first to see an enemy
        bool bDefault = false;                  // still on the Follow it started with
        bool bPassive = false;
        ESandboxMove Move = ESandboxMove::Random;  // Random: no post
        FVector Spot = FVector::ZeroVector;
        FVector Goal = FVector::ZeroVector;     // Advance: the player's spot, then where an enemy was last seen
        double PatrolSide = 1.0;
    };

    UPROPERTY()
    TArray<TObjectPtr<ASkirmishCharacter>> Characters;
    TArray<FGroupState> Groups;
    TArray<FScoutSighting> Sightings;
    int32 Controlled = INDEX_NONE;
    double BrokenOffAt = -1.0;   // the Commander's last attack that its bodyguards have dropped
    bool bHeld = false;
    // Since Release, until the Commander moves or fights.
    bool bAwaiting = false;
    FVector AwaitedFrom = FVector::ZeroVector;
    double ReleasedAt = 0.0;
    void EndWait();

    // Sets the group's characters to work on its order, from the start.
    void Apply(int32 Group);
    void ApplyFire(int32 Group);
    // Defend: walks the anchor to the goal, or turns it if it is there.
    void TakePost(int32 Group);
    // The order is over: hold this place, facing as ordered if it got there.
    void DefendHere(int32 Group);
    void TickAttackMove(int32 Group, ASkirmishCharacter& Anchor);
    bool HasFight(int32 Group, const ASkirmishCharacter& Anchor) const;
    // The nearest living figure of the same side and Group as Fallen, or nullptr.
    static ASkirmishCharacter* NextOfGroup(const ASkirmishCharacter& Fallen);
    // What the groups following the Commander should attack with it, or nullptr.
    ASkirmishCharacter* FindBodyguardTarget();
    void TickBodyguard(int32 Group, const ASkirmishCharacter& Anchor, ASkirmishCharacter* Target);
    // On contact: records a sighting and restores the order held before.
    void TickScout(int32 Group, const ASkirmishCharacter& Anchor);
    void TickPatrol(int32 Group, ASkirmishCharacter& Anchor);
    void TickAdvance(int32 Group, ASkirmishCharacter& Anchor);
    // The enemy this side sees nearest From, or nullptr.
    const ASkirmishCharacter* FindSeenFoe(const ASkirmishCharacter& Anchor, const FVector& From) const;
    // Every member holds formation around its anchor at the group's pace, and following groups line up behind their leader.
    void UpdateFormations();
};
