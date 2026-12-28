#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Sight/SkirmishSight.h"

#define ARMY_SIGHT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Sight.Army." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

ARMY_SIGHT_TEST(FArmySpottingTest, "Spotting")
bool FArmySpottingTest::RunTest(const FString&)
{
    FArmySightRules R;
    R.SightMetresPerPoint = 10;   // the distances below are worked with these
    R.RangeMetresPerPoint = 5;
    const FArmyStats Archers{ 2, 1, 4, 4, 1, 3, 4 };
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 };
    TestEqual(TEXT("archer range"), SkirmishRangeCm(Archers, R), 2000.0);
    TestEqual(TEXT("melee has none"), SkirmishRangeCm(Warriors, R), 0.0);
    TestEqual(TEXT("open"), SkirmishSpotCm(Archers, false, false, R), 4000.0);
    TestEqual(TEXT("trees"), SkirmishSpotCm(Archers, true, false, R), 1360.0);
    TestEqual(TEXT("higher"), SkirmishSpotCm(Archers, false, true, R), 5000.0);
    TestEqual(TEXT("higher into trees"), SkirmishSpotCm(Archers, true, true, R), 1700.0);
    TestEqual(TEXT("warriors into trees"), SkirmishSpotCm(Warriors, true, false, R), 680.0);

    FSkirmishSightContext C; C.DistanceCm = 4000.0;
    TestTrue(TEXT("at the limit"), SkirmishSpots(Archers, C, R));
    C.DistanceCm = 4001.0;
    TestFalse(TEXT("beyond"), SkirmishSpots(Archers, C, R));
    C.bObserverHigher = true;
    TestTrue(TEXT("from above"), SkirmishSpots(Archers, C, R));
    C.bBlocked = true;
    TestFalse(TEXT("blocked"), SkirmishSpots(Archers, C, R));
    C.bContact = true;
    TestTrue(TEXT("contact beats all"), SkirmishSpots(Archers, C, R));
    return true;
}

ARMY_SIGHT_TEST(FArmyKnowledgeTest, "Knowledge")
bool FArmyKnowledgeTest::RunTest(const FString&)
{
    const FArmySightRules R;
    const FVector2D A(100, 0), B(200, 0);
    FSkirmishKnowledge K;
    K.Update(1.f, false, false, A, R);
    TestFalse(TEXT("unknown is hidden"), K.bVisible);
    TestFalse(TEXT("and unmarked"), K.HasMarker());

    K.Update(1.f, true, false, A, R);
    TestTrue(TEXT("spotted"), K.bVisible);
    K.Update(1.f, false, false, B, R);
    TestFalse(TEXT("lost"), K.bVisible);
    TestTrue(TEXT("marked"), K.HasMarker());
    TestTrue(TEXT("where last seen"), K.LastSeen.Equals(A));
    for (int32 i = 0; i < 4; ++i) { K.Update(1.f, false, false, B, R); }
    TestTrue(TEXT("still marked at 4 s"), K.HasMarker());
    K.Update(1.f, false, false, B, R);
    TestFalse(TEXT("gone at 5 s"), K.HasMarker());

    K.Update(1.f, false, true, B, R);
    TestTrue(TEXT("an attacker is seen unspotted"), K.bVisible);
    K.Update(1.f, false, false, B, R);
    K.Update(1.f, false, false, B, R);
    TestTrue(TEXT("still revealed after 2 s"), K.bVisible);
    K.Update(1.f, false, false, B, R);
    TestFalse(TEXT("hidden after 3 s"), K.bVisible);
    TestTrue(TEXT("leaves a marker"), K.HasMarker() && K.LastSeen.Equals(B));

    K.Update(1.f, true, false, A, R);
    TestFalse(TEXT("seeing it again clears the marker"), K.HasMarker());
    TestTrue(TEXT("and moves the last seen"), K.LastSeen.Equals(A));
    return true;
}

#endif
