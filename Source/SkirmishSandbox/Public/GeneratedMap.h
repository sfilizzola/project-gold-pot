#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MapPlan.h"
#include "GeneratedMap.generated.h"

class UBoxComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UProceduralMeshComponent;
struct FMapMesh;

// A planned map built in the world: ground, water, objects, edge walls and light. Meant to stand at the origin, unturned.
UCLASS()
class SKIRMISHSANDBOX_API AGeneratedMap : public AActor
{
    GENERATED_BODY()

public:
    AGeneratedMap();

    // Plans and builds the map for Seed; calling again replaces everything.
    void Generate(int32 Seed);
    const FMapPlan& GetPlan() const { return Plan; }
    // P on the ground: Z is the plan height.
    FVector GroundPoint(FVector2D P) const;
    float GetPlanMs() const { return PlanMs; }
    float GetBuildMs() const { return BuildMs; }
    // The first generated map in World, or nullptr on the flat arena.
    static AGeneratedMap* Find(const UWorld* World);

private:
    void ApplyMesh(UProceduralMeshComponent* Component, const FMapMesh& Mesh, bool bCollide);
    void BuildObjects();
    void PlaceEdgeWalls();

    FMapPlan Plan;
    float PlanMs = 0.f;
    float BuildMs = 0.f;

    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Ground;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Water;
    // All blocking shapes, and all shapes without collision, one section per colour.
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Solid;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Decor;
    UPROPERTY() TArray<TObjectPtr<UBoxComponent>> EdgeWalls;
    // One per object kind that has a mesh override.
    UPROPERTY(Transient) TArray<TObjectPtr<UInstancedStaticMeshComponent>> Overrides;
    UPROPERTY() TObjectPtr<UMaterialInterface> BaseMaterial;
    UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;
};
