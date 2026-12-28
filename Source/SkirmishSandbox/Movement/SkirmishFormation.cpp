#include "Movement/SkirmishFormation.h"

TArray<FVector2D> SkirmishFormationOffsets(int32 MemberCount, float Spacing)
{
    TArray<FVector2D> Offsets;
    if (MemberCount <= 0) { return Offsets; }
    Offsets.Add(FVector2D::ZeroVector);   // the anchor
    if (MemberCount == 3)
    {
        Offsets.Add(FVector2D(-Spacing, -0.6f * Spacing));
        Offsets.Add(FVector2D(-Spacing, 0.6f * Spacing));
        return Offsets;
    }
    // Rows of Columns members, anchor at the front left; 4 gives the 2 x 2 square.
    const int32 Columns = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(static_cast<float>(MemberCount))));
    for (int32 Index = 1; Index < MemberCount; ++Index)
    {
        Offsets.Add(FVector2D(-(Index / Columns) * Spacing, (Index % Columns) * Spacing));
    }
    return Offsets;
}
