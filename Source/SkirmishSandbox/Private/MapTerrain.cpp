#include "MapLayers.h"

// Layers 0-2 of the plan. Looks that are not game rules (hill spacing, widths of water and road) are constants here.
namespace
{
    constexpr double HillSpacingCm = 5000.0;
    constexpr double RouteSampleCm = 200.0;
    constexpr double BendSampleCm = 500.0;
    constexpr double RoadHalfWidthCm = 200.0;

    // Calls Visit(X, Y) once or more for every grid point within Radius of the polyline.
    // Point (X, Y) of the grid sits at (Origin + X * Step, Origin + Y * Step).
    void ForEachNear(const TArray<FVector2D>& Line, double Radius, int32 Side, double Origin, double Step,
        TFunctionRef<void(int32, int32)> Visit)
    {
        const auto Index = [Side, Origin, Step](double Value)
        {
            return FMath::Clamp(FMath::FloorToInt32((Value - Origin) / Step), 0, Side - 1);
        };
        for (int32 i = 0; i + 1 < Line.Num(); ++i)
        {
            const FVector2D A = Line[i];
            const FVector2D B = Line[i + 1];
            const int32 MaxX = FMath::Min(Index(FMath::Max(A.X, B.X) + Radius) + 1, Side - 1);
            const int32 MaxY = FMath::Min(Index(FMath::Max(A.Y, B.Y) + Radius) + 1, Side - 1);
            for (int32 X = Index(FMath::Min(A.X, B.X) - Radius); X <= MaxX; ++X)
            {
                for (int32 Y = Index(FMath::Min(A.Y, B.Y) - Radius); Y <= MaxY; ++Y)
                {
                    const FVector2D P(Origin + X * Step, Origin + Y * Step);
                    if (FVector2D::DistSquared(P, FMath::ClosestPointOnSegment2D(P, A, B)) <= Radius * Radius) { Visit(X, Y); }
                }
            }
        }
    }

    void MarkCells(FMapPlan& Plan, const TArray<FVector2D>& Line, double Radius, uint8 Flag)
    {
        const int32 Side = Plan.FlagSide();
        const double Origin = -0.5 * Plan.SizeCm + 0.5 * Plan.FlagCellCm;
        ForEachNear(Line, Radius, Side, Origin, Plan.FlagCellCm, [&Plan, Side, Flag](int32 X, int32 Y) { Plan.Flags[X * Side + Y] |= Flag; });
    }

    // A wavy line along one axis from map edge to map edge. MaxOffset bounds how far it strays from the centre line.
    TArray<FVector2D> Meander(const FMapPlan& Plan, FRandomStream& Stream, bool bAlongY, double MaxBase, double MaxOffset)
    {
        const double Half = 0.5 * Plan.SizeCm;
        const double Base = Stream.FRandRange(-MaxBase, MaxBase);
        const double Amplitude = Stream.FRandRange(500.f, 2000.f);
        const double Wavelength = Stream.FRandRange(5000.f, 14000.f);
        const double Phase = Stream.FRandRange(0.f, UE_TWO_PI);
        const int32 Steps = FMath::Max(1, FMath::CeilToInt32(Plan.SizeCm / BendSampleCm));

        TArray<FVector2D> Line;
        for (int32 i = 0; i <= Steps; ++i)
        {
            const double Along = -Half + Plan.SizeCm * i / Steps;
            const double Across = FMath::Clamp(Base + Amplitude * FMath::Sin(Phase + UE_DOUBLE_TWO_PI * Along / Wavelength), -MaxOffset, MaxOffset);
            Line.Add(bAlongY ? FVector2D(Across, Along) : FVector2D(Along, Across));
        }
        return Line;
    }

    void ReserveZones(FMapPlan& Plan, const FMapRules& Rules)
    {
        const double Half = 0.5 * Rules.SizeCm;
        const double HalfWidth = 0.5 * Rules.StartWidthCm;
        Plan.StartZones[0] = FBox2D(FVector2D(-Half, -HalfWidth), FVector2D(-Half + Rules.StartDepthCm, HalfWidth));
        Plan.StartZones[1] = FBox2D(FVector2D(Half - Rules.StartDepthCm, -HalfWidth), FVector2D(Half, HalfWidth));

        const int32 Side = Plan.FlagSide();
        for (int32 X = 0; X < Side; ++X)
        {
            for (int32 Y = 0; Y < Side; ++Y)
            {
                const FVector2D Centre = Plan.CellCentre(X, Y);
                if (Plan.StartZones[0].IsInside(Centre) || Plan.StartZones[1].IsInside(Centre)) { Plan.Flags[X * Side + Y] |= Cell_Start; }
            }
        }
    }

