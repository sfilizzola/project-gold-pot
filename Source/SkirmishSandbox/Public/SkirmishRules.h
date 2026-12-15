#pragma once

#include "CoreMinimal.h"
#include "SkirmishRules.generated.h"

// Character size. Every character of a size has identical base stats.
UENUM(BlueprintType)
enum class ESkirmishSize : uint8
{
    Small,
    Medium,
    Large
};

constexpr int32 SkirmishSizeCount = 3;

// Base stats of one size. These are starting values for balancing, not validated by play.
USTRUCT(BlueprintType)
struct SKIRMISHSANDBOX_API FSkirmishSizeStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
    int32 RangedAttack = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
    int32 MeleeAttack = 0;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
    int32 Defense = 0;

    // Unreal's unit: centimetres per second. Designers think in metres per second, so
    // 6.0 m/s is entered here as 600. Use GetSpeedMetersPerSecond() to read it back in m/s.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", Units = "cm/s"))
    float SpeedCmPerSecond = 0.f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
    int32 HitPoints = 1;

    // Points this character costs against the team budget.
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
    int32 Cost = 1;

    float GetSpeedMetersPerSecond() const { return SpeedCmPerSecond / 100.f; }
};

// The numbers team building runs on: the budget and the per-size stats.
USTRUCT(BlueprintType)
struct SKIRMISHSANDBOX_API FSkirmishRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules", meta = (ClampMin = "0"))
    int32 PointBudget = 1200;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
    FSkirmishSizeStats Small;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
    FSkirmishSizeStats Medium;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules")
    FSkirmishSizeStats Large;

    FSkirmishRules();

    const FSkirmishSizeStats& GetStats(ESkirmishSize Size) const;
    int32 GetCost(ESkirmishSize Size) const { return GetStats(Size).Cost; }

    // Most characters of this size one team can hold: the budget divided by the cost, rounded down.
    int32 GetMaxPerTeam(ESkirmishSize Size) const;
};

SKIRMISHSANDBOX_API const TCHAR* LexToString(ESkirmishSize Size);
