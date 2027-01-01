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
        TestEqual(TEXT("idle text"), ActivityText(State.Groups[0]), FString(TEXT("In hand")));
        TestTrue(TEXT("nothing selected: the Controlled group takes orders"), State.bOrdersShown);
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

// With nobody selected the order bar is the Controlled group's.
ORDER_TEST(FHudOrderBarTest, "UI.Hud.OrderBar")
bool FHudOrderBarTest::RunTest(const FString&)
{
    // The order buttons marked so, hold fire aside.
    const auto Marked = [](const FSkirmishHudState& State, bool FSkirmishOrderView::* Mark)
    {
        TArray<int32> Out;
        for (int32 i = 0; i < Order_HoldFire; ++i) { if (State.Orders[i].*Mark) { Out.Add(i); } }
        return Out;
    };
    const TArray<int32> None, Attack{ Order_AttackMove };
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
        Skirmish.bFight = false;
        ASkirmishController* C = Skirmish.Controller;
        USkirmishOrderInputComponent& Input = *C->GetOrderInput();
        UGroupCommandComponent& Commands = *C->GetMatch()->GetCommands();
        FSkirmishHudState State = BuildHudState(*C);
        TestTrue(TEXT("shown with nobody selected"), State.bOrdersShown);
        TestTrue(TEXT("in hand: none lit"), Marked(State, &FSkirmishOrderView::bCurrent) == None);
        TestFalse(TEXT("the Commander follows nobody"), State.Orders[Order_Follow].bAvailable);
        TestFalse(TEXT("already in hand: no X"), State.Orders[Order_Stop].bAvailable);
        TestTrue(TEXT("the others can be given"), State.Orders[Order_Charge].bAvailable && State.Orders[Order_AttackMove].bAvailable
            && State.Orders[Order_Scout].bAvailable && State.Orders[Order_Move].bAvailable);
        TestTrue(TEXT("only the Controlled group is in hand"), State.Groups[0].bInHand && !State.Groups[1].bInHand);
        TestEqual(TEXT("and says so"), ActivityText(State.Groups[0]), FString(TEXT("In hand")));

        const TPair<EOrderVerb, int32> Verbs[] = { { EOrderVerb::AttackMove, Order_AttackMove }, { EOrderVerb::Move, Order_Move }, { EOrderVerb::Scout, Order_Scout } };
        for (const TPair<EOrderVerb, int32>& Verb : Verbs)
        {
            Input.ArmOrder(EKeys::T, Verb.Key);   // another verb switches
            TestTrue(TEXT("armed lights its button alone"), Marked(BuildHudState(*C), &FSkirmishOrderView::bArmed) == TArray<int32>{ Verb.Value });
        }
        Input.Disarm();
        TestTrue(TEXT("disarmed"), Marked(BuildHudState(*C), &FSkirmishOrderView::bArmed) == None);

        // Attack where it stands.
        Commands.Issue(0, FGroupOrder{ EGroupOrder::Attack, C->GetSelection()->GetGroupAnchor(0)->GetActorLocation() });
        Skirmish.Tick(2);
        State = BuildHudState(*C);
        TestTrue(TEXT("Attack lights E"), Marked(State, &FSkirmishOrderView::bCurrent) == Attack);
        TestTrue(TEXT("X takes it back"), State.Orders[Order_Stop].bAvailable);
        TestFalse(TEXT("no longer in hand"), State.Groups[0].bInHand);
        TestEqual(TEXT("it says Attack"), ActivityText(State.Groups[0]), FString(TEXT("Attack")));
        TestEqual(TEXT("with the attack icon"), FString(OrderIconName(State.Groups[0].Order)), FString(TEXT("T_Order_Attack")));

        // WASD pauses it; the order is still the Group's.
        Commands.NotifyControlledMove(Skirmish.World->GetTimeSeconds());
        State = BuildHudState(*C);
        TestTrue(TEXT("paused"), State.Groups[0].bInHand);
        TestTrue(TEXT("still lit, and X still works"), Marked(State, &FSkirmishOrderView::bCurrent) == Attack && State.Orders[Order_Stop].bAvailable);
        Input.StopSelected();
        State = BuildHudState(*C);
        TestTrue(TEXT("X: nothing lit"), Marked(State, &FSkirmishOrderView::bCurrent) == None && !State.Orders[Order_Stop].bAvailable);

        // Bound for a place, the Controlled group has its Command line and marker like any other.
        const FVector Goal = At(C, 0) + FVector(1500.f, 0.f, 0.f);
        const TPair<EGroupOrder, int32> Places[] = { { EGroupOrder::Move, Order_Move }, { EGroupOrder::AttackMove, Order_AttackMove } };
        for (const TPair<EGroupOrder, int32>& Place : Places)
        {
            FGroupOrder Order;
            Order.Kind = Place.Key;
            Order.Goal = Goal;
            Commands.Issue(0, Order);
            Skirmish.Tick(1);
            State = BuildHudState(*C);
            const FSkirmishGroupView& Mine = State.Groups[0];
            TestTrue(TEXT("its marker"), Mine.bActive && Mine.Destination.IsSet() && Mine.Destination->Equals(Goal, 1.0));
            TestTrue(TEXT("its Command line"), Mine.Route.Num() >= 2 && FVector::Dist2D(Mine.Route.Last(), Goal) < 1.0);
            TestTrue(TEXT("lit"), Marked(State, &FSkirmishOrderView::bCurrent) == TArray<int32>{ Place.Value });
        }

        C->GetSelection()->ToggleCommandGroup(1);
        State = BuildHudState(*C);
        TestTrue(TEXT("a recipient can follow and stop"), State.Orders[Order_Follow].bAvailable && State.Orders[Order_Stop].bAvailable);
        C->GetSelection()->ClearRecipients();
        C->GetSelection()->SelectGroup(1);
        TestTrue(TEXT("a Controlled group that is not the Commander's can follow"), BuildHudState(*C).Orders[Order_Follow].bAvailable);
    }
    FSkirmishTestWorld Placing(true);
    if (!TestTrue(TEXT("arranging opens"), OpenArranging(Placing, TEXT("M1")))) { return false; }
    TestFalse(TEXT("arranging needs recipients"), BuildHudState(*Placing.Controller).bOrdersShown);
    Placing.Controller->GetSelection()->ToggleCommandGroup(1);
    TestTrue(TEXT("and has orders for them"), BuildHudState(*Placing.Controller).bOrdersShown);
    return true;
}

