#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Map/GeneratedMap.h"
#include "Engine/TargetPoint.h"

#define BATTLE_TEST(Class, Name) ORDER_TEST(Class, "Combat.Battle." Name)

BATTLE_TEST(FBattleEqualTest, "EqualWarriorsFallTogether")
bool FBattleEqualTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    for (int32 i = 0; i < 29; ++i) { Battle->Resolve(); }
    TestEqual(TEXT("ours after 29"), Us->GetRoster()->GetHealth(0), 28);
    TestEqual(TEXT("theirs after 29"), Them->GetRoster()->GetHealth(0), 28);
    Battle->Resolve();
    TestEqual(TEXT("ours after 30"), Us->GetRoster()->GetHealth(0), 0);
    TestEqual(TEXT("theirs after 30"), Them->GetRoster()->GetHealth(0), 0);
    TestTrue(TEXT("both fell"), C->GetSelection()->GetGroupAnchor(0) == nullptr && EnemiesIn(Skirmish).IsEmpty());
    return true;
}

BATTLE_TEST(FBattleClockTest, "OneBlowASecond")
bool FBattleClockTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    Skirmish.Tick(5 * 60 + 30);
    TestEqual(TEXT("one at once, then five in five and a half seconds"), Lost(Them, 0), 6 * 28);
    return true;
}

BATTLE_TEST(FBattleSpecialRulesTest, "SpecialRulesChangeTheBlows")
bool FBattleSpecialRulesTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Guards"), { 130, 0 }, 180.f } });
    GetMutableDefault<UArmyRulesSettings>()->Rules.SpecialRules = FArmyRules().SpecialRules;
    TArray<int32> Told;
    Battle->OnBlow.AddLambda([&Told](const FSkirmishBlowReport& Report) { Told.Add(Report.Damage); });
    Battle->Resolve();
    TestEqual(TEXT("warriors on guards, not 20"), Lost(Them, 0), 23);
    TestEqual(TEXT("guards on warriors, not 21"), Lost(Us, 0), 18);
    TestTrue(TEXT("and it is told so"), Told.Contains(23) && Told.Contains(18));
    return true;
}

BATTLE_TEST(FBattleRearTest, "BehindAndSideDoMore")
bool FBattleRearTest::RunTest(const FString&)
{
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } },
            { { TEXT("Warriors"), { 130, 0 }, 180.f }, { TEXT("Warriors"), { -130, 0 } } });
        Battle->Resolve();
        TestEqual(TEXT("front and rear"), Lost(Us, 0), 28 + 36);
        TestEqual(TEXT("strikes the one in front"), Lost(Them, 0), 28);
        TestEqual(TEXT("not the one behind"), Lost(Them, 1), 0);
    }
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } },
            { { TEXT("Warriors"), { 130, 0 }, 180.f }, { TEXT("Warriors"), { 0, 130 }, -90.f } });
        Battle->Resolve();
        TestEqual(TEXT("front and side"), Lost(Us, 0), 28 + 35);
    }
    return true;
}

BATTLE_TEST(FBattleMovingTest, "MovingStrikesNothing")
bool FBattleMovingTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    C->GetSelection()->GetGroupAnchor(0)->GetCharacterMovement()->Velocity = FVector(-300, 0, 0);
    Battle->Resolve();
    TestEqual(TEXT("walking away, it strikes nothing"), Lost(Them, 0), 0);
    TestEqual(TEXT("and shows its back"), Lost(Us, 0), 36);
    return true;
}

BATTLE_TEST(FBattleReachedTest, "ReachedArchersFightThenShootAgain")
bool FBattleReachedTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Archers"), { 0, 0 } } },
        { { TEXT("Warriors"), { 1000, 0 }, 180.f }, { TEXT("Warriors"), { 2500, 2500 }, 180.f } });
    Battle->Resolve();
    TestEqual(TEXT("shoots"), Lost(Them, 0), 28);
    ASkirmishCharacter* Reacher = Them->GetRoster()->GetAnchor(1);
    Reacher->SetActorLocation(FVector(-130, 0, Reacher->GetActorLocation().Z));
    Battle->Resolve();
    TestEqual(TEXT("fights the one that reached it, hand to hand"), Lost(Them, 1), 7);
    TestEqual(TEXT("and leaves the first"), Lost(Them, 0), 28);
    Reacher->SetActorLocation(FVector(2500, 2500, Reacher->GetActorLocation().Z));
    Battle->Resolve();
    TestEqual(TEXT("then shoots it again"), Lost(Them, 0), 56);
    TestEqual(TEXT("whom it struck last"), Battle->GetTarget(0, 0), 0);
    return true;
}

