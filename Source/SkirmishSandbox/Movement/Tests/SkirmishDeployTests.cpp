#if WITH_DEV_AUTOMATION_TESTS

#include "Movement/SkirmishDeploy.h"
#include "Misc/AutomationTest.h"

#define DEPLOY_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Movement.Army.Deploy" Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    const FBox2D DeployArea(FVector2D(0, 0), FVector2D(2000, 4000));

    // Two figures, the second 100 cm behind the first.
    FSkirmishFootprint Pair() { return { { FVector2D(0, 0), FVector2D(-100, 0) }, 40.f }; }

    bool Everywhere(const FVector2D&, float) { return true; }
    bool Dry(const FVector2D&) { return false; }
}

DEPLOY_TEST(FArmyDeployDropTest, "Drop")
bool FArmyDeployDropTest::RunTest(const FString&)
{
    const FSkirmishFootprint Group = Pair();
    TestEqual(TEXT("the circle holds every figure"), Group.RadiusCm(), 140.0);
    TArray<FSkirmishSpot> Spots = { { FVector2D(1000, 1000), 140.0 }, { FVector2D(1000, 2000), 140.0 } };
    TestTrue(TEXT("inside on open ground"), SkirmishCheckDrop(DeployArea, Spots, 0, Group, 0.f, Everywhere) == ESkirmishDrop::Ok);

    Spots[0].Position = FVector2D(100, 1000);
    TestTrue(TEXT("over the edge"), SkirmishCheckDrop(DeployArea, Spots, 0, Group, 0.f, Everywhere) == ESkirmishDrop::Outside);
    Spots[0].Position = FVector2D(1000, 1900);
    TestTrue(TEXT("onto another Group"), SkirmishCheckDrop(DeployArea, Spots, 0, Group, 0.f, Everywhere) == ESkirmishDrop::Overlaps);

    Spots[0].Position = FVector2D(1000, 1000);
    // Solid ground only behind the anchor, so only the second figure is on it when facing +X.
    const auto Rock = [](const FVector2D& P, float) { return !(P.X < 950.0); };
    TestTrue(TEXT("one figure in a solid object"), SkirmishCheckDrop(DeployArea, Spots, 0, Group, 0.f, Rock) == ESkirmishDrop::Blocked);
    TestTrue(TEXT("turned away from it"), SkirmishCheckDrop(DeployArea, Spots, 0, Group, 180.f, Rock) == ESkirmishDrop::Ok);
    return true;
}

DEPLOY_TEST(FArmyDeployLayoutTest, "Layout")
bool FArmyDeployLayoutTest::RunTest(const FString&)
{
    const TArray<FSkirmishFootprint> Groups = { Pair(), Pair(), Pair() };
    const TArray<FVector2D> Packed = { FVector2D(1500, 1500), FVector2D(1500, 2000), FVector2D(1500, 2500) };
    TestTrue(TEXT("open dry ground keeps the packed spots"), SkirmishStartLayout(DeployArea, Groups, Packed, Everywhere, Dry) == Packed);

    const auto Legal = [&](const TCHAR* When, const TArray<FVector2D>& Out, TFunctionRef<bool(const FVector2D&, float)> Open)
    {
        TArray<FSkirmishSpot> Spots;
        for (int32 i = 0; i < Out.Num(); ++i) { Spots.Add({ Out[i], Groups[i].RadiusCm() }); }
        for (int32 i = 0; i < Out.Num(); ++i)
        {
            TestTrue(FString::Printf(TEXT("%s: group %d is legal"), When, i), SkirmishCheckDrop(DeployArea, Spots, i, Groups[i], 0.f, Open) == ESkirmishDrop::Ok);
        }
    };
    const auto Strip = [](const FVector2D& P, float) { return P.X < 1200.0 || P.X > 1700.0; };
    const TArray<FVector2D> Moved = SkirmishStartLayout(DeployArea, Groups, Packed, Strip, Dry);
    if (!TestEqual(TEXT("one spot each"), Moved.Num(), 3)) { return false; }
    Legal(TEXT("a solid strip"), Moved, Strip);

    const auto River = [](const FVector2D& P) { return P.X > 1200.0; };
    for (const FVector2D& At : SkirmishStartLayout(DeployArea, Groups, Packed, Everywhere, River))
    {
        TestTrue(TEXT("dry ground while there is room"), At.X <= 1200.0);
    }
    const auto Flood = [](const FVector2D&) { return true; };
    TestTrue(TEXT("all water: stays put"), SkirmishStartLayout(DeployArea, Groups, Packed, Everywhere, Flood) == Packed);
    return true;
}

#endif
