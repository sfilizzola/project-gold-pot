#pragma once

#include "CoreMinimal.h"
#include "SkirmishRules.h"
#include "SkirmishTeam.generated.h"

// One player's squad as a list of character sizes. Pure data: it knows nothing about the sandbox,
// actors or the world. Every call takes the rules explicitly, so tests and future UI can use any budget.
USTRUCT(BlueprintType)
struct SKIRMISHSANDBOX_API FSkirmishTeam
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Team")
    TArray<ESkirmishSize> Members;

    int32 Num() const { return Members.Num(); }
    int32 CountOf(ESkirmishSize Size) const;

    // Points spent by the current members.
    int32 SpentPoints(const FSkirmishRules& Rules) const;

    // Budget minus spent points. Negative when the rules changed under an existing team.
    int32 RemainingPoints(const FSkirmishRules& Rules) const;

    // True if one more character of this size fits in the remaining points.
    bool CanAdd(const FSkirmishRules& Rules, ESkirmishSize Size) const;

    // Adds one character and returns true, or returns false and leaves the team unchanged.
    bool TryAdd(const FSkirmishRules& Rules, ESkirmishSize Size);

    // Removes one character of this size. Returns false if the team has none.
    bool Remove(ESkirmishSize Size);

    // True if the team fits the rules. If it does not, OutProblems (when given) says why.
    // Meant for match setup and UI to call before a team is accepted.
    bool Validate(const FSkirmishRules& Rules, TArray<FString>* OutProblems = nullptr) const;

    // Builds a team from text like "S4,M4,L3" (a size letter and a count, comma separated, any order).
    // Returns false and leaves OutTeam empty if the text is malformed or the team does not fit the rules.
    static bool Parse(const FString& Text, const FSkirmishRules& Rules, FSkirmishTeam& OutTeam);

    // The reverse: "S4,M4,L3" (sizes with a zero count are left out).
    FString ToString() const;
};
