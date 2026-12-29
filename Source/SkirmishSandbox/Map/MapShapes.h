#pragma once

#include "Map/MapPlan.h"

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
        // One a vertex: the ground's blend weights, else Tint.
        TArray<FColor> Colors;
    };
    FSection Sections[static_cast<int32>(EMapColour::Count)];

    // The vertex colour of the faces added next. White leaves the material's colour as it is.
    FColor Tint = FColor::White;

    // Adds a face seen from the side Outward points to, whatever the order of the corners.
    void Triangle(EMapColour Colour, FVector A, FVector B, FVector C, const FVector& Outward);
    // The same with a vertex colour for each corner, in the order of the corners.
    void Triangle(EMapColour Colour, FVector A, FVector B, FVector C, const FVector& Outward, const FColor (&Corners)[3]);
};

namespace MapShapes
{
    // bBlend: one Meadow section whose vertex colours say how much meadow (R), dry grass (G), dirt (B) and forest
    // floor (A) each corner is. Otherwise a section for each colour.
    void AddGround(const FMapPlan& Plan, float WaterSurfaceCm, FMapMesh& Mesh, bool bBlend);
    // One quad a cell, over the water cells and the cells around them. Vertex colours are WaterDepthColour.
    // LiftCm raises the sheet, for the mist above the water; the depths stay those of the water.
    void AddWater(const FMapPlan& Plan, float WaterSurfaceCm, FMapMesh& Mesh, float LiftCm = 0.f);
    // R says how far the ground is below the surface: 127.5 at the waterline, 100 cm over the whole range.
    FColor WaterDepthColour(float DepthCm);
    // Blockers go into Solid and stay inside their footprints; everything without collision goes into Decor.
    // Index only varies the looks.
    void AddObject(const FMapPlan& Plan, const FMapObject& Object, int32 Index, FMapMesh& Solid, FMapMesh& Decor);
    // Whether the Tree spot at Position grows a broadleaf instead of a pine. Kinds come in patches.
    bool IsBroadleaf(int32 Seed, const FVector2D& Position);
    // Lowest (X) and highest (Y) ground under the footprint.
    FVector2D GroundRange(const FMapPlan& Plan, const FMapFootprint& Print);
}
