#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Combat/SkirmishBattleComponent.h"

ORDER_TEST(FBattleRecordTest, "Combat.BattleRecord")
bool FBattleRecordTest::RunTest(const FString&)
{
    {
        // The enemy faces away and is passive: a rear attack that stays one.
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 } } });
        C->GetMatch()->GetEnemyCommands()->SetPassive(0, true);
        Battle->Resolve();
        const FSkirmishBattleRecord Mine = Battle->GetRecord(0, 0), Theirs = Battle->GetRecord(1, 0);
        TestEqual(TEXT("struck their Group"), Mine.DealtTo, 0);
        TestTrue(TEXT("dealt from behind"), Mine.Dealt.Side == ESkirmishSide::Behind);
        TestTrue(TEXT("taken from behind"), Theirs.Taken.Side == ESkirmishSide::Behind);
        TestTrue(TEXT("stamped"), Mine.DealtAt >= 0.0 && Theirs.TakenAt >= 0.0);
        TestTrue(TEXT("a Group that struck nothing"), Theirs.DealtAt < 0.0 && Mine.TakenAt < 0.0);
        Battle->Reset();
        TestTrue(TEXT("reset clears"), Battle->GetRecord(0, 0).DealtAt < 0.0 && Battle->GetRecord(1, 0).TakenAt < 0.0);
        TestTrue(TEXT("unknown Group"), Battle->GetRecord(0, 7).DealtTo == INDEX_NONE);
    }
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } }, { TEXT("Warriors"), { 260, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
        C->GetMatch()->GetEnemyCommands()->SetPassive(0, true);
        Battle->Resolve();
        TestTrue(TEXT("the worst side is kept"), Battle->GetRecord(1, 0).Taken.Side == ESkirmishSide::Behind);
    }
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 600, 0 } } });
        USkirmishRosterComponent* Roster = C->GetMatch()->GetEnemyCommands()->GetRoster();
        int32 Wipes = 0, Standing = 0;
        Roster->OnWiped.AddLambda([&](int32 Group) { ++Wipes; Standing = Roster->GetMembers(Group).Num(); });
        Roster->DamageGroup(0, 100000);
        Roster->DamageGroup(0, 100000);
        TestEqual(TEXT("one wipe"), Wipes, 1);
        TestTrue(TEXT("told while the figures still stand"), Standing > 0);
    }
    return true;
}

#endif
