#include "Player/SkirmishSelectionComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Combat/SkirmishBattleComponent.h"

#define TIMER_TEST(Class, Name) ORDER_TEST(Class, "Combat.BlowTimer." Name)

// Two Warriors in contact, each with a Rate of fire under the shipped times. A blow takes 28 of 840.
#define DUEL(OurRate, TheirRate) \
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } }); \
    GetMutableDefault<UArmyRulesSettings>()->Rules.Combat.SecondsBetweenBlows = FArmyCombatRules().SecondsBetweenBlows; \
    SetRate(Us, OurRate); \
    SetRate(Them, TheirRate)

namespace
{
    constexpr int32 DuelBlow = 28;

    void SetRate(const UGroupCommandComponent* Side, int32 Rate)
    {
        ASkirmishCharacter* Figure = Side->GetRoster()->GetAnchor(0);
        FArmyUnitType Unit = Figure->GetUnit();
        Unit.Stats.RateOfFire = Rate;
        Figure->ApplyUnit(Unit, UArmyRulesSettings::GetRules());
    }

    void Fight(USkirmishBattleComponent* Battle, double Seconds, double Frame = 1.0 / 60.0)
    {
        for (int32 i = FMath::RoundToInt32(Seconds / Frame); i > 0; --i) { Battle->Advance(static_cast<float>(Frame)); }
    }
}

TIMER_TEST(FTimerOwnRateTest, "OwnRate")
bool FTimerOwnRateTest::RunTest(const FString&)
{
    DUEL(5, 1);
    Fight(Battle, 5.5);
    TestEqual(TEXT("rating 5: eight blows"), Lost(Them, 0), 8 * DuelBlow);
    TestEqual(TEXT("rating 1: four blows"), Lost(Us, 0), 4 * DuelBlow);
    return true;
}

TIMER_TEST(FTimerFrameRateTest, "SameAtAnyFrameRate")
bool FTimerFrameRateTest::RunTest(const FString&)
{
    for (const double Frame : { 1.0 / 60.0, 1.0 / 30.0, 1.0 / 20.0 })
    {
        DUEL(4, 2);
        Fight(Battle, 6.0, Frame);
        TestEqual(TEXT("rating 4: steps 1 to 120 by 17"), Lost(Them, 0), 8 * DuelBlow);
        TestEqual(TEXT("rating 2: steps 1 to 120 by 25"), Lost(Us, 0), 5 * DuelBlow);
    }
    return true;
}

TIMER_TEST(FTimerHitchTest, "Hitch")
bool FTimerHitchTest::RunTest(const FString&)
{
    DUEL(5, 1);
    Battle->Advance(3.f);
    TestEqual(TEXT("one blow of ours"), Lost(Them, 0), DuelBlow);
    TestEqual(TEXT("one of theirs"), Lost(Us, 0), DuelBlow);
    return true;
}

TIMER_TEST(FTimerLeavingTest, "NoResetByLeaving")
bool FTimerLeavingTest::RunTest(const FString&)
{
    DUEL(3, 3);
    constexpr double Step = 0.05;
    Fight(Battle, Step, Step);
    TestEqual(TEXT("strikes at once"), Lost(Them, 0), DuelBlow);
    UCharacterMovementComponent* Legs = Us->GetRoster()->GetAnchor(0)->GetCharacterMovement();
    Legs->Velocity = FVector(-300, 0, 0);
    Fight(Battle, 6 * Step, Step);
    Legs->Velocity = FVector::ZeroVector;
    Fight(Battle, 13 * Step, Step);
    TestEqual(TEXT("still waiting"), Lost(Them, 0), DuelBlow);
    Fight(Battle, Step, Step);
    TestEqual(TEXT("a full second after the first"), Lost(Them, 0), 2 * DuelBlow);
    return true;
}

TIMER_TEST(FTimerReadyTest, "ReadyStrikesAtOnce")
bool FTimerReadyTest::RunTest(const FString&)
{
    DUEL(3, 3);
    ASkirmishCharacter* Enemy = Them->GetRoster()->GetAnchor(0);
    const FVector Near = Enemy->GetActorLocation();
    Enemy->SetActorLocation(Near + FVector(2000, 0, 0));
    Fight(Battle, 5.0);
    TestEqual(TEXT("nobody in reach"), Lost(Them, 0), 0);
    Enemy->SetActorLocation(Near);
    Fight(Battle, 0.1);
    TestEqual(TEXT("one blow, at once"), Lost(Them, 0), DuelBlow);
    return true;
}

TIMER_TEST(FTimerEqualTest, "EqualFallTogether")
bool FTimerEqualTest::RunTest(const FString&)
{
    DUEL(4, 4);
    int32 Frames = 0;
    while (Lost(Us, 0) < 840 && Lost(Them, 0) < 840 && ++Frames < 60 * 60) { Battle->Advance(1.f / 60.f); }
    TestEqual(TEXT("ours"), Us->GetRoster()->GetHealth(0), 0);
    TestEqual(TEXT("theirs, in the same frame"), Them->GetRoster()->GetHealth(0), 0);
    TestTrue(TEXT("29 waits of 0.85 s"), FMath::IsNearlyEqual(Frames / 60.0, 29 * 0.85, 0.1));
    return true;
}

// Faster than any shipped rate, on a frame just short of a hitch.
TIMER_TEST(FTimerSlowFrameTest, "OneBlowAFrame")
bool FTimerSlowFrameTest::RunTest(const FString&)
{
    DUEL(5, 1);
    GetMutableDefault<UArmyRulesSettings>()->Rules.Combat.SecondsBetweenBlows[4] = 0.1f;
    SetRate(Us, 5);
    Battle->Advance(0.25f);
    TestEqual(TEXT("one blow"), Lost(Them, 0), DuelBlow);
    Battle->Advance(0.05f);
    TestEqual(TEXT("and the next in the next frame"), Lost(Them, 0), 2 * DuelBlow);
    return true;
}

#endif
