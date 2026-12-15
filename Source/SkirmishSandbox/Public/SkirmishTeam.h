#pragma once

#include "CoreMinimal.h"
#include "SkirmishRules.h"
#include "SkirmishTeam.generated.h"

enum class ESkirmishAddResult : uint8
{
    Ok,
    InvalidSelection,   // not one of the four selection types, or its definition is unusable
    SecondCommander,
    NoFreeSlot,
    OverBudget
};

SKIRMISHSANDBOX_API const TCHAR* LexToString(ESkirmishAddResult Result);

// One character a team will field, with the stats to spawn it with. Future runtime spawning
// reads this; it is the only place a selection turns into characters.
struct FSkirmishRosterEntry
{
    int32 SelectionIndex = 0;   // index into FSkirmishTeam::Selections
    ESkirmishSelectionType Type = ESkirmishSelectionType::SmallGroup;
    FSkirmishCharacterStats Stats;
};

// One player's team as a list of selections. Pure data: no actors, no world. Every call takes the
// rules explicitly, so tests and future UI can use any budget. Incomplete teams are allowed while editing.
USTRUCT(BlueprintType)
struct SKIRMISHSANDBOX_API FSkirmishTeam
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team")
    TArray<ESkirmishSelectionType> Selections;

    int32 Num() const { return Selections.Num(); }
    int32 CountOf(ESkirmishSelectionType Type) const;
    int32 CommanderCount() const { return CountOf(ESkirmishSelectionType::Commander); }
    bool HasExactlyOneCommander() const { return CommanderCount() == 1; }

    int32 SpentPoints(const FSkirmishRules& Rules) const;
    int32 RemainingPoints(const FSkirmishRules& Rules) const;
    int32 TotalCharacters(const FSkirmishRules& Rules) const;
    int32 OccupiedSlots(const FSkirmishRules& Rules) const;
    int32 AvailableSlots(const FSkirmishRules& Rules) const;

    // Says whether one more selection of this type would be accepted, and why not.
    ESkirmishAddResult CheckAdd(const FSkirmishRules& Rules, ESkirmishSelectionType Type) const;
    bool CanAdd(const FSkirmishRules& Rules, ESkirmishSelectionType Type) const { return CheckAdd(Rules, Type) == ESkirmishAddResult::Ok; }

    // Adds one selection and returns true, or returns false and leaves the team unchanged.
    bool TryAdd(const FSkirmishRules& Rules, ESkirmishSelectionType Type, ESkirmishAddResult* OutResult = nullptr);

    // Removes the last selection of this type. Returns false if the team has none.
    bool Remove(ESkirmishSelectionType Type);

    // Editing validity: the rules are usable, and the team is within budget, slots and one Commander.
    // Incomplete teams pass. OutProblems (when given) says why not.
    bool Validate(const FSkirmishRules& Rules, TArray<FString>* OutProblems = nullptr) const;

    // Competitive readiness: valid, exactly one Commander, every slot filled and the whole budget spent.
    bool IsReadyForCompetitivePlay(const FSkirmishRules& Rules, TArray<FString>* OutProblems = nullptr) const;

    // Expands the selections into the individual characters they contain, in selection order.
    TArray<FSkirmishRosterEntry> BuildRoster(const FSkirmishRules& Rules) const;

    // Text like "C1,S3,M2,L2" (S Small Group, M Medium Group, L Large Unit, C Commander, with a count each).
    // Returns false and leaves OutTeam empty if malformed or if any addition is rejected.
    static bool Parse(const FString& Text, const FSkirmishRules& Rules, FSkirmishTeam& OutTeam);
    FString ToString() const;
};
