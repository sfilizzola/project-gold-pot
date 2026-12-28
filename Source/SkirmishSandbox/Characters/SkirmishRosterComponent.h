#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"
#include "Components/ActorComponent.h"
#include "SkirmishRosterComponent.generated.h"

class ASkirmishCharacter;

struct FSkirmishRosterGroup
{
    int32 Id = 0;
    FArmyUnitType Unit;
    int32 Health = 0;           // one pool for the whole Group
    int32 MaxHealth = 0;
    int32 Figures = 0;          // how many it took the field with
    TOptional<double> HurtAt;   // game seconds
    // Set by whoever gives the orders, read by the fighting.
    bool bHoldFire = false;
    bool bPassive = false;      // never strikes, shoots or turns to an enemy
    bool bReached = false;      // an enemy is in contact
};

// Who is in each Group of one side, and the health they share. It knows nothing of orders.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishRosterComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // A new army, grouped by GroupId in first-seen order, at full health.
    void SetCharacters(const TArray<ASkirmishCharacter*>& InCharacters);
    // Without authority: the Groups as this machine's figures of one side show them, GroupId being the Group's index.
    // At least Slots Groups; one with no figure here has no health. Runs no game logic.
    void Mirror(const TArray<ASkirmishCharacter*>& Figures, int32 Slots = 0);
    // Without authority: exactly Count Groups, the ones already there kept.
    void MirrorCount(int32 Count);
    int32 GetGroupCount() const { return Groups.Num(); }
    int32 GroupIndexOf(const ASkirmishCharacter* Character) const;
    // The living ones; the first is the group's anchor, which carries the order while the rest keep formation on it.
    TArray<ASkirmishCharacter*> GetMembers(int32 Group) const;
    ASkirmishCharacter* GetAnchor(int32 Group) const;
    // The group of the living Commander, INDEX_NONE without one.
    int32 GetCommanderGroup() const;
    const FArmyUnitType* GetUnit(int32 Group) const { return Groups.IsValidIndex(Group) ? &Groups[Group].Unit : nullptr; }
    int32 GetHealth(int32 Group) const { return Groups.IsValidIndex(Group) ? Groups[Group].Health : 0; }
    int32 GetMaxHealth(int32 Group) const { return Groups.IsValidIndex(Group) ? Groups[Group].MaxHealth : 0; }
    // Takes health from the Group's pool; figures fall as it drops, the one being led last.
    void DamageGroup(int32 Group, int32 Damage);
    // Once, when a Group's health reaches 0, while its figures still stand.
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnWiped, int32);
    FOnWiped OnWiped;
    // Game seconds since anyone in the group took damage, the fallen included; very large if nobody has.
    double GetSecondsSinceHurt(int32 Group) const;
    // Group must exist.
    FSkirmishRosterGroup& At(int32 Group) { return Groups[Group]; }
    const FSkirmishRosterGroup& At(int32 Group) const { return Groups[Group]; }
    bool IsHoldingFire(int32 Group) const { return Groups.IsValidIndex(Group) && Groups[Group].bHoldFire; }
    bool IsPassive(int32 Group) const { return Groups.IsValidIndex(Group) && Groups[Group].bPassive; }
    // An enemy is in contact with the Group, or none is. Broadcasts OnReached when that changes.
    void SetReached(int32 Group, bool bReached);
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnReached, int32);
    FOnReached OnReached;
    // The enemy figure the Group is ordered onto, nullptr for none; asked of whoever gives the orders.
    TFunction<const ASkirmishCharacter*(int32)> Sought;
    const ASkirmishCharacter* GetSoughtTarget(int32 Group) const { return Sought ? Sought(Group) : nullptr; }

private:
    UPROPERTY()
    TArray<TObjectPtr<ASkirmishCharacter>> Characters;
    TArray<FSkirmishRosterGroup> Groups;
};
