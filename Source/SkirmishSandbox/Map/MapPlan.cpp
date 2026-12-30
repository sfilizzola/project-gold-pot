#include "Map/MapPlan.h"
#include "Map/MapLayers.h"

namespace
{
    constexpr int32 MaxRetries = 20;
    // Closer than this counts as touching, so float error cannot turn a joint into a squeeze point.
    constexpr double TouchCm = 0.5;

    struct FCorners { FVector2D Point[4]; };

    FCorners CornersOf(const FMapFootprint& Print)
    {
        const FVector2D X = FVector2D(Print.HalfExtent.X, 0).GetRotated(Print.YawDegrees);
        const FVector2D Y = FVector2D(0, Print.HalfExtent.Y).GetRotated(Print.YawDegrees);
        return { { Print.Centre + X + Y, Print.Centre - X + Y, Print.Centre - X - Y, Print.Centre + X - Y } };
    }

    // True if one of the sides of Of separates the two rectangles.
    bool Separates(const FMapFootprint& Of, const FCorners& Other)
    {
        for (int32 Axis = 0; Axis < 2; ++Axis)
        {
            const FVector2D Direction = FVector2D(Axis == 0 ? 1 : 0, Axis == 0 ? 0 : 1).GetRotated(Of.YawDegrees);
            double Low = TNumericLimits<double>::Max(), High = TNumericLimits<double>::Lowest();
            for (const FVector2D& P : Other.Point)
            {
                const double Along = FVector2D::DotProduct(P - Of.Centre, Direction);
                Low = FMath::Min(Low, Along);
                High = FMath::Max(High, Along);
            }
            const double Half = Axis == 0 ? Of.HalfExtent.X : Of.HalfExtent.Y;
            if (Low > Half + TouchCm || High < -Half - TouchCm) { return true; }
        }
        return false;
    }

    double PointGap(const FVector2D& P, const FMapFootprint& Print)
    {
        const FVector2D Local = (P - Print.Centre).GetRotated(-Print.YawDegrees);
        const FVector2D Outside(FMath::Max(FMath::Abs(Local.X) - Print.HalfExtent.X, 0.0), FMath::Max(FMath::Abs(Local.Y) - Print.HalfExtent.Y, 0.0));
        return Outside.Size();
    }
}

TArray<FMapFootprint> MapFootprints(const FMapObject& Object)
{
    if (Object.Kind != EMapObjectKind::RuinArch)
    {
        return { { Object.Position, FVector2D(Object.Size.X, Object.Size.Y) * 0.5, Object.YawDegrees } };
    }
    // Square pillars as thick as the arch, standing at the two ends of its width.
    const double Pillar = Object.Size.Y;
    const FVector2D Offset = FVector2D(0.5 * (Object.Size.X - Pillar), 0).GetRotated(Object.YawDegrees);
    const FVector2D Half(0.5 * Pillar, 0.5 * Pillar);
    return { { Object.Position - Offset, Half, Object.YawDegrees }, { Object.Position + Offset, Half, Object.YawDegrees } };
}

bool IsBlockingKind(EMapObjectKind Kind)
{
    return Kind == EMapObjectKind::Boulder || Kind == EMapObjectKind::Pine || Kind == EMapObjectKind::RuinWall
        || Kind == EMapObjectKind::RuinArch || Kind == EMapObjectKind::Fence;
}

bool IsSlowingKind(EMapObjectKind Kind)
{
    return Kind == EMapObjectKind::Brush || Kind == EMapObjectKind::Rubble;
}

bool IsTreeKind(EMapObjectKind Kind)
{
    return Kind == EMapObjectKind::Pine || Kind == EMapObjectKind::ForestTree;
}

float FootprintGapCm(const FMapFootprint& A, const FMapFootprint& B)
{
    const FCorners CornersA = CornersOf(A);
    const FCorners CornersB = CornersOf(B);
    if (!Separates(A, CornersB) && !Separates(B, CornersA)) { return 0.f; }
    // Apart, the shortest distance between two rectangles always starts at a corner of one of them.
    double Gap = TNumericLimits<double>::Max();
    for (const FVector2D& P : CornersA.Point) { Gap = FMath::Min(Gap, PointGap(P, B)); }
    for (const FVector2D& P : CornersB.Point) { Gap = FMath::Min(Gap, PointGap(P, A)); }
    return static_cast<float>(Gap);
}

