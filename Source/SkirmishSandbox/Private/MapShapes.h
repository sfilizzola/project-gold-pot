#pragma once

#include "MapPlan.h"

// The built-in low-poly looks: turns a plan into flat-shaded triangles, grouped by colour. No components here.

enum class EMapColour : uint8 { Meadow, DryGrass, Dirt, Needles, Tips, Timber, Stone, Shadow, Pool,
    // Collides but is never drawn.
    Unseen, Count };

// The sRGB colour of the gate kit (docs/maps/gate/kit.md).
FColor MapColourValue(EMapColour Colour);

// Unshared vertices, so every face keeps its own normal.
struct FMapMesh
{
    struct FSection
    {
        TArray<FVector> Vertices;
        TArray<int32> Triangles;
        TArray<FVector> Normals;
    };
    FSection Sections[static_cast<int32>(EMapColour::Count)];

    // Adds a face seen from the side Outward points to, whatever the order of the corners.
    void Triangle(EMapColour Colour, FVector A, FVector B, FVector C, const FVector& Outward);
};

namespace MapShapes
{
    void AddGround(const FMapPlan& Plan, float WaterSurfaceCm, FMapMesh& Mesh);
    void AddWater(const FMapPlan& Plan, float WaterSurfaceCm, FMapMesh& Mesh);
    // Blockers go into Solid and stay inside their footprints; everything without collision goes into Decor.
    // Index only varies the looks.
    void AddObject(const FMapPlan& Plan, const FMapObject& Object, int32 Index, FMapMesh& Solid, FMapMesh& Decor);
    // Lowest (X) and highest (Y) ground under the footprint.
    FVector2D GroundRange(const FMapPlan& Plan, const FMapFootprint& Print);
}
