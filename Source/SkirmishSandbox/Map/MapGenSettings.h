#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MapGenSettings.generated.h"

UENUM()
enum class EMapObjectKind : uint8 { Boulder, Pine, RuinWall, RuinArch, Fence, Brush, Rubble, GrassTuft, Pebble, Torch, ForestTree, FallenLog };

// Every number the map planner works from. Distances are in cm.
USTRUCT()
struct SKIRMISHSANDBOX_API FMapRules
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, Category = "Map") float SizeCm = 20000.f;
    UPROPERTY(EditAnywhere, Category = "Map") float HeightCellCm = 200.f;
    UPROPERTY(EditAnywhere, Category = "Map") float FlagCellCm = 100.f;
    UPROPERTY(EditAnywhere, Category = "Ground") float MaxHillCm = 800.f;
    UPROPERTY(EditAnywhere, Category = "Ground") float MaxSlopeDegrees = 30.f;
    UPROPERTY(EditAnywhere, Category = "Water") float WaterBedCm = -50.f;
    UPROPERTY(EditAnywhere, Category = "Water") float WaterSurfaceCm = -15.f;
    UPROPERTY(EditAnywhere, Category = "Movement") float SlowSpeedFactor = .5f;
    UPROPERTY(EditAnywhere, Category = "Movement") float MinGapCm = 400.f;
    UPROPERTY(EditAnywhere, Category = "Movement") float RouteWidthCm = 800.f;
    UPROPERTY(EditAnywhere, Category = "Map") float StartDepthCm = 2000.f;
    UPROPERTY(EditAnywhere, Category = "Map") float StartWidthCm = 4000.f;
    UPROPERTY(EditAnywhere, Category = "Map") float EdgeMarginCm = 500.f;
    UPROPERTY(EditAnywhere, Category = "Water") float RiverChance = .5f;
    UPROPERTY(EditAnywhere, Category = "Ground") float RoadChance = .5f;
    UPROPERTY(EditAnywhere, Category = "Water") int32 MaxPonds = 4;
    UPROPERTY(EditAnywhere, Category = "Objects") int32 MaxBigObjects = 220;
    UPROPERTY(EditAnywhere, Category = "Objects") int32 MaxRuinClusters = 3;
    UPROPERTY(EditAnywhere, Category = "Objects") int32 MinForests = 9;
    UPROPERTY(EditAnywhere, Category = "Objects") int32 MaxForests = 14;
    UPROPERTY(EditAnywhere, Category = "Objects") int32 MaxSlowPatches = 40;
    UPROPERTY(EditAnywhere, Category = "Objects") int32 MaxSmallObjects = 1500;

    // False if the planner cannot work from these values; OutError then names the first problem.
    bool Validate(FString* OutError = nullptr) const;
};

// Map generator rules, editable in Unreal Editor under Edit > Project Settings > Game > Map Generator Rules.
// Changes are saved as text to Config/DefaultGame.ini. Runtime code reads them through GetRules().
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Map Generator Rules"))
class SKIRMISHSANDBOX_API UMapGenSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UMapGenSettings();

    UPROPERTY(EditAnywhere, Config, Category = "Rules")
    FMapRules Rules;

    // Real models that replace the built-in shapes, per object kind. The model is stretched to the planned size;
    // blocking kinds use its own collision, which should stay inside the planned footprint.
    UPROPERTY(EditAnywhere, Config, Category = "Looks")
    TMap<EMapObjectKind, TSoftObjectPtr<UStaticMesh>> MeshOverrides;

    // The configured rules, or the defaults (with a warning) if the configured ones are invalid.
    static const FMapRules& GetRules();

#if WITH_EDITOR
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
