#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "SkirmishRouteRibbon.generated.h"

struct FSkirmishGroupView;
class AGeneratedMap;

struct FSkirmishShape
{
    TArray<FVector> Vertices;
    TArray<int32> Triangles;
    TArray<FLinearColor> Colors;
    void Draw(UProceduralMeshComponent& Mesh, int32 Section) const;
};

SKIRMISHSANDBOX_API FSkirmishShape BuildRouteStrip(TConstArrayView<FVector> Route,
    TFunctionRef<double(const FVector2D&)> HeightAt, const FLinearColor& Color, float Alpha);

UCLASS()
class USkirmishRouteRibbon : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    void Show(TConstArrayView<FSkirmishGroupView> Groups, const AGeneratedMap* Map);
};
