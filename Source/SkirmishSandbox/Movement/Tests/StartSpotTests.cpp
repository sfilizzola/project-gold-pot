#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Movement/SkirmishDeploy.h"

#define START_SPOT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Movement.Spot." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

START_SPOT_TEST(FArmyStartSpotTest, "StartSpot")
bool FArmyStartSpotTest::RunTest(const FString&)
{
    const FBox2D Area(FVector2D(0, 0), FVector2D(2000, 4000));
    TArray<FSkirmishSpot> S = { { FVector2D(100, 100), 100 }, { FVector2D(300, 100), 100 } };
    TestTrue(TEXT("touching edge and neighbour"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Ok);
    S[1].Position.X = 299;
    TestTrue(TEXT("overlap"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Overlaps);
    TestTrue(TEXT("both report it"), SkirmishCheckSpot(Area, S, 1) == ESkirmishSpotResult::Overlaps);
    S[0].Position.X = 99;
    TestTrue(TEXT("outside first"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Outside);
    S[0].Position = FVector2D(1901, 100);
    TestTrue(TEXT("past the far edge"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Outside);
    TestTrue(TEXT("no such Group"), SkirmishCheckSpot(Area, S, 2) == ESkirmishSpotResult::Outside);
    TestTrue(TEXT("negative index"), SkirmishCheckSpot(Area, S, -1) == ESkirmishSpotResult::Outside);
    S[0].RadiusCm = 3000;
    TestTrue(TEXT("too big for the area"), SkirmishCheckSpot(Area, S, 0) == ESkirmishSpotResult::Outside);
    return true;
}

#endif
