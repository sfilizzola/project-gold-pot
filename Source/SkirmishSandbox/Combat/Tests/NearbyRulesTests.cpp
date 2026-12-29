#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Combat/SkirmishNearbyRulesComponent.h"
#include "GameFramework/GameStateBase.h"

#define NEARBY_TEST(Class, Name) ORDER_TEST(Class, "Combat.NearbyRules." Name)

namespace
{
    // The Commander gives friendly Groups within 10 m half as much again of Effect.
    FArmySpecialRule CommanderHelps(EArmyRuleEffect Effect, EArmyRuleRole Role = EArmyRuleRole::Commander)
    {
        FArmySpecialRule Rule;
        Rule.Role = Role;
        Rule.Effect = Effect;
        Rule.Amount = 50;
        Rule.NearbyMetres = 10;
        return Rule;
    }

    void UseRules(TConstArrayView<FArmySpecialRule> Rules)
    {
        GetMutableDefault<UArmyRulesSettings>()->Rules.SpecialRules = TArray<FArmySpecialRule>(Rules);
    }

    void RefreshHelp(const FSkirmishTestWorld& Skirmish)
    {
        Skirmish.World->GetGameState()->FindComponentByClass<USkirmishNearbyRulesComponent>()->Refresh();
    }

    float SpeedOf(const UGroupCommandComponent* Side, int32 Group) { return Side->GetRoster()->GetAnchor(Group)->GetMover()->GetSpeed(); }

    // Stands Moved to the right of Still with GapCm between their edges.
    void StandApart(ASkirmishCharacter* Moved, const ASkirmishCharacter* Still, double GapCm)
    {
        Moved->SetActorLocation(Moved->GetActorLocation() + FVector(GapCm - SkirmishGapCm(*Moved, *Still), 0.0, 0.0));
    }
}

NEARBY_TEST(FNearbyHelpsTest, "HelpsNear")
bool FNearbyHelpsTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Commander"), { 0, 0 } }, { TEXT("Guards"), { 1000, 0 } } }, { { TEXT("Guards"), { 0, 500 }, 180.f } });
    const float Commander = SpeedOf(Us, 0), Guards = SpeedOf(Us, 1);
    UseRules({ CommanderHelps(EArmyRuleEffect::Speed) });
    const USkirmishRosterComponent* Roster = Us->GetRoster();
    StandApart(Roster->GetAnchor(1), Roster->GetAnchor(0), 900.0);
    RefreshHelp(Skirmish);
    TestEqual(TEXT("9 m away: faster"), SpeedOf(Us, 1), 1.5f * Guards);
    TestEqual(TEXT("not itself"), SpeedOf(Us, 0), Commander);
    TestEqual(TEXT("not an enemy"), SpeedOf(Them, 0), Guards);
    StandApart(Roster->GetAnchor(1), Roster->GetAnchor(0), 1100.0);
    RefreshHelp(Skirmish);
    TestEqual(TEXT("11 m away: as before"), SpeedOf(Us, 1), Guards);
    return true;
}

// Through the match's own frame, so that it is known to run there.
NEARBY_TEST(FNearbyEndsTest, "EndsWithItsOwner")
bool FNearbyEndsTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Commander"), { 0, 0 } }, { TEXT("Guards"), { 500, 0 } } }, { { TEXT("Guards"), { 0, 5000 }, 180.f } });
    const float Guards = SpeedOf(Us, 1);
    UseRules({ CommanderHelps(EArmyRuleEffect::Speed) });
    C->GetMatch()->Advance(0.3f);
    TestEqual(TEXT("helped"), SpeedOf(Us, 1), 1.5f * Guards);
    Us->GetRoster()->DamageGroup(0, Us->GetRoster()->GetMaxHealth(0));
    C->GetMatch()->Advance(0.3f);
    TestEqual(TEXT("the owner fell"), SpeedOf(Us, 1), Guards);
    return true;
}

NEARBY_TEST(FNearbyOnceTest, "CountsOnce")
bool FNearbyOnceTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } }, { TEXT("Warriors"), { 0, 400 } }, { TEXT("Guards"), { 500, 0 } } }, { { TEXT("Guards"), { 0, 5000 }, 180.f } });
    const float Guards = SpeedOf(Us, 2);
    const FArmySpecialRule Rule = CommanderHelps(EArmyRuleEffect::Speed, EArmyRuleRole::Warriors);
    UseRules({ Rule });
    RefreshHelp(Skirmish);
    TestEqual(TEXT("two owners of one rule"), SpeedOf(Us, 2), 1.5f * Guards);
    UseRules({ Rule, Rule });
    RefreshHelp(Skirmish);
    TestEqual(TEXT("two rules"), SpeedOf(Us, 2), 2.f * Guards);
    UseRules({});
    RefreshHelp(Skirmish);
    TestEqual(TEXT("none left"), SpeedOf(Us, 2), Guards);
    return true;
}

NEARBY_TEST(FNearbyDamageTest, "Damage")
bool FNearbyDamageTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } }, { TEXT("Guards"), { -500, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    Battle->Resolve();
    TestEqual(TEXT("alone"), Lost(Them, 0), 28);
    UseRules({ CommanderHelps(EArmyRuleEffect::DamageDealt, EArmyRuleRole::Guards) });
    RefreshHelp(Skirmish);
    Battle->Resolve();
    TestEqual(TEXT("helped: 42 more"), Lost(Them, 0), 28 + 42);
    return true;
}

// The match starts from where the Groups were arranged, not where they were spawned.
NEARBY_TEST(FNearbyArrangedTest, "AfterArranging")
bool FNearbyArrangedTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Commander"), { 0, 0 } }, { TEXT("Guards"), { 1500, 0 } } }, { { TEXT("Guards"), { 0, 5000 }, 180.f } });
    const float Guards = SpeedOf(Us, 1);
    UseRules({ CommanderHelps(EArmyRuleEffect::Speed) });
    C->GetMatch()->SetSides();
    TestEqual(TEXT("too far"), SpeedOf(Us, 1), Guards);
    StandApart(Us->GetRoster()->GetAnchor(1), Us->GetRoster()->GetAnchor(0), 500.0);
    C->GetMatch()->ResetSight();
    TestEqual(TEXT("moved close before the start"), SpeedOf(Us, 1), 1.5f * Guards);
    return true;
}

// Help that comes on the march lets it see farther: it must also go for what it now sees, not stop and stare.
NEARBY_TEST(FNearbyMarchTest, "AttackMoveWithLongerSight")
bool FNearbyMarchTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Commander"), { -400, 0 } }, { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Guards"), { 900, 0 }, 180.f } });
    GetMutableDefault<UArmyRulesSettings>()->Rules.Sight.SightMetresPerPoint = 3;
    Refit(Skirmish);
    FGroupOrder March;
    March.Kind = EGroupOrder::AttackMove;
    March.Goal = FVector(0, 1500, 98);
    C->GetMatch()->GetCommands()->Issue(1, March);
    FArmySpecialRule Farther = CommanderHelps(EArmyRuleEffect::SightPerPoint);
    Farther.Amount = 300;
    UseRules({ Farther });
    Skirmish.Tick(360);
    TestTrue(TEXT("walked up and struck"), Lost(Them, 0) > 0);
    return true;
}

#endif
