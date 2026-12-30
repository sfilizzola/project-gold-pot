#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Map/MapPlan.h"
#include "Map/MapPath.h"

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

    // Calls Visit(Flags) for every cell whose centre lies inside the footprint; returns how many there were.
    int32 ForEachCellIn(const FMapPlan& Plan, const FMapFootprint& Print, TFunctionRef<void(uint8)> Visit)
    {
        const double Reach = Print.HalfExtent.Size();
        const double Half = 0.5 * Plan.SizeCm;
        const auto Index = [&Plan, Half](double V) { return FMath::Clamp(FMath::FloorToInt32((V + Half) / Plan.FlagCellCm), 0, Plan.FlagSide() - 1); };
        int32 Count = 0;
        for (int32 X = Index(Print.Centre.X - Reach); X <= Index(Print.Centre.X + Reach); ++X)
        {
            for (int32 Y = Index(Print.Centre.Y - Reach); Y <= Index(Print.Centre.Y + Reach); ++Y)
            {
                const FVector2D Local = (Plan.CellCentre(X, Y) - Print.Centre).GetRotated(-Print.YawDegrees);
                if (FMath::Abs(Local.X) <= Print.HalfExtent.X && FMath::Abs(Local.Y) <= Print.HalfExtent.Y)
                {
                    ++Count;
                    Visit(Plan.Flags[X * Plan.FlagSide() + Y]);
                }
            }
        }
        return Count;
    }

    int32 CountBlockers(const FMapPlan& Plan)
    {
        int32 Count = 0;
        for (const FMapObject& Object : Plan.Objects) { Count += IsBlockingKind(Object.Kind) ? 1 : 0; }
        return Count;
    }

    FMapFootprint SegmentPrint(const FVector2D& A, const FVector2D& B)
    {
        const FVector2D Delta = B - A;
        return { (A + B) * 0.5, FVector2D(0.5 * Delta.Size(), 0), static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X))) };
    }

    // Distance from the footprint to the route line itself.
    double RouteGap(const FMapPlan& Plan, const FMapFootprint& Print)
    {
        double Gap = TNumericLimits<double>::Max();
        for (int32 i = 0; i + 1 < Plan.Route.Num(); ++i)
        {
            Gap = FMath::Min<double>(Gap, FootprintGapCm(Print, SegmentPrint(Plan.Route[i], Plan.Route[i + 1])));
        }
        return Gap;
    }

    // Distance from the footprint to the start zone rectangle, 0 if they overlap.

    // Distance from the footprint to the nearest map edge.
    double EdgeGap(const FMapPlan& Plan, const FMapFootprint& Print)
    {
        double Gap = TNumericLimits<double>::Max();
        for (const FVector2D Corner : { FVector2D(1, 1), FVector2D(1, -1), FVector2D(-1, 1), FVector2D(-1, -1) })
        {
            const FVector2D P = Print.Centre + (Corner * Print.HalfExtent).GetRotated(Print.YawDegrees);
            Gap = FMath::Min(Gap, 0.5 * Plan.SizeCm - FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)));
        }
        return Gap;
    }

    // A flat 40 m map with nothing on it, for the pathfinder.
    FMapPlan FlatPlan()
    {
        FMapPlan Plan;
        Plan.SizeCm = 4000.f;
        Plan.HeightCellCm = 200.f;
        Plan.FlagCellCm = 100.f;
        Plan.Heights.Init(0.f, Plan.HeightSide() * Plan.HeightSide());
        Plan.Flags.Init(0, Plan.FlagSide() * Plan.FlagSide());
        return Plan;
    }

    void Mark(FMapPlan& Plan, const FMapFootprint& Print, uint8 Flag)
    {
        for (int32 X = 0; X < Plan.FlagSide(); ++X)
        {
            for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
            {
                const FVector2D Local = (Plan.CellCentre(X, Y) - Print.Centre).GetRotated(-Print.YawDegrees);
                if (FMath::Abs(Local.X) <= Print.HalfExtent.X && FMath::Abs(Local.Y) <= Print.HalfExtent.Y) { Plan.Flags[X * Plan.FlagSide() + Y] |= Flag; }
            }
        }
    }

    // A ruin wall as the planner records it: the object and its blocked cells.
    FMapFootprint AddTestWall(FMapPlan& Plan, FVector2D Centre, double Length, double Thick, float Yaw)
    {
        Plan.Objects.Add({ EMapObjectKind::RuinWall, Centre, Yaw, FVector(Length, Thick, 200) });
        const FMapFootprint Print = MapFootprints(Plan.Objects.Last())[0];
        Mark(Plan, Print, Cell_Blocked);
        return Print;
    }

    // The least distance from the walk From, Points... to any blocking footprint.
    double WalkGap(const FMapPlan& Plan, FVector2D From, const TArray<FVector2D>& Points)
    {
        double Gap = TNumericLimits<double>::Max();
        for (const FVector2D& To : Points)
        {
            const FMapFootprint Line = SegmentPrint(From, To);
            for (const FMapObject& Object : Plan.Objects)
            {
                if (!IsBlockingKind(Object.Kind)) { continue; }
                for (const FMapFootprint& Print : MapFootprints(Object)) { Gap = FMath::Min<double>(Gap, FootprintGapCm(Line, Print)); }
            }
            From = To;
        }
        return Gap;
    }

    bool WalksThrough(const FMapPlan& Plan, FVector2D From, const TArray<FVector2D>& Points, uint8 Flag)
    {
        for (const FVector2D& To : Points)
        {
            for (int32 i = 0; i <= 200; ++i)
            {
                if (Plan.FlagsAt(FMath::Lerp(From, To, i / 200.0)) & Flag) { return true; }
            }
            From = To;
        }
        return false;
    }

    // Clearances of an S, M and L unit: capsule radius 42 x body scale, plus the margin of 30.
    constexpr float Clearances[] = { 51.f, 72.f, 93.f };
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

