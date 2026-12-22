#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "MapPlan.h"

// Map plans are pure data, so these tests need no world.

#define MAP_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Map." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace
{
    constexpr int32 SeedCount = 50;

    bool InBox(const FBox2D& Box, const FVector2D& P)
    {
        return P.X >= Box.Min.X && P.X <= Box.Max.X && P.Y >= Box.Min.Y && P.Y <= Box.Max.Y;
    }

    bool HasFlag(const FMapPlan& Plan, uint8 Flag)
    {
        return Plan.Flags.ContainsByPredicate([Flag](uint8 Cell) { return (Cell & Flag) != 0; });
    }
}

MAP_TEST(FMapSameSeedTest, "SameSeedSamePlan")
bool FMapSameSeedTest::RunTest(const FString&)
{
    const FMapRules Rules;
    const FMapPlan A = PlanMap(7, Rules);
    const FMapPlan B = PlanMap(7, Rules);
    TestEqual(TEXT("height vertex count"), A.Heights.Num(), 101 * 101);
    TestEqual(TEXT("flag cell count"), A.Flags.Num(), 200 * 200);
    TestTrue(TEXT("same heights"), A.Heights == B.Heights);
    TestTrue(TEXT("same flags"), A.Flags == B.Flags);
    TestTrue(TEXT("same route"), A.Route == B.Route);
    TestTrue(TEXT("another seed gives other heights"), PlanMap(8, Rules).Heights != A.Heights);
    return true;
}

MAP_TEST(FMapStartZonesTest, "StartZonesFlatAndDry")
bool FMapStartZonesTest::RunTest(const FString&)
{
    const FMapRules Rules;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        if (!TestEqual(TEXT("height vertex count"), Plan.Heights.Num(), 101 * 101)) { return false; }
        TestTrue(TEXT("zone 0 at the -X end"), Plan.StartZones[0].Min == FVector2D(-10000, -2000) && Plan.StartZones[0].Max == FVector2D(-8000, 2000));
        TestTrue(TEXT("zone 1 at the +X end"), Plan.StartZones[1].Min == FVector2D(8000, -2000) && Plan.StartZones[1].Max == FVector2D(10000, 2000));

        int32 NotFlat = 0, NotStart = 0, Wet = 0, ZoneCells = 0;
        const int32 Side = Plan.HeightSide();
        for (const FBox2D& Zone : Plan.StartZones)
        {
            for (int32 X = 0; X < Side; ++X)
            {
                for (int32 Y = 0; Y < Side; ++Y)
                {
                    const FVector2D P(-10000 + X * Plan.HeightCellCm, -10000 + Y * Plan.HeightCellCm);
                    if (InBox(Zone, P) && Plan.Heights[X * Side + Y] != 0.f) { ++NotFlat; }
                }
            }
            for (int32 X = 0; X < Plan.FlagSide(); ++X)
            {
                for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
                {
                    if (!InBox(Zone, Plan.CellCentre(X, Y))) { continue; }
                    const uint8 Cell = Plan.Flags[X * Plan.FlagSide() + Y];
                    ++ZoneCells;
                    if (!(Cell & Cell_Start)) { ++NotStart; }
                    if (Cell & (Cell_Water | Cell_Road)) { ++Wet; }
                }
            }
        }
        TestEqual(FString::Printf(TEXT("seed %d: cells in both zones"), Seed), ZoneCells, 2 * 20 * 40);
        TestEqual(FString::Printf(TEXT("seed %d: raised or sunk zone vertices"), Seed), NotFlat, 0);
        TestEqual(FString::Printf(TEXT("seed %d: zone cells without Cell_Start"), Seed), NotStart, 0);
        TestEqual(FString::Printf(TEXT("seed %d: zone cells with water or road"), Seed), Wet, 0);
    }
    return true;
}

MAP_TEST(FMapHeightsTest, "HeightsInLimits")
bool FMapHeightsTest::RunTest(const FString&)
{
    const FMapRules Rules;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        if (!TestEqual(TEXT("height vertex count"), Plan.Heights.Num(), 101 * 101)) { return false; }

        int32 OutOfRange = 0;
        for (const float H : Plan.Heights)
        {
            if (H != -50.f && !(H >= 0.f && H <= 800.f)) { ++OutOfRange; }
        }

        // Every ground triangle, split along the (x, y) to (x + 1, y + 1) diagonal.
        double Steepest = 0;
        int32 Mismatched = 0;
        const int32 Side = Plan.HeightSide();
        const double Step = Plan.HeightCellCm;
        for (int32 X = 0; X + 1 < Side; ++X)
        {
            for (int32 Y = 0; Y + 1 < Side; ++Y)
            {
                const FVector V00(-10000 + X * Step, -10000 + Y * Step, Plan.Heights[X * Side + Y]);
                const FVector V10(V00.X + Step, V00.Y, Plan.Heights[(X + 1) * Side + Y]);
                const FVector V01(V00.X, V00.Y + Step, Plan.Heights[X * Side + Y + 1]);
                const FVector V11(V00.X + Step, V00.Y + Step, Plan.Heights[(X + 1) * Side + Y + 1]);
                const FVector Triangles[2][3] = { { V00, V10, V11 }, { V00, V11, V01 } };
                for (const FVector (&T)[3] : Triangles)
                {
                    const FVector Normal = FVector::CrossProduct(T[1] - T[0], T[2] - T[0]).GetSafeNormal();
                    Steepest = FMath::Max(Steepest, FMath::RadiansToDegrees(FMath::Acos(FMath::Abs(Normal.Z))));
                    const FVector Centroid = (T[0] + T[1] + T[2]) / 3.0;
                    if (!FMath::IsNearlyEqual(Plan.HeightAt(FVector2D(Centroid.X, Centroid.Y)), static_cast<float>(Centroid.Z), 0.01f)) { ++Mismatched; }
                }
            }
        }

        // Water cells are where the ground sits under the water surface.
        int32 BadWater = 0;
        for (int32 X = 0; X < Plan.FlagSide(); ++X)
        {
            for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
            {
                const bool bWater = (Plan.Flags[X * Plan.FlagSide() + Y] & Cell_Water) != 0;
                if (bWater != (Plan.HeightAt(Plan.CellCentre(X, Y)) < -15.f)) { ++BadWater; }
            }
        }

        TestEqual(FString::Printf(TEXT("seed %d: heights outside -50 or [0, 800]"), Seed), OutOfRange, 0);
        TestTrue(FString::Printf(TEXT("seed %d: steepest triangle %.3f degrees"), Seed, Steepest), Steepest <= 30.01);
        TestEqual(FString::Printf(TEXT("seed %d: HeightAt differs from the triangles"), Seed), Mismatched, 0);
        TestEqual(FString::Printf(TEXT("seed %d: water flags that disagree with the ground"), Seed), BadWater, 0);
    }
    TestTrue(TEXT("outside the map is blocked"), PlanMap(0, Rules).FlagsAt(FVector2D(10001, 0)) == Cell_Blocked);
    return true;
}