BATTLE_TEST(FBattleCoverTest, "WallsStopShotsPinesCutThem")
bool FBattleCoverTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Archers"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    AActor* Wall = SpawnWall(Skirmish.World, FVector(500, 0, 150), FVector(1, 3, 3));
    Battle->Resolve();
    TestEqual(TEXT("a wall blocks"), Lost(Them, 0), 0);
    Wall->Destroy();
    AActor* Pine = Skirmish.World->SpawnActor<ATargetPoint>(FVector(500, 0, 0), FRotator::ZeroRotator);
    Pine->Tags.Add(TEXT("SkirmishPine"));
    Battle->Resolve();
    TestEqual(TEXT("through a pine"), Lost(Them, 0), 21);
    Pine->SetActorLocation(FVector(1150, 0, 0));
    Battle->Resolve();
    TestEqual(TEXT("beside a pine"), Lost(Them, 0), 42);
    Pine->SetActorLocation(FVector(500, 800, 0));
    Battle->Resolve();
    TestEqual(TEXT("clear"), Lost(Them, 0), 70);
    return true;
}

BATTLE_TEST(FBattleCornerTest, "AnyFigureWithAClearLineShoots")
bool FBattleCornerTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Archers"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    // A second figure of the same Group, farther off and clear of the wall.
    ASkirmishCharacter* First = Us->GetRoster()->GetAnchor(0);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ASkirmishCharacter* Second = Skirmish.World->SpawnActor<ASkirmishCharacter>(FVector(0, 600, 98), FRotator::ZeroRotator, Params);
    Second->SetGroupId(First->GetGroupId());
    Become(Second, TEXT("Archers"));
    Skirmish.Controller->GetSelection()->SetSquad({ First, Second });
    SpawnWall(Skirmish.World, FVector(100, 0, 150), FVector(0.2, 2, 3));
    Battle->Resolve();
    TestEqual(TEXT("shoots"), Lost(Them, 0), 28);
    return true;
}

BATTLE_TEST(FBattlePickTest, "OrderedEnemyWhenInReach")
bool FBattlePickTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } },
        { { TEXT("Warriors"), { 130, 0 }, 180.f }, { TEXT("Warriors"), { 0, 130 }, -90.f }, { TEXT("Warriors"), { 2000, 0 }, 180.f } });
    const auto Attack = [C, Them](int32 Group)
    {
        FGroupOrder Order;
        Order.Kind = EGroupOrder::AttackTarget;
        Order.Target = Them->GetRoster()->GetAnchor(Group);
        return C->GetMatch()->GetCommands()->Issue(0, Order);
    };
    TestTrue(TEXT("ordered"), Attack(1));
    Battle->Resolve();
    TestEqual(TEXT("the ordered one"), Lost(Them, 1), 28);
    TestEqual(TEXT("not the nearer to its front"), Lost(Them, 0), 0);
    Attack(2);
    Battle->Resolve();
    TestEqual(TEXT("others while the ordered one is out of reach"), Lost(Them, 0) + Lost(Them, 1), 56);
    return true;
}

BATTLE_TEST(FBattleHoldTest, "HoldFireStillFightsInContact")
bool FBattleHoldTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Archers"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    C->GetMatch()->GetCommands()->SetHoldFire(0, true);
    Battle->Resolve();
    TestEqual(TEXT("shoots nothing"), Lost(Them, 0), 0);
    Them->GetRoster()->GetAnchor(0)->SetActorLocation(FVector(130, 0, Them->GetRoster()->GetAnchor(0)->GetActorLocation().Z));
    Battle->Resolve();
    TestEqual(TEXT("fights in contact"), Lost(Them, 0), 7);
    return true;
}

