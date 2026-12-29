#pragma once

#include "CoreMinimal.h"
#include "Map/MapGenSettings.h"

// The planned map as plain data: no actors, no world. PlanMap builds it; the game builds geometry from it.

enum EMapCell : uint8
{
    Cell_Start = 1,
    Cell_Route = 2,
    Cell_Road = 4,
    Cell_Water = 8,
    Cell_Slow = 16,
    Cell_Blocked = 32,
    Cell_Forest = 64
};

// What slows a unit down.
constexpr uint8 MapSlowFlags(bool bIgnoresSlow) { return bIgnoresSlow ? Cell_Water : Cell_Water | Cell_Slow; }

struct FMapObject
{
    EMapObjectKind Kind;
    FVector2D Position;
    float YawDegrees;
    // Full extents before turning: X and Y along the object's own axes, Z up.
    FVector Size;

    bool operator==(const FMapObject& Other) const
    {
        return Kind == Other.Kind && Position == Other.Position && YawDegrees == Other.YawDegrees && Size == Other.Size;
    }
};

// The ground an object stands on: a rectangle turned YawDegrees about its centre.
struct FMapFootprint
{
    FVector2D Centre;
    FVector2D HalfExtent;
    float YawDegrees;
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

// A ruin arch gives its two pillars, with the opening between them; every other object gives one rectangle.
SKIRMISHSANDBOX_API TArray<FMapFootprint> MapFootprints(const FMapObject& Object);
// Blockers stop movement, shots and sight; slow patches only slow; every other kind is decoration.
SKIRMISHSANDBOX_API bool IsBlockingKind(EMapObjectKind Kind);
SKIRMISHSANDBOX_API bool IsSlowingKind(EMapObjectKind Kind);
SKIRMISHSANDBOX_API bool IsTreeKind(EMapObjectKind Kind);
// The shortest distance between two footprints, 0 when they touch or overlap.
SKIRMISHSANDBOX_API float FootprintGapCm(const FMapFootprint& A, const FMapFootprint& B);
// True if every cell without Cell_Blocked can be walked to from the middle of zone 0 in steps along X or Y.
SKIRMISHSANDBOX_API bool IsFullyConnected(const FMapPlan& Plan);

// True if at least half of a side's start area can be stood on, its middle included. Water counts.
SKIRMISHSANDBOX_API bool IsStartAreaUsable(const FMapPlan& Plan, int32 Side);

// The same seed, rules and build give the same plan. Invalid rules are replaced by the defaults.
SKIRMISHSANDBOX_API FMapPlan PlanMap(int32 Seed, const FMapRules& Rules);
