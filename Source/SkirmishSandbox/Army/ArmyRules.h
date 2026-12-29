#pragma once

#include "CoreMinimal.h"
#include "ArmyRules.generated.h"

// The army rules (docs/game-rules.md) as data, edited in Project Settings.

UENUM()
enum class ESkirmishArmy : uint8 { Dwarves, OrcsAndGoblins, Elves };

// The job a Unit type does.
UENUM()
enum class EArmyRole : uint8 { Guards, Warriors, Archers, Riders, Brute, Commander };

constexpr int32 ArmyRoleCount = 6;
constexpr int32 ArmyMaxStat = 5;

// Ratings from 0 to ArmyMaxStat. Health and Speed are at least 1.
USTRUCT()
struct FArmyStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Stats") int32 Health = 1;
    UPROPERTY(EditAnywhere, Category = "Stats") int32 Melee = 0;
    UPROPERTY(EditAnywhere, Category = "Stats") int32 Ranged = 0;
    // How far the weapon reaches; separate from Sight.
    UPROPERTY(EditAnywhere, Category = "Stats") int32 Range = 0;
    UPROPERTY(EditAnywhere, Category = "Stats") int32 Defense = 0;
    UPROPERTY(EditAnywhere, Category = "Stats") int32 Speed = 1;
    UPROPERTY(EditAnywhere, Category = "Stats") int32 Sight = 0;
    // How often it strikes or shoots, from 1 to ArmyMaxStat.
    UPROPERTY(EditAnywhere, Category = "Stats") int32 RateOfFire = 3;
};

// An entry in an Army's list.
USTRUCT()
struct FArmyUnitType
{
    GENERATED_BODY()

    // Used in team text and by teams, so renaming it invalidates them.
    UPROPERTY(EditAnywhere, Category = "Unit type") FName Id;
    UPROPERTY(EditAnywhere, Category = "Unit type") FString Name;
    UPROPERTY(EditAnywhere, Category = "Unit type") EArmyRole Role = EArmyRole::Guards;
    UPROPERTY(EditAnywhere, Category = "Unit type") int32 Cost = 100;
    UPROPERTY(EditAnywhere, Category = "Unit type") FArmyStats Stats;
    // Off: the game does not offer it to anyone. Test fixtures and launch flags can still field it.
    UPROPERTY(EditAnywhere, Category = "Unit type") bool bInGame = true;
};

USTRUCT()
struct FArmyList
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Army") ESkirmishArmy Army = ESkirmishArmy::Dwarves;
    // What can be bought; never Role Commander.
    UPROPERTY(EditAnywhere, Category = "Army") TArray<FArmyUnitType> Units;
    // The first is the Army's Commander. More are for later.
    UPROPERTY(EditAnywhere, Category = "Army") TArray<FArmyUnitType> Commanders;

    // The Units the game offers, in list order. An Army with none cannot be chosen.
    TArray<const FArmyUnitType*> Offered() const
    {
        TArray<const FArmyUnitType*> Result;
        for (const FArmyUnitType& Unit : Units) { if (Unit.bInGame) { Result.Add(&Unit); } }
        return Result;
    }
};

// The numbers a fight runs on. Percentages are whole numbers.
USTRUCT()
struct FArmyCombatRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Combat") int32 HealthPerPoint = 280;
    UPROPERTY(EditAnywhere, Category = "Combat") int32 DamagePerPoint = 15;
    UPROPERTY(EditAnywhere, Category = "Combat") int32 DefensePercentPerPoint = 10;
    UPROPERTY(EditAnywhere, Category = "Combat") int32 SidePercent = 25;
    UPROPERTY(EditAnywhere, Category = "Combat") int32 RearPercent = 30;
    UPROPERTY(EditAnywhere, Category = "Combat") int32 HigherGroundPercent = 25;
    UPROPERTY(EditAnywhere, Category = "Combat") int32 TreeCoverPercent = 25;
    // One for each Rate of fire, from 1 to ArmyMaxStat.
    UPROPERTY(EditAnywhere, Category = "Combat") TArray<float> SecondsBetweenBlows = { 1.5f, 1.25f, 1.f, .85f, .7f };
};

// Distances, concealment and how long an enemy stays known.
USTRUCT()
struct FArmySightRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Sight") int32 SightMetresPerPoint = 6;
    UPROPERTY(EditAnywhere, Category = "Sight") int32 RangeMetresPerPoint = 5;
    // Off the spotting distance, for trees around the target or in the way.
    UPROPERTY(EditAnywhere, Category = "Sight") int32 TreeConcealPercent = 66;
    UPROPERTY(EditAnywhere, Category = "Sight") int32 HigherGroundPercent = 25;
    UPROPERTY(EditAnywhere, Category = "Sight") float RevealSeconds = 3.f;
    UPROPERTY(EditAnywhere, Category = "Sight") float MarkerSeconds = 5.f;
    // The share of its sight or range a Group guards round its post.
    UPROPERTY(EditAnywhere, Category = "Sight") float GuardZoneFraction = 0.5f;
    // How far past that zone an enemy gets before it is let go.
    UPROPERTY(EditAnywhere, Category = "Sight") float EngageBreakOffCm = 200.f;
};

USTRUCT()
struct FArmyMatchRules
{
    GENERATED_BODY()

    // With no blow landed for this long, both sides see every enemy until the next one.
    UPROPERTY(EditAnywhere, Category = "Match") float QuietRevealSeconds = 300.f;
};

