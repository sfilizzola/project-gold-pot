#pragma once

#include "CoreMinimal.h"

// Where a Group may stand while the Team is being arranged, with no world or actors.

// A Group's footprint while arranging.
struct FSkirmishSpot
{
    FVector2D Position = FVector2D::ZeroVector;
    double RadiusCm = 0.0;
};

enum class ESkirmishSpotResult : uint8 { Ok, Outside, Overlaps };
// Whether the Group at Index fits the start area among the others. Outside is reported before Overlaps.
SKIRMISHSANDBOX_API ESkirmishSpotResult SkirmishCheckSpot(const FBox2D& Area, TConstArrayView<FSkirmishSpot> Spots, int32 Index);

// The ground a Group takes: its figures' spots around its anchor when facing +X.
struct SKIRMISHSANDBOX_API FSkirmishFootprint
{
    TArray<FVector2D> Offsets;
    float BodyRadiusCm = 0.f;
    double RadiusCm() const;
};

enum class ESkirmishDrop : uint8 { Ok, Outside, Overlaps, Blocked };

// Whether the Group at Index may stand at Spots[Index] facing Yaw. Open is true where a figure of that radius can stand.
SKIRMISHSANDBOX_API ESkirmishDrop SkirmishCheckDrop(const FBox2D& Area, TConstArrayView<FSkirmishSpot> Spots, int32 Index, const FSkirmishFootprint& Group,
    float Yaw, TFunctionRef<bool(const FVector2D&, float)> Open);

// A legal spot for every Group, facing +X, as near its packed spot as the ground allows. Dry ground is taken first.
// A Group with no legal spot at all keeps its packed one.
SKIRMISHSANDBOX_API TArray<FVector2D> SkirmishStartLayout(const FBox2D& Area, TConstArrayView<FSkirmishFootprint> Groups,
    TConstArrayView<FVector2D> Packed, TFunctionRef<bool(const FVector2D&, float)> Open, TFunctionRef<bool(const FVector2D&)> Wet);
