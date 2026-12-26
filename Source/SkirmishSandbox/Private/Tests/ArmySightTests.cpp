#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ArmySight.h"

#define ARMY_SIGHT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_SIGHT_TEST(FArmySpottingTest, "Spotting")
bool FArmySpottingTest::RunTest(const FString&)
{
    const FArmySightRules R;
    const FArmyStats Archers{ 2, 1, 4, 4, 1, 3, 4 };
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    TestEqual(TEXT("archer range"), ArmyRangeCm(Archers, R), 2000.0);
    TestEqual(TEXT("melee has none"), ArmyRangeCm(Warriors, R), 0.0);
    TestEqual(TEXT("open"), ArmySpotCm(Archers, false, false, R), 4000.0);
    TestEqual(TEXT("trees"), ArmySpotCm(Archers, true, false, R), 1360.0);
    TestEqual(TEXT("higher"), ArmySpotCm(Archers, false, true, R), 5000.0);
    TestEqual(TEXT("higher into trees"), ArmySpotCm(Archers, true, true, R), 1700.0);
    TestEqual(TEXT("warriors into trees"), ArmySpotCm(Warriors, true, false, R), 680.0);

    FArmySightContext C; C.DistanceCm = 4000.0;
    TestTrue(TEXT("at the limit"), ArmySpots(Archers, C, R));
    C.DistanceCm = 4001.0;
    TestFalse(TEXT("beyond"), ArmySpots(Archers, C, R));
    C.bObserverHigher = true;
    TestTrue(TEXT("from above"), ArmySpots(Archers, C, R));
    C.bBlocked = true;
    TestFalse(TEXT("blocked"), ArmySpots(Archers, C, R));
    C.bContact = true;
    TestTrue(TEXT("contact beats all"), ArmySpots(Archers, C, R));
    return true;
}

#endif