BATTLE_TEST(FBattleFollowerTest, "ReachedFollowerStopsThenRejoins")
bool FBattleFollowerTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { -1000, 1000 } }, { TEXT("Commander"), { 0, 0 } }, { TEXT("Warriors"), { -300, 0 } } },
        { { TEXT("Guards"), { -430, 0 } } });
    UGroupCommandComponent* Orders = C->GetMatch()->GetCommands();
    FGroupOrder Follow;
    Follow.Kind = EGroupOrder::Follow;
    Follow.Leader = 1;
    TestTrue(TEXT("follows"), Orders->Issue(2, Follow));
    ASkirmishCharacter* Follower = Orders->GetRoster()->GetAnchor(2);
    ASkirmishCharacter* Leader = Orders->GetRoster()->GetAnchor(1);
    Leader->SetActorLocation(FVector(2000, 0, Leader->GetActorLocation().Z));
    const FVector Stood = Follower->GetActorLocation();
    Skirmish.Tick(90);
    TestTrue(TEXT("stops to fight"), FVector::Dist2D(Stood, Follower->GetActorLocation()) < 100.0);
    TestTrue(TEXT("and strikes"), Lost(Them, 0) > 0);
    for (ASkirmishCharacter* Enemy : EnemiesIn(Skirmish)) { Enemy->Destroy(); }
    Skirmish.Tick(180);
    TestTrue(TEXT("then catches up"), FVector::Dist2D(Stood, Follower->GetActorLocation()) > 500.0);
    return true;
}

BATTLE_TEST(FBattleMoveOnTest, "OnMoveItKeepsGoing")
bool FBattleMoveOnTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { -1000, 1000 } }, { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Guards"), { 0, 150 } } });
    FGroupOrder Move;
    Move.Kind = EGroupOrder::Move;
    Move.Goal = FVector(1500, 0, 98);
    TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, Move));
    Skirmish.Tick(90);
    TestTrue(TEXT("walked on"), C->GetMatch()->GetCommands()->GetRoster()->GetAnchor(1)->GetActorLocation().X > 400.0);
    return true;
}

namespace
{
    // Turns the view so that the crosshair is on At.
    void Face(FSkirmishTestWorld& Skirmish, const FVector& Where)
    {
        ASkirmishController* C = Skirmish.Controller;
        for (int32 i = 0; i < 20; ++i)
        {
            FVector Eye; FRotator Look;
            C->GetPlayerViewPoint(Eye, Look);
            C->SetControlRotation((Where - Eye).Rotation());
            Skirmish.Tick(1);
            if (C->PlayerCameraManager) { C->PlayerCameraManager->UpdateCamera(1.f / 60.f); }
        }
    }
}

BATTLE_TEST(FBattleLeftPickTest, "LeftGroupDefendsWhereItIs")
bool FBattleLeftPickTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } }, { TEXT("Warriors"), { -600, 600 } } },
        { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    C->GetMatch()->GetCommands()->SetHoldFire(0, true);
    Face(Skirmish, Them->GetRoster()->GetAnchor(0)->GetActorLocation());
    C->GetOrderInput()->SelectPressed();
    C->GetOrderInput()->SelectReleased();
    C->GetSelection()->SelectSlot(1);
    TestEqual(TEXT("control moved"), C->GetSelection()->GetActiveGroup(), 1);
    TestTrue(TEXT("left where it was, not sent at the enemy"), Us->GetOrder(0).Kind == EGroupOrder::Defend && !Us->HasExplicitOrder(0));
    return true;
}

BATTLE_TEST(FBattleClickTest, "OnlyTheOrderButtonAttacks")
bool FBattleClickTest::RunTest(const FString&)
{
    // Hold fire, so that neither side moves or dies while the view turns.
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
        Face(Skirmish, Them->GetRoster()->GetAnchor(0)->GetActorLocation());
        C->GetOrderInput()->SelectPressed();
        C->GetOrderInput()->SelectReleased();
        TestTrue(TEXT("left click in the action view does nothing"), C->GetNotices()->GetNotice().IsEmpty()
            && C->GetMatch()->GetCommands()->IsControlledInHand() && Us->GetOrder(0).Kind == EGroupOrder::Defend);
    }
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
        Face(Skirmish, Them->GetRoster()->GetAnchor(0)->GetActorLocation());
        C->GetOrderInput()->PressOrder(EKeys::RightMouseButton, EOrderVerb::Smart);
        C->GetOrderInput()->ReleaseOrder(EKeys::RightMouseButton);
        TestTrue(TEXT("order button with nobody selected"), Us->GetOrder(0).Kind == EGroupOrder::AttackTarget);
    }
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
        Face(Skirmish, Them->GetRoster()->GetAnchor(0)->GetActorLocation());
        C->GetOrderInput()->PressOrder(EKeys::Gamepad_RightTrigger, EOrderVerb::Smart);
        C->GetOrderInput()->ReleaseOrder(EKeys::Gamepad_RightTrigger);
        TestTrue(TEXT("trigger with nobody selected"), Us->GetOrder(0).Kind == EGroupOrder::AttackTarget);
    }
    return true;
}

