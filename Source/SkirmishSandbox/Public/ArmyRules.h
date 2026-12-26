#pragma once

#include "CoreMinimal.h"
#include "SandboxMenu.h"
#include "ArmyRules.generated.h"

// The new army rules (docs/game-rules.md). The game does not use them yet: FSkirmishRules still runs it.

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
};

USTRUCT()
struct FArmyList
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Army") ESandboxArmy Army = ESandboxArmy::Dwarves;
    // What can be bought; never Role Commander.
    UPROPERTY(EditAnywhere, Category = "Army") TArray<FArmyUnitType> Units;
    // The first is the Army's Commander. More are for later.
    UPROPERTY(EditAnywhere, Category = "Army") TArray<FArmyUnitType> Commanders;
};

USTRUCT()
struct SKIRMISHSANDBOX_API FArmyRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Rules") int32 TotalPoints = 1200;
    UPROPERTY(EditAnywhere, Category = "Rules") int32 MaxGroups = 8;
    UPROPERTY(EditAnywhere, Category = "Rules") TArray<FArmyList> Armies;

    FArmyRules();

    const FArmyList* FindList(ESandboxArmy Army) const;
    // Bought Unit types only; null for the Commander.
    const FArmyUnitType* FindUnit(ESandboxArmy Army, FName Id) const;
    const FArmyUnitType* FindCommander(ESandboxArmy Army) const;

    // True if a damaged Group of this Role fights more weakly.
    static bool Weakens(EArmyRole Role) { return Role != EArmyRole::Brute && Role != EArmyRole::Commander; }

    bool Validate(TArray<FString>* OutProblems = nullptr) const;
};

SKIRMISHSANDBOX_API const TCHAR* LexToString(ESandboxArmy Army);