MAP_TEST(FMapRouteTest, "RouteLinksZones")
bool FMapRouteTest::RunTest(const FString&)
{
    const FMapRules Rules;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        if (!TestTrue(TEXT("has a route"), Plan.Route.Num() >= 2)) { return false; }
        TestTrue(FString::Printf(TEXT("seed %d: starts in zone 0"), Seed), InBox(Plan.StartZones[0], Plan.Route[0]));
        TestTrue(FString::Printf(TEXT("seed %d: ends in zone 1"), Seed), InBox(Plan.StartZones[1], Plan.Route.Last()));

        int32 Missing = 0;
        for (int32 X = 0; X < Plan.FlagSide(); ++X)
        {
            for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
            {
                if (Plan.Flags[X * Plan.FlagSide() + Y] & Cell_Route) { continue; }
                const FVector2D Centre = Plan.CellCentre(X, Y);
                for (int32 i = 0; i + 1 < Plan.Route.Num(); ++i)
                {
                    const FVector2D Closest = FMath::ClosestPointOnSegment2D(Centre, Plan.Route[i], Plan.Route[i + 1]);
                    if (FVector2D::DistSquared(Centre, Closest) <= 400.0 * 400.0) { ++Missing; break; }
                }
            }
        }
        TestEqual(FString::Printf(TEXT("seed %d: cells near the route without Cell_Route"), Seed), Missing, 0);
    }
    return true;
}

MAP_TEST(FMapSeedsVaryTest, "SeedsVary")
bool FMapSeedsVaryTest::RunTest(const FString&)
{
    const FMapRules Rules;
    int32 Water = 0, Road = 0;
    float LowestPeak = TNumericLimits<float>::Max(), HighestPeak = 0.f;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        if (HasFlag(Plan, Cell_Water)) { ++Water; }
        if (HasFlag(Plan, Cell_Road)) { ++Road; }
        const float Peak = FMath::Max(Plan.Heights);
        LowestPeak = FMath::Min(LowestPeak, Peak);
        HighestPeak = FMath::Max(HighestPeak, Peak);
    }
    AddInfo(FString::Printf(TEXT("peaks %.0f to %.0f cm, %d seeds with water, %d with road"), LowestPeak, HighestPeak, Water, Road));
    TestTrue(FString::Printf(TEXT("every seed has hills (lowest peak %.0f cm)"), LowestPeak), LowestPeak >= 200.f);
    TestTrue(FString::Printf(TEXT("%d seeds have water"), Water), Water > 0 && Water < SeedCount);
    TestTrue(FString::Printf(TEXT("%d seeds have a road"), Road), Road > 0 && Road < SeedCount);
    return true;
}

MAP_TEST(FMapBadRulesTest, "BadRulesRejected")
bool FMapBadRulesTest::RunTest(const FString&)
{
    const FMapRules Defaults;
    TestTrue(TEXT("default rules are valid"), Defaults.Validate());
    const FMapPlan Expected = PlanMap(5, Defaults);

    AddExpectedError(TEXT("Map Generator Rules"), EAutomationExpectedErrorFlags::Contains, 0);
    auto Rejected = [this, &Expected](const TCHAR* What, TFunctionRef<void(FMapRules&)> Break)
    {
        FMapRules Rules;
        Break(Rules);
        FString Error;
        TestFalse(FString::Printf(TEXT("%s is invalid"), What), Rules.Validate(&Error));
        TestFalse(FString::Printf(TEXT("%s is explained"), What), Error.IsEmpty());
        const FMapPlan Plan = PlanMap(5, Rules);
        TestTrue(FString::Printf(TEXT("%s falls back to the default plan"), What),
            Plan.Heights == Expected.Heights && Plan.Flags == Expected.Flags && Plan.Route == Expected.Route);
    };
    Rejected(TEXT("zero flag cell"), [](FMapRules& R) { R.FlagCellCm = 0; });
    Rejected(TEXT("negative big object count"), [](FMapRules& R) { R.MaxBigObjects = -1; });
    Rejected(TEXT("route wider than the map"), [](FMapRules& R) { R.RouteWidthCm = 30000; });
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