MAP_TEST(FMapStartZonesTest, "StartZonesAreNatural")
bool FMapStartZonesTest::RunTest(const FString&)
{
    const FMapRules Rules;
    int32 Raised = 0, Watered = 0, Built = 0;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        TestTrue(TEXT("zone 0 at the -X end"), Plan.StartZones[0].Min == FVector2D(-10000, -2000) && Plan.StartZones[0].Max == FVector2D(-8000, 2000));
        TestTrue(TEXT("zone 1 at the +X end"), Plan.StartZones[1].Min == FVector2D(8000, -2000) && Plan.StartZones[1].Max == FVector2D(10000, 2000));
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const FBox2D Zone = Plan.StartZones[Side];
            TestTrue(FString::Printf(TEXT("seed %d: area %d usable"), Seed, Side), IsStartAreaUsable(Plan, Side));
            bool bRaised = false, bWet = false, bBuilt = false;
            for (int32 X = 0; X < Plan.FlagSide(); ++X)
            {
                for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
                {
                    const FVector2D P = Plan.CellCentre(X, Y);
                    if (!InBox(Zone, P)) { continue; }
                    const uint8 Cell = Plan.Flags[X * Plan.FlagSide() + Y];
                    bRaised |= Plan.HeightAt(P) > 1.f;
                    bWet |= (Cell & Cell_Water) != 0;
                    bBuilt |= (Cell & Cell_Blocked) != 0;
                }
            }
            Raised += bRaised;
            Watered += bWet;
            Built += bBuilt;
        }
    }
    TestTrue(TEXT("some start area has a hill"), Raised > 0);
    TestTrue(TEXT("some start area has water"), Watered > 0);
    TestTrue(TEXT("some start area holds a solid object"), Built > 0);
    return true;
}

MAP_TEST(FMapStartUsableTest, "StartAreaUsableNeedsHalfTheGround")
bool FMapStartUsableTest::RunTest(const FString&)
{
    FMapPlan Plan = PlanMap(0, FMapRules());
    for (uint8& Cell : Plan.Flags) { Cell &= ~Cell_Blocked; }
    TestTrue(TEXT("open ground"), IsStartAreaUsable(Plan, 0));
    const FBox2D Zone = Plan.StartZones[0];
    for (int32 X = 0; X < Plan.FlagSide(); ++X)
    {
        for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
        {
            const FVector2D P = Plan.CellCentre(X, Y);
            if (InBox(Zone, P) && FMath::Abs(P.Y - Zone.GetCenter().Y) > 800.0) { Plan.Flags[X * Plan.FlagSide() + Y] |= Cell_Blocked; }
        }
    }
    TestFalse(TEXT("more than half solid"), IsStartAreaUsable(Plan, 0));
    TestTrue(TEXT("the other area"), IsStartAreaUsable(Plan, 1));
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
        // Planning with bad rules that wrongly pass could exhaust memory, so stop here.
        if (!TestFalse(FString::Printf(TEXT("%s is invalid"), What), Rules.Validate(&Error))) { return; }
        TestFalse(FString::Printf(TEXT("%s is explained"), What), Error.IsEmpty());
        const FMapPlan Plan = PlanMap(5, Rules);
        TestTrue(FString::Printf(TEXT("%s falls back to the default plan"), What),
            Plan.Heights == Expected.Heights && Plan.Flags == Expected.Flags && Plan.Route == Expected.Route);
    };
    Rejected(TEXT("zero flag cell"), [](FMapRules& R) { R.FlagCellCm = 0; });
    Rejected(TEXT("negative big object count"), [](FMapRules& R) { R.MaxBigObjects = -1; });
    Rejected(TEXT("route wider than the map"), [](FMapRules& R) { R.RouteWidthCm = 30000; });
    // Units cannot walk up anything steeper.
    Rejected(TEXT("slopes of 45 degrees"), [](FMapRules& R) { R.MaxSlopeDegrees = 45; });
    Rejected(TEXT("huge map"), [](FMapRules& R) { R.SizeCm = 1.e8f; R.HeightCellCm = 1.e5f; R.FlagCellCm = 1.e5f; });
    Rejected(TEXT("too many big objects"), [](FMapRules& R) { R.MaxBigObjects = 100000; });
    Rejected(TEXT("too many slow patches"), [](FMapRules& R) { R.MaxSlowPatches = 100000; });
    Rejected(TEXT("too many ruin clusters"), [](FMapRules& R) { R.MaxRuinClusters = 100000; });
    FMapRules Steepest;
    Steepest.MaxSlopeDegrees = 44;
    TestTrue(TEXT("slopes of 44 degrees are valid"), Steepest.Validate());
    return true;
}

