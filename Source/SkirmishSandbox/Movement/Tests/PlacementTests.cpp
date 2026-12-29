#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Movement/SkirmishPlacement.h"
#include "Map/MapPlan.h"
#include "Map/MapPath.h"

#define PLACE_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Movement.Placement." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    FPlacementGroup Group(int32 Index, int32 Members, FVector2D Anchor)
    {
        FPlacementGroup Out;
        Out.Group = Index; Out.Members = Members; Out.Anchor = Anchor;
        return Out;
    }

    double Nearest(const FPlacedGroup& A, const FPlacedGroup& B)
    {
        double Best = TNumericLimits<double>::Max();
        for (const FVector2D& P : A.Members) { for (const FVector2D& Q : B.Members) { Best = FMath::Min(Best, FVector2D::Distance(P, Q)); } }
        return Best;
    }

    FVector2D Middle(const FPlacedGroup& G)
    {
        FVector2D Sum = FVector2D::ZeroVector;
        for (const FVector2D& P : G.Members) { Sum += P; }
        return Sum / G.Members.Num();
    }

    // Open flat ground of 100 m, with one wall the tests can use: 1 m thick, 12 m long, across X = 1500.
    FMapPlan WalledPlan()
    {
        FMapPlan Plan;
        Plan.SizeCm = 10000.f;
        Plan.HeightCellCm = 200.f;
        Plan.FlagCellCm = 100.f;
        Plan.Heights.Init(0.f, Plan.HeightSide() * Plan.HeightSide());
        Plan.Flags.Init(0, Plan.FlagSide() * Plan.FlagSide());
        Plan.Objects.Add({ EMapObjectKind::RuinWall, FVector2D(1500, 0), 0.f, FVector(100, 1200, 300) });
        return Plan;
    }
}

PLACE_TEST(FPlacementLineTest, "LineAbreastKeepsOrderAndRoom")
bool FPlacementLineTest::RunTest(const FString&)
{
    const FPlacementWorld World;
    // Square and triangle, the triangle to the right of the square (+Y when facing +X).
    const TArray<FPlacementGroup> Groups = { Group(2, 3, FVector2D(-1000, 500)), Group(1, 4, FVector2D(-1000, -500)) };
    const FPlacement Out = PlanPlacement(Groups, FVector2D(500, 0), 0.f, World);
    if (!TestTrue(TEXT("valid"), Out.bValid && Out.Groups.Num() == 2)) { return false; }
    const FPlacedGroup& Square = *Out.Groups.FindByPredicate([](const FPlacedGroup& G) { return G.Group == 1; });
    const FPlacedGroup& Triangle = *Out.Groups.FindByPredicate([](const FPlacedGroup& G) { return G.Group == 2; });
    TestTrue(TEXT("four and three members"), Square.Members.Num() == 4 && Triangle.Members.Num() == 3);
    TestTrue(TEXT("kept left to right"), Middle(Square).Y < Middle(Triangle).Y);
    TestTrue(TEXT("abreast"), FMath::Abs(Middle(Square).X - Middle(Triangle).X) < 50.0);
    TestTrue(TEXT("apart"), Nearest(Square, Triangle) >= PlacementGapCm + 80.0);
    TestTrue(TEXT("centred on the destination"), FVector2D::Distance((Middle(Square) + Middle(Triangle)) * 0.5, FVector2D(500, 0)) < 150.0);
    TestEqual(TEXT("both face the drag"), Square.Yaw + Triangle.Yaw, 0.f);

    const FPlacement Turned = PlanPlacement(Groups, FVector2D(500, 0), 90.f, World);
    TestTrue(TEXT("facing +Y the line lies along X"), Turned.bValid && FMath::Abs(Middle(Turned.Groups[0]).Y - Middle(Turned.Groups[1]).Y) < 50.0);

    const FPlacement Travel = PlanPlacement({ Group(0, 1, FVector2D(0, -1000)) }, FVector2D(0, 0), TOptional<float>(), World);
    TestEqual(TEXT("without a drag it faces the way it goes"), Travel.Groups[0].Yaw, 90.f, 1.f);
    TestTrue(TEXT("a lone body stands on the point"), Travel.Groups[0].Anchor.Equals(FVector2D(0, 0), 1.0));
    TestTrue(TEXT("route ends at the spot"), Travel.Groups[0].Route.Num() > 0 && Travel.Groups[0].Route.Last().Equals(Travel.Groups[0].Anchor, 1.0));
    return true;
}

