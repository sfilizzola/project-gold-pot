#pragma once

#include "CoreMinimal.h"
#include "SkirmishRules.generated.h"

// Character size. Every character of a size shares the stats of its selection's preset.
UENUM(BlueprintType)
enum class ESkirmishSize : uint8
{
    Small,
    Medium,
    Large
};

constexpr int32 SkirmishSizeCount = 3;

// What a player buys with command slots and points. A selection can hold several characters
// (a Small Group has 4) but is controlled as one unit and occupies one command slot.
UENUM(BlueprintType)
enum class ESkirmishSelectionType : uint8
{
    SmallGroup,
    MediumGroup,
    LargeUnit,
    Commander
};

constexpr int32 SkirmishSelectionTypeCount = 4;

// Stats of one individual character. Provisional values, not validated by play.
// Each character has its own HP; a group never shares a pool.
USTRUCT(BlueprintType)
struct SKIRMISHSANDBOX_API FSkirmishCharacterStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
    ESkirmishSize Size = ESkirmishSize::Medium;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
    int32 RangedAttack = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
    int32 MeleeAttack = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
    int32 Defense = 0;

    // Unreal's unit: centimetres per second. 6.0 m/s is entered as 600.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1", Units = "cm/s"))
    float SpeedCmPerSecond = 450.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
    int32 HitPoints = 1;

    float GetSpeedMetersPerSecond() const { return SpeedCmPerSecond / 100.f; }
};

// What one selection of a type is: how many characters it spawns, what it costs, how many command
// slots it takes and the stats of each character in it. A selection holds one size only, so a
// group can never mix sizes.
USTRUCT(BlueprintType)
struct SKIRMISHSANDBOX_API FSkirmishSelectionDefinition
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection", meta = (ClampMin = "1"))
    int32 CharacterCount = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection", meta = (ClampMin = "1"))
    int32 Cost = 150;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection", meta = (ClampMin = "1"))
    int32 CommandSlots = 1;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Selection")
    FSkirmishCharacterStats Stats;
};

// The numbers team building runs on. Defaults come from the design brief (docs/game-design.md).
USTRUCT(BlueprintType)
struct SKIRMISHSANDBOX_API FSkirmishRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules", meta = (ClampMin = "1"))
    int32 PointBudget = 1200;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules", meta = (ClampMin = "1"))
    int32 MaxCommandSlots = 8;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
    FSkirmishSelectionDefinition SmallGroup;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
    FSkirmishSelectionDefinition MediumGroup;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
    FSkirmishSelectionDefinition LargeUnit;

    // Placeholder preset: the Large Unit's numbers at Medium size and 4.5 m/s. Editable now;
    // future Commander customization replaces these values, not the structure.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
    FSkirmishSelectionDefinition Commander;

    FSkirmishRules();

    // The definition for a type. Only call with a valid type (see IsValidSelection).
    const FSkirmishSelectionDefinition& GetDefinition(ESkirmishSelectionType Type) const;

    // The size every character of this type must have.
    static ESkirmishSize RequiredSize(ESkirmishSelectionType Type);

    // True if the numeric value names one of the four selection types.
    static bool IsValidSelection(ESkirmishSelectionType Type) { return static_cast<uint8>(Type) < SkirmishSelectionTypeCount; }

    // Checks the configuration itself (positive budget, costs, counts, sizes, Commander = 1 Medium).
    // Returns true when usable; OutProblems (when given) lists every problem found.
    bool Validate(TArray<FString>* OutProblems = nullptr) const;
};

SKIRMISHSANDBOX_API const TCHAR* LexToString(ESkirmishSize Size);
SKIRMISHSANDBOX_API const TCHAR* LexToString(ESkirmishSelectionType Type);
