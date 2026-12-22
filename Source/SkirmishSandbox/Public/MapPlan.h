#pragma once

#include "CoreMinimal.h"
#include "MapGenSettings.h"
#include "MapPlan.generated.h"

// The planned map as plain data: no actors, no world. PlanMap builds it; the game builds geometry from it.

enum EMapCell : uint8
{
    Cell_Start = 1,
    Cell_Route = 2,
    Cell_Road = 4,
    Cell_Water = 8,
    Cell_Slow = 16,
    Cell_Blocked = 32
};

UENUM()
enum class EMapObjectKind : uint8 { Boulder, Pine, RuinWall, RuinArch, Fence, Brush, Rubble, GrassTuft, Pebble, Torch };

struct FMapObject
{
    EMapObjectKind Kind;
    FVector2D Position;
    float YawDegrees;
    FVector Size;
};

struct SKIRMISHSANDBOX_API FMapPlan
{
    int32 Seed = 0;
    int32 Attempt = 0;
    float SizeCm = 0.f;
    float HeightCellCm = 0.f;
    float FlagCellCm = 0.f;
    // HeightSide() x HeightSide() ground vertices, indexed X * HeightSide() + Y.
    TArray<float> Heights;
    // FlagSide() x FlagSide() cells of EMapCell bits, indexed X * FlagSide() + Y.
    TArray<uint8> Flags;
    TArray<FMapObject> Objects;
    TArray<FVector2D> Route;
    // [0] is the -X end (player), [1] the +X end (enemy).
    FBox2D StartZones[2];

    int32 HeightSide() const;
    int32 FlagSide() const;
    bool IsInside(FVector2D P) const;
    // Ground height at P, clamped into the map. Each height cell is two triangles split along the
    // diagonal from vertex (X, Y) to vertex (X + 1, Y + 1); the ground mesh must use the same split.
    float HeightAt(FVector2D P) const;
    // Cell_Blocked outside the map.
    uint8 FlagsAt(FVector2D P) const;
    FVector2D CellCentre(int32 X, int32 Y) const;
};

// The same seed, rules and build give the same plan. Invalid rules are replaced by the defaults.
SKIRMISHSANDBOX_API FMapPlan PlanMap(int32 Seed, const FMapRules& Rules);