// The line above the buttons says who the next order is for, or how to place the one that waits.
ORDER_TEST(FHudOrderTitleTest, "UI.Hud.OrderTitle")
bool FHudOrderTitleTest::RunTest(const FString&)
{
    const auto Lit = [](const FSkirmishHudState& State, bool FSkirmishOrderView::* Mark)
    {
        TArray<int32> Out;
        for (int32 i = 0; i < Order_HoldFire; ++i) { if (State.Orders[i].*Mark) { Out.Add(i); } }
        return Out;
    };
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,S1,M1")))) { return false; }
        Skirmish.bFight = false;
        ASkirmishController* C = Skirmish.Controller;
        USkirmishOrderInputComponent& Input = *C->GetOrderInput();
        UGroupCommandComponent& Commands = *C->GetMatch()->GetCommands();
        const auto Title = [C]() { return BuildHudState(*C).OrderBarTitle; };
        const auto Is = [C](ESkirmishOrderBarState Want) { return BuildHudState(*C).OrderBarState == Want; };
        const FString Commander = BuildHudState(*C).Groups[0].Name;
        const FString First = BuildHudState(*C).Groups[1].Name;

        TestTrue(TEXT("nobody selected: controlled"), Is(ESkirmishOrderBarState::Controlled));
        TestEqual(TEXT("your group by name"), Title(), FString::Printf(TEXT("ORDERS FOR: YOUR GROUP (%s)"), *Commander));
        C->GetSelection()->ToggleCommandGroup(1);
        TestTrue(TEXT("one selected"), Is(ESkirmishOrderBarState::Selected));
        TestEqual(TEXT("number and name"), Title(), TEXT("ORDERS FOR: 1 ") + First);
        C->GetSelection()->ToggleCommandGroup(2);
        TestEqual(TEXT("several by number"), Title(), FString(TEXT("ORDERS FOR: 1, 2")));
        C->GetSelection()->SelectAllForCommand();
        TestEqual(TEXT("all of them"), Title(), FString(TEXT("ORDERS FOR: ALL GROUPS")));

        const struct { EOrderVerb Verb; FKey Key; int32 Order; const TCHAR* Word; const TCHAR* Letter; } Waiting[] = {
            { EOrderVerb::Move, EKeys::T, Order_Move, TEXT("MOVE"), TEXT("T") },
            { EOrderVerb::AttackMove, EKeys::E, Order_AttackMove, TEXT("ATTACK-MOVE"), TEXT("E") },
            { EOrderVerb::Scout, EKeys::V, Order_Scout, TEXT("SCOUT"), TEXT("V") } };
        for (const bool bSelected : { false, true })
        {
            C->GetSelection()->ClearRecipients();
            if (bSelected) { C->GetSelection()->ToggleCommandGroup(1); }
            const FString Who = bSelected ? TEXT("1 ") + First : FString(TEXT("YOUR GROUP"));
            for (const auto& Each : Waiting)
            {
                Input.ArmOrder(Each.Key, Each.Verb);
                const FSkirmishHudState State = BuildHudState(*C);
                TestTrue(TEXT("waiting"), State.OrderBarState == ESkirmishOrderBarState::Waiting);
                TestEqual(TEXT("how to place it"), State.OrderBarTitle, FString::Printf(
                    TEXT("%s %s:  %s or left click = place   hold = turn   right click = cancel"), Each.Word, *Who, Each.Letter));
                TestTrue(TEXT("its button alone waits"), Lit(State, &FSkirmishOrderView::bArmed) == TArray<int32>{ Each.Order });
            }
            Input.Disarm();
        }

        const struct { EGroupOrder Kind; TArray<int32> Lit; } Buttons[] = {
            { EGroupOrder::Defend, {} }, { EGroupOrder::Move, { Order_Move } }, { EGroupOrder::AttackMove, { Order_AttackMove } },
            { EGroupOrder::Attack, { Order_AttackMove } }, { EGroupOrder::Charge, { Order_Charge } },
            { EGroupOrder::Scout, { Order_Scout } }, { EGroupOrder::Follow, { Order_Follow } } };
        for (const auto& Button : Buttons)
        {
            FGroupOrder Order;
            Order.Kind = Button.Kind;
            Order.Goal = At(C, 1) + FVector(1500.0, 0.0, 0.0);
            Order.Leader = 0;
            TestTrue(TEXT("given"), Commands.Issue(1, Order));
            TestTrue(FString(TEXT("lit for ")) + GroupOrderName(Button.Kind), Lit(BuildHudState(*C), &FSkirmishOrderView::bCurrent) == Button.Lit);
        }
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(3000.0, 0.0));
        FGroupOrder Target;
        Target.Kind = EGroupOrder::AttackTarget;
        Target.Target = Enemy;
        TestTrue(TEXT("given"), Commands.Issue(1, Target));
        TestTrue(TEXT("lit for one enemy"), Lit(BuildHudState(*C), &FSkirmishOrderView::bCurrent) == TArray<int32>{ Order_AttackMove });
    }
    // With one Group to select, it is named: not "all of them".
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ToggleCommandGroup(1);
    const FSkirmishHudState State = BuildHudState(*C);
    TestEqual(TEXT("the only one"), State.OrderBarTitle, TEXT("ORDERS FOR: 1 ") + State.Groups[1].Name);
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


