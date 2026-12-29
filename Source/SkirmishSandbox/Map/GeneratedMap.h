#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Map/MapPlan.h"
#include "GeneratedMap.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
struct FMapMesh;
class FMapPathfinder;

// A planned map built in the world: ground, water, objects, edge walls and light. Meant to stand at the origin, unturned.
UCLASS()
class SKIRMISHSANDBOX_API AGeneratedMap : public AActor
{
    GENERATED_BODY()

public:
    AGeneratedMap();
    // Out of line, where FMapPathfinder is complete.
    AGeneratedMap(FVTableHelper& Helper);
    virtual ~AGeneratedMap() override;

    // Plans and builds the map for Seed; calling again replaces everything.
    void Generate(int32 Seed);
    // Builds a plan made elsewhere, replacing everything.
    void Build(FMapPlan InPlan, const FMapRules& InRules);
    const FMapPlan& GetPlan() const { return Plan; }
    // P on the ground: Z is the plan height.
    FVector GroundPoint(FVector2D P) const;
    // What walking speed is multiplied by at P: the SlowSpeedFactor rule in water and slow patches, else 1.
    // Units that ignore slow ground are slowed by water only.
    float SpeedFactorAt(const FVector& P, bool bIgnoresSlow = false) const;
    // Paths over the current plan; rebuilt by every Generate.
    // The viewer's side walks round the other side's standing figures; the other side plans on the bare map, unless both
    // sides are played by people, when each walks round what it sees.
    const FMapPathfinder& GetPathfinder(int32 Side = 0, bool bIgnoresSlow = false) const;
    void SetViewerSide(int32 Side);
    void SetTwoViewers(bool bBoth);
    bool HasTwoViewers() const { return bTwoViewers; }
    // Makes the living figures a viewing side sees of its enemy obstacles to its paths, where they are now. Called when one
    // appears or goes. Does nothing on the flat arena.
    static void UpdateBlocks(const UWorld* World);
    float GetPlanMs() const { return PlanMs; }
    float GetBuildMs() const { return BuildMs; }
    static constexpr int32 MaxForestRevealSpots = 16;
    // Updates the world positions where forest canopy opens toward the camera (empty = completely opaque).
    void SetForestRevealSpots(TConstArrayView<FVector> Spots);
    const TArray<FVector>& GetForestRevealSpots() const { return ForestRevealSpots; }
    // The first generated map in World, or nullptr on the flat arena.
    static AGeneratedMap* Find(const UWorld* World);

private:
    void ApplyMesh(UProceduralMeshComponent* Component, const FMapMesh& Mesh, bool bCollide);
    void ApplyForestMesh(const FMapMesh& Mesh);
    void PushForestRevealParams();
    void BuildObjects();
    void PlaceEdgeWalls();
    // Empties both sides' blocks and fills those of whoever is viewing.
    void ResetBlocks();

    FMapPlan Plan;
    float SlowFactor = 1.f;
    int32 ViewerSide = 0;
    bool bTwoViewers = false;
    // By side, then for units that slow ground slows and those that ignore it.
    TUniquePtr<FMapPathfinder> Pathfinders[2][2];
    float PlanMs = 0.f;
    float BuildMs = 0.f;

    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Ground;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Water;
    // Thin mist a little above the water; empty when its material is missing.
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Mist;
    // All blocking shapes, and all shapes without collision, one section per colour.
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Solid;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Decor;
    // Trees: edge pines that block units and the camera, but no shot or sight.
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Trees;
    // Walkable forest trees: no collision on any channel, surprise-preserving see-through material.
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Forest;
    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> EdgeWalls;
    // One per object kind that has a mesh override.
    UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Overrides;
    UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> ForestMaterials;
    TArray<FVector> ForestRevealSpots;
    // The blending ground material, or null when its asset is missing.
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> GroundMaterial;
    UPROPERTY(Transient) TObjectPtr<UMaterialInterface> MistMaterial;
};
