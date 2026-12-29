#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishRequest.h"
#include "Components/ActorComponent.h"
#include "Orders/GroupOrders.h"
#include "GroupCommandComponent.generated.h"

class ASkirmishCharacter;

// Where a scout ran into the enemy.
USTRUCT()
struct FScoutSighting
{
    GENERATED_BODY()

    UPROPERTY() FVector At = FVector::ZeroVector;
    UPROPERTY() double Time = 0.0;          // game seconds
    UPROPERTY() int32 Group = INDEX_NONE;   // the scout
    UPROPERTY() bool bEnemySeen = false;    // At is the enemy; else the scout, hit by something it did not see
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
    // The side whose orders these are. Call once, before anything else.
    void Setup(USkirmishRosterComponent* InRoster);
    USkirmishRosterComponent* GetRoster() const { return Roster; }
    // A new army (see USkirmishRosterComponent). The Commander's group defends where it stands and the others
    // follow it; with no Commander every group defends.
    // With bFollowCommander false every group starts on Defend.
    void SetCharacters(const TArray<ASkirmishCharacter*>& InCharacters, bool bFollowCommander = true);
    // Set on a guest: orders, hold fire and the controlled group's takeover are then only shown here and sent to the
    // host, whose next view overwrites them.
    TFunction<void(const FSkirmishRequest&)> Send;
    // The GroupId of the enemy Group picked for a Group to take on first, INDEX_NONE for none. Set by whoever holds
    // the picks; unset, no Group has one.
    TFunction<int32(int32 Group)> PreferredEnemy;
    // Without authority: the host's orders by Group, controlled Group, whether that is in hand and by Group whether
    // somebody gave the order, stored and not carried out.
    void Mirror(TConstArrayView<FGroupOrder> Orders, int32 InControlled, bool bInHand = true, TConstArrayView<bool> Explicit = {});
    // Replaces the group's order. False, changing nothing, if the group is gone, or controlled while held, or if the
    // order cannot be carried out: a dead target, a unit that cannot attack, a leader that is gone or follows this group.
    // The controlled group carries it out by itself. With bExplicit false nobody gave it: switching back to the group
    // finds it in hand.
    // A Scout that runs into the enemy goes back to the order held before it, and to Defend if that one no longer can
    // be carried out. Attack, AttackMove and AttackTarget switch hold fire off; the other orders leave it as it is.
    bool Issue(int32 Group, const FGroupOrder& Order, bool bExplicit = true);
    // The controlled group is moved by hand (in hand), rather than carrying out an order.
    bool IsControlledInHand() const { return bControlledInHand; }
    // Whether somebody gave the Group the order it is on.
    bool HasExplicitOrder(int32 Group) const { return Groups.IsValidIndex(Group) && Groups[Group].bExplicitOrder; }
    // X: the controlled group stops what it is doing and is in hand.
    void TakeControlledInHand();
    // Movement input for the controlled group at Now (game seconds). It takes a Move, Scout or Follow in hand for good;
    // Defend and attack orders wait, and are taken up where the group stands RepostDelaySeconds after the last input.
    void NotifyControlledMove(double Now);
    static constexpr double RepostDelaySeconds = 0.5;
    // How often a guest tells the host that input goes on, while an Order waits there.
    static constexpr double MoveInputSeconds = 0.15;
    // The Group attacks from where its anchor stands, facing as it does. Hold fire stays as it is.
    void AttackHere(int32 Group);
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
    // The group somebody controls, INDEX_NONE for none. With no explicit order it is in hand: its anchor goes only where
    // it is led; with one it carries it out. The one let go keeps an explicit order, else defends where it stands.
    // Call it again when the group's anchor changes.
    void SetControlled(int32 Group);
    // A group on hold fire never attacks on its own, whatever its order, until switched off or issued an attack order.
    void SetHoldFire(int32 Group, bool bHold);
    // False if Leader is gone, is Group itself, or follows it, directly or through others.
    bool CanFollow(int32 Group, int32 Leader) const;

    int32 GetControlled() const { return Controlled; }
    // The enemy figure the Group is ordered onto, by its own order or with the Commander; nullptr for none.
    const ASkirmishCharacter* GetSoughtTarget(int32 Group) const;
    TConstArrayView<FScoutSighting> GetSightings() const { return Sightings; }
    FOnScoutSighting OnSighting;
    // Keeps the sighting and broadcasts it.
    void Report(const FScoutSighting& Sighting);
    // The sight rules: this Group is first to see an enemy there.
    void NoteSpotted(int32 Group, const FVector& At);