MAP_TEST(FMapPlayableTest, "FiveHundredSeedsPlayable")
bool FMapPlayableTest::RunTest(const FString&)
{
    const FMapRules Rules;
    int32 Retried = 0, MostAttempts = 0, Fewest = MAX_int32, Most = 0;
    int64 Blockers = 0, Slow = 0, Small = 0;
    const double Start = FPlatformTime::Seconds();
    for (int32 Seed = 0; Seed < 500; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        TestTrue(FString::Printf(TEXT("seed %d: connected"), Seed), IsFullyConnected(Plan));
        for (const FBox2D& Zone : Plan.StartZones)
        {
            TestTrue(FString::Printf(TEXT("seed %d: zone centre open"), Seed), !(Plan.FlagsAt(Zone.GetCenter()) & Cell_Blocked));
        }
        Retried += Plan.Attempt > 0 ? 1 : 0;
        MostAttempts = FMath::Max(MostAttempts, Plan.Attempt);
        const int32 Count = CountBlockers(Plan);
        Fewest = FMath::Min(Fewest, Count);
        Most = FMath::Max(Most, Count);
        Blockers += Count;
        for (const FMapObject& Object : Plan.Objects)
        {
            Slow += IsSlowingKind(Object.Kind) ? 1 : 0;
            Small += !IsSlowingKind(Object.Kind) && !IsBlockingKind(Object.Kind) ? 1 : 0;
        }
    }
    AddInfo(FString::Printf(TEXT("500 seeds in %.1f s; blockers %d to %d (mean %lld), slow mean %lld, small mean %lld; %d seeds retried, worst attempt %d"),
        FPlatformTime::Seconds() - Start, Fewest, Most, Blockers / 500, Slow / 500, Small / 500, Retried, MostAttempts));
    return true;
}

MAP_TEST(FMapReservationsTest, "BlockersRespectReservations")
bool FMapReservationsTest::RunTest(const FString&)
{
    const FMapRules Rules;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        int32 Reserved = 0, Wet = 0, Outside = 0;
        double NearestRoute = TNumericLimits<double>::Max();
        for (const FMapObject& Object : Plan.Objects)
        {
            if (!IsBlockingKind(Object.Kind) && !IsSlowingKind(Object.Kind)) { continue; }
            for (const FMapFootprint& Print : MapFootprints(Object))
            {
                if (EdgeGap(Plan, Print) < -0.01) { ++Outside; }
                NearestRoute = FMath::Min(NearestRoute, RouteGap(Plan, Print));
                ForEachCellIn(Plan, Print, [&Reserved, &Wet](uint8 Cell)
                {
                    Reserved += (Cell & Cell_Route) ? 1 : 0;
                    Wet += (Cell & Cell_Water) ? 1 : 0;
                });
            }
        }
        TestEqual(FString::Printf(TEXT("seed %d: covered route cells"), Seed), Reserved, 0);
        TestEqual(FString::Printf(TEXT("seed %d: covered water cells"), Seed), Wet, 0);
        TestEqual(FString::Printf(TEXT("seed %d: footprints past the map edge"), Seed), Outside, 0);
        TestTrue(FString::Printf(TEXT("seed %d: nearest footprint %.1f cm from the route"), Seed, NearestRoute), NearestRoute >= 399.99);
    }
    return true;
}

MAP_TEST(FMapGapsTest, "GapsHeld")
bool FMapGapsTest::RunTest(const FString&)
{
    // The gap measure itself: 100 cm squares, side by side, touching, overlapping and turned.
    const FMapFootprint Box{ FVector2D(0, 0), FVector2D(50, 50), 0.f };
    TestEqual(TEXT("apart"), FootprintGapCm(Box, FMapFootprint{ FVector2D(400, 0), FVector2D(50, 50), 0.f }), 300.f, 0.01f);
    TestTrue(TEXT("touching"), FootprintGapCm(Box, FMapFootprint{ FVector2D(100, 0), FVector2D(50, 50), 0.f }) <= 0.f);
    TestTrue(TEXT("overlapping"), FootprintGapCm(Box, FMapFootprint{ FVector2D(30, 30), FVector2D(50, 50), 20.f }) <= 0.f);
    TestEqual(TEXT("turned"), FootprintGapCm(Box, FMapFootprint{ FVector2D(200, 0), FVector2D(50, 50), 45.f }),
        static_cast<float>(150.0 - 50.0 * UE_DOUBLE_SQRT_2), 0.01f);

    TestEqual(TEXT("from a line"), FootprintGapCm(Box, SegmentPrint(FVector2D(-300, 250), FVector2D(300, 250))), 200.f, 0.01f);
    TestTrue(TEXT("crossed by a line"), FootprintGapCm(Box, SegmentPrint(FVector2D(-300, 0), FVector2D(300, 20))) <= 0.f);

    const FMapObject Arch{ EMapObjectKind::RuinArch, FVector2D::ZeroVector, 30.f, FVector(720, 150, 500) };
    const TArray<FMapFootprint> Pillars = MapFootprints(Arch);
    if (!TestEqual(TEXT("arch pillars"), Pillars.Num(), 2)) { return false; }
    TestTrue(TEXT("arch opening"), FootprintGapCm(Pillars[0], Pillars[1]) >= 400.f);

    const FMapRules Rules;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        TArray<FMapFootprint> Prints;
        TArray<int32> Owners;
        for (int32 i = 0; i < Plan.Objects.Num(); ++i)
        {
            if (!IsBlockingKind(Plan.Objects[i].Kind)) { continue; }
            for (const FMapFootprint& Print : MapFootprints(Plan.Objects[i])) { Prints.Add(Print); Owners.Add(i); }
        }
        int32 Squeezes = 0, EdgeSqueezes = 0;
        for (int32 A = 0; A < Prints.Num(); ++A)
        {
            const double Edge = EdgeGap(Plan, Prints[A]);
            if (Edge > 0.5 && Edge < 399.99) { ++EdgeSqueezes; }
            for (int32 B = A + 1; B < Prints.Num(); ++B)
            {
                if (Owners[A] == Owners[B]) { continue; }
                const float Gap = FootprintGapCm(Prints[A], Prints[B]);
                if (Gap > 0.f && Gap < 399.99f) { ++Squeezes; }
            }
        }
        TestEqual(FString::Printf(TEXT("seed %d: squeeze points between blockers"), Seed), Squeezes, 0);
        TestEqual(FString::Printf(TEXT("seed %d: squeeze points at the edge"), Seed), EdgeSqueezes, 0);
    }
    return true;
}

