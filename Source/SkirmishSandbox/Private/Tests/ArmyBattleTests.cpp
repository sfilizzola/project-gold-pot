#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "ArmyBattleComponent.h"
#include "Engine/TargetPoint.h"

#define BATTLE_TEST(Class, Name) ORDER_TEST(Class, "Battle." Name)

namespace
{
    struct FStand
    {
        const TCHAR* Unit;
        FVector2D At;
        float Yaw = 0.f;
    };

    // Clears the field and stands one figure per Group on it, so that a blow can be read off each Group's health.
    bool Field(FSandboxTestWorld& Sandbox, TConstArrayView<FStand> Ours, TConstArrayView<FStand> Theirs)
    {
        if (!Sandbox.IsReady()) { return false; }
        for (TActorIterator<ASandboxDummy> It(Sandbox.World); It; ++It) { It->Destroy(); }
        int32 NextGroup = 0;
        const auto Spawn = [&](const FStand& Stand, int32 Side)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const FTransform Spot(FRotator(0.f, Stand.Yaw, 0.f), FVector(Stand.At.X, Stand.At.Y, 98.f));
            ASandboxDummy* Dummy = Sandbox.World->SpawnActor<ASandboxDummy>(ASandboxDummy::StaticClass(), Spot, Params);
            Dummy->SetSide(Side);
            Dummy->SetGroupId(NextGroup);
            Dummy->SetSlot(NextGroup++);
            Become(Dummy, Stand.Unit);
            return Dummy;
        };
        TArray<ASandboxDummy*> Player, Enemy;
        for (const FStand& Stand : Ours) { Player.Add(Spawn(Stand, 0)); }
        for (const FStand& Stand : Theirs) { Enemy.Add(Spawn(Stand, 1)); }
        Sandbox.Controller->SetSquad(Player);
        Sandbox.Controller->SetEnemySquad(Enemy);
        return true;
    }

    int32 Lost(const UGroupCommandComponent* Commands, int32 Group) { return Commands->GetMaxHealth(Group) - Commands->GetHealth(Group); }
}

#define BATTLE_SETUP(...) \
    FSandboxTestWorld Sandbox; \
    if (!TestTrue(TEXT("field"), Field(Sandbox, __VA_ARGS__))) { return false; } \
    ASandboxController* C = Sandbox.Controller; \
    UArmyBattleComponent* Battle = C->GetBattle(); \
    const UGroupCommandComponent* Us = C->GetCommands(); \
    const UGroupCommandComponent* Them = C->GetEnemyCommands(); \
    (void)Us; (void)Them; (void)Battle

BATTLE_TEST(FBattleEqualTest, "EqualWarriorsFallTogether")
bool FBattleEqualTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    for (int32 i = 0; i < 29; ++i) { Battle->Resolve(); }
    TestEqual(TEXT("ours after 29"), Us->GetHealth(0), 28);
    TestEqual(TEXT("theirs after 29"), Them->GetHealth(0), 28);
    Battle->Resolve();
    TestEqual(TEXT("ours after 30"), Us->GetHealth(0), 0);
    TestEqual(TEXT("theirs after 30"), Them->GetHealth(0), 0);
    TestTrue(TEXT("both fell"), C->GetGroupAnchor(0) == nullptr && EnemiesIn(Sandbox).IsEmpty());
    return true;
}

BATTLE_TEST(FBattleClockTest, "OneBlowASecond")
bool FBattleClockTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 130, 0 }, 180.f } });
    Sandbox.Tick(5 * 60 + 30);
    TestEqual(TEXT("five blows in five and a half seconds"), Lost(Them, 0), 5 * 28);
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
    C->GetGroupAnchor(0)->GetCharacterMovement()->Velocity = FVector(-300, 0, 0);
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
    ASandboxDummy* Reacher = Them->GetAnchor(1);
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
    AActor* Wall = SpawnWall(Sandbox.World, FVector(500, 0, 150), FVector(1, 3, 3));
    Battle->Resolve();
    TestEqual(TEXT("a wall blocks"), Lost(Them, 0), 0);
    Wall->Destroy();
    AActor* Pine = Sandbox.World->SpawnActor<ATargetPoint>(FVector(500, 0, 0), FRotator::ZeroRotator);
    Pine->Tags.Add(TEXT("SandboxPine"));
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
    ASandboxDummy* First = Us->GetAnchor(0);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ASandboxDummy* Second = Sandbox.World->SpawnActor<ASandboxDummy>(FVector(0, 600, 98), FRotator::ZeroRotator, Params);
    Second->SetGroupId(First->GetGroupId());
    Become(Second, TEXT("Archers"));
    Sandbox.Controller->SetSquad({ First, Second });
    SpawnWall(Sandbox.World, FVector(100, 0, 150), FVector(0.2, 2, 3));
    Battle->Resolve();
    TestEqual(TEXT("shoots"), Lost(Them, 0), 28);
    return true;
}

