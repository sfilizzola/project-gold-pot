#include "Orders/GroupEngagement.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGroupEngagementZonesTest,
    "SkirmishSandbox.Orders.GroupEngagement.ZonesAndTargets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGroupEngagementZonesTest::RunTest(const FString&)
{
    // Figures have no radius here, so a distance along X from the first spot is the gap.
    const auto Enemy = [](int32 Group, float X, bool bClearLine = false, bool bCanStrike = false, bool bContact = false)
    {
        return FGroupEngageEnemy{ Group, { { FVector2D(X, 0.), 0.f } }, bClearLine, bCanStrike, bContact };
    };
    bool bStrike = false;
    const auto Choose = [&bStrike](const FGroupEngageQuery& Query, const TArray<FGroupEngageEnemy>& Seen)
    {
        return SkirmishChooseGroupTarget(Query, Seen, bStrike);
    };

    FGroupEngageQuery Melee;
    Melee.SightCm = 1600.f;
    Melee.PostSpots = { { FVector2D::ZeroVector, 0.f } };
    Melee.CurrentSpots = Melee.PostSpots;
    TestEqual(TEXT("melee guard zone"), SkirmishGroupZoneCm(Melee), 800.f);
    TestEqual(TEXT("past the guard zone"), Choose(Melee, { Enemy(0, 900.f) }), (int32)INDEX_NONE);
    FGroupEngageQuery Wide = Melee;
    Wide.PostSpots.Add({ FVector2D(0., 500.), 0.f });
    const FGroupEngageEnemy Flank{ 3, { { FVector2D(0., 1250.), 0.f } } };
    TestEqual(TEXT("near a formation spot"), Choose(Wide, { Flank }), 3);

    FGroupEngageQuery Radii = Melee;
    Radii.PostSpots[0].RadiusCm = 60.f;
    FGroupEngageEnemy Big = Enemy(0, 900.f);
    Big.Figures[0].RadiusCm = 60.f;
    TestEqual(TEXT("gap is surface to surface"), Choose(Radii, { Big }), 0);

    FGroupEngageQuery Holding = Melee;
    Holding.CurrentGroup = 0;
    TestEqual(TEXT("inside break off"), Choose(Holding, { Enemy(0, 950.f) }), 0);
    TestEqual(TEXT("past break off"), Choose(Holding, { Enemy(0, 1050.f) }), (int32)INDEX_NONE);
    TestEqual(TEXT("contact holds"), Choose(Holding, { Enemy(0, 1200.f, false, false, true) }), 0);

    FGroupEngageQuery Ranged = Melee;
    Ranged.bShoots = true;
    Ranged.SightCm = 2400.f;
    Ranged.RangeCm = 2000.f;
    Ranged.PostSpots = { { FVector2D(-5000., 0.), 0.f } };
    TestEqual(TEXT("ranged zone is range"), SkirmishGroupZoneCm(Ranged), 2000.f);
    TestEqual(TEXT("ranged never chases"), Choose(Ranged, { Enemy(0, 1500.f, true) }), (int32)INDEX_NONE);
    TestEqual(TEXT("shoots from where it is"), Choose(Ranged, { Enemy(0, 1500.f, true, true) }), 0);
    Ranged.CurrentGroup = 0;
    TestEqual(TEXT("held target still needs a shot"), Choose(Ranged, { Enemy(0, 1500.f, true) }), (int32)INDEX_NONE);

    // A melee leash does not touch a shooting Group.
    for (const float Leash : { 0.f, 800.f })
    {
        FGroupEngageQuery Stood = Ranged;
        Stood.CurrentGroup = INDEX_NONE;
        Stood.LeashCm = Leash;
        TestEqual(TEXT("leashed ranged zone is range"), SkirmishGroupZoneCm(Stood), 2000.f);
        TestEqual(TEXT("leashed ranged shoots from where it is"), Choose(Stood, { Enemy(0, 1500.f, true, true) }), 0);
        TestEqual(TEXT("leashed ranged still needs a shot"), Choose(Stood, { Enemy(0, 1500.f, true) }), (int32)INDEX_NONE);
    }

    FGroupEngageQuery Marksmen = Melee;
    Marksmen.Order = EGroupOrder::Attack;
    Marksmen.bShoots = true;
    Marksmen.RangeCm = 2500.f;
    TestEqual(TEXT("attack zone takes the range"), SkirmishGroupZoneCm(Marksmen), 2500.f);
    TestEqual(TEXT("marksmen go for it"), Choose(Marksmen, { Enemy(0, 2200.f) }), 0);
    FGroupEngageQuery Charge = Melee;
    Charge.Order = EGroupOrder::Attack;
    TestEqual(TEXT("attack zone takes the sight"), Choose(Charge, { Enemy(0, 1500.f) }), 0);
    TestEqual(TEXT("past sight"), Choose(Charge, { Enemy(0, 1700.f) }), (int32)INDEX_NONE);

    // A charge has no zone: measured from where the Group is, the nearest enemy anywhere, seen or not through cover.
    FGroupEngageQuery Charging = Melee;
    Charging.Order = EGroupOrder::Charge;
    Charging.PostSpots = { { FVector2D(-50000., 0.), 0.f } };
    TestEqual(TEXT("charge zone"), SkirmishGroupZoneCm(Charging), TNumericLimits<float>::Max());
    TestEqual(TEXT("far beyond sight"), Choose(Charging, { Enemy(0, 10000.f) }), 0);
    TestEqual(TEXT("the nearer over a clear line"), Choose(Charging, { Enemy(1, 1200.f, true), Enemy(2, 400.f) }), 2);
    Charging.CurrentGroup = 2;
    TestEqual(TEXT("keeps its target"), Choose(Charging, { Enemy(1, 400.f), Enemy(2, 1200.f) }), 2);
    TestEqual(TEXT("contact beats the kept one"), Choose(Charging, { Enemy(1, 400.f, false, false, true), Enemy(2, 1200.f) }), 1);
    TestEqual(TEXT("both in contact: the kept one"), Choose(Charging, { Enemy(1, 40.f, false, false, true), Enemy(2, 50.f, false, false, true) }), 2);

    FGroupEngageQuery March = Marksmen;
    March.Order = EGroupOrder::AttackMove;
    March.PostSpots = { { FVector2D(-5000., 0.), 0.f } };
    TestEqual(TEXT("ranged attack-move zone"), SkirmishGroupZoneCm(March), 2500.f);
    TestEqual(TEXT("measured from where it is"), Choose(March, { Enemy(0, 2200.f) }), 0);
    March.bShoots = false;
    TestEqual(TEXT("melee attack-move zone"), SkirmishGroupZoneCm(March), 1600.f);

    FGroupEngageQuery Leashed = Melee;
    Leashed.LeashCm = 0.f;
    TestEqual(TEXT("no leash, no chase"), Choose(Leashed, { Enemy(0, 100.f) }), (int32)INDEX_NONE);
    TestEqual(TEXT("contact beats the leash"), Choose(Leashed, { Enemy(0, 100.f, false, false, true) }), 0);
    Leashed.SightCm = 400.f;
    Leashed.LeashCm = 800.f;
    TestEqual(TEXT("leash overrides half sight"), Choose(Leashed, { Enemy(0, 750.f) }), 0);

    FGroupEngageQuery Order = Melee;
    Order.CurrentGroup = 2;
    TArray<FGroupEngageEnemy> Seen = { Enemy(4, 100.f), Enemy(3, 200.f, true), Enemy(2, 300.f), Enemy(1, 400.f) };
    TestEqual(TEXT("current first"), Choose(Order, Seen), 2);
    Order.CurrentGroup = INDEX_NONE;
    TestEqual(TEXT("then nearest clear line"), Choose(Order, Seen), 3);
    Seen[1].bClearLine = false;
    TestEqual(TEXT("then nearest"), Choose(Order, Seen), 4);

    Order.CurrentGroup = 1;
    TestEqual(TEXT("out-of-zone current falls through"), Choose(Order, { Enemy(1, 1100.f), Enemy(2, 300.f) }), 2);

    bStrike = false;
    Choose(Wide, { FGroupEngageEnemy{ 3, Flank.Figures, true, true } });
    TestTrue(TEXT("any member can strike"), bStrike);
    Choose(Melee, { Enemy(0, 500.f) });
    TestFalse(TEXT("nobody can strike yet"), bStrike);
    bStrike = true;
    Choose(Melee, {});
    TestFalse(TEXT("no target, no strike"), bStrike);

    // Bad settings fall back to the defaults.
    for (const float Bad : { 0.f, -1.f, 1.5f, NAN })
    {
        FGroupEngageQuery Query = Melee;
        Query.GuardFraction = Bad;
        TestEqual(TEXT("bad guard fraction"), SkirmishGroupZoneCm(Query), 800.f);
    }
    for (const float Bad : { -1.f, NAN })
    {
        FGroupEngageQuery Query = Holding;
        Query.BreakOffCm = Bad;
        TestEqual(TEXT("bad break off keeps 200"), Choose(Query, { Enemy(0, 950.f) }), 0);
        TestEqual(TEXT("bad break off stops at 200"), Choose(Query, { Enemy(0, 1050.f) }), (int32)INDEX_NONE);
    }
    return true;
}

#endif