MAP_TEST(FMapFlagsTest, "FlagsMatchObjects")
bool FMapFlagsTest::RunTest(const FString&)
{
    const FMapRules Rules;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        int32 Missing = 0, Invisible = 0, SmallOnBlocked = 0;
        for (const FMapObject& Object : Plan.Objects)
        {
            const uint8 Expected = IsBlockingKind(Object.Kind) ? Cell_Blocked : IsSlowingKind(Object.Kind) ? Cell_Slow : 0;
            if (!Expected)
            {
                SmallOnBlocked += (Plan.FlagsAt(Object.Position) & Cell_Blocked) ? 1 : 0;
                continue;
            }
            for (const FMapFootprint& Print : MapFootprints(Object))
            {
                const int32 Cells = ForEachCellIn(Plan, Print, [&Missing, Expected](uint8 Cell) { Missing += (Cell & Expected) ? 0 : 1; });
                // Even a thin fence must show up in the grid, or paths would run through it.
                if (Expected == Cell_Blocked && Cells == 0 && !(Plan.FlagsAt(Print.Centre) & Cell_Blocked)) { ++Invisible; }
            }
        }
        TestEqual(FString::Printf(TEXT("seed %d: unflagged cells under objects"), Seed), Missing, 0);
        TestEqual(FString::Printf(TEXT("seed %d: blockers missing from the grid"), Seed), Invisible, 0);
        TestEqual(FString::Printf(TEXT("seed %d: small objects on blocked cells"), Seed), SmallOnBlocked, 0);
    }
    return true;
}

MAP_TEST(FMapCoverTest, "EverySeedHasCover")
bool FMapCoverTest::RunTest(const FString&)
{
    const FMapRules Rules;
    TArray<TArray<FMapObject>> First;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        TestTrue(FString::Printf(TEXT("seed %d: %d blockers"), Seed, CountBlockers(Plan)), CountBlockers(Plan) >= 40);
        if (Seed < 10) { First.Add(Plan.Objects); }
    }
    for (int32 A = 0; A < First.Num(); ++A)
    {
        for (int32 B = A + 1; B < First.Num(); ++B)
        {
            TestFalse(FString::Printf(TEXT("seeds %d and %d have the same objects"), A, B), First[A] == First[B]);
        }
    }
    return true;
}

MAP_TEST(FMapRepairTest, "RepairKeepsDeterminism")
bool FMapRepairTest::RunTest(const FString&)
{
    FMapRules Rules;
    Rules.MinGapCm = 0;
    Rules.MaxBigObjects = 3000;
    const double Start = FPlatformTime::Seconds();
    const FMapPlan A = PlanMap(3, Rules);
    AddInfo(FString::Printf(TEXT("attempt %d, %d blockers left, %.1f s"), A.Attempt, CountBlockers(A), FPlatformTime::Seconds() - Start));
    const FMapPlan B = PlanMap(3, Rules);
    TestTrue(TEXT("connected"), IsFullyConnected(A));
    TestEqual(TEXT("retries ran out, so repair ran"), A.Attempt, 20);
    TestTrue(TEXT("same objects"), A.Objects == B.Objects);
    TestTrue(TEXT("same flags"), A.Flags == B.Flags);
    TestTrue(TEXT("same heights"), A.Heights == B.Heights);

    // A grid with a walled-off corner is reported as not connected.
    FMapPlan Sealed = PlanMap(0, FMapRules());
    const int32 Side = Sealed.FlagSide();
    for (int32 i = 0; i <= 3; ++i)
    {
        Sealed.Flags[3 * Side + i] |= Cell_Blocked;
        Sealed.Flags[i * Side + 3] |= Cell_Blocked;
    }
    Sealed.Flags[0] &= ~Cell_Blocked;
    TestFalse(TEXT("sealed corner found"), IsFullyConnected(Sealed));
    return true;
}