// How the rules are measured on the map.
USTRUCT()
struct FArmyFieldRules
{
    GENERATED_BODY()

    // Cm per second, one for each Speed from 1 to ArmyMaxStat.
    UPROPERTY(EditAnywhere, Category = "Field") TArray<int32> SpeedCm = { 200, 400, 600, 1000, 1250 };
    UPROPERTY(EditAnywhere, Category = "Field") int32 ContactCm = 150;
    UPROPERTY(EditAnywhere, Category = "Field") int32 HigherGroundCm = 150;
    UPROPERTY(EditAnywhere, Category = "Field") int32 TreeNearCm = 200;
    UPROPERTY(EditAnywhere, Category = "Field") int32 ProjectileCmPerSecond = 2500;
};

// The choices of a special rule: the game's own, with "Any" first.
UENUM()
enum class EArmyRuleArmy : uint8 { Any, Dwarves, OrcsAndGoblins, Elves };
UENUM()
enum class EArmyRuleRole : uint8 { Any, Guards, Warriors, Archers, Riders, Brute, Commander };
UENUM()
enum class EArmyRuleAttack : uint8 { Any, Melee, Shooting };
UENUM()
enum class EArmyRuleEffect : uint8 { DamageDealt, DamageTaken, SightPerPoint, RangePerPoint, Speed, RateOfFire, IgnoresSlowGround };

// A row's index is its bit in a 64-bit mask.
constexpr int32 ArmyMaxSpecialRules = 64;
constexpr int32 ArmyMinPercent = -90;
constexpr int32 ArmyMaxPercent = 200;
constexpr bool ArmyIsDamage(EArmyRuleEffect Effect) { return Effect == EArmyRuleEffect::DamageDealt || Effect == EArmyRuleEffect::DamageTaken; }
constexpr bool ArmyIsPercent(EArmyRuleEffect Effect) { return ArmyIsDamage(Effect) || Effect == EArmyRuleEffect::Speed || Effect == EArmyRuleEffect::RateOfFire; }

// One advantage or weakness. Army, Role and Unit say who has it; all that are set must match.
USTRUCT()
struct FArmySpecialRule
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Special rule") EArmyRuleArmy Army = EArmyRuleArmy::Any;
    UPROPERTY(EditAnywhere, Category = "Special rule") EArmyRuleRole Role = EArmyRuleRole::Any;
    // A Unit type id; None is any.
    UPROPERTY(EditAnywhere, Category = "Special rule") FName Unit;
    // The enemy's Role. Damage effects only.
    UPROPERTY(EditAnywhere, Category = "Special rule") EArmyRuleRole Against = EArmyRuleRole::Any;
    // Damage effects only.
    UPROPERTY(EditAnywhere, Category = "Special rule") EArmyRuleAttack When = EArmyRuleAttack::Any;
    UPROPERTY(EditAnywhere, Category = "Special rule") EArmyRuleEffect Effect = EArmyRuleEffect::DamageDealt;
    // Percent, or centimetres for Sight and Range per point. Not used by Ignores Slow Ground.
    UPROPERTY(EditAnywhere, Category = "Special rule") int32 Amount = 0;
    // 0: helps the Group that has it. Above 0: helps other friendly Groups this near instead.
    UPROPERTY(EditAnywhere, Category = "Special rule") int32 NearbyMetres = 0;
};

USTRUCT()
struct SKIRMISHSANDBOX_API FArmyRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Rules") int32 TotalPoints = 1200;
    UPROPERTY(EditAnywhere, Category = "Rules") int32 MaxGroups = 8;
    UPROPERTY(EditAnywhere, Category = "Rules") TArray<FArmyList> Armies;
    UPROPERTY(EditAnywhere, Category = "Rules") FArmyCombatRules Combat;
    UPROPERTY(EditAnywhere, Category = "Rules") FArmySightRules Sight;
    UPROPERTY(EditAnywhere, Category = "Rules") FArmyMatchRules Match;
    UPROPERTY(EditAnywhere, Category = "Rules") FArmyFieldRules Field;
    UPROPERTY(EditAnywhere, Category = "Rules") TArray<FArmySpecialRule> SpecialRules;

    FArmyRules();

    const FArmyList* FindList(ESkirmishArmy Army) const;
    // Bought Unit types only; null for the Commander.
    const FArmyUnitType* FindUnit(ESkirmishArmy Army, FName Id) const;
    const FArmyUnitType* FindCommander(ESkirmishArmy Army) const;

    bool Validate(TArray<FString>* OutProblems = nullptr) const;
};

// How many figures a Group of this Role shows; looks only.
SKIRMISHSANDBOX_API int32 ArmyFigures(EArmyRole Role);

// Stops at Range on an attack order: it has a Range, and Ranged at least Melee.
SKIRMISHSANDBOX_API bool SkirmishPrefersShooting(const FArmyStats& Stats);
// How far one that sees SightCm in the open spots such a target.
SKIRMISHSANDBOX_API double SkirmishSpotCm(double SightCm, bool bTrees, bool bObserverHigher,
    const FArmySightRules& Rules);

// The health pool of a Group.
SKIRMISHSANDBOX_API int32 SkirmishMaxHealth(const FArmyStats& Stats, const FArmyCombatRules& Rules);

SKIRMISHSANDBOX_API const TCHAR* LexToString(ESkirmishArmy Army);
// As a screen writes it; LexToString is the short form for logs and flags.
SKIRMISHSANDBOX_API const TCHAR* ArmyDisplayName(ESkirmishArmy Army);