PLACE_TEST(FPlacementWrapTest, "WideLinesWrapAndEdgesReject")
bool FPlacementWrapTest::RunTest(const FString&)
{
    const FPlacementWorld World;
    TArray<FPlacementGroup> Groups;
    for (int32 i = 0; i < 7; ++i) { Groups.Add(Group(i, 4, FVector2D(-1500, -900 + 300 * i))); }
    const FPlacement Out = PlanPlacement(Groups, FVector2D(0, 0), 0.f, World);
    if (!TestTrue(TEXT("valid"), Out.bValid)) { return false; }
    double Front = -1.e9, Back = 1.e9;
    for (int32 i = 0; i < 7; ++i)
    {
        Front = FMath::Max(Front, Middle(Out.Groups[i]).X);
        Back = FMath::Min(Back, Middle(Out.Groups[i]).X);
        for (int32 j = i + 1; j < 7; ++j) { TestTrue(TEXT("no overlap"), Nearest(Out.Groups[i], Out.Groups[j]) >= 100.0); }
    }
    TestTrue(TEXT("a second row behind"), Front - Back > 300.0);

    const FPlacement Outside = PlanPlacement({ Groups[0] }, FVector2D(3000, 0), 0.f, World);
    TestTrue(TEXT("off the arena is rejected with a reason"), !Outside.bValid && !Outside.Reason.IsEmpty());
    const FPlacement Edge = PlanPlacement({ Groups[0] }, FVector2D(2050, 0), 0.f, World);
    TestTrue(TEXT("just over the edge is pulled in"), Edge.bValid && Edge.Groups[0].State == EPlacementState::Adjusted);

    FPlacementWorld Busy;
    Busy.Occupied.Emplace(0.f, 0.f, 60.f);
    const FPlacement Aside = PlanPlacement({ Group(0, 1, FVector2D(-500, 0)) }, FVector2D(0, 0), 0.f, Busy);
    TestTrue(TEXT("steps aside from a unit standing there"), Aside.bValid && FVector2D::Distance(Aside.Groups[0].Anchor, FVector2D::ZeroVector) >= 100.0
        && FVector2D::Distance(Aside.Groups[0].Anchor, FVector2D::ZeroVector) <= PlacementAdjustCm + 1.0);
    return true;
}

PLACE_TEST(FPlacementMapTest, "WallsAndWaterOnAMap")
bool FPlacementMapTest::RunTest(const FString&)
{
    FMapPlan Plan = WalledPlan();
    const FMapPathfinder Paths(Plan, 0.5f);
    FPlacementWorld World;
    World.Paths = &Paths;
    World.Plan = &Plan;
    const FPlacementGroup Lone = Group(0, 1, FVector2D(0, 0));

    const FPlacement Near = PlanPlacement({ Lone }, FVector2D(1500, 0), 0.f, World);
    TestTrue(TEXT("on a wall: moved beside it"), Near.bValid && Near.Groups[0].State == EPlacementState::Adjusted
        && FVector2D::Distance(Near.Groups[0].Anchor, FVector2D(1500, 0)) <= PlacementAdjustCm + 1.0);
    const FPlacement Round = PlanPlacement({ Lone }, FVector2D(3000, 0), 0.f, World);
    TestTrue(TEXT("the route goes round the wall"), Round.bValid && Round.Groups[0].Route.Num() > 1);

    // A blocker far wider than the adjustment reaches.
    Plan.Objects.Add({ EMapObjectKind::RuinWall, FVector2D(-2000, 0), 0.f, FVector(1400, 1400, 300) });
    const FMapPathfinder Blocked(Plan, 0.5f);
    World.Paths = &Blocked;
    const FPlacement None = PlanPlacement({ Lone, Group(1, 1, FVector2D(0, 300)) }, FVector2D(-2000, 0), 0.f, World);
    TestTrue(TEXT("no room within reach: rejected"), !None.bValid && !None.Reason.IsEmpty());

    for (int32 i = 0; i < Plan.Flags.Num(); ++i) { Plan.Flags[i] |= Cell_Water; }
    const FPlacement Wet = PlanPlacement({ Lone }, FVector2D(0, 2000), 0.f, World);
    TestTrue(TEXT("water is allowed with a warning"), Wet.bValid && Wet.Groups[0].State == EPlacementState::Penalty);

    // One that ignores slow ground is warned of water only, and its route goes straight through brush.
    FPlacementGroup Brute = Lone;
    Brute.bIgnoresSlow = true;
    TestTrue(TEXT("water warns it too"), PlanPlacement({ Brute }, FVector2D(0, 2000), 0.f, World).Groups[0].State == EPlacementState::Penalty);
    FMapPlan Brush = WalledPlan();
    for (int32 i = 0; i < Brush.Flags.Num(); ++i)
    {
        const FVector2D P = Brush.CellCentre(i / Brush.FlagSide(), i % Brush.FlagSide());
        if (FMath::Abs(P.X) < 300.0 && P.Y > 500.0 && P.Y < 2500.0) { Brush.Flags[i] = Cell_Slow; }
    }
    const FMapPathfinder Slowed(Brush, 0.5f), Free(Brush, 0.5f, true);
    World.Paths = &Slowed;
    World.FreePaths = &Free;
    World.Plan = &Brush;
    TestTrue(TEXT("brush warns most"), PlanPlacement({ Lone }, FVector2D(0, 2000), 0.f, World).Groups[0].State == EPlacementState::Penalty);
    TestTrue(TEXT("but not it"), PlanPlacement({ Brute }, FVector2D(0, 2000), 0.f, World).Groups[0].State == EPlacementState::Valid);
    TestTrue(TEXT("most go round"), PlanPlacement({ Lone }, FVector2D(0, 3500), 0.f, World).Groups[0].Route.Num() > 1);
    TestEqual(TEXT("it goes through"), PlanPlacement({ Brute }, FVector2D(0, 3500), 0.f, World).Groups[0].Route.Num(), 1);
    return true;
}