MAP_TEST(FMapPathWallTest, "PathGoesRoundWall")
bool FMapPathWallTest::RunTest(const FString&)
{
    FMapPlan Plan = FlatPlan();
    AddTestWall(Plan, FVector2D::ZeroVector, 2600, 150, 90.f);
    const FMapPathfinder Finder(Plan, 0.5f);
    const FVector2D From(-800, 0), To(800, 0);
    TestFalse(TEXT("the straight line is blocked"), Finder.IsLineClear(From, To, 72.f));
    TestTrue(TEXT("a line beside the wall is clear"), Finder.IsLineClear(From, FVector2D(-800, 900), 72.f));
    for (const float Clearance : Clearances)
    {
        TArray<FVector2D> Points;
        if (!TestTrue(TEXT("found"), Finder.Find(From, To, Clearance, Points) && Points.Num() > 1)) { continue; }
        TestTrue(TEXT("ends on the goal"), Points.Last().Equals(To, 1.0));
        FVector2D At = From;
        for (const FVector2D& Next : Points)
        {
            TestTrue(TEXT("every segment is clear"), Finder.IsLineClear(At, Next, Clearance));
            At = Next;
        }
        TestTrue(TEXT("the walk keeps off the wall"), WalkGap(Plan, From, Points) >= Clearance - 0.5);
        TestTrue(TEXT("string pulled"), Points.Num() <= 8);
    }
    return true;
}

MAP_TEST(FMapPathSlowTest, "PathWeighsSlowGround")
bool FMapPathSlowTest::RunTest(const FString&)
{
    const FVector2D From(-1500, 0), To(1500, 0);
    // A patch 10 m long and 6 m across: going round costs little.
    FMapPlan Small = FlatPlan();
    Mark(Small, { FVector2D::ZeroVector, FVector2D(500, 300), 0.f }, Cell_Slow);
    TArray<FVector2D> Points;
    TestFalse(TEXT("slow ground spoils the straight line"), FMapPathfinder(Small, 0.5f).IsLineClear(From, To, 72.f));
    TestTrue(TEXT("found"), FMapPathfinder(Small, 0.5f).Find(From, To, 72.f, Points));
    TestFalse(TEXT("a short detour is taken"), WalksThrough(Small, From, Points, Cell_Slow));

    // A band across almost the whole map: the way round is far longer than wading through. Water counts too.
    for (const uint8 Flag : { uint8(Cell_Slow), uint8(Cell_Water) })
    {
        FMapPlan Band = FlatPlan();
        Mark(Band, { FVector2D(0, -200), FVector2D(200, 1800), 0.f }, Flag);
        TestTrue(TEXT("found"), FMapPathfinder(Band, 0.5f).Find(From, To, 72.f, Points));
        TestTrue(TEXT("a long detour is not taken"), WalksThrough(Band, From, Points, Flag));
        for (const FVector2D& P : Points) { TestTrue(TEXT("stays near the straight line"), FMath::Abs(P.Y) < 300.0); }
    }
    return true;
}

MAP_TEST(FMapPathIgnoresSlowTest, "PathCanIgnoreSlowGroundButNotWater")
bool FMapPathIgnoresSlowTest::RunTest(const FString&)
{
    const FVector2D From(-1500, 0), To(1500, 0);
    const auto Patch = [](uint8 Flags)
    {
        FMapPlan Plan = FlatPlan();
        Mark(Plan, { FVector2D::ZeroVector, FVector2D(500, 300), 0.f }, Flags);
        return Plan;
    };
    TArray<FVector2D> Points;
    const FMapPlan Brush = Patch(Cell_Slow);
    TestTrue(TEXT("brush: a clear line"), FMapPathfinder(Brush, 0.5f, true).IsLineClear(From, To, 72.f));
    TestTrue(TEXT("brush: straight through"), FMapPathfinder(Brush, 0.5f, true).Find(From, To, 72.f, Points) && Points.Num() == 1);
    for (const uint8 Flags : { uint8(Cell_Water), uint8(Cell_Water | Cell_Slow) })
    {
        const FMapPlan Water = Patch(Flags);
        TestTrue(TEXT("water: found"), FMapPathfinder(Water, 0.5f, true).Find(From, To, 72.f, Points));
        TestFalse(TEXT("water: goes round"), WalksThrough(Water, From, Points, Cell_Water));
    }
    return true;
}

MAP_TEST(FMapPathGoalTest, "PathGoalIsNearestOpen")
bool FMapPathGoalTest::RunTest(const FString&)
{
    FMapPlan Plan = FlatPlan();
    const FMapFootprint Wall = AddTestWall(Plan, FVector2D::ZeroVector, 1000, 300, 90.f);
    const FMapPathfinder Finder(Plan, 0.5f);
    for (const float Clearance : Clearances)
    {
        const FVector2D Inside(40, 0);
        const FVector2D Open = Finder.NearestOpen(Inside, Clearance);
        TestTrue(TEXT("out of the wall"), FootprintGapCm(Wall, { Open, FVector2D::ZeroVector, 0.f }) >= Clearance - 0.5f);
        TestTrue(TEXT("and no farther than needed"), FVector2D::Distance(Open, Inside) <= 150.0 + Clearance + 110.0);
        TArray<FVector2D> Points;
        TestTrue(TEXT("found"), Finder.Find(FVector2D(-1200, 0), Inside, Clearance, Points) && Points.Num() > 0);
        TestTrue(TEXT("a goal in the wall ends at the nearest open spot"), Points.Num() > 0 && Points.Last().Equals(Open, 1.0));

        for (const FVector2D Outside : { FVector2D(9000, 300), FVector2D(-9000, -9000), FVector2D(0, 2500) })
        {
            TestTrue(TEXT("found"), Finder.Find(FVector2D(-1200, 0), Outside, Clearance, Points) && Points.Num() > 0);
            const FVector2D End = Points.Num() > 0 ? Points.Last() : Outside;
            TestTrue(TEXT("a goal past the edge ends inside"), FMath::Max(FMath::Abs(End.X), FMath::Abs(End.Y)) <= 2000.0 - Clearance + 0.5);
            TestTrue(TEXT("and near the edge"), FMath::Max(FMath::Abs(End.X), FMath::Abs(End.Y)) >= 1800.0);
        }
        const FVector2D Free(700, 500);
        TestTrue(TEXT("an open point is left alone"), Finder.NearestOpen(Free, Clearance) == Free);
    }
    return true;
}

