#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"
#include "ArmyTeam.generated.h"

enum class EArmyAddResult : uint8
{
    Ok,
    UnknownUnit,   // not in the Army's list
    NoFreeSlot,
    OverBudget
};

// One player's Team under the new rules. Pure data: every call takes the rules. The Commander comes with the
// Army and is not listed. Points may be left unspent and slots empty.
USTRUCT()
struct SKIRMISHSANDBOX_API FArmyTeam
{
    GENERATED_BODY()

    UPROPERTY() ESkirmishArmy Army = ESkirmishArmy::Dwarves;
    // Bought Unit type ids in the order bought.
    UPROPERTY() TArray<FName> Units;

    // A Team belongs to one Army, so changing Army empties it.
    void SetArmy(ESkirmishArmy InArmy);

    // Groups on the field, the Commander included.
    int32 NumGroups() const { return Units.Num() + 1; }
    // Total less the Commander's price: the number the player sees.
    int32 Allowance(const FArmyRules& Rules) const;
    int32 Spent(const FArmyRules& Rules) const;
    // Negative when over.
    int32 Remaining(const FArmyRules& Rules) const { return Allowance(Rules) - Spent(Rules); }

    EArmyAddResult CheckAdd(const FArmyRules& Rules, FName Id) const;
    bool TryAdd(const FArmyRules& Rules, FName Id, EArmyAddResult* OutResult = nullptr);
    // Removes the last one with this id. False if there is none.
    bool Remove(FName Id);

    bool Validate(const FArmyRules& Rules, TArray<FString>* OutProblems = nullptr) const;

    // The Unit types to field, Commander first. Ids no longer in the list are skipped.
    TArray<FArmyUnitType> BuildGroups(const FArmyRules& Rules) const;

    // Text like "Elves:Marksmen,Guards", in buying order. "Dwarves:" is the Commander alone.
    FString ToString() const;
    // False, leaving OutTeam default, if malformed or if any addition is refused.
    static bool Parse(const FString& Text, const FArmyRules& Rules, FArmyTeam& OutTeam);
};

// A random Army with random Groups bought until nothing more fits.
SKIRMISHSANDBOX_API FArmyTeam ArmyRandomTeam(const FArmyRules& Rules, FRandomStream& Stream);