TArray<bool> MapLayers::ReachableCells(const FMapPlan& Plan)
{
    const int32 Side = Plan.FlagSide();
    TArray<bool> Reached;
    if (Side < 1 || Plan.Flags.Num() != Side * Side) { return Reached; }
    Reached.Init(false, Side * Side);

    const double Half = 0.5 * Plan.SizeCm;
    const FVector2D Start = Plan.StartZones[0].GetCenter();
    const int32 StartX = FMath::Clamp(FMath::FloorToInt32((Start.X + Half) / Plan.FlagCellCm), 0, Side - 1);
    const int32 StartY = FMath::Clamp(FMath::FloorToInt32((Start.Y + Half) / Plan.FlagCellCm), 0, Side - 1);

    TArray<int32> Open;
    const auto Visit = [&Plan, &Reached, &Open, Side](int32 X, int32 Y)
    {
        if (X < 0 || Y < 0 || X >= Side || Y >= Side) { return; }
        const int32 Index = X * Side + Y;
        if (Reached[Index] || (Plan.Flags[Index] & Cell_Blocked)) { return; }
        Reached[Index] = true;
        Open.Add(Index);
    };
    Visit(StartX, StartY);
    while (Open.Num() > 0)
    {
        const int32 Index = Open.Pop(EAllowShrinking::No);
        const int32 X = Index / Side;
        const int32 Y = Index % Side;
        Visit(X - 1, Y);
        Visit(X + 1, Y);
        Visit(X, Y - 1);
        Visit(X, Y + 1);
    }
    return Reached;
}

bool IsFullyConnected(const FMapPlan& Plan)
{
    const TArray<bool> Reached = MapLayers::ReachableCells(Plan);
    if (Reached.Num() == 0) { return false; }
    for (int32 i = 0; i < Reached.Num(); ++i)
    {
        if (!Reached[i] && !(Plan.Flags[i] & Cell_Blocked)) { return false; }
    }
    return true;
}

bool IsStartAreaUsable(const FMapPlan& Plan, int32 Side)
{
    const FBox2D& Zone = Plan.StartZones[Side];
    int32 Cells = 0, Open = 0;
    for (int32 X = 0; X < Plan.FlagSide(); ++X)
    {
        for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
        {
            const FVector2D Centre = Plan.CellCentre(X, Y);
            if (!Zone.IsInside(Centre)) { continue; }
            ++Cells;
            if (!(Plan.FlagsAt(Centre) & Cell_Blocked)) { ++Open; }
        }
    }
    return Cells > 0 && Open * 2 >= Cells && !(Plan.FlagsAt(Zone.GetCenter()) & Cell_Blocked);
}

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

    for (int32 Attempt = 0;; ++Attempt)
    {
        FMapPlan Plan;
        Plan.Seed = Seed;
        Plan.Attempt = Attempt;
        Plan.SizeCm = Rules.SizeCm;
        Plan.HeightCellCm = Rules.HeightCellCm;
        Plan.FlagCellCm = Rules.FlagCellCm;

        // A retry starts over from a seed derived from the first, so the result stays repeatable.
        FRandomStream Stream(Attempt == 0 ? Seed : static_cast<int32>(HashCombine(static_cast<uint32>(Seed), static_cast<uint32>(Attempt))));
        MapLayers::PlanTerrain(Plan, Rules, Stream);
        // Keep tree density and cosmetic variations independent of the obstacle rolls.
        FRandomStream ForestStream(Stream.GetCurrentSeed());
        MapLayers::PlanForests(Plan, Rules, ForestStream);
        MapLayers::PlanObjects(Plan, Rules, Stream);
        if (IsFullyConnected(Plan) && IsStartAreaUsable(Plan, 0) && IsStartAreaUsable(Plan, 1)) { return Plan; }
        if (Attempt == MaxRetries)
        {
            MapLayers::OpenSealedAreas(Plan);
            return Plan;
        }
    }
}