MAP_TEST(FMapPathMarginTest, "PathLeavesClearanceMargin")
bool FMapPathMarginTest::RunTest(const FString&)
{
    // Units pressed against either face of a fence and a wall, at several angles, wanting the far side.
    for (const double Thick : { 40.0, 150.0 })
    {
        for (const float Yaw : { 90.f, 45.f, 70.f })
        {
            FMapPlan Plan = FlatPlan();
            AddTestWall(Plan, FVector2D::ZeroVector, 1400, Thick, Yaw);
            const FMapPathfinder Finder(Plan, 0.5f);
            const FVector2D Across = FVector2D(0, 1).GetRotated(Yaw);
            for (const float Clearance : Clearances)
            {
                const double Radius = Clearance - 30.0;
                for (const double Side : { -1.0, 1.0 })
                {
                    const FVector2D From = Across * (Side * (0.5 * Thick + Radius));
                    const FVector2D To = Across * (-Side * 600.0);
                    TArray<FVector2D> Points;
                    if (!TestTrue(TEXT("found"), Finder.Find(From, To, Clearance, Points) && Points.Num() > 0)) { continue; }
                    TestTrue(TEXT("ends on the goal"), Points.Last().Equals(To, 1.0));
                    // It may start close to the wall but never walks into or through it.
                    TestTrue(FString::Printf(TEXT("thick %.0f yaw %.0f radius %.0f side %.0f: does not cross (%.1f)"), Thick, Yaw, Radius, Side,
                        WalkGap(Plan, From, Points)), WalkGap(Plan, From, Points) >= 0.6 * Radius);
                }
            }
        }
    }
    return true;
}

MAP_TEST(FMapPathGapTest, "PathFitsEverySizeThroughGaps")
bool FMapPathGapTest::RunTest(const FString&)
{
    // Two walls across the whole map leave one gap of 400 cm, the least the planner allows.
    for (float Yaw = 0.f; Yaw < 180.f; Yaw += 7.5f)
    {
        for (const double Shift : { 0.0, 33.0, 71.0 })
        {
            FMapPlan Plan = FlatPlan();
            const FVector2D Along = FVector2D(1, 0).GetRotated(Yaw), Across = FVector2D(0, 1).GetRotated(Yaw);
            for (const double Side : { -1.0, 1.0 }) { AddTestWall(Plan, Across * Shift + Along * (Side * 3200.0), 6000, 150, Yaw); }
            const FMapPathfinder Finder(Plan, 0.5f);
            const FVector2D From = Across * (Shift - 700.0), To = Across * (Shift + 700.0);
            TArray<FVector2D> Points;
            const bool bFound = Finder.Find(From, To, 93.f, Points);
            TestTrue(FString::Printf(TEXT("yaw %.1f shift %.0f: a Large unit passes (%.1f)"), Yaw, Shift, WalkGap(Plan, From, Points)),
                bFound && Points.Num() > 0 && Points.Last().Equals(To, 1.0) && WalkGap(Plan, From, Points) >= 92.5);
        }
    }

    // A gap narrower than the clearance on both sides still gives a route rather than none.
    FMapPlan Narrow = FlatPlan();
    for (const double Side : { -1.0, 1.0 }) { AddTestWall(Narrow, FVector2D(0, Side * 1075.0), 2000, 150, 90.f); }
    TArray<FVector2D> Points;
    TestTrue(TEXT("found"), FMapPathfinder(Narrow, 0.5f).Find(FVector2D(-800, 0), FVector2D(800, 0), 93.f, Points));
    TestTrue(TEXT("through the narrow gap, not through the walls"), WalkGap(Narrow, FVector2D(-800, 0), Points) > 0.0);
    TestTrue(TEXT("all the way to the goal asked for"), Points.Num() > 0 && Points.Last().Equals(FVector2D(800, 0), 1.0));
    return true;
}

MAP_TEST(FMapPathSeedsTest, "PathsOnPlannedMaps")
bool FMapPathSeedsTest::RunTest(const FString&)
{
    const FMapRules Rules;
    FRandomStream Stream(3);
    int32 Tried = 0, Failed = 0, Tight = 0;
    for (int32 Seed = 0; Seed < 20; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        const FMapPathfinder Finder(Plan, Rules.SlowSpeedFactor);
        for (int32 Trip = 0; Trip < 12; ++Trip)
        {
            const float Clearance = Clearances[Trip % 3];
            const auto Anywhere = [&Stream]() { const float X = Stream.FRandRange(-10500.f, 10500.f); const float Y = Stream.FRandRange(-10500.f, 10500.f); return FVector2D(X, Y); };
            const FVector2D From = Finder.NearestOpen(Trip < 3 ? Plan.StartZones[0].GetCenter() : Anywhere(), Clearance);
            const FVector2D To = Finder.NearestOpen(Trip < 3 ? Plan.StartZones[1].GetCenter() : Anywhere(), Clearance);
            TArray<FVector2D> Points;
            ++Tried;
            if (!Finder.Find(From, To, Clearance, Points) || Points.Num() == 0 || !Points.Last().Equals(To, 1.0)) { ++Failed; continue; }
            Tight += WalkGap(Plan, From, Points) < Clearance - 30.0 ? 1 : 0;
        }
    }
    TestEqual(FString::Printf(TEXT("trips without a route, of %d"), Tried), Failed, 0);
    TestEqual(FString::Printf(TEXT("trips closer to a blocker than the unit's radius, of %d"), Tried), Tight, 0);
    return true;
}