BATTLE_TEST(FBattlePickTest, "PickedEnemyWhenInReach")
bool FBattlePickTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } },
        { { TEXT("Warriors"), { 130, 0 }, 180.f }, { TEXT("Warriors"), { 0, 130 }, -90.f }, { TEXT("Warriors"), { 2000, 0 }, 180.f } });
    TestTrue(TEXT("picked"), C->PickEnemy(Them->GetAnchor(1)));
    Battle->Resolve();
    TestEqual(TEXT("the pick"), Lost(Them, 1), 28);
    TestEqual(TEXT("not the nearer to its front"), Lost(Them, 0), 0);
    C->PickEnemy(Them->GetAnchor(2));
    Battle->Resolve();
    TestEqual(TEXT("others while the pick is out of reach"), Lost(Them, 0) + Lost(Them, 1), 56);
    return true;
}

BATTLE_TEST(FBattleHoldTest, "HoldFireStillFightsInContact")
bool FBattleHoldTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Archers"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    C->GetCommands()->SetHoldFire(0, true);
    Battle->Resolve();
    TestEqual(TEXT("shoots nothing"), Lost(Them, 0), 0);
    Them->GetAnchor(0)->SetActorLocation(FVector(130, 0, Them->GetAnchor(0)->GetActorLocation().Z));
    Battle->Resolve();
    TestEqual(TEXT("fights in contact"), Lost(Them, 0), 7);
    return true;
}

BATTLE_TEST(FBattleFollowerTest, "ReachedFollowerStopsThenRejoins")
bool FBattleFollowerTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { -1000, 1000 } }, { TEXT("Commander"), { 0, 0 } }, { TEXT("Warriors"), { -300, 0 } } },
        { { TEXT("Guards"), { -430, 0 } } });
    UGroupCommandComponent* Orders = C->GetCommands();
    FGroupOrder Follow;
    Follow.Kind = EGroupOrder::Follow;
    Follow.Leader = 1;
    TestTrue(TEXT("follows"), Orders->Issue(2, Follow));
    ASandboxDummy* Follower = Orders->GetAnchor(2);
    ASandboxDummy* Leader = Orders->GetAnchor(1);
    Leader->SetActorLocation(FVector(2000, 0, Leader->GetActorLocation().Z));
    const FVector Stood = Follower->GetActorLocation();
    Sandbox.Tick(90);
    TestTrue(TEXT("stops to fight"), FVector::Dist2D(Stood, Follower->GetActorLocation()) < 100.0);
    TestTrue(TEXT("and strikes"), Lost(Them, 0) > 0);
    for (ASandboxDummy* Enemy : EnemiesIn(Sandbox)) { Enemy->Destroy(); }
    Sandbox.Tick(180);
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
    TestTrue(TEXT("ordered"), C->GetCommands()->Issue(1, Move));
    Sandbox.Tick(90);
    TestTrue(TEXT("walked on"), C->GetCommands()->GetAnchor(1)->GetActorLocation().X > 400.0);
    return true;
}

BATTLE_TEST(FBattleLeftPickTest, "LeftGroupGoesOnAttackingItsPick")
bool FBattleLeftPickTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } }, { TEXT("Warriors"), { -600, 600 } } },
        { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestTrue(TEXT("picked"), C->PickEnemy(Them->GetAnchor(0)));
    C->SelectSlot(1);
    TestEqual(TEXT("control moved"), C->GetActiveGroup(), 1);
    TestTrue(TEXT("left to attack it"), Us->GetOrder(0).Kind == EGroupOrder::AttackTarget && Us->GetOrder(0).Target == Them->GetAnchor(0));
    return true;
}

