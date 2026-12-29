#include "Sandbox/TestCourse.h"
#include "Map/MapLayers.h"

namespace
{
    constexpr float CourseCm = 5000.f;
    constexpr float HeightCell = 200.f;
    constexpr float FlagCell = 100.f;

    const FVector2D HillCentre(1500, 1900);   // on a height vertex, so its top is a real point
    constexpr double HillRadiusCm = 600.0;
    constexpr double HillHeightCm = 200.0;    // slopes stay under 30 degrees

    const FBox2D Pond(FVector2D(-900, -1800), FVector2D(-300, -900));
}

FMapPlan PlanTestCourse(const FMapRules& Rules)
{
    FMapPlan Plan;
    Plan.SizeCm = CourseCm;
    Plan.HeightCellCm = HeightCell;
    Plan.FlagCellCm = FlagCell;
    const double Half = 0.5 * CourseCm;

    const int32 Heights = Plan.HeightSide();
    Plan.Heights.SetNumZeroed(Heights * Heights);
    for (int32 X = 0; X < Heights; ++X)
    {
        for (int32 Y = 0; Y < Heights; ++Y)
        {
            const FVector2D At(-Half + X * HeightCell, -Half + Y * HeightCell);
            float& Height = Plan.Heights[X * Heights + Y];
            const double Out = FVector2D::Distance(At, HillCentre) / HillRadiusCm;
            if (Out < 1.0) { Height = static_cast<float>(HillHeightCm * 0.5 * (1.0 + FMath::Cos(UE_DOUBLE_PI * Out))); }
            if (Pond.IsInsideOrOn(At)) { Height = Rules.WaterBedCm; }
        }
    }

    const int32 Cells = Plan.FlagSide();
    Plan.Flags.SetNumZeroed(Cells * Cells);
    for (int32 X = 0; X < Cells; ++X)
    {
        for (int32 Y = 0; Y < Cells; ++Y)
        {
            if (Plan.HeightAt(Plan.CellCentre(X, Y)) < Rules.WaterSurfaceCm) { Plan.Flags[X * Cells + Y] |= Cell_Water; }
        }
    }

    Plan.StartZones[0] = FBox2D(FVector2D(-2300, -2000), FVector2D(-1700, 2000));
    Plan.StartZones[1] = FBox2D(FVector2D(1500, -2000), FVector2D(2100, 2000));

    Plan.Objects = {
        { EMapObjectKind::RuinWall, FVector2D(500, 0), 0.f, FVector(40, 700, 250) },
        { EMapObjectKind::Boulder, FVector2D(500, 1500), 20.f, FVector(250, 250, 200) },
        { EMapObjectKind::Fence, FVector2D(-500, 1400), 0.f, FVector(600, 20, 110) },
        { EMapObjectKind::Brush, FVector2D(-500, -250), 0.f, FVector(400, 500, 100) },
    };
    // Walkable forest patch for testing cover, concealment, slow speed and see-through canopy.
    const FVector2D ForestCentre(850.0, -900.0);
    auto ForestRadiusAt = [](double Angle)
    {
        return 420.0 * (1.0 + 0.10 * FMath::Sin(3.0 * Angle + 0.7) + 0.05 * FMath::Cos(5.0 * Angle - 0.4));
    };
    for (int32 X = 0; X < Cells; ++X)
    {
        for (int32 Y = 0; Y < Cells; ++Y)
        {
            const FVector2D Delta = Plan.CellCentre(X, Y) - ForestCentre;
            if (Delta.Size() <= ForestRadiusAt(FMath::Atan2(Delta.Y, Delta.X)))
            {
                Plan.Flags[X * Cells + Y] |= Cell_Forest | Cell_Slow;
            }
        }
    }
    FRandomStream ForestRng(104729);
    constexpr double Spacing = 200.0;
    const double RowStep = Spacing * 0.8660254;
    for (int32 Row = -3; Row <= 3; ++Row)
    {
        for (int32 Col = -3; Col <= 3; ++Col)
        {
            const double Jx = ForestRng.FRandRange(-25.f, 25.f);
            const double Jy = ForestRng.FRandRange(-25.f, 25.f);
            const FVector2D Delta(Col * Spacing + ((Row & 1) ? 0.5 * Spacing : 0.0) + Jx, Row * RowStep + Jy);
            if (Delta.Size() > ForestRadiusAt(FMath::Atan2(Delta.Y, Delta.X)) - 30.0) { continue; }
            const float Crown = ForestRng.FRandRange(260.f, 330.f);
            const float Height = ForestRng.FRandRange(640.f, 840.f);
            const float Yaw = ForestRng.FRandRange(0.f, 360.f);
            Plan.Objects.Add({ EMapObjectKind::ForestTree, ForestCentre + Delta, Yaw, FVector(Crown, Crown, Height) });
        }
    }
    Plan.Objects.Add({ EMapObjectKind::FallenLog, ForestCentre + FVector2D(-210.0, -140.0), 28.f, FVector(340, 56, 56) });
    Plan.Objects.Add({ EMapObjectKind::FallenLog, ForestCentre + FVector2D(170.0, 150.0), -42.f, FVector(390, 62, 62) });
    Plan.Objects.Add({ EMapObjectKind::FallenLog, ForestCentre + FVector2D(60.0, -260.0), 75.f, FVector(310, 52, 52) });
    for (const FMapObject& Object : Plan.Objects) { MapLayers::StampCells(Plan, Object); }
    return Plan;
}

FVector2D TestCourseStart()
{
    return FVector2D(-2000, 0);
}

FVector2D TestCourseFoeSpot(int32 Index, int32 Count)
{
    // Middle, west, east.
    const double Sides[] = { 0.0, -1200.0, 1200.0 };
    return FVector2D(1800, Sides[FMath::Clamp(Count == 2 ? Index + 1 : Index, 0, 2)]);
}
