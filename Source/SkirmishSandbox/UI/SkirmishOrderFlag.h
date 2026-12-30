#pragma once
#include "UI/SkirmishRouteRibbon.h"
#include "SkirmishOrderFlag.generated.h"

struct FSkirmishFlagView;
SKIRMISHSANDBOX_API FSkirmishShape BuildOrderFlag(int32 Number, const FLinearColor& Color);

UCLASS()
class USkirmishOrderFlag : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    void Plant(const FSkirmishFlagView& Flag, const FVector& Eye, const FRotator& Look);

private:
    int32 LastNumber = INDEX_NONE;
    FLinearColor LastColor = FLinearColor::Transparent;
};
