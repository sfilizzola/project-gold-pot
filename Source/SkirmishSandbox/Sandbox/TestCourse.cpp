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
    // Trees for cover: apart enough to walk between.
    for (const double X : { 600.0, 900.0, 1200.0 })
    {
        for (const double Y : { -1100.0, -700.0 })
        {
            Plan.Objects.Add({ EMapObjectKind::Pine, FVector2D(X, Y), static_cast<float>(X + Y), FVector(140, 140, 700) });
        }
    }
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
