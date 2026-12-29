#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/SkirmishForecast.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishForecastTest, "SkirmishSandbox.Combat.Forecast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishForecastTest::RunTest(const FString&)
{
    using ESk = ESkirmishForecast;
    const FArmyCombatRules Rules;
    const FArmyStats Warriors{ 3, 4, 0, 0, 3, 3, 2 }, Berserkers{ 3, 3, 3, 2, 1, 3, 4 }, Brute{ 5, 5, 0, 0, 3, 2, 1 };
    FSkirmishBlowContext Melee;
    Melee.bContact = true;
    FSkirmishBlowContext Rear = Melee;
    Rear.Side = ESkirmishSide::Behind;
    FSkirmishBlowContext Shot;
    Shot.bInRange = true;

    const FSkirmishForecast Mirror = SkirmishForecastFight({ Warriors, 840, Melee }, { Warriors, 840, Melee }, Rules);
    TestTrue(TEXT("mirror: both fall"), Mirror.Result == ESk::BothFall);
    TestEqual(TEXT("mirror deal"), Mirror.Deal, 42);
    TestEqual(TEXT("mirror take"), Mirror.Take, 42);
    TestFalse(TEXT("mirror is not barely"), Mirror.bBarely);

    const FSkirmishForecast Flank = SkirmishForecastFight({ Warriors, 840, Rear }, { Warriors, 840, Melee }, Rules);
    TestTrue(TEXT("from behind: win"), Flank.Result == ESk::Win);
    TestEqual(TEXT("from behind deal"), Flank.Deal, 55);
    TestTrue(TEXT("168 of 840 left is barely"), Flank.bBarely);

    const FSkirmishForecast Flanked = SkirmishForecastFight({ Warriors, 840, Melee }, { Warriors, 840, Rear }, Rules);
    TestTrue(TEXT("struck from behind: lose"), Flanked.Result == ESk::Lose);
    TestTrue(TEXT("and barely"), Flanked.bBarely);

    const FSkirmishForecast Axes = SkirmishForecastFight({ Berserkers, 840, Shot }, { Brute, 1400, {} }, Rules);
    TestTrue(TEXT("shooting a slow brute: win"), Axes.Result == ESk::Win);
    TestEqual(TEXT("axe damage"), Axes.Deal, 32);
    TestEqual(TEXT("takes nothing"), Axes.Take, 0);
    TestFalse(TEXT("untouched is not barely"), Axes.bBarely);

    TestTrue(TEXT("nobody can strike"), SkirmishForecastFight({ Warriors, 840, {} }, { Warriors, 840, {} }, Rules).Result == ESk::NoHarm);
    TestTrue(TEXT("I cannot, they can"), SkirmishForecastFight({ Warriors, 840, {} }, { Warriors, 840, Melee }, Rules).Result == ESk::Lose);
    TestTrue(TEXT("already dead"), SkirmishForecastFight({ Warriors, 0, Melee }, { Warriors, 840, Melee }, Rules).Result == ESk::Lose);

    // The same number of blows as the real resolution.
    TArray<FSkirmishFighter> Fighters{ { Warriors, 840 }, { Warriors, 840 } };
    const FSkirmishBlow Blows[] = { { 0, 1, Rear }, { 1, 0, Melee } };
    while (Fighters[0].Health > 0 && Fighters[1].Health > 0) { SkirmishResolveBlows(Fighters, Blows, Rules); }
    TestTrue(TEXT("the real fight agrees"), Fighters[1].Health == 0 && Fighters[0].Health == 168);

    // A quicker one wins the mirror, and the forecast agrees with a fight that strikes by the two clocks.
    const auto Rated = [&](int32 Steps, int32 Health = 840) { return FSkirmishForecastSide{ Warriors, Health, Melee, {}, Steps }; };
    const FSkirmishForecast Quicker = SkirmishForecastFight(Rated(14), Rated(20), Rules);
    TestTrue(TEXT("quicker: win"), Quicker.Result == ESk::Win);
    TestFalse(TEXT("252 of 840 left is not barely"), Quicker.bBarely);
    TestTrue(TEXT("slower: lose"), SkirmishForecastFight(Rated(20), Rated(14), Rules).Result == ESk::Lose);
    TestTrue(TEXT("as slow: both fall"), SkirmishForecastFight(Rated(25), Rated(25), Rules).Result == ESk::BothFall);
    TestTrue(TEXT("one blow each lands at once, whatever the rate"), SkirmishForecastFight(Rated(14, 40), Rated(30, 40), Rules).Result == ESk::BothFall);
    Fighters = { { Warriors, 840 }, { Warriors, 840 } };
    for (int32 Step = 0; Fighters[0].Health > 0 && Fighters[1].Health > 0; ++Step)
    {
        TArray<FSkirmishBlow> Now;
        if (Step % 14 == 0) { Now.Add({ 0, 1, Melee }); }
        if (Step % 20 == 0) { Now.Add({ 1, 0, Melee }); }
        SkirmishResolveBlows(Fighters, Now, Rules);
    }
    TestTrue(TEXT("the timed fight agrees"), Fighters[1].Health == 0 && Fighters[0].Health == 252);

    TestEqual(TEXT("guards melee"), SkirmishBaseDamage({ 4, 3, 0, 0, 5, 2, 2 }, true, Rules), 45);
    TestEqual(TEXT("guards no shot"), SkirmishBaseDamage({ 4, 3, 0, 0, 5, 2, 2 }, false, Rules), 0);
    TestEqual(TEXT("marksmen shot"), SkirmishBaseDamage({ 2, 1, 5, 5, 1, 3, 2 }, false, Rules), 75);
    TestEqual(TEXT("pathfinders shot"), SkirmishBaseDamage({ 3, 2, 4, 4, 1, 4, 5 }, false, Rules), 60);
    return true;
}

#endif