PLACE_TEST(FPlacementTravelTest, "FacingFollowsTheFormationsCentre")
bool FPlacementTravelTest::RunTest(const FString&)
{
    const FPlacementWorld World;
    // A square facing +X: its anchor is the front left corner, its middle behind and to the right.
    FPlacementGroup Square = Group(0, 4, FVector2D(0, 0));
    Square.Centre = FVector2D(-120, 120);
    const FPlacement Ahead = PlanPlacement({ Square }, FVector2D(480, 120), TOptional<float>(), World);
    TestEqual(TEXT("straight ahead faces ahead"), Ahead.Groups[0].Yaw, 0.f, 2.f);
    Square.Yaw = 30.f;
    const FPlacement Again = PlanPlacement({ Square }, FVector2D(-120, 120), TOptional<float>(), World);
    TestEqual(TEXT("ordered to where it is, it keeps its facing"), Again.Groups[0].Yaw, 30.f, 1.f);

    // Two pairs beside each other, clicked between them: the room is reserved for the way they will face.
    TArray<FPlacementGroup> Pairs = { Group(0, 2, FVector2D(0, -300)), Group(1, 2, FVector2D(0, 300)) };
    const FPlacement Between = PlanPlacement(Pairs, FVector2D(150, 0), TOptional<float>(), World);
    TestTrue(TEXT("nobody is displaced"), Between.bValid && Between.Groups[0].State == EPlacementState::Valid && Between.Groups[1].State == EPlacementState::Valid);
    return true;
}

PLACE_TEST(FPlacementChokeTest, "ChokePoint")
bool FPlacementChokeTest::RunTest(const FString&)
{
    FMapPlan Plan = WalledPlan();
    // Two long walls across the map with a 200 cm gap between them.
    Plan.Objects = { { EMapObjectKind::RuinWall, FVector2D(1500, -2600), 0.f, FVector(100, 5000, 300) },
        { EMapObjectKind::RuinWall, FVector2D(1500, 2600), 0.f, FVector(100, 5000, 300) } };
    const FMapPathfinder Paths(Plan, 0.5f);
    FPlacementWorld World;
    World.Paths = &Paths;
    World.Plan = &Plan;
    const FPlacement Through = PlanPlacement({ Group(0, 4, FVector2D(0, 1000)) }, FVector2D(3000, 1000), 0.f, World);
    if (!TestTrue(TEXT("a square gets past the gap"), Through.bValid)) { return false; }
    const bool bByGap = Through.Groups[0].Route.ContainsByPredicate([](const FVector2D& P) { return FMath::Abs(P.Y) < 150.0 && FMath::Abs(P.X - 1500) < 200.0; });
    TestTrue(TEXT("its route uses the gap"), bByGap);
    // Standing in the gap itself, the square does not fit and is moved out of it.
    const FPlacement Inside = PlanPlacement({ Group(0, 4, FVector2D(0, 0)) }, FVector2D(1500, 0), 0.f, World);
    TestTrue(TEXT("no standing in the choke"), !Inside.bValid || Inside.Groups[0].State == EPlacementState::Adjusted);
    return true;
}

#endif
