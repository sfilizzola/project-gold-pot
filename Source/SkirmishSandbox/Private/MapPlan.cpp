#include "MapPlan.h"
#include "MapLayers.h"

int32 FMapPlan::HeightSide() const
{
    return HeightCellCm > 0.f ? FMath::RoundToInt(SizeCm / HeightCellCm) + 1 : 0;
}

int32 FMapPlan::FlagSide() const
{
    return FlagCellCm > 0.f ? FMath::RoundToInt(SizeCm / FlagCellCm) : 0;
}

bool FMapPlan::IsInside(FVector2D P) const
{
    const double Half = SizeCm * 0.5;
    return FMath::Abs(P.X) <= Half && FMath::Abs(P.Y) <= Half;
}

float FMapPlan::HeightAt(FVector2D P) const
{
    const int32 Side = HeightSide();
    if (Side < 2 || Heights.Num() != Side * Side) { return 0.f; }
    const double Half = SizeCm * 0.5;
    const double GridX = (FMath::Clamp(P.X, -Half, Half) + Half) / HeightCellCm;
    const double GridY = (FMath::Clamp(P.Y, -Half, Half) + Half) / HeightCellCm;
    const int32 X = FMath::Clamp(FMath::FloorToInt32(GridX), 0, Side - 2);
    const int32 Y = FMath::Clamp(FMath::FloorToInt32(GridY), 0, Side - 2);
    const double FracX = GridX - X;
    const double FracY = GridY - Y;
    const double H00 = Heights[X * Side + Y];
    const double H10 = Heights[(X + 1) * Side + Y];
    const double H01 = Heights[X * Side + Y + 1];
    const double H11 = Heights[(X + 1) * Side + Y + 1];
    return static_cast<float>(FracX >= FracY
        ? H00 + (H10 - H00) * FracX + (H11 - H10) * FracY
        : H00 + (H11 - H01) * FracX + (H01 - H00) * FracY);
}

uint8 FMapPlan::FlagsAt(FVector2D P) const
{
    const int32 Side = FlagSide();
    if (!IsInside(P) || Side < 1 || Flags.Num() != Side * Side) { return Cell_Blocked; }
    const double Half = SizeCm * 0.5;
    const int32 X = FMath::Clamp(FMath::FloorToInt32((P.X + Half) / FlagCellCm), 0, Side - 1);
    const int32 Y = FMath::Clamp(FMath::FloorToInt32((P.Y + Half) / FlagCellCm), 0, Side - 1);
    return Flags[X * Side + Y];
}

FVector2D FMapPlan::CellCentre(int32 X, int32 Y) const
{
    const double Half = SizeCm * 0.5;
    return FVector2D(-Half + (X + 0.5) * FlagCellCm, -Half + (Y + 0.5) * FlagCellCm);
}

FMapPlan PlanMap(int32 Seed, const FMapRules& Rules)
{
    FString Error;
    if (!Rules.Validate(&Error))
    {
        UE_LOG(LogTemp, Warning, TEXT("Map Generator Rules: %s; using the defaults"), *Error);
        return PlanMap(Seed, FMapRules());
    }

    FMapPlan Plan;
    Plan.Seed = Seed;
    Plan.SizeCm = Rules.SizeCm;
    Plan.HeightCellCm = Rules.HeightCellCm;
    Plan.FlagCellCm = Rules.FlagCellCm;

    FRandomStream Stream(Seed);
    MapLayers::PlanTerrain(Plan, Rules, Stream);
    return Plan;
}
