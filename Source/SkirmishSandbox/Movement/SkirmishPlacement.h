#pragma once

#include "CoreMinimal.h"

class FMapPathfinder;
struct FMapPlan;

// Where ordered groups will stand. Pure maths over the planned map: no actors. The preview and the order use the same
// result, so what is shown is what happens.

constexpr float PlacementGapCm = 100.f;      // between neighbouring footprints
constexpr float PlacementLineCm = 2000.f;    // a wider line wraps into another row behind
constexpr float PlacementAdjustCm = 300.f;   // the farthest a blocked footprint is moved

struct FPlacementGroup
{
    int32 Group = 0;
    int32 Number = 0;   // as the player knows it, for the reason given; 0 means Group + 1
    int32 Members = 1;
    float BodyScale = 1.f;
    float RadiusCm = 42.f;   // one body
    FVector2D Anchor = FVector2D::ZeroVector;   // where member 0 stands now
    TOptional<FVector2D> Centre;   // the middle of the members now; the anchor if unset
    float Yaw = 0.f;               // the way it faces now
    bool bIgnoresSlow = false;     // slow ground, but not water
};

enum class EPlacementState : uint8 { Valid, Penalty, Adjusted, Blocked };

struct FPlacedGroup
{
    int32 Group = 0;
    float RadiusCm = 42.f;
    float Yaw = 0.f;
    FVector2D Anchor = FVector2D::ZeroVector;
    TArray<FVector2D> Members;   // member 0 is the anchor
    TArray<FVector2D> Route;     // from where the anchor is now to its spot
    EPlacementState State = EPlacementState::Valid;
};

struct FPlacement
{
    TArray<FPlacedGroup> Groups;
    bool bValid = false;
    FString Reason;   // why nobody can go
};

struct FPlacementWorld
{
    const FMapPathfinder* Paths = nullptr;   // the generated map, else the flat arena
    const FMapPathfinder* FreePaths = nullptr;   // the same for groups that ignore slow ground (Paths if unset)
    const FMapPlan* Plan = nullptr;
    float ArenaHalfCm = 2000.f;              // used without a map
    TArray<FVector> Occupied;                // X, Y and radius of whatever stands still and is not being ordered
};

// Groups stand in a line abreast centred on Destination, keeping their left-to-right order. With Yaw they all face it;
// without, each faces its direction of travel and the line lies across the average direction.
SKIRMISHSANDBOX_API FPlacement PlanPlacement(TConstArrayView<FPlacementGroup> Groups, const FVector2D& Destination,
    TOptional<float> Yaw, const FPlacementWorld& World);