ORDER_TEST(FOrderMarksTest, "UI.Hud.OrderMarks")
bool FOrderMarksTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->OrderMoveTo(FVector(1800.f, 0.f, 0.f));
    const auto Group1 = [&]() { return *BuildHudState(*C).Groups.FindByPredicate([](const FSkirmishGroupView& G) { return G.Number == 1; }); };
    TestEqual(TEXT("full"), Group1().LineAlpha, 1.f);
    TestEqual(TEXT("two flags"), BuildHudState(*C).Flags.Num(), 2);
    TestTrue(TEXT("no plate for a place"), !NeedsDestinationPlate(Group1()));
    Skirmish.Tick(195);   // 3.25 s
    TestEqual(TEXT("half faded"), Group1().LineAlpha, 0.5f, 0.05f);
    Skirmish.Tick(30);
    TestEqual(TEXT("gone"), Group1().LineAlpha, 0.f);
    TestEqual(TEXT("flags stay"), BuildHudState(*C).Flags.Num(), 2);
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->OrderMoveTo(FVector(1800.f, 0.f, 0.f));
    TestEqual(TEXT("the same order again shows it again"), Group1().LineAlpha, 1.f);
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->PreviewPlacement(FVector(1000.f, 900.f, 0.f), 0.f);
    TestEqual(TEXT("the preview's flags replace them"), BuildHudState(*C).Flags.Num(), 2);
    return true;
}
#endif
