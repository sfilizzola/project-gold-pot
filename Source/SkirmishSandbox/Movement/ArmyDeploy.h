#pragma once

#include "CoreMinimal.h"
#include "Match/ArmyMatch.h"

// Where a Group may stand while the Team is being arranged, with no world or actors.

// The ground a Group takes: its figures' spots around its anchor when facing +X.
struct SKIRMISHSANDBOX_API FArmyFootprint
{
    TArray<FVector2D> Offsets;
    float BodyRadiusCm = 0.f;
    double RadiusCm() const;
};

enum class EArmyDrop : uint8 { Ok, Outside, Overlaps, Blocked };

// Whether the Group at Index may stand at Spots[Index] facing Yaw. Open is true where a figure of that radius can stand.
SKIRMISHSANDBOX_API EArmyDrop ArmyCheckDrop(const FBox2D& Area, TConstArrayView<FArmySpot> Spots, int32 Index, const FArmyFootprint& Group,
    float Yaw, TFunctionRef<bool(const FVector2D&, float)> Open);

// A legal spot for every Group, facing +X, as near its packed spot as the ground allows. Dry ground is taken first.
// A Group with no legal spot at all keeps its packed one.
SKIRMISHSANDBOX_API TArray<FVector2D> ArmyStartLayout(const FBox2D& Area, TConstArrayView<FArmyFootprint> Groups,
    TConstArrayView<FVector2D> Packed, TFunctionRef<bool(const FVector2D&, float)> Open, TFunctionRef<bool(const FVector2D&)> Wet);
