#include "Map/MapGenSettings.h"

namespace
{
    // Upper bounds keep a mistyped value from asking for gigabytes of cells or endless placement loops.
    constexpr float MaxSizeCm = 100000.f;
    // Just under the steepest floor a character walks on (the engine's 44.77 degrees).
    constexpr float MaxWalkableDegrees = 44.f;
    constexpr float MaxCellsPerSide = 1000.f;
    constexpr int32 MaxPondLimit = 64;
    // Blockers and slow patches are checked against each other and the route, on every retry.
    constexpr int32 MaxPlacedLimit = 5000;
    // Decoration costs the same for each piece.
    constexpr int32 MaxSmallLimit = 100000;

    bool DividesMap(float Size, float Cell)
    {
        if (!(Cell > 0.f)) { return false; }
        const float Cells = Size / Cell;
        return Cells >= 1.f && Cells <= MaxCellsPerSide && FMath::IsNearlyEqual(Cells, FMath::RoundToFloat(Cells), 1.e-3f);
    }
}

bool FMapRules::Validate(FString* OutError) const
{
    const auto Fail = [OutError](const TCHAR* Problem)
    {
        if (OutError) { *OutError = Problem; }
        return false;
    };

    for (const float Value : { SizeCm, HeightCellCm, FlagCellCm, MaxHillCm, MaxSlopeDegrees, WaterBedCm, WaterSurfaceCm,
        SlowSpeedFactor, MinGapCm, RouteWidthCm, StartDepthCm, StartWidthCm, EdgeMarginCm, RiverChance, RoadChance })
    {
        if (!FMath::IsFinite(Value)) { return Fail(TEXT("every value must be a finite number")); }
    }
    if (!(SizeCm > 0.f && SizeCm <= MaxSizeCm)) { return Fail(TEXT("SizeCm must be above 0 and at most 100000")); }
    if (!DividesMap(SizeCm, HeightCellCm)) { return Fail(TEXT("HeightCellCm must divide SizeCm into 1 to 1000 cells")); }
    if (!DividesMap(SizeCm, FlagCellCm)) { return Fail(TEXT("FlagCellCm must divide SizeCm into 1 to 1000 cells")); }
    if (MaxHillCm < 0.f) { return Fail(TEXT("MaxHillCm must not be negative")); }
    if (!(MaxSlopeDegrees > 0.f && MaxSlopeDegrees <= MaxWalkableDegrees)) { return Fail(TEXT("MaxSlopeDegrees must be above 0 and at most 44, the steepest units can walk")); }
    if (!(WaterBedCm < WaterSurfaceCm && WaterSurfaceCm <= 0.f)) { return Fail(TEXT("WaterBedCm must be below WaterSurfaceCm, which must not be above 0")); }
    // A bank must be able to climb from the bed back to ground level within one height cell.
    if (FMath::Tan(FMath::DegreesToRadians(MaxSlopeDegrees)) * HeightCellCm / UE_SQRT_2 < -WaterBedCm)
    {
        return Fail(TEXT("WaterBedCm is too deep for MaxSlopeDegrees and HeightCellCm"));
    }
    if (!(SlowSpeedFactor > 0.f && SlowSpeedFactor <= 1.f)) { return Fail(TEXT("SlowSpeedFactor must be above 0 and at most 1")); }
    if (MinGapCm < 0.f) { return Fail(TEXT("MinGapCm must not be negative")); }
    if (!(StartDepthCm > 0.f && 2.f * StartDepthCm < SizeCm)) { return Fail(TEXT("StartDepthCm must be above 0 and under half of SizeCm")); }
    if (!(StartWidthCm > 0.f && StartWidthCm <= SizeCm)) { return Fail(TEXT("StartWidthCm must be above 0 and at most SizeCm")); }
    if (EdgeMarginCm < 0.f) { return Fail(TEXT("EdgeMarginCm must not be negative")); }
    if (!(RouteWidthCm > 0.f && RouteWidthCm <= StartWidthCm && RouteWidthCm + 2.f * EdgeMarginCm <= SizeCm))
    {
        return Fail(TEXT("RouteWidthCm must be above 0, fit a start zone and fit inside the edge margins"));
    }
    if (RiverChance < 0.f || RiverChance > 1.f || RoadChance < 0.f || RoadChance > 1.f) { return Fail(TEXT("chances must be between 0 and 1")); }
    if (MaxPonds < 0 || MaxPonds > MaxPondLimit) { return Fail(TEXT("MaxPonds must be between 0 and 64")); }
    if (MinForests < 0 || MaxForests < MinForests || MaxForests > MaxPondLimit)
    {
        return Fail(TEXT("MinForests and MaxForests must satisfy 0 <= MinForests <= MaxForests <= 64"));
    }
    for (const int32 Count : { MaxBigObjects, MaxRuinClusters, MaxSlowPatches })
    {
        if (Count < 0 || Count > MaxPlacedLimit) { return Fail(TEXT("MaxBigObjects, MaxRuinClusters and MaxSlowPatches must be between 0 and 5000")); }
    }
    if (MaxSmallObjects < 0 || MaxSmallObjects > MaxSmallLimit) { return Fail(TEXT("MaxSmallObjects must be between 0 and 100000")); }
    return true;
}

UMapGenSettings::UMapGenSettings()
{
    CategoryName = TEXT("Game");
    SectionName = TEXT("Map Generator Rules");
}

const FMapRules& UMapGenSettings::GetRules()
{
    const FMapRules& Configured = GetDefault<UMapGenSettings>()->Rules;
    FString Error;
    if (Configured.Validate(&Error)) { return Configured; }
    UE_LOG(LogTemp, Warning, TEXT("Map Generator Rules: %s; using the defaults"), *Error);
    static const FMapRules Defaults;
    return Defaults;
}

#if WITH_EDITOR
void UMapGenSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    FString Error;
    if (!Rules.Validate(&Error)) { UE_LOG(LogTemp, Warning, TEXT("Map Generator Rules: %s"), *Error); }
}
#endif
