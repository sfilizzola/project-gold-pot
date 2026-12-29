#include "GameFramework/CharacterMovementComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Combat/SkirmishBattleComponent.h"
#include "UI/SkirmishHudState.h"

namespace
{
    const FSkirmishGroupView& FirstView(const ASkirmishController* C, FSkirmishHudState& State)
    {
        State = BuildHudState(*C);
        return State.Groups[0];
    }
}

ORDER_TEST(FHudIdentityTest, "UI.Hud.Identity")
bool FHudIdentityTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,M1,S1"));
    Skirmish.Tick(5);
    ASkirmishController* C = Skirmish.Controller;
    FSkirmishHudState State = BuildHudState(*C);
    for (int32 Group = 0; Group < State.Groups.Num(); ++Group)
    {
        const FArmyUnitType& Unit = C->GetSelection()->GetGroupAnchor(Group)->GetUnit();
        TestEqual(TEXT("name"), State.Groups[Group].Name, Unit.Name);
        TestTrue(TEXT("role and id"), State.Groups[Group].Role == Unit.Role && State.Groups[Group].Unit == Unit.Id);
    }
    const FString Lost = State.Groups[1].Name;
    C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 1000000);
    Skirmish.Tick(2);
    State = BuildHudState(*C);
    TestEqual(TEXT("two live cards"), State.Groups.Num(), 2);
    if (!TestEqual(TEXT("one fallen"), State.Fallen.Num(), 1)) { return false; }
    TestEqual(TEXT("its number"), State.Fallen[0].Number, 1);
    TestEqual(TEXT("its name"), State.Fallen[0].Name, Lost);
    return true;
}

ORDER_TEST(FHudActivityTest, "UI.Hud.Activity")
bool FHudActivityTest::RunTest(const FString&)
{
    {
        // We strike a passive enemy that faces away.
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 } } });
        C->GetMatch()->GetEnemyCommands()->SetPassive(0, true);
        FSkirmishHudState State;
        TestTrue(TEXT("idle shows the order"), FirstView(C, State).Activity == ESkirmishActivity::Order && State.Groups[0].Edge == ESkirmishEdge::None);
        TestEqual(TEXT("idle text"), ActivityText(State.Groups[0]), FString(TEXT("Defend")));
        TestFalse(TEXT("nothing selected"), State.bOrdersShown);
        Battle->Resolve();
        const FSkirmishGroupView& Mine = FirstView(C, State);
        TestTrue(TEXT("fighting from behind"), Mine.Activity == ESkirmishActivity::Fighting && Mine.Edge == ESkirmishEdge::AttackingBehind);
        TestEqual(TEXT("names the enemy"), ActivityText(Mine), FString::Printf(TEXT("Fighting %s \u00B7 Attacking from behind"), *TestUnit(TEXT("Warriors")).Name));
        for (ASkirmishCharacter* Enemy : EnemiesIn(Skirmish)) { Enemy->Destroy(); }
        Skirmish.Tick(96);
        TestTrue(TEXT("reverts"), FirstView(C, State).Activity == ESkirmishActivity::Order && State.Groups[0].Edge == ESkirmishEdge::None);
        C->GetSelection()->GetGroupAnchor(0)->GetCharacterMovement()->Velocity = FVector(-300, 0, 0);
        TestTrue(TEXT("moving"), FirstView(C, State).Activity == ESkirmishActivity::Moving);
    }
    {
        // A passive Group of ours, struck from behind.
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { -130, 0 } } });
        C->GetMatch()->GetCommands()->SetPassive(0, true);
        Battle->Resolve();
        FSkirmishHudState State;
        const FSkirmishGroupView& Mine = FirstView(C, State);
        TestTrue(TEXT("attacked from behind"), Mine.Activity == ESkirmishActivity::UnderAttack && Mine.Edge == ESkirmishEdge::AttackedBehind);
        // Its attacker may be slower than it is.
        GetMutableDefault<UArmyRulesSettings>()->Rules.Combat.SecondsBetweenBlows = FArmyCombatRules().SecondsBetweenBlows;
        Skirmish.bFight = false;
        Skirmish.Tick(96);
        TestTrue(TEXT("still under attack between slow blows"), FirstView(C, State).Activity == ESkirmishActivity::UnderAttack);
    }
    return true;
}