    // A passive Group never strikes, shoots or turns to an enemy. Forgotten by SetCharacters.
    void SetPassive(int32 Group, bool bPassive);
    bool IsPassive(int32 Group) const { return Roster->IsPassive(Group); }
    // For behaviour layered over orders (the unit sandbox's posts):
    // Defend at Spot facing Yaw, never stepping farther than LeashCm from LeashAt if that is set.
    void Stand(int32 Group, const FVector& Spot, float Yaw, TOptional<FVector> LeashAt, float LeashCm);
    // Moves the order's goal; true if the Group is free to walk there now, being neither fighting nor reached.
    bool Redirect(int32 Group, const FVector& Goal);
    bool IsHeld() const { return bHeld; }
    // Each living Group not held or in hand, just before its order is carried on.
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnTickGroup, int32);
    FOnTickGroup OnTickGroup;
    // SetCharacters is replacing the army.
    FSimpleMulticastDelegate OnReset;

    // Groups following the Commander join its attack on an enemy this near it (cm, to the enemy's surface).
    static constexpr float BodyguardCm = 800.f;

private:
    struct FGroupState
    {
        FGroupOrder Order;
        TWeakObjectPtr<ASkirmishCharacter> Anchor;   // who carries the order
        bool bEngaged = false;                  // AttackMove: stopped to fight
        double TurnedAsideCm = 0.0;             // AttackMove: how far from the goal it last stopped to fight
        // AttackMove: it fights only this near the goal. Giving up on an enemy brings it closer, so the group always
        // gets past one it cannot reach.
        double FightWithinCm = TNumericLimits<double>::Max();
        int32 EngagedEnemyGroup = INDEX_NONE;   // Defend, Attack, AttackMove: the enemy Group it has taken on
        TMap<int32, double> UnreachableGroups;  // and those it found no way to, left alone until then
        FGroupOrder Before;                     // Scout: the order to go back to
        TWeakObjectPtr<ASkirmishCharacter> Joined;        // Follow: the Commander's enemy it is attacking
        TWeakObjectPtr<ASkirmishCharacter> Unreachable;   // Follow: one it found no way to attack, left alone for a while
        double UnreachableUntil = 0.0;
        int32 ScoutHealth = 0;                  // Scout: what the group had when sent; less means it was hit
        TOptional<FVector> Spotted;             // Scout: where it was first to see an enemy
        bool bDefault = false;                  // still on the Follow it started with
        bool bExplicitOrder = false;            // somebody gave the order
        TOptional<FVector> LeashAt;
        float LeashCm = 0.f;
    };

    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> Roster;
    TArray<FGroupState> Groups;
    void OnReached(int32 Group);
    TArray<FScoutSighting> Sightings;
    int32 Controlled = INDEX_NONE;
    bool bControlledInHand = true;
    TOptional<double> ResumeOrderAt;   // when a Defend or Attack that movement input interrupted is taken up again
    bool IsInHand(int32 Group) const { return Group == Controlled && bControlledInHand; }
    // Takes the Group's order up from where its anchor now stands.
    void Repost(int32 Group);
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
    // Defend and Attack: walks the anchor to the goal, or turns it if it is there.
    void TakePost(int32 Group);
    // The order is over: hold this place, facing as ordered if it got there.
    void DefendHere(int32 Group);
    void HoldHere(int32 Group, EGroupOrder Kind);
    // Picks one enemy Group for the whole Group (see GroupEngagement) and returns the figure it goes for, or nullptr.
    ASkirmishCharacter* TickEngagement(int32 Group, ASkirmishCharacter& Anchor);
    void TickAttackMove(int32 Group, ASkirmishCharacter& Anchor);
    // The nearest living figure of the same side and Group as Fallen, or nullptr.
    static ASkirmishCharacter* NextOfGroup(const ASkirmishCharacter& Fallen);
    // What the groups following the Commander should attack with it, or nullptr.
    ASkirmishCharacter* FindBodyguardTarget();
    void TickBodyguard(int32 Group, const ASkirmishCharacter& Anchor, ASkirmishCharacter* Target);
    // On contact: records a sighting and restores the order held before.
    void TickScout(int32 Group, const ASkirmishCharacter& Anchor);
    // Every member holds formation around its anchor at the group's pace, and following groups line up behind their leader.
    void UpdateFormations();
};