    // Zone centre to zone centre through 3 to 5 sideways waypoints, smoothed with a Catmull-Rom spline.
    void PlanRoute(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)
    {
        const double MaxY = 0.5 * Rules.SizeCm - Rules.EdgeMarginCm - 0.5 * Rules.RouteWidthCm;
        const FVector2D Start = Plan.StartZones[0].GetCenter();
        const FVector2D End = Plan.StartZones[1].GetCenter();
        const double From = Plan.StartZones[0].Max.X;
        const double To = Plan.StartZones[1].Min.X;

        TArray<FVector2D> Points;
        Points.Add(Start);
        const int32 Waypoints = Stream.RandRange(3, 5);
        for (int32 i = 1; i <= Waypoints; ++i)
        {
            Points.Add(FVector2D(From + (To - From) * i / (Waypoints + 1), Stream.FRandRange(-MaxY, MaxY)));
        }
        Points.Add(End);

        Plan.Route.Add(Start);
        for (int32 i = 0; i + 1 < Points.Num(); ++i)
        {
            const FVector2D P0 = Points[FMath::Max(i - 1, 0)];
            const FVector2D P1 = Points[i];
            const FVector2D P2 = Points[i + 1];
            const FVector2D P3 = Points[FMath::Min(i + 2, Points.Num() - 1)];
            const int32 Samples = FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(P1, P2) / RouteSampleCm));
            for (int32 Sample = 1; Sample <= Samples; ++Sample)
            {
                const double T = static_cast<double>(Sample) / Samples;
                FVector2D P = (P1 * 2.0 + (P2 - P0) * T + (P0 * 2.0 - P1 * 5.0 + P2 * 4.0 - P3) * (T * T)
                    + (P1 * 3.0 - P0 - P2 * 3.0 + P3) * (T * T * T)) * 0.5;
                P.Y = FMath::Clamp(P.Y, -MaxY, MaxY);
                Plan.Route.Add(P);
            }
        }
        MarkCells(Plan, Plan.Route, 0.5 * Rules.RouteWidthCm, Cell_Route);
    }

    void RaiseHills(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)
    {
        const double OffsetX = Stream.FRandRange(0.f, 256.f);
        const double OffsetY = Stream.FRandRange(0.f, 256.f);
        const double Gain = Stream.FRandRange(0.9f, 2.f);
        const int32 Side = Plan.HeightSide();
        for (int32 X = 0; X < Side; ++X)
        {
            for (int32 Y = 0; Y < Side; ++Y)
            {
                const FVector2D P(OffsetX + X * Plan.HeightCellCm / HillSpacingCm, OffsetY + Y * Plan.HeightCellCm / HillSpacingCm);
                const double Noise = FMath::PerlinNoise2D(P) + 0.5 * FMath::PerlinNoise2D(P * 2.0);
                Plan.Heights[X * Side + Y] = static_cast<float>(FMath::Clamp(Noise * Gain, 0.0, 1.0) * Rules.MaxHillCm);
            }
        }
    }

    // The road runs across the map between the two start zones, so it never enters them.
    void LayRoad(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)
    {
        if (Stream.FRand() >= Rules.RoadChance) { return; }
        const double Half = 0.5 * Rules.SizeCm;
        const double MaxX = Half - Rules.StartDepthCm - RoadHalfWidthCm - Rules.FlagCellCm;
        if (MaxX <= 0.0) { return; }
        MarkCells(Plan, Meander(Plan, Stream, true, 0.5 * MaxX, MaxX), RoadHalfWidthCm, Cell_Road);
    }

    // Returns which height vertices are under water: ponds in the lowest of a few random spots, and perhaps a river.
    TArray<bool> FloodWater(const FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)
    {
        const int32 Side = Plan.HeightSide();
        const double Half = 0.5 * Rules.SizeCm;
        const double Step = Plan.HeightCellCm;
        TArray<bool> Water;
        Water.Init(false, Side * Side);

        const int32 Ponds = Stream.RandRange(0, Rules.MaxPonds);
        for (int32 Pond = 0; Pond < Ponds; ++Pond)
        {
            FVector2D Centre = FVector2D::ZeroVector;
            float Lowest = TNumericLimits<float>::Max();
            for (int32 Try = 0; Try < 8; ++Try)
            {
                const double CandidateX = Stream.FRandRange(-Half, Half);
                const double CandidateY = Stream.FRandRange(-Half, Half);
                const float Height = Plan.HeightAt(FVector2D(CandidateX, CandidateY));
                if (Height < Lowest) { Lowest = Height; Centre = FVector2D(CandidateX, CandidateY); }
            }
            const double RadiusX = Stream.FRandRange(500.f, 1500.f);
            const double RadiusY = Stream.FRandRange(500.f, 1500.f);
            const double Yaw = Stream.FRandRange(0.f, 180.f);
            for (int32 X = 0; X < Side; ++X)
            {
                for (int32 Y = 0; Y < Side; ++Y)
                {
                    const FVector2D Local = (FVector2D(-Half + X * Step, -Half + Y * Step) - Centre).GetRotated(-Yaw);
                    if (FMath::Square(Local.X / RadiusX) + FMath::Square(Local.Y / RadiusY) <= 1.0) { Water[X * Side + Y] = true; }
                }
            }
        }

        if (Stream.FRand() < Rules.RiverChance)
        {
            const bool bAlongY = Stream.FRand() < 0.5f;
            const double HalfWidth = Stream.FRandRange(300.f, 600.f);
            ForEachNear(Meander(Plan, Stream, bAlongY, 0.6 * Half, Half), HalfWidth, Side, -Half, Step,
                [&Water, Side](int32 X, int32 Y) { Water[X * Side + Y] = true; });
        }

        // A dry rim of two height cells keeps water and its banks out of the start zones.
        for (const FBox2D& Zone : Plan.StartZones)
        {
            const FBox2D Dry = Zone.ExpandBy(2.0 * Step);
            for (int32 X = 0; X < Side; ++X)
            {
                for (int32 Y = 0; Y < Side; ++Y)
                {
                    if (Dry.IsInsideOrOn(FVector2D(-Half + X * Step, -Half + Y * Step))) { Water[X * Side + Y] = false; }
                }
            }
        }
        return Water;
    }

    // Holds zone vertices at 0 and water vertices at the bed, then lowers every vertex that stands too far
    // above a neighbour. Heights only ever go down, so this terminates. The allowed rise per neighbour is
    // tan(slope) * cell / sqrt(2), which bounds each triangle's rise along both axes and so its slope.
    void ShapeGround(FMapPlan& Plan, const FMapRules& Rules, const TArray<bool>& Water)
    {
        const int32 Side = Plan.HeightSide();
        const double Half = 0.5 * Rules.SizeCm;
        const double Step = Plan.HeightCellCm;
        for (int32 X = 0; X < Side; ++X)
        {
            for (int32 Y = 0; Y < Side; ++Y)
            {
                const FVector2D P(-Half + X * Step, -Half + Y * Step);
                float& Height = Plan.Heights[X * Side + Y];
                // Every corner of a height cell that overlaps a zone is flat, so the whole zone is.
                for (const FBox2D& Zone : Plan.StartZones)
                {
                    if (Zone.ExpandBy(Step - 1.0).IsInsideOrOn(P)) { Height = 0.f; }
                }
                if (Water[X * Side + Y]) { Height = Rules.WaterBedCm; }
            }
        }

        const float Rise = static_cast<float>(FMath::Tan(FMath::DegreesToRadians(Rules.MaxSlopeDegrees)) * Step / UE_DOUBLE_SQRT_2);
        bool bChanged = true;
        for (int32 Pass = 0; bChanged; ++Pass)
        {
            bChanged = false;
            // Alternating the sweep direction settles long slopes in far fewer passes.
            const int32 Count = Side * Side;
            for (int32 i = 0; i < Count; ++i)
            {
                const int32 Index = (Pass % 2 == 0) ? i : Count - 1 - i;
                const int32 X = Index / Side;
                const int32 Y = Index % Side;
                float Limit = Plan.Heights[Index];
                for (int32 NX = FMath::Max(X - 1, 0); NX <= FMath::Min(X + 1, Side - 1); ++NX)
                {
                    for (int32 NY = FMath::Max(Y - 1, 0); NY <= FMath::Min(Y + 1, Side - 1); ++NY)
                    {
                        Limit = FMath::Min(Limit, Plan.Heights[NX * Side + NY] + Rise);
                    }
                }
                if (Limit < Plan.Heights[Index] - 0.001f)
                {
                    Plan.Heights[Index] = Limit;
                    bChanged = true;
                }
            }
        }
    }

    // A cell is water when the ground at its centre is under the surface. Water replaces road.
    void MarkWaterCells(FMapPlan& Plan, const FMapRules& Rules)
    {
        const int32 Side = Plan.FlagSide();
        for (int32 X = 0; X < Side; ++X)
        {
            for (int32 Y = 0; Y < Side; ++Y)
            {
                if (Plan.HeightAt(Plan.CellCentre(X, Y)) < Rules.WaterSurfaceCm)
                {
                    uint8& Cell = Plan.Flags[X * Side + Y];
                    Cell = (Cell | Cell_Water) & ~Cell_Road;
                }
            }
        }
    }
}

void MapLayers::PlanTerrain(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)
{
    Plan.Heights.Init(0.f, Plan.HeightSide() * Plan.HeightSide());
    Plan.Flags.Init(0, Plan.FlagSide() * Plan.FlagSide());

    ReserveZones(Plan, Rules);
    PlanRoute(Plan, Rules, Stream);
    RaiseHills(Plan, Rules, Stream);
    LayRoad(Plan, Rules, Stream);
    ShapeGround(Plan, Rules, FloodWater(Plan, Rules, Stream));
    MarkWaterCells(Plan, Rules);
}