ORDER_TEST(FHudForecastTest, "UI.Hud.ForecastHidden")
bool FHudForecastTest::RunTest(const FString&)
{
    for (const bool bPassive : { false, true })
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } }, { TEXT("Warriors"), { 0, 2000 } } }, { { TEXT("Warriors"), { 130, 0 } } });
        C->GetMatch()->GetEnemyCommands()->SetPassive(0, bPassive);
        ASkirmishCharacter* Enemy = EnemiesIn(Skirmish)[0];
        TestFalse(TEXT("no enemy, no forecast"), BuildForecast(*C, nullptr).IsSet());
        Enemy->SetSeen(false);
        TestFalse(TEXT("unseen"), BuildForecast(*C, Enemy).IsSet());
        Enemy->SetSeen(true);
        const TOptional<FSkirmishForecastView> View = BuildForecast(*C, Enemy);
        if (!TestTrue(TEXT("seen"), View.IsSet())) { return false; }
        TestTrue(TEXT("side"), View->MyBlow.Side == (bPassive ? ESkirmishSide::Behind : ESkirmishSide::Front));
        TestTrue(TEXT("the controlled Group"), View->Mine == TestUnit(TEXT("Warriors")).Name || View->Mine.EndsWith(TestUnit(TEXT("Warriors")).Name));
        int32 Real = 0;
        Battle->OnBlow.AddLambda([&](const FSkirmishBlowReport& Blow) { if (Blow.AttackerSide == 0 && Blow.AttackerGroup == 0) { Real = Blow.Damage; } });
        Battle->Resolve();
        TestEqual(TEXT("same damage as the real blow"), View->Forecast.Deal, Real);
        C->GetSelection()->ToggleCommandGroup(1);
        TestTrue(TEXT("orders shown with a recipient"), BuildHudState(*C).bOrdersShown);
        const TOptional<FSkirmishForecastView> Selected = BuildForecast(*C, Enemy);
        TestTrue(TEXT("the first selected Group"), Selected.IsSet() && FVector::Dist2D(Selected->From, C->GetSelection()->GetGroupAnchor(1)->GetActorLocation()) < 1.0);
        Enemy->Destroy();
        TestFalse(TEXT("dead"), BuildForecast(*C, Enemy).IsSet());
    }
    return true;
}

// A side bonus is judged as the battle judges it: from the middle of each Group, not from the nearest two figures.
ORDER_TEST(FHudForecastSideTest, "UI.Hud.ForecastSide")
bool FHudForecastSideTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 600 }, 180.f } });
    C->GetMatch()->GetEnemyCommands()->SetPassive(0, true);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ASkirmishCharacter* Leader = EnemiesIn(Skirmish)[0];
    ASkirmishCharacter* Wing = Skirmish.World->SpawnActor<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), FVector(130, 0, 98), FRotator(0.f, 180.f, 0.f), Params);
    Wing->SetSide(1);
    Wing->SetGroupId(1);
    Wing->SetSlot(1);
    Become(Wing, TEXT("Warriors"));
    C->GetMatch()->SetEnemySquad({ Leader, Wing });
    C->GetMatch()->GetEnemyCommands()->SetPassive(0, true);
    Leader->SetSeen(true);
    Wing->SetSeen(true);
    const TOptional<FSkirmishForecastView> View = BuildForecast(*C, Leader);
    if (!TestTrue(TEXT("forecast"), View.IsSet())) { return false; }
    TestTrue(TEXT("side of the wide Group, though its near wing faces us"), View->MyBlow.Side == ESkirmishSide::Side);
    int32 Real = 0;
    Battle->OnBlow.AddLambda([&](const FSkirmishBlowReport& Blow) { if (Blow.AttackerSide == 0) { Real = Blow.Damage; } });
    Battle->Resolve();
    TestEqual(TEXT("and the damage the battle does"), View->Forecast.Deal, Real);

    // Walking away from an enemy is not a weakness in a fight you would start: attacking turns you to face it.
    C->GetSelection()->GetGroupAnchor(0)->GetCharacterMovement()->Velocity = FVector(-300, 0, 0);
    const TOptional<FSkirmishForecastView> Walking = BuildForecast(*C, Leader);
    TestTrue(TEXT("no flank on you"), Walking.IsSet() && Walking->TheirBlow.Side == ESkirmishSide::Front);
    return true;
}

#endif