namespace
{
    // Turns the view so that the crosshair is on At.
    void Face(FSandboxTestWorld& Sandbox, const FVector& Where)
    {
        ASandboxController* C = Sandbox.Controller;
        for (int32 i = 0; i < 20; ++i)
        {
            FVector Eye; FRotator Look;
            C->GetPlayerViewPoint(Eye, Look);
            C->SetControlRotation((Where - Eye).Rotation());
            Sandbox.Tick(1);
            if (C->PlayerCameraManager) { C->PlayerCameraManager->UpdateCamera(1.f / 60.f); }
        }
    }
}

BATTLE_TEST(FBattleClickTest, "ClickingAnEnemyPicksIt")
bool FBattleClickTest::RunTest(const FString&)
{
    // Hold fire, so that neither side moves or dies while the view turns.
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
        Face(Sandbox, Them->GetAnchor(0)->GetActorLocation());
        C->SelectPressed();
        C->SelectReleased();
        TestEqual(TEXT("left click in the action view"), Battle->GetPick(0), 0);
    }
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
        Face(Sandbox, Them->GetAnchor(0)->GetActorLocation());
        C->PressOrder(EKeys::RightMouseButton, EOrderVerb::Smart);
        C->ReleaseOrder(EKeys::RightMouseButton);
        TestEqual(TEXT("order button with nobody selected"), Battle->GetPick(0), 0);
    }
    {
        BATTLE_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
        Face(Sandbox, Them->GetAnchor(0)->GetActorLocation());
        C->PressOrder(EKeys::Gamepad_RightTrigger, EOrderVerb::Smart);
        C->ReleaseOrder(EKeys::Gamepad_RightTrigger);
        TestEqual(TEXT("trigger with nobody selected"), Battle->GetPick(0), 0);
    }
    return true;
}

BATTLE_TEST(FBattleCaughtOrderTest, "CaughtGroupDoesNotMarchOut")
bool FBattleCaughtOrderTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { -1000, 1000 } }, { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Guards"), { 130, 0 }, 180.f } });
    Sandbox.Tick(30);
    FGroupOrder March;
    March.Kind = EGroupOrder::AttackMove;
    March.Goal = FVector(-2000, 0, 98);
    TestTrue(TEXT("ordered"), C->GetCommands()->Issue(1, March));
    const FVector Stood = Us->GetAnchor(1)->GetActorLocation();
    Sandbox.Tick(90);
    TestTrue(TEXT("stays to fight"), FVector::Dist2D(Stood, Us->GetAnchor(1)->GetActorLocation()) < 60.0);
    for (ASandboxDummy* Enemy : EnemiesIn(Sandbox)) { Enemy->Destroy(); }
    Sandbox.Tick(120);
    TestTrue(TEXT("then marches"), Us->GetAnchor(1) && Us->GetAnchor(1)->GetActorLocation().X < -300.0);
    return true;
}

BATTLE_TEST(FBattleChargeTest, "HigherMeleeWalksInToStrike")
bool FBattleChargeTest::RunTest(const FString&)
{
    // The Dwarf Commander can throw from 10 m, but strikes harder by hand.
    BATTLE_SETUP({ { TEXT("Warriors"), { -1000, 1000 } }, { TEXT("Commander"), { 0, 0 } } }, { { TEXT("Guards"), { 900, 0 }, 180.f } });
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    Us->GetAnchor(1)->ApplyUnit(*Rules.FindCommander(ESandboxArmy::Dwarves), Rules);
    C->SelectSlot(0);
    TestEqual(TEXT("the Commander is left to take orders"), C->GetActiveGroup(), 0);
    FGroupOrder Attack;
    Attack.Kind = EGroupOrder::AttackTarget;
    Attack.Target = Them->GetAnchor(0);
    TestTrue(TEXT("ordered"), C->GetCommands()->Issue(1, Attack));
    Sandbox.Tick(240);
    TestTrue(TEXT("walked in"), Us->GetAnchor(1) && Us->GetAnchor(1)->GetActorLocation().X > 600.0);
    return true;
}

#endif