BATTLE_TEST(FBattleCaughtOrderTest, "CaughtGroupDoesNotMarchOut")
bool FBattleCaughtOrderTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { -1000, 1000 } }, { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Guards"), { 130, 0 }, 180.f } });
    Skirmish.Tick(30);
    FGroupOrder March;
    March.Kind = EGroupOrder::AttackMove;
    March.Goal = FVector(-2000, 0, 98);
    TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, March));
    const FVector Stood = Us->GetRoster()->GetAnchor(1)->GetActorLocation();
    Skirmish.Tick(90);
    TestTrue(TEXT("stays to fight"), FVector::Dist2D(Stood, Us->GetRoster()->GetAnchor(1)->GetActorLocation()) < 60.0);
    for (ASkirmishCharacter* Enemy : EnemiesIn(Skirmish)) { Enemy->Destroy(); }
    Skirmish.Tick(120);
    TestTrue(TEXT("then marches"), Us->GetRoster()->GetAnchor(1) && Us->GetRoster()->GetAnchor(1)->GetActorLocation().X < -300.0);
    return true;
}

BATTLE_TEST(FBattleChargeTest, "HigherMeleeWalksInToStrike")
bool FBattleChargeTest::RunTest(const FString&)
{
    // The Dwarf Commander can throw from 10 m, but strikes harder by hand.
    BATTLE_SETUP({ { TEXT("Warriors"), { -1000, 1000 } }, { TEXT("Commander"), { 0, 0 } } }, { { TEXT("Guards"), { 900, 0 }, 180.f } });
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    Us->GetRoster()->GetAnchor(1)->ApplyUnit(*Rules.FindCommander(ESkirmishArmy::Dwarves), Rules);
    C->GetSelection()->SelectSlot(0);
    C->GetMatch()->GetEnemyCommands()->SetHoldFire(0, true);   // or the Guards come to us
    TestEqual(TEXT("the Commander is left to take orders"), C->GetSelection()->GetActiveGroup(), 0);
    FGroupOrder Attack;
    Attack.Kind = EGroupOrder::AttackTarget;
    Attack.Target = Them->GetRoster()->GetAnchor(0);
    TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, Attack));
    Skirmish.Tick(240);
    TestTrue(TEXT("walked in"), Us->GetRoster()->GetAnchor(1) && Us->GetRoster()->GetAnchor(1)->GetActorLocation().X > 600.0);
    return true;
}

BATTLE_TEST(FBattleForestTreeGatherTest, "ForestTreesCountForCover")
bool FBattleForestTreeGatherTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = Skirmish.World->SpawnActor<AGeneratedMap>();
    if (!TestNotNull(TEXT("map"), Map)) { return false; }

    FMapPlan Plan;
    Plan.SizeCm = 2000.f;
    Plan.HeightCellCm = 200.f;
    Plan.FlagCellCm = 100.f;
    Plan.Heights.SetNumZeroed(Plan.HeightSide() * Plan.HeightSide());
    Plan.Flags.SetNumZeroed(Plan.FlagSide() * Plan.FlagSide());
    Plan.Objects.Add({ EMapObjectKind::ForestTree, FVector2D(500, 0), 0.f, FVector(300, 300, 700) });
    Plan.Objects.Add({ EMapObjectKind::FallenLog, FVector2D(200, 0), 0.f, FVector(350, 60, 60) });
    Map->Build(Plan, FMapRules());

    const TArray<FSkirmishPine> Pines = SkirmishGatherPines(Skirmish.World);
    if (!TestEqual(TEXT("only ForestTree gathered"), Pines.Num(), 1)) { return false; }
    TestTrue(TEXT("position matches"), Pines[0].At.Equals(FVector2D(500, 0), 0.1));
    TestTrue(TEXT("radius matches"), FMath::IsNearlyEqual(Pines[0].RadiusCm, 150.0, 0.1));
    return true;
}

#endif