MAP_TEST(FMapPathFenceTest, "PathNeverStepsOverAFence")
bool FMapPathFenceTest::RunTest(const FString&)
{
    // A 40 cm fence lying between two rows of cell centres, so no cell of it is closed.
    for (const float Clearance : Clearances)
    {
        FMapPlan Shut = FlatPlan();
        Shut.Objects.Add({ EMapObjectKind::Fence, FVector2D(500, 0), 90.f, FVector(6000, 40, 120) });
        const FMapPathfinder Finder(Shut, 0.5f);
        const FVector2D From(-800, 0), To(1200, 0);
        TArray<FVector2D> Points;
        TestTrue(TEXT("found"), Finder.Find(From, To, Clearance, Points) && Points.Num() > 0);
        TestTrue(FString::Printf(TEXT("radius %.0f: never over the fence"), Clearance - 30.f), WalkGap(Shut, From, Points) > 0.0);
        TestTrue(TEXT("a goal no route reaches is moved to this side"), Finder.NearestOpen(To, Clearance).X < 500.0);

        // With a 150 cm opening the far side is reached through it, at any angle.
        for (float Yaw = 0.f; Yaw < 180.f; Yaw += 15.f)
        {
            FMapPlan Open = FlatPlan();
            const FVector2D Along = FVector2D(1, 0).GetRotated(Yaw), Across = FVector2D(0, 1).GetRotated(Yaw);
            for (const double Side : { -1.0, 1.0 })
            {
                Open.Objects.Add({ EMapObjectKind::Fence, Along * (Side * 3075.0), Yaw, FVector(6000, 40, 120) });
            }
            const FVector2D Near = Across * -600.0, Far = Across * 600.0;
            const bool bFound = FMapPathfinder(Open, 0.5f).Find(Near, Far, Clearance, Points);
            TestTrue(FString::Printf(TEXT("radius %.0f yaw %.0f: through the opening (%.1f)"), Clearance - 30.f, Yaw, WalkGap(Open, Near, Points)),
                bFound && Points.Num() > 0 && Points.Last().Equals(Far, 1.0) && WalkGap(Open, Near, Points) > 0.0);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMapPathIsOpenTest, "SkirmishSandbox.Map.PathIsOpen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FMapPathIsOpenTest::RunTest(const FString&)
{
    const FMapPathfinder Finder(FlatPlan(), 0.5f);
    // Half a centimetre past the last spot a unit of this clearance can stand on: inside one tolerance, not the other.
    const FVector2D Past(2000.0 - 72.0 + 0.5, 0.0);
    TestTrue(TEXT("open ground"), Finder.IsOpen(FVector2D::ZeroVector, 72.f, nullptr, 0.1));
    TestTrue(TEXT("within the wider tolerance"), Finder.IsOpen(Past, 72.f, nullptr, 1.0));
    TestFalse(TEXT("outside the narrow one"), Finder.IsOpen(Past, 72.f, nullptr, 0.1));
    return true;
}

MAP_TEST(FMapDenseWoodsTest, "DenseForestDistribution")
bool FMapDenseWoodsTest::RunTest(const FString&)
{
    int32 Least = MAX_int32, Most = 0;
    int32 Varied = 0, TotalWoods = 0;
    for (int32 Seed = 0; Seed < SeedCount; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, FMapRules());
        const int32 Side = Plan.FlagSide();
        TBitArray<> Covered(false, Plan.Flags.Num());
        // A tree within this distance of the centre hides even the far corner of a 1 m cell.
        for (const FMapObject& Tree : Plan.Objects)
        {
            if (Tree.Kind != EMapObjectKind::ForestTree) { continue; }
            const double Reach = 200. + Tree.Size.X * .5 - Plan.FlagCellCm * .707107;
            const int32 X = FMath::FloorToInt32((Tree.Position.X + Plan.SizeCm * .5) / Plan.FlagCellCm);
            const int32 Y = FMath::FloorToInt32((Tree.Position.Y + Plan.SizeCm * .5) / Plan.FlagCellCm);
            for (int32 I = X - 3; I <= X + 3; ++I)
            {
                for (int32 J = Y - 3; J <= Y + 3; ++J)
                {
                    if (FVector2D::Distance(Tree.Position, Plan.CellCentre(I, J)) <= Reach) { Covered[I * Side + J] = true; }
                }
            }
        }
        TBitArray<> Visited(false, Plan.Flags.Num());
        int32 Cells = 0, Missing = 0, Invalid = 0, Woods = 0;
        bool Left = false, Right = false, Start = false, End = false, Middle = false;
        for (int32 Index = 0; Index < Plan.Flags.Num(); ++Index)
        {
            if (!(Plan.Flags[Index] & Cell_Forest)) { continue; }
            ++Cells;
            Missing += !Covered[Index];
            Invalid += Plan.Flags[Index] != (Cell_Forest | Cell_Slow);
            const FVector2D At = Plan.CellCentre(Index / Side, Index % Side);
            Left |= At.Y < -4500.;
            Right |= At.Y > 4500.;
            Start |= At.X < -5000. && FMath::Abs(At.Y) < 4500.;
            End |= At.X > 5000. && FMath::Abs(At.Y) < 4500.;
            Middle |= At.Size() < 4500.;
            if (Visited[Index]) { continue; }
            ++Woods;
            FBox2D Bounds(ForceInit);
            int32 Area = 0;
            TArray<int32> Stack{ Index };
            Visited[Index] = true;
            while (!Stack.IsEmpty())
            {
                const int32 K = Stack.Pop(EAllowShrinking::No);
                ++Area;
                Bounds += Plan.CellCentre(K / Side, K % Side);
                for (int32 Next : { K - Side, K + Side, K - 1, K + 1 })
                {
                    if (Plan.Flags.IsValidIndex(Next) && !Visited[Next] && (Plan.Flags[Next] & Cell_Forest))
                    {
                        Stack.Add(Next);
                        Visited[Next] = true;
                    }
                }
            }
            // A disc fills about 79% of a square. Look for pronounced elongation
            // or substantial indents, rather than counting a few uneven rim cells.
            const FVector2D Span = Bounds.GetSize() / Plan.FlagCellCm + FVector2D(1., 1.);
            ++TotalWoods;
            if (Span.GetMax() > 1.35 * Span.GetMin() || Area < .65 * Span.X * Span.Y) { ++Varied; }
        }
        Least = FMath::Min(Least, Cells);
        Most = FMath::Max(Most, Cells);
        const FString Id = FString::Printf(TEXT("seed %d (%d forests, %d cells) "), Seed, Woods, Cells);
        TestTrue(Id + TEXT("9 to 14 separate forests"), Woods >= 9 && Woods <= 14);
        TestEqual(Id + TEXT("uncovered cells"), Missing, 0);
        TestEqual(Id + TEXT("reserved or blocked cells"), Invalid, 0);
        TestTrue(Id + TEXT("both approaches, flanks and midfield"), Left && Right && Start && End && Middle);
        TestTrue(Id + TEXT("15 to 25 percent"), Cells >= 6000 && Cells <= 10000);
    }
    AddInfo(FString::Printf(TEXT("%d of %d woods elongated or indented"), Varied, TotalWoods));
    TestTrue(TEXT("most woods have a distinctly non-circular outline"), Varied * 2 > TotalWoods);
    AddInfo(FString::Printf(TEXT("Forest coverage %d to %d cells"), Least, Most));
    FMapRules Off;
    Off.MinForests = Off.MaxForests = 0;
    TestFalse(TEXT("forests disabled"), HasFlag(PlanMap(0, Off), Cell_Forest));
    return true;
}

MAP_TEST(FMapForestKindsTest, "ForestKindsAndRules")
bool FMapForestKindsTest::RunTest(const FString&)
{
    TestEqual(TEXT("Cell_Forest bit"), static_cast<int32>(Cell_Forest), 64);
    TestEqual(TEXT("Cell_Forest distinct from other flags"),
        static_cast<int32>(Cell_Forest & (Cell_Start | Cell_Route | Cell_Road | Cell_Water | Cell_Slow | Cell_Blocked)), 0);

    TestTrue(TEXT("Pine is a tree kind"), IsTreeKind(EMapObjectKind::Pine));
    TestTrue(TEXT("ForestTree is a tree kind"), IsTreeKind(EMapObjectKind::ForestTree));
    TestFalse(TEXT("FallenLog is not a tree kind"), IsTreeKind(EMapObjectKind::FallenLog));
    TestFalse(TEXT("Boulder is not a tree kind"), IsTreeKind(EMapObjectKind::Boulder));

    TestFalse(TEXT("ForestTree does not block"), IsBlockingKind(EMapObjectKind::ForestTree));
    TestFalse(TEXT("FallenLog does not block"), IsBlockingKind(EMapObjectKind::FallenLog));
    TestFalse(TEXT("ForestTree is not a slow patch"), IsSlowingKind(EMapObjectKind::ForestTree));
    TestFalse(TEXT("FallenLog is not a slow patch"), IsSlowingKind(EMapObjectKind::FallenLog));

    const FMapRules Defaults;
    TestEqual(TEXT("default MinForests"), Defaults.MinForests, 9);
    TestEqual(TEXT("default MaxForests"), Defaults.MaxForests, 14);
    TestTrue(TEXT("default rules valid"), Defaults.Validate());

    FMapRules Zero;
    Zero.MinForests = 0;
    Zero.MaxForests = 0;
    TestTrue(TEXT("zero forests valid"), Zero.Validate());

    FMapRules Negative;
    Negative.MinForests = -1;
    TestFalse(TEXT("negative MinForests rejected"), Negative.Validate());

    FMapRules TooMany;
    TooMany.MaxForests = 65;
    TestFalse(TEXT("MaxForests > 64 rejected"), TooMany.Validate());

    FMapRules Reversed;
    Reversed.MinForests = 5;
    Reversed.MaxForests = 3;
    TestFalse(TEXT("MinForests > MaxForests rejected"), Reversed.Validate());
    return true;
}

#endif
