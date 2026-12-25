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

// The states of the test enemies in a match: all four in turn, or one for every enemy.
UENUM(BlueprintType)
enum class EEnemyMix : uint8
{
    Mixed,
    Stopped,
    StoppedFighting,
    Moving,
    MovingFighting
};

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

    // Combat. A unit with Ranged enabled fires projectiles at the closest enemy within RangedRangeCm; a unit with Melee
    // enabled walks up to the closest enemy and hits it when adjacent. Editable in Project Settings > Skirmish Team Rules.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    bool bRangedEnabled = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
    bool bMeleeEnabled = false;

    // Reach of the ranged attack, in cm (1000 = 10 m).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0", Units = "cm"))
    float RangedRangeCm = 1000.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
    int32 RangedDamage = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0"))
    int32 MeleeDamage = 10;

    // Seconds between two attacks.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0.05", Units = "s"))
    float AttackIntervalSeconds = 1.f;

    // How close (cm, between the body and the target's surface) a melee unit must be to hit.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0", Units = "cm"))
    float MeleeReachCm = 30.f;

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

    // Enemy training blocks placed at the arena's far edge (see ASandboxEnemy).
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies", meta = (ClampMin = "0"))
    int32 EnemyCount = 10;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies", meta = (ClampMin = "1"))
    int32 EnemyHitPoints = 100;

    // Which states the test enemies get. -SandboxEnemies= overrides it.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies")
    EEnemyMix EnemyMix = EEnemyMix::Mixed;

    // How far a fighting enemy shoots, centre to centre.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies", meta = (ClampMin = "0", Units = "cm"))
    float EnemyRangeCm = 1000.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies", meta = (ClampMin = "0"))
    int32 EnemyDamage = 4;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies", meta = (ClampMin = "0.05", Units = "s"))
    float EnemyAttackIntervalSeconds = 1.5f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies", meta = (ClampMin = "0", Units = "cm/s"))
    float EnemySpeedCmPerSecond = 300.f;

    // How far a patrolling enemy goes from side to side, centred on where it started.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies", meta = (ClampMin = "0", Units = "cm"))
    float EnemyPatrolCm = 1500.f;

    // Speed of ranged projectiles, cm/s.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "1", Units = "cm/s"))
    float ProjectileSpeedCmPerSecond = 2500.f;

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
