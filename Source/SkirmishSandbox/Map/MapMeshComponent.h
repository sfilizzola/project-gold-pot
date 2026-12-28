#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "MapMeshComponent.generated.h"

// A procedural mesh whose cached collision is told apart by its triangles. In editor builds UE 5.9 keeps cooked
// collision under a key made from the body setup's settings and the mesh id; the plain component has no id, so
// every large procedural mesh was given whichever triangles had been cached first.
UCLASS()
class UMapMeshComponent : public UProceduralMeshComponent
{
    GENERATED_BODY()

public:
    virtual void GetMeshId(FString& OutMeshId) override;
};
