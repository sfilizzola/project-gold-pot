#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "SandboxProjectile.h"
#include "GeneratedMap.h"
#include "GroupCommandComponent.h"
#include "MapPath.h"
#include "Components/InputComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/InputSettings.h"
#include "SkirmishFormation.h"
#include "GameFramework/ProjectileMovementComponent.h"

namespace
{
    // Ticks the world and flies the shots, which bare test worlds do not do.
    void Run(FSandboxTestWorld& Sandbox, int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Sandbox.Tick(1);
            TArray<ASandboxProjectile*> Shots;
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { Shots.Add(*It); }
            for (ASandboxProjectile* Shot : Shots)
            {
                Shot->FindComponentByClass<UProjectileMovementComponent>()->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
            }
        }
    }

    int32 GroupHp(const ASandboxController* C, int32 Group)
    {
        int32 Sum = 0;
        for (const ASandboxDummy* Member : C->GetGroupMembers(Group)) { Sum += Member->GetHitPoints(); }
        return Sum;
    }

    // One Medium group, holding fire, and one enemy of the given state Away cm ahead of its anchor.
    ASandboxEnemy* Face(FSandboxTestWorld& Sandbox, EEnemyState State, float Away = 600.f)
    {
        if (!SpawnSpread(Sandbox, TEXT("M1"))) { return nullptr; }
        Sandbox.Controller->GetCommands()->SetHoldFire(0, true);
        const FVector Anchor = At(Sandbox.Controller, 0);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Anchor.X + Away, Anchor.Y));
        if (Enemy) { Enemy->SetState(State); }
        return Enemy;
    }

    void Defend(ASandboxController* C, int32 Group)
    {
        C->ClickRecipient(INDEX_NONE, false);
        C->ToggleCommandGroup(Group);
        C->StopSelected();
        C->ToggleCommandGroup(Group);   // the order cleared it
    }
}

ORDER_TEST(FDefendShootsTest, "Command.DefendShoots")
bool FDefendShootsTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,L1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;

    Defend(C, 1);
    TestTrue(TEXT("Defend fires from the spot"), C->GetGroupAnchor(1)->GetFireRule() == EFireRule::FromSpot);
    // Behind the group, so that turning to shoot swings the formation round.
    ASandboxEnemy* Behind = SpawnEnemy(Sandbox, FVector2D(At(C, 1).X - 600.f, At(C, 1).Y));
    TMap<ASandboxDummy*, FVector> Stood;
    for (ASandboxDummy* Member : C->GetGroupMembers(1)) { Stood.Add(Member, Member->GetActorLocation()); }
    Run(Sandbox, 120);
    TestTrue(TEXT("ranged defenders shoot"), Behind->GetHitPoints() < Behind->GetMaxHitPoints());
    for (const TPair<ASandboxDummy*, FVector>& Member : Stood)
    {
        TestTrue(TEXT("and do not move"), FVector::Dist2D(Member.Key->GetActorLocation(), Member.Value) < 20.0);
    }
    Behind->Destroy();

    Defend(C, 2);
    Sandbox.Tick(30);
    ASandboxDummy* Brute = C->GetGroupAnchor(2);
    const FVector Spot = Brute->GetActorLocation();
    const float Yaw = Brute->GetActorRotation().Yaw;
    // The block's surface 200 cm from the spot.
    ASandboxEnemy* Near = SpawnEnemy(Sandbox, FVector2D(Spot.X, Spot.Y + 200.f + 0.5f * ASandboxEnemy::BlockSizeCm));
    double Farthest = 0.0;
    for (int32 i = 0; i < 18; ++i)
    {
        Sandbox.Tick(10);
        Farthest = FMath::Max(Farthest, FVector::Dist2D(Brute->GetActorLocation(), Spot));
    }
    TestTrue(TEXT("the melee defender steps out"), Farthest > 50.0);
    TestTrue(TEXT("and hits"), Near->GetHitPoints() < Near->GetMaxHitPoints());
    TestFalse(TEXT("on its feet"), Brute->bIsCrouched);
    Near->Destroy();
    Sandbox.Tick(180);
    TestTrue(TEXT("then walks back"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 50.0);
    TestTrue(TEXT("faces the way it did"), FMath::Abs(FMath::FindDeltaAngleDegrees(Brute->GetActorRotation().Yaw, Yaw)) < 5.f);
    TestTrue(TEXT("and crouches again"), Brute->bIsCrouched);

    const FVector Settled = Brute->GetActorLocation();
    ASandboxEnemy* Far = SpawnEnemy(Sandbox, FVector2D(Settled.X + 600.f, Settled.Y));
    Sandbox.Tick(120);
    TestTrue(TEXT("a far enemy does not draw it out"), FVector::Dist2D(Brute->GetActorLocation(), Settled) < 20.0);
    TestEqual(TEXT("and is not hit by it"), Far->GetHitPoints(), Far->GetMaxHitPoints());
    return true;
}

ORDER_TEST(FDefendFormsUpTest, "Command.DefendFormsUp")
bool FDefendFormsUpTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Defend(C, 1);
    const FVector Goal(400.f, -600.f, At(C, 1).Z);
    const float Yaw = 90.f;
    // Behind the ordered facing and in range all the way, so that turning to shoot would swing the formation.
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Goal.X, Goal.Y - 600.f));
    if (!TestEqual(TEXT("ordered"), C->OrderMoveTo(Goal, Yaw), 1)) { return false; }
    Run(Sandbox, 360);
    TestTrue(TEXT("shooting"), Enemy->GetHitPoints() < Enemy->GetMaxHitPoints());
    const TArray<ASandboxDummy*> Members = C->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Members[0]->GetBodyScale());
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        const FVector Spot = At(C, 1) + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Offsets[i].X, Offsets[i].Y, 0.f));
        const double Off = FVector::Dist2D(Members[i]->GetActorLocation(), Spot);
        TestTrue(FString::Printf(TEXT("follower %d holds its ordered spot (%.0f cm off)"), i, Off), Off < 40.0);
    }
    return true;
}

ORDER_TEST(FSeekEngageTest, "Command.SeekEngageDistance")
bool FSeekEngageTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1")))) { return false; }
    ASandboxDummy* Brute = Sandbox.Controller->GetGroupAnchor(1);
    const FVector Spot = Brute->GetActorLocation();
    Brute->SetFireRule(EFireRule::Seek, 500.f);
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Spot.X + 700.f, Spot.Y));
    Sandbox.Tick(60);
    TestTrue(TEXT("an enemy beyond the engage distance is left alone"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 20.0);
    Enemy->SetActorLocation(FVector(Spot.X + 450.f, Spot.Y, Enemy->GetActorLocation().Z));
    Sandbox.Tick(60);
    TestTrue(TEXT("one within it is taken on"), FVector::Dist2D(Brute->GetActorLocation(), Spot) > 100.0);
    return true;
}

ORDER_TEST(FEnemyStatesTest, "Command.EnemyStates")
bool FEnemyStatesTest::RunTest(const FString&)
{
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Face(Sandbox, EEnemyState::Stopped);
        if (!TestNotNull(TEXT("stopped"), Enemy)) { return false; }
        const FVector Start = Enemy->GetActorLocation();
        const int32 Hp = GroupHp(Sandbox.Controller, 0);
        Run(Sandbox, 180);
        TestTrue(TEXT("a stopped enemy stays"), Enemy->GetActorLocation().Equals(Start, 1.0));
        TestEqual(TEXT("and does no harm"), GroupHp(Sandbox.Controller, 0), Hp);
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Face(Sandbox, EEnemyState::StoppedFighting);
        if (!TestNotNull(TEXT("stopped fighting"), Enemy)) { return false; }
        const FVector Start = Enemy->GetActorLocation();
        const int32 Hp = GroupHp(Sandbox.Controller, 0);
        Run(Sandbox, 180);
        TestTrue(TEXT("a stopped fighter stays"), Enemy->GetActorLocation().Equals(Start, 1.0));
        TestTrue(TEXT("and hurts the group"), GroupHp(Sandbox.Controller, 0) < Hp);
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Face(Sandbox, EEnemyState::StoppedFighting);
        if (!TestNotNull(TEXT("behind a wall"), Enemy)) { return false; }
        const FVector Anchor = At(Sandbox.Controller, 0);
        SpawnWall(Sandbox.World, FVector(Anchor.X + 300.f, Anchor.Y, 150.f), FVector(0.5f, 8.f, 3.f));
        const int32 Hp = GroupHp(Sandbox.Controller, 0);
        Run(Sandbox, 180);
        TestEqual(TEXT("not through a wall"), GroupHp(Sandbox.Controller, 0), Hp);
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Face(Sandbox, EEnemyState::Moving);
        if (!TestNotNull(TEXT("moving"), Enemy)) { return false; }
        const FVector Start = Enemy->GetActorLocation();
        const int32 Hp = GroupHp(Sandbox.Controller, 0);
        double Farthest = 0.0;
        bool bShot = false;
        for (int32 Frame = 0; Frame < 180; ++Frame)
        {
            Run(Sandbox, 1);
            Farthest = FMath::Max(Farthest, FVector::Dist2D(Enemy->GetActorLocation(), Start));
            bShot |= static_cast<bool>(TActorIterator<ASandboxProjectile>(Sandbox.World));
        }
        TestTrue(FString::Printf(TEXT("a patrol leaves its start (%.0f cm)"), Farthest), Farthest > 500.0);
        TestTrue(FString::Printf(TEXT("and stays near it (%.0f cm)"), Farthest), Farthest <= 751.0);
        TestFalse(TEXT("fires nothing"), bShot);
        TestEqual(TEXT("and does no harm"), GroupHp(Sandbox.Controller, 0), Hp);
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Face(Sandbox, EEnemyState::MovingFighting, 2000.f);
        if (!TestNotNull(TEXT("moving fighting"), Enemy)) { return false; }
        const FVector Start = Enemy->GetActorLocation();
        const int32 Hp = GroupHp(Sandbox.Controller, 0);
        Run(Sandbox, 60);
        TestEqual(TEXT("walks 3 m a second"), FVector::Dist2D(Enemy->GetActorLocation(), Start), 300.0, 15.0);
        // Closing from 20 m to 10 m takes over 3 s at that pace.
        Run(Sandbox, 300);
        const double Away = FVector::Dist2D(Enemy->GetActorLocation(), At(Sandbox.Controller, 0));
        TestTrue(FString::Printf(TEXT("closed in (%.0f cm)"), Away), Away <= 1000.0);
        const FVector Stopped = Enemy->GetActorLocation();
        Run(Sandbox, 30);
        TestTrue(TEXT("and stopped"), Enemy->GetActorLocation().Equals(Stopped, 1.0));
        TestTrue(TEXT("and hurts the group"), GroupHp(Sandbox.Controller, 0) < Hp);
    }
    return true;
}

ORDER_TEST(FUnitsDieTest, "Command.UnitsDie")
bool FUnitsDieTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,S1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    ASandboxDummy* Unit = C->GetGroupAnchor(1);
    TestTrue(TEXT("never hit"), Unit->GetSecondsSinceHit() > 1.0e6f);
    const int32 Full = Unit->GetHitPoints();
    TestEqual(TEXT("damage dealt"), Unit->ApplyHit(Full - 4), Full - 4);
    TestEqual(TEXT("4 HP left"), Unit->GetHitPoints(), 4);
    Sandbox.Tick(30);
    TestEqual(TEXT("time since the hit"), Unit->GetSecondsSinceHit(), 0.5f, 0.05f);
    TestEqual(TEXT("no more than what is left"), Unit->ApplyHit(FSkirmishRules().EnemyDamage + 1), 4);
    TestFalse(TEXT("destroyed"), IsValid(Unit));
    Sandbox.Tick(1);
    TestEqual(TEXT("two berserkers left"), C->GetGroupMembers(1).Num(), 2);
    return true;
}

ORDER_TEST(FAnchorDiesMidOrderTest, "Command.AnchorDiesMidOrder")
bool FAnchorDiesMidOrderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->ClickRecipient(INDEX_NONE, false);
    C->ToggleCommandGroup(1);
    const FVector Goal(400.f, -600.f, At(C, 1).Z);
    const float Yaw = 90.f;
    if (!TestEqual(TEXT("ordered"), C->OrderMoveTo(Goal, Yaw), 1)) { return false; }
    // The point ordered is the middle of the formation, so the anchor's spot is ahead of it.
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(C->GetGroupMembers(1).Num(), SkirmishSpacingCm * C->GetGroupAnchor(1)->GetBodyScale());
    const FVector2D Middle = FBox2D(Offsets).GetCenter();
    const FVector Spot = Goal - FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Middle.X, Middle.Y, 0.f));
    Sandbox.Tick(30);
    TestTrue(TEXT("still on the way"), FVector::Dist2D(At(C, 1), Spot) > 500.0);
    C->GetGroupAnchor(1)->ApplyHit(1000);
    Sandbox.Tick(360);
    const TArray<ASandboxDummy*> Members = C->GetGroupMembers(1);
    if (!TestEqual(TEXT("two left"), Members.Num(), 2)) { return false; }
    const double Short = FVector::Dist2D(At(C, 1), Spot);
    TestTrue(FString::Printf(TEXT("the group still arrives (%.0f cm short)"), Short), Short < 60.0);
    for (const ASandboxDummy* Member : Members)
    {
        const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(Member->GetActorRotation().Yaw, Yaw));
        TestTrue(FString::Printf(TEXT("facing as ordered (%.0f degrees off)"), Off), Off < 5.f);
    }
    return true;
}

namespace
{
    FGroupOrder Order(EGroupOrder Kind, const FVector& Goal = FVector::ZeroVector, TOptional<float> Yaw = TOptional<float>())
    {
        FGroupOrder Out;
        Out.Kind = Kind; Out.Goal = Goal; Out.Yaw = Yaw;
        return Out;
    }

    FGroupOrder Attack(ASandboxEnemy* Target)
    {
        FGroupOrder Out;
        Out.Kind = EGroupOrder::AttackTarget; Out.Target = Target;
        return Out;
    }

    bool Is(const ASandboxController* C, int32 Group, EGroupOrder Kind) { return C->GetCommands()->GetOrder(Group).Kind == Kind; }
    bool IsGone(const ASandboxEnemy* Enemy) { return !IsValid(Enemy) || Enemy->IsDead(); }
    // Enough for a few hits.
    constexpr int32 WeakHp = 60;
}

ORDER_TEST(FOrdersTest, "Command.Orders")
bool FOrdersTest::RunTest(const FString&)
{
    const TCHAR* Team = TEXT("C1,M1,L1,S1");
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, Team))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        for (int32 Group = 0; Group < 4; ++Group) { TestTrue(TEXT("defends where it was put"), Is(C, Group, EGroupOrder::Defend)); }
        TestTrue(TEXT("crouched"), C->GetGroupAnchor(1)->bIsCrouched);

        // Past an enemy 600 cm off the route and still in range of it at the end.
        const FVector Goal(800.f, -600.f, 0.f);
        TestTrue(TEXT("move"), C->GetCommands()->Issue(1, Order(EGroupOrder::Move, Goal)));
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(200.f, -1200.f));
        TestTrue(TEXT("moving"), Is(C, 1, EGroupOrder::Move));
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::Move); ++i) { Run(Sandbox, 1); }
        TestEqual(TEXT("a move does not attack"), Enemy->GetHitPoints(), Enemy->GetMaxHitPoints());
        TestTrue(TEXT("then defends"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("at the goal"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
        Run(Sandbox, 180);
        TestTrue(TEXT("and shoots"), Enemy->GetHitPoints() < Enemy->GetMaxHitPoints());
    }
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, Team))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FVector Goal(1200.f, -600.f, 0.f);
        TestTrue(TEXT("attack-move"), C->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, Goal, 90.f)));
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(900.f, -1100.f), WeakHp);
        for (int32 i = 0; i < 1200 && !IsGone(Enemy); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("ranged: the enemy is destroyed"), IsGone(Enemy));
        TestTrue(TEXT("having stopped short of the goal"), FVector::Dist2D(At(C, 1), Goal) > 500.0);
        TestTrue(TEXT("and the order goes on"), Is(C, 1, EGroupOrder::AttackMove));
        Run(Sandbox, 480);
        TestTrue(TEXT("then it arrives"), FVector::Dist2D(At(C, 1), Goal) < 100.0);
        TestTrue(TEXT("and defends"), Is(C, 1, EGroupOrder::Defend));
        TestEqual(TEXT("facing as ordered"), C->GetGroupAnchor(1)->GetActorRotation().Yaw, 90.0, 5.0);
    }
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, Team))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(3, true);
        const FVector Goal(1000.f, 0.f, 0.f);
        ASandboxEnemy* Aside = SpawnEnemy(Sandbox, FVector2D(200.f, 1500.f));
        TestTrue(TEXT("melee attack-move"), C->GetCommands()->Issue(2, Order(EGroupOrder::AttackMove, Goal)));
        double Strayed = 0.0;
        for (int32 i = 0; i < 1200 && Is(C, 2, EGroupOrder::AttackMove); ++i)
        {
            Run(Sandbox, 1);
            Strayed = FMath::Max(Strayed, FMath::Abs(At(C, 2).Y));
        }
        TestTrue(FString::Printf(TEXT("an enemy 15 m aside is ignored (strayed %.0f cm)"), Strayed), Strayed < 50.0);
        TestTrue(TEXT("and the goal reached"), FVector::Dist2D(At(C, 2), Goal) < 100.0);
        TestEqual(TEXT("unhurt"), Aside->GetHitPoints(), Aside->GetMaxHitPoints());

        const FVector Back(-600.f, 0.f, 0.f);
        ASandboxEnemy* Close = SpawnEnemy(Sandbox, FVector2D(200.f, 500.f), WeakHp);
        C->GetCommands()->Issue(2, Order(EGroupOrder::AttackMove, Back));
        for (int32 i = 0; i < 1800 && Is(C, 2, EGroupOrder::AttackMove); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("one 5 m aside is destroyed"), IsGone(Close));
        TestTrue(TEXT("before it arrives"), FVector::Dist2D(At(C, 2), Back) < 100.0);
    }
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, Team))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        ASandboxEnemy* Target = SpawnEnemy(Sandbox, FVector2D(900.f, 0.f), WeakHp);
        C->GetCommands()->SetHoldFire(1, true);
        C->GetCommands()->SetHoldFire(3, true);
        TestTrue(TEXT("attack target"), C->GetCommands()->Issue(2, Attack(Target)));
        for (int32 i = 0; i < 1200 && !IsGone(Target); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("destroyed"), IsGone(Target));
        Run(Sandbox, 30);
        TestTrue(TEXT("then defends"), Is(C, 2, EGroupOrder::Defend));
        const FVector Ended = At(C, 2);
        TestTrue(TEXT("away from where it began"), Ended.X > 0.0);
        Run(Sandbox, 90);
        TestTrue(TEXT("where it stands"), FVector::Dist2D(At(C, 2), Ended) < 20.0);
        TestTrue(TEXT("crouched"), C->GetGroupAnchor(2)->bIsCrouched);
        TestFalse(TEXT("a dead target is refused"), C->GetCommands()->Issue(2, Attack(nullptr)));
    }
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, Team))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(1, true);
        TestTrue(TEXT("holding fire"), C->GetCommands()->IsHoldingFire(1));
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(100.f, -900.f));
        Run(Sandbox, 180);
        TestEqual(TEXT("no shot on hold fire"), Enemy->GetHitPoints(), Enemy->GetMaxHitPoints());
        C->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, FVector(0.f, -600.f, 0.f)));
        C->GetCommands()->SetHoldFire(1, true);   // the attack order ended it
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::AttackMove); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("it goes straight through"), FVector::Dist2D(At(C, 1), FVector(0.f, -600.f, 0.f)) < 100.0);
        TestEqual(TEXT("still no shot"), Enemy->GetHitPoints(), Enemy->GetMaxHitPoints());
        C->GetCommands()->SetHoldFire(1, false);
        Run(Sandbox, 180);
        TestTrue(TEXT("shoots once released"), Enemy->GetHitPoints() < Enemy->GetMaxHitPoints());
    }
    return true;
}

// Seen over a low wall but out of a melee unit's reach: it must not stand there for good.
ORDER_TEST(FAttackMovePassesTest, "Command.AttackMovePassesUnreachable")
bool FAttackMovePassesTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FVector2D Middle(200.f, -1000.f);
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, Middle);
    for (const float Side : { -1.f, 1.f })
    {
        SpawnWall(Sandbox.World, FVector(Middle.X + Side * 200.f, Middle.Y, 40.f), FVector(0.2f, 4.2f, 0.8f));
        SpawnWall(Sandbox.World, FVector(Middle.X, Middle.Y + Side * 200.f, 40.f), FVector(4.2f, 0.2f, 0.8f));
    }
    const FVector Goal(1200.f, -600.f, 0.f);
    TestTrue(TEXT("ordered"), C->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, Goal)));
    bool bTookOn = false;
    for (int32 i = 0; i < 40 * 60 && Is(C, 1, EGroupOrder::AttackMove); ++i)
    {
        Run(Sandbox, 1);
        bTookOn |= C->GetGroupAnchor(1)->GetAttackTarget() == Enemy;
    }
    TestTrue(TEXT("tried"), bTookOn);
    TestEqual(TEXT("could not reach it"), Enemy->GetHitPoints(), Enemy->GetMaxHitPoints());
    TestTrue(TEXT("and went on to the goal"), FVector::Dist2D(At(C, 1), Goal) < 100.0);
    return true;
}

ORDER_TEST(FAnchorDiesDefendingTest, "Command.AnchorDiesDefending")
bool FAnchorDiesDefendingTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FVector Goal(0.f, -600.f, 0.f);
    TestTrue(TEXT("defend there"), C->GetCommands()->Issue(1, Order(EGroupOrder::Defend, Goal, 90.f)));
    Sandbox.Tick(300);
    TestTrue(TEXT("went there"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
    C->GetGroupAnchor(1)->ApplyHit(1000);
    Sandbox.Tick(240);
    TestTrue(TEXT("the next in line holds the spot"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
    TestTrue(TEXT("still defending"), Is(C, 1, EGroupOrder::Defend));
    for (const ASandboxDummy* Member : C->GetGroupMembers(1)) { TestEqual(TEXT("facing as ordered"), Member->GetActorRotation().Yaw, 90.0, 5.0); }

    // An attack and an attack-move go on too.
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(1700.f, -600.f));
    TestTrue(TEXT("attack"), C->GetCommands()->Issue(1, Attack(Enemy)));
    Sandbox.Tick(10);
    C->GetGroupAnchor(1)->ApplyHit(1000);
    Sandbox.Tick(10);
    TestTrue(TEXT("the attack goes on"), Is(C, 1, EGroupOrder::AttackTarget) && C->GetGroupAnchor(1)->GetPriorityTarget() == Enemy);
    return true;
}

// Whatever changes the rule, a unit's posture fits it: one called off while it was out of its post crouches again.
ORDER_TEST(FPostureTest, "Command.PostureFollowsTheRule")
bool FPostureTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->GetCommands()->Issue(1, Order(EGroupOrder::Defend, At(C, 1)));
    ASandboxDummy* Brute = C->GetGroupAnchor(1);
    const FVector Spot = Brute->GetActorLocation();
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Spot.X, Spot.Y + 260.f));
    Sandbox.Tick(60);
    TestFalse(TEXT("out of its post it stands"), Brute->bIsCrouched);
    Enemy->Destroy();
    Brute->SetFireRule(EFireRule::FromSpot);
    Sandbox.Tick(30);
    TestTrue(TEXT("called off, it crouches"), Brute->bIsCrouched);
    Brute->SetFireRule(EFireRule::Seek);
    Sandbox.Tick(30);
    TestFalse(TEXT("a hunter stands"), Brute->bIsCrouched);

    // Holding fire calls it back.
    C->GetCommands()->Issue(1, Order(EGroupOrder::Defend, Spot));
    Sandbox.Tick(120);
    SpawnEnemy(Sandbox, FVector2D(Spot.X, Spot.Y + 260.f));
    Sandbox.Tick(60);
    TestTrue(TEXT("out again"), FVector::Dist2D(Brute->GetActorLocation(), Spot) > 50.0);
    C->GetCommands()->SetHoldFire(1, true);
    Sandbox.Tick(120);
    TestTrue(TEXT("back at its spot"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 60.0);
    TestTrue(TEXT("crouched there"), Brute->bIsCrouched);
    return true;
}

ORDER_TEST(FControlledOrdersTest, "Command.ControlledTakesNoOrders")
bool FControlledOrdersTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FVector Goal(800.f, -600.f, 0.f);
    TestFalse(TEXT("the controlled group is refused"), C->GetCommands()->Issue(0, Order(EGroupOrder::Move, Goal)));
    TestFalse(TEXT("so is one that does not exist"), C->GetCommands()->Issue(7, Order(EGroupOrder::Move, Goal)));
    TestTrue(TEXT("another is not"), C->GetCommands()->Issue(1, Order(EGroupOrder::Move, Goal)));
    Sandbox.Tick(30);
    C->SelectGroup(1);
    TestFalse(TEXT("taking control ends the walk"), C->GetGroupAnchor(1)->HasMoveOrder());
    C->SelectGroup(0);
    TestTrue(TEXT("let go, it defends"), Is(C, 1, EGroupOrder::Defend));
    const FVector Left = At(C, 1);
    Sandbox.Tick(120);
    TestTrue(TEXT("where it stands"), FVector::Dist2D(At(C, 1), Left) < 20.0);
    FGroupOrder Follow = Order(EGroupOrder::Follow);
    Follow.Leader = 2;
    TestTrue(TEXT("follow"), C->GetCommands()->Issue(1, Follow));
    Follow.Leader = 1;
    TestFalse(TEXT("no ring of followers"), C->GetCommands()->Issue(2, Follow));
    TestFalse(TEXT("nor itself"), C->GetCommands()->Issue(1, Follow));
    return true;
}

namespace
{
    // The team as a match spawns it, on the flat arena with no enemies.
    bool SpawnFresh(FSandboxTestWorld& Sandbox, const TCHAR* Text)
    {
        if (!Sandbox.IsReady()) { return false; }
        for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { It->Destroy(); }
        FSkirmishTeam Team;
        FSkirmishTeam::Parse(Text, FSkirmishRules(), Team);
        Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
        Sandbox.Tick(300);
        return Sandbox.Controller->GetGroupCount() == Team.Num();
    }

    // Moves the whole group by hand and has it defend there.
    void Place(ASandboxController* C, int32 Group, const FVector2D& Where)
    {
        const FVector Delta = FVector(Where.X, Where.Y, 0.f) - FVector(1, 1, 0) * C->GetGroupAnchor(Group)->GetActorLocation();
        for (ASandboxDummy* Member : C->GetGroupMembers(Group)) { Member->SetActorLocation(Member->GetActorLocation() + Delta); }
        C->GetCommands()->Issue(Group, Order(EGroupOrder::Defend, C->GetGroupAnchor(Group)->GetActorLocation()));
    }

    bool Follows(const ASandboxController* C, int32 Group, int32 Leader)
    {
        return Is(C, Group, EGroupOrder::Follow) && C->GetCommands()->GetOrder(Group).Leader == Leader;
    }
}

ORDER_TEST(FFollowTest, "Command.Follow")
bool FFollowTest::RunTest(const FString&)
{
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("C1,M1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        TestEqual(TEXT("the Commander's group"), C->GetCommanderGroup(), 0);
        TestTrue(TEXT("group 1 follows the Commander after spawn"), Follows(C, 1, 0));
        TestTrue(TEXT("so does group 2"), Follows(C, 2, 0));
        TestTrue(TEXT("the Commander defends"), Is(C, 0, EGroupOrder::Defend));
        TestTrue(TEXT("fire from the spot"), C->GetGroupAnchor(1)->GetFireRule() == EFireRule::FromSpot);

        C->SelectGroup(2);
        const FVector Goal = At(C, 0) + FVector(800.f, 0.f, 0.f);
        TestTrue(TEXT("the Commander is sent on"), C->GetCommands()->Issue(0, Order(EGroupOrder::Move, Goal)));
        Sandbox.Tick(480);
        const double Follower = FVector::Dist2D(At(C, 1), At(C, 0));
        const double Left = FVector::Dist2D(At(C, 2), At(C, 0));
        TestTrue(FString::Printf(TEXT("the follower keeps up (%.0f against %.0f cm)"), Follower, Left), Follower < Left - 300.0);

        // F is the Commander, whoever is controlled.
        C->ClickRecipient(1, false);
        C->StopSelected();
        C->ClickRecipient(1, false);
        C->FollowCommander();
        TestTrue(TEXT("F follows the Commander"), Follows(C, 1, 0));
        TestEqual(TEXT("which is not a named group"), C->GetFollowLeader(1), static_cast<int32>(INDEX_NONE));

        C->GetGroupAnchor(0)->ApplyHit(1000);
        Sandbox.Tick(5);
        TestEqual(TEXT("no Commander"), C->GetCommanderGroup(), static_cast<int32>(INDEX_NONE));
        TestTrue(TEXT("a lost leader means defend"), Is(C, 1, EGroupOrder::Defend));
        TestEqual(TEXT("the player is told"), C->GetNotice(), FString(TEXT("The Commander is lost")));
        Sandbox.Tick(200);
        TestTrue(TEXT("once"), C->GetNotice().IsEmpty());
        C->ClickRecipient(1, false);
        C->FollowCommander();
        TestTrue(TEXT("F has nobody to follow"), Is(C, 1, EGroupOrder::Defend));
        TestFalse(TEXT("and says so"), C->GetNotice().IsEmpty());
    }
    for (const TCHAR* Team : { TEXT("C1,M1"), TEXT("C1,L1") })
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, Team))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        const bool bMelee = !C->GetGroupAnchor(1)->GetStats().bRangedEnabled;
        TMap<ASandboxDummy*, FVector> Stood;
        for (ASandboxDummy* Member : C->GetGroupMembers(1)) { Stood.Add(Member, Member->GetActorLocation()); }
        // Behind the group. For the melee unit: out of its reach but near enough for a defender to step out to.
        const FVector Spot = At(C, 1);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Spot.X - (bMelee ? 0.f : 600.f), Spot.Y + (bMelee ? 260.f : 0.f)));
        Run(Sandbox, 180);
        TestTrue(TEXT("still following"), Follows(C, 1, 0));
        if (!bMelee) { TestTrue(TEXT("a follower shoots"), Enemy->GetHitPoints() < Enemy->GetMaxHitPoints()); }
        for (const TPair<ASandboxDummy*, FVector>& Member : Stood)
        {
            const double Moved = FVector::Dist2D(Member.Key->GetActorLocation(), Member.Value);
            TestTrue(FString::Printf(TEXT("%s: without leaving its spot (%.0f cm)"), Team, Moved), Moved < 20.0);
        }
    }
    return true;
}

// Whatever the mix, the groups behind the Commander have room of their own, and one leaving moves nobody across.
ORDER_TEST(FFollowSlotsTest, "Command.FollowSlots")
bool FFollowSlotsTest::RunTest(const FString&)
{
    for (const TCHAR* Team : { TEXT("C1,S1,M1,L1"), TEXT("C1,L1,M1,S1"), TEXT("S1,M1,C1,L1,S1"), TEXT("C1,S1,M1,L1,S1,M1,L1,S1"),
        TEXT("C1,L1,L1,M1,M1,S1,S1,M1"), TEXT("C1,S7"), TEXT("C1,M7") })
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, Team))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const int32 Leader = C->GetCommanderGroup();
        FGroupOrder Follow = Order(EGroupOrder::Follow);
        Follow.Leader = Leader;
        for (int32 Group = 0; Group < C->GetGroupCount(); ++Group) { if (Group != Leader) { C->GetCommands()->Issue(Group, Follow); } }

        // Every assigned spot in the Commander's frame, with the body's radius as Z.
        const auto Check = [&](const FString& What)
        {
            TArray<TPair<int32, FVector>> Spots;
            Spots.Emplace(Leader, FVector(0.0, 0.0, C->GetGroupAnchor(Leader)->GetCapsuleComponent()->GetScaledCapsuleRadius()));
            for (int32 Group = 0; Group < C->GetGroupCount(); ++Group)
            {
                if (!Follows(C, Group, Leader)) { continue; }
                const TArray<ASandboxDummy*> Members = C->GetGroupMembers(Group);
                for (const ASandboxDummy* Member : Members)
                {
                    const FVector2D Spot = Members[0]->GetFollowOffset() + (Member == Members[0] ? FVector2D::ZeroVector : Member->GetFollowOffset());
                    Spots.Emplace(Group, FVector(Spot.X, Spot.Y, Member->GetCapsuleComponent()->GetScaledCapsuleRadius()));
                }
            }
            double Least = TNumericLimits<double>::Max();
            for (const TPair<int32, FVector>& A : Spots)
            {
                for (const TPair<int32, FVector>& B : Spots)
                {
                    if (A.Key < B.Key) { Least = FMath::Min(Least, FVector::Dist2D(A.Value, B.Value) - A.Value.Z - B.Value.Z); }
                }
            }
            TestTrue(FString::Printf(TEXT("%s: %s, groups keep apart (%.0f cm)"), Team, *What, Least), Least >= 50.0);
        };
        Check(TEXT("all following"));
        for (int32 Gone = 0; Gone < C->GetGroupCount(); ++Gone)
        {
            if (Gone == Leader) { continue; }
            TMap<int32, double> Before;
            for (int32 Group = 0; Group < C->GetGroupCount(); ++Group) { Before.Add(Group, C->GetGroupAnchor(Group)->GetFollowOffset().Y); }
            C->GetCommands()->Issue(Gone, Order(EGroupOrder::Defend, At(C, Gone)));
            for (int32 Group = 0; Group < C->GetGroupCount(); ++Group)
            {
                if (Group == Gone || Group == Leader) { continue; }
                TestTrue(FString::Printf(TEXT("%s: group %d keeps its side without %d"), Team, Group, Gone),
                    C->GetGroupAnchor(Group)->GetFollowOffset().Y * Before[Group] > 0.0);
            }
            Check(FString::Printf(TEXT("without %d"), Gone));
            C->GetCommands()->Issue(Gone, Follow);
        }
    }
    return true;
}

// A patrol crosses at 3 m a second: a shot or blow aimed at where it is now misses.
ORDER_TEST(FHitsMovingTest, "Command.HitsMovingEnemies")
bool FHitsMovingTest::RunTest(const FString&)
{
    const FVector Goal(1200.f, -600.f, 0.f);
    for (const TCHAR* Team : { TEXT("C1,M1"), TEXT("C1,L1") })
    {
        for (const EGroupOrder Kind : { EGroupOrder::AttackMove, EGroupOrder::AttackTarget })
        {
            const FString What = FString::Printf(TEXT("%s %s"), Team, GroupOrderName(Kind));
            FSandboxTestWorld Sandbox;
            if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, Team))) { return false; }
            ASandboxController* C = Sandbox.Controller;
            C->GetCommands()->SetHoldFire(0, true);
            ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(800.f, -600.f), 200);
            Enemy->SetState(EEnemyState::Moving);
            TestTrue(What + TEXT(": ordered"), C->GetCommands()->Issue(1, Kind == EGroupOrder::AttackMove ? Order(Kind, Goal) : Attack(Enemy)));
            int32 Frames = 0, Attacks = 0;
            float Cooldown = 0.f;
            while (Frames < 30 * 60 && !IsGone(Enemy))
            {
                Run(Sandbox, 1);
                ++Frames;
                const float Now = C->GetGroupAnchor(1)->GetAttackCooldown();
                Attacks += Now > Cooldown;
                Cooldown = Now;
            }
            TestTrue(FString::Printf(TEXT("%s: the patrol is destroyed (%.1f s, %d HP left)"), *What, Frames / 60.0, IsGone(Enemy) ? 0 : Enemy->GetHitPoints()), IsGone(Enemy));
            const int32 Needed = FMath::DivideAndRoundUp(200, C->GetGroupAnchor(1)->GetStats().MeleeDamage);
            AddInfo(FString::Printf(TEXT("%s: %.1f s, %d attacks"), *What, Frames / 60.0, Attacks));
            if (!C->GetGroupAnchor(1)->GetStats().bRangedEnabled)
            {
                TestTrue(FString::Printf(TEXT("%s: most blows land (%d swings for %d)"), *What, Attacks, Needed), Attacks <= Needed + 1);
            }
            Run(Sandbox, 600);
            TestTrue(What + TEXT(": then defends"), Is(C, 1, EGroupOrder::Defend));
            if (Kind == EGroupOrder::AttackMove) { TestTrue(What + TEXT(": at the goal"), FVector::Dist2D(At(C, 1), Goal) < 100.0); }
        }
    }
    // A melee defender hits one that passes its post, and is not drawn off after it.
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        const FVector Post = At(C, 1);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Post.X + 250.f, Post.Y), 200);
        Enemy->SetState(EEnemyState::Moving);
        double Farthest = 0.0;
        int32 Frames = 0;
        for (; Frames < 60 * 60 && !IsGone(Enemy); ++Frames)
        {
            Run(Sandbox, 1);
            Farthest = FMath::Max(Farthest, FVector::Dist2D(At(C, 1), Post));
        }
        TestTrue(FString::Printf(TEXT("a passing patrol is destroyed (%.1f s)"), Frames / 60.0), IsGone(Enemy));
        TestTrue(FString::Printf(TEXT("within the leash (%.0f cm)"), Farthest), Farthest <= ASandboxDummy::DefendReachCm + 20.0);
        AddInfo(FString::Printf(TEXT("melee defender: %.1f s, %.0f cm out"), Frames / 60.0, Farthest));
        Run(Sandbox, 300);
        const double Off = FVector::Dist2D(At(C, 1), Post);
        TestTrue(FString::Printf(TEXT("back at its post (%.0f cm off)"), Off), Off < 60.0);
    }
    // Not into the wall it is about to pass behind. Several widths, so that some shot comes due as the enemy nears the edge.
    for (const float Width : { 4.f, 5.f, 6.f, 7.f, 8.f })
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        const FVector Post = At(C, 1);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Post.X + 900.f, Post.Y));
        SpawnWall(Sandbox.World, FVector(Post.X + 780.f, Post.Y, 150.f), FVector(0.2f, Width, 3.f));
        Enemy->SetState(EEnemyState::Moving);
        int32 Wasted = 0, Fired = 0;
        TSet<ASandboxProjectile*> Seen;
        for (int32 i = 0; i < 20 * 60; ++i)
        {
            Run(Sandbox, 1);
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It)
            {
                bool bKnown = false;
                Seen.Add(*It, &bKnown);
                if (bKnown) { continue; }
                ++Fired;
                FHitResult Hit;
                FCollisionQueryParams Params;
                Params.AddIgnoredActor(Enemy);
                const FVector From = It->GetActorLocation(), Way = It->FindComponentByClass<UProjectileMovementComponent>()->Velocity.GetSafeNormal();
                Wasted += Sandbox.World->LineTraceSingleByChannel(Hit, From, From + Way * 880.0, ECC_Visibility, Params) && Hit.ImpactPoint.X < Post.X + 800.0;
            }
        }
        TestTrue(TEXT("shoots it in the open"), Fired > 0 && Enemy->GetHitPoints() < Enemy->GetMaxHitPoints());
        TestEqual(FString::Printf(TEXT("no shot into the wall, %.0f m wide (of %d)"), Width, Fired), Wasted, 0);
    }
    return true;
}

ORDER_TEST(FScoutTest, "Command.Scout")
bool FScoutTest::RunTest(const FString&)
{
    const auto Sightings = [](const ASandboxController* C) { return C->GetCommands()->GetSightings(); };
    // From Follow, an enemy 2000 cm ahead: seen at once.
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        const FVector Start = At(C, 1);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Start.X + 2000.f, Start.Y));
        TestTrue(TEXT("scout"), C->GetCommands()->Issue(1, Order(EGroupOrder::Scout, FVector(Start.X + 1500.f, Start.Y, 0.f))));
        TestTrue(TEXT("scouting"), Is(C, 1, EGroupOrder::Scout) && C->GetGroupAnchor(1)->HasMoveOrder());
        TestTrue(TEXT("without firing"), C->GetGroupAnchor(1)->GetFireRule() == EFireRule::None);
        Run(Sandbox, 2);
        TestTrue(TEXT("follows again"), Follows(C, 1, 0));
        if (!TestEqual(TEXT("one sighting"), Sightings(C).Num(), 1)) { return false; }
        TestTrue(TEXT("at the enemy"), Sightings(C)[0].At.Equals(Enemy->GetActorLocation(), 1.0));
        TestEqual(TEXT("by the scout"), Sightings(C)[0].Group, 1);
        TestEqual(TEXT("the player is told"), C->GetNotice(), FString(TEXT("Group 1: enemy sighted")));
        TestEqual(TEXT("now"), Sightings(C)[0].Time, Sandbox.World->GetTimeSeconds(), 0.1);
    }
    // From Defend, out of sight range at the start: it walks up, never fires and goes back to its post.
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        Place(C, 1, FVector2D(-1800.f, -600.f));
        Sandbox.Tick(30);
        const FVector Post = At(C, 1);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(1400.f, -600.f));
        const FGroupOrder Ahead = Order(EGroupOrder::Scout, FVector(1000.f, -600.f, 0.f));
        TestTrue(TEXT("scout"), C->GetCommands()->Issue(1, Ahead));
        Run(Sandbox, 30);
        TestTrue(TEXT("nothing seen yet"), Is(C, 1, EGroupOrder::Scout) && Sightings(C).Num() == 0);
        // Told again: what it goes back to is still the defence.
        TestTrue(TEXT("scout again"), C->GetCommands()->Issue(1, Ahead));
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::Scout); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("defends again"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("having gone forward"), At(C, 1).X - Post.X > 300.0);
        TestEqual(TEXT("one sighting"), Sightings(C).Num(), 1);
        TestEqual(TEXT("never fired"), Enemy->GetHitPoints(), Enemy->GetMaxHitPoints());
        Run(Sandbox, 360);
        TestTrue(TEXT("back at its post"), FVector::Dist2D(At(C, 1), Post) < 150.0);
    }
    // Hit by something nobody sees.
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FVector Start = At(C, 1);
        C->GetGroupAnchor(1)->ApplyHit(1);   // before the order: not this scout's contact
        TestTrue(TEXT("scout"), C->GetCommands()->Issue(1, Order(EGroupOrder::Scout, Start + FVector(1500.f, 0.f, 0.f))));
        Sandbox.Tick(60);
        TestTrue(TEXT("an old hit does not stop it"), Is(C, 1, EGroupOrder::Scout));
        const FVector Where = At(C, 1);
        C->GetGroupMembers(1).Last()->ApplyHit(1);
        Sandbox.Tick(1);
        TestTrue(TEXT("damage aborts"), Follows(C, 1, 0));
        if (!TestEqual(TEXT("marked"), Sightings(C).Num(), 1)) { return false; }
        TestTrue(TEXT("where the scout was"), FVector::Dist2D(Sightings(C)[0].At, Where) < 20.0);
    }
    // No contact.
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FVector Goal = At(C, 1) + FVector(1200.f, 0.f, 0.f);
        C->GetCommands()->Issue(1, Order(EGroupOrder::Scout, Goal));
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::Scout); ++i) { Sandbox.Tick(1); }
        TestTrue(TEXT("arrives and defends"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("there"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
        TestEqual(TEXT("nothing to report"), Sightings(C).Num(), 0);
    }
    // The order held before can no longer be carried out: its leader now follows the scout.
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("C1,M1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        FGroupOrder Behind = Order(EGroupOrder::Follow);
        Behind.Leader = 2;
        C->GetCommands()->Issue(1, Behind);
        C->GetCommands()->Issue(1, Order(EGroupOrder::Scout, At(C, 1) + FVector(1200.f, 0.f, 0.f)));
        Behind.Leader = 1;
        TestTrue(TEXT("its old leader follows the scout"), C->GetCommands()->Issue(2, Behind));
        C->GetGroupAnchor(1)->ApplyHit(1);
        Sandbox.Tick(1);
        TestTrue(TEXT("no ring of followers: it defends"), Is(C, 1, EGroupOrder::Defend));
    }
    return true;
}

ORDER_TEST(FEnemyMixTest, "Command.EnemyMix")
bool FEnemyMixTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    for (const EEnemyMix Mix : { EEnemyMix::Mixed, EEnemyMix::Stopped, EEnemyMix::StoppedFighting, EEnemyMix::Moving, EEnemyMix::MovingFighting })
    {
        for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { It->Destroy(); }
        Sandbox.GameMode->SetEnemyMix(Mix);
        Sandbox.GameMode->SpawnEnemies();
        TSet<EEnemyState> States;
        for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { States.Add(It->GetState()); }
        const FString What = FString::Printf(TEXT("mix %d"), static_cast<int32>(Mix));
        if (Mix == EEnemyMix::Mixed) { TestEqual(*What, States.Num(), 4); }
        else { TestTrue(*What, States.Num() == 1 && States.Contains(static_cast<EEnemyState>(static_cast<int32>(Mix) - 1))); }
    }
    return true;
}

ORDER_TEST(FMovingEnemyNoBlockTest, "Map.MovingEnemyIsNoBlock")
bool FMovingEnemyNoBlockTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { It->Destroy(); }
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    const FVector2D Spot = Map->GetPlan().StartZones[1].GetCenter();
    const auto Blocked = [Map, Spot]() { return !Map->GetPathfinder().IsWayOpen(Spot - FVector2D(500, 0), Spot + FVector2D(500, 0), 93.f); };
    TestFalse(TEXT("open before"), Blocked());
    ASandboxEnemy* Enemy = Sandbox.World->SpawnActor<ASandboxEnemy>(Map->GroundPoint(Spot) + FVector(0, 0, 60), FRotator::ZeroRotator);
    TestTrue(TEXT("a stopped enemy blocks"), Blocked());
    Enemy->SetState(EEnemyState::Moving);
    TestFalse(TEXT("a moving one does not"), Blocked());
    Enemy->SetState(EEnemyState::MovingFighting);
    TestFalse(TEXT("nor a moving fighter"), Blocked());
    Enemy->SetState(EEnemyState::StoppedFighting);
    TestTrue(TEXT("a stopped fighter blocks"), Blocked());
    return true;
}

ORDER_TEST(FNumbersTest, "Command.Numbers")
bool FNumbersTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    // The Commander second, so that numbers and group indices differ.
    if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("M1,C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const auto Chosen = [C](std::initializer_list<int32> Groups) { return C->GetRecipients() == TArray<int32>(Groups); };
    const int32 None = INDEX_NONE;

    TestEqual(TEXT("a match starts as the Commander"), C->GetActiveGroup(), 1);
    TestEqual(TEXT("1"), C->GroupForNumber(1), 0);
    TestEqual(TEXT("2"), C->GroupForNumber(2), 2);
    TestEqual(TEXT("3"), C->GroupForNumber(3), 3);
    TestEqual(TEXT("no fourth"), C->GroupForNumber(4), None);
    TestEqual(TEXT("0 is no group"), C->GroupForNumber(0), None);
    TestEqual(TEXT("the Commander has no number"), C->NumberForGroup(1), 0);
    TestEqual(TEXT("the last group"), C->NumberForGroup(3), 3);

    C->TapNumber(2, false, 0.0);
    TestTrue(TEXT("a tap selects"), Chosen({ 2 }));
    TestEqual(TEXT("control unchanged"), C->GetActiveGroup(), 1);
    C->TapNumber(1, true, 1.0);
    TestTrue(TEXT("Shift adds"), Chosen({ 0, 2 }));
    C->TapNumber(1, true, 1.1);
    TestTrue(TEXT("Shift removes"), Chosen({ 2 }));
    TestEqual(TEXT("Shift twice takes nobody over"), C->GetActiveGroup(), 1);
    C->TapNumber(1, false, 1.2);
    TestEqual(TEXT("nor does a tap after Shift"), C->GetActiveGroup(), 1);
    C->TapNumber(0, false, 2.0);
    TestTrue(TEXT("0 selects all but the Commander"), Chosen({ 0, 2, 3 }));

    C->TapNumber(2, false, 10.0);
    C->TapNumber(2, false, 10.4);
    TestEqual(TEXT("two slow taps only select"), C->GetActiveGroup(), 1);
    TestTrue(TEXT("still selected"), Chosen({ 2 }));
    C->TapNumber(2, false, 20.0);
    C->TapNumber(3, false, 20.1);
    C->TapNumber(2, false, 20.2);
    TestEqual(TEXT("another number in between breaks the double tap"), C->GetActiveGroup(), 1);

    C->TapNumber(2, false, 30.0);
    C->TapNumber(2, false, 30.2);
    TestEqual(TEXT("a double tap takes control"), C->GetActiveGroup(), 2);
    TestTrue(TEXT("its anchor possessed"), C->GetPawn() == C->GetGroupAnchor(2));
    TestEqual(TEXT("selection empty"), C->GetRecipients().Num(), 0);
    TestTrue(TEXT("the Commander defends"), Is(C, 1, EGroupOrder::Defend));
    TestTrue(TEXT("where it was left"), FVector::Dist2D(C->GetCommands()->GetOrder(1).Goal, At(C, 1)) < 1.0);
    C->TapNumber(2, false, 31.0);
    TestEqual(TEXT("the controlled group cannot be selected"), C->GetRecipients().Num(), 0);
    C->TapNumber(0, false, 32.0);
    TestTrue(TEXT("0 skips the controlled group and the Commander"), Chosen({ 0, 3 }));

    // Click, box and the wheel skip the Commander too.
    C->ClickRecipient(1, false);
    TestTrue(TEXT("a click on the Commander does nothing"), Chosen({ 0, 3 }));
    C->ClickRecipient(1, true);
    C->ToggleCommandGroup(1);
    TestTrue(TEXT("nor can it be added"), Chosen({ 0, 3 }));
    C->BoxRecipients({ 0, 1 }, false);
    TestTrue(TEXT("a box skips it"), Chosen({ 0 }));
    const auto Flat = [](const FVector& W, FVector2D& S) { S = FVector2D(W); return true; };
    TestTrue(TEXT("and does not list it"), C->GroupsInBox(FBox2D(FVector2D(-5000, -5000), FVector2D(5000, 5000)), Flat) == TArray<int32>({ 0, 3 }));

    C->GetGroupAnchor(2)->SetActorLocation(C->GetGroupAnchor(2)->GetActorLocation() + FVector(300.f, 0.f, 0.f));
    const FVector Stood = At(C, 2);
    C->TakeCommander();
    TestEqual(TEXT("Tab takes the Commander"), C->GetActiveGroup(), 1);
    TestTrue(TEXT("the group left defends"), Is(C, 2, EGroupOrder::Defend));
    TestTrue(TEXT("where it stands"), FVector::Dist2D(C->GetCommands()->GetOrder(2).Goal, Stood) < 1.0);

    C->ClickRecipient(0, false);
    C->TapNumber(7, false, 40.0);
    C->TapNumber(7, false, 40.1);
    TestTrue(TEXT("a number with no group changes nothing"), C->GetActiveGroup() == 1 && Chosen({ 0 }));
    for (ASandboxDummy* Member : C->GetGroupMembers(3)) { Member->Destroy(); }
    Sandbox.Tick(5);
    C->TapNumber(3, false, 50.0);
    C->TapNumber(3, false, 50.1);
    TestTrue(TEXT("nor does a wiped group"), C->GetActiveGroup() == 1 && Chosen({ 0 }));

    C->TapNumber(2, false, 60.0);
    C->TapNumber(2, false, 60.1);
    for (ASandboxDummy* Member : C->GetGroupMembers(2)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestEqual(TEXT("the controlled group wiped out: back to the Commander"), C->GetActiveGroup(), 1);

    C->TapNumber(1, false, 70.0);
    C->TapNumber(1, false, 70.1);
    C->GetGroupAnchor(1)->ApplyHit(1000);
    Sandbox.Tick(5);
    TestEqual(TEXT("numbers stay without the Commander"), C->GroupForNumber(2), 2);
    TestEqual(TEXT("as before"), C->NumberForGroup(1), 0);
    C->TakeCommander();
    TestEqual(TEXT("Tab keeps control"), C->GetActiveGroup(), 0);
    TestFalse(TEXT("and says why"), C->GetNotice().IsEmpty());
    return true;
}

// The keys themselves: 0-7 and Tab are bound, and the old selection keys are not.
ORDER_TEST(FNumberKeysTest, "Command.NumberKeys")
bool FNumberKeysTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    // The engine has set the input up by now; a second set-up would bind every key twice.
    if (!TestNotNull(TEXT("input"), C->InputComponent.Get())) { return false; }
    const auto Press = [C](const FKey& Key)
    {
        int32 Bound = 0;
        for (FInputKeyBinding& Binding : C->InputComponent->KeyBindings)
        {
            if (Binding.Chord.Key == Key && Binding.KeyEvent == IE_Pressed) { Binding.KeyDelegate.Execute(Key); ++Bound; }
        }
        return Bound;
    };
    for (const FKey& Key : { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Tab })
    {
        TestEqual(Key.ToString() + TEXT(" is bound once"), Press(Key), 1);
    }
    for (const FKey& Key : { EKeys::Eight, EKeys::Nine, EKeys::R }) { TestEqual(Key.ToString() + TEXT(" is free"), Press(Key), 0); }
    for (const FInputActionKeyMapping& Mapping : GetDefault<UInputSettings>()->GetActionMappings())
    {
        TestFalse(Mapping.ActionName.ToString() + TEXT(" is gone"), Mapping.ActionName.ToString().StartsWith(TEXT("Select")) && Mapping.Key.IsDigital() && !Mapping.Key.IsGamepadKey());
    }

    Sandbox.Tick(200);   // the notices of those presses are gone
    Press(EKeys::Zero);
    TestEqual(TEXT("0 selects both"), C->GetRecipients().Num(), 2);
    Press(EKeys::Two);
    TestTrue(TEXT("2 selects the second"), C->GetRecipients() == TArray<int32>({ 2 }));
    Press(EKeys::Two);
    TestEqual(TEXT("twice takes it"), C->GetActiveGroup(), 2);
    Press(EKeys::Tab);
    TestEqual(TEXT("Tab returns"), C->GetActiveGroup(), 0);
    TestTrue(TEXT("without a word"), C->GetNotice().IsEmpty());
    Press(EKeys::One);
    Press(EKeys::Tab);
    TestEqual(TEXT("Tab as the Commander stays"), C->GetActiveGroup(), 0);
    TestEqual(TEXT("and says so"), C->GetNotice(), FString(TEXT("You already control the Commander")));
    TestTrue(TEXT("keeping the selection"), C->GetRecipients() == TArray<int32>({ 1 }));
    Press(EKeys::Two);
    Press(EKeys::Two);
    TestEqual(TEXT("off to another group"), C->GetActiveGroup(), 2);
    TestTrue(TEXT("which ends that notice"), C->GetNotice().IsEmpty());
    return true;
}

ORDER_TEST(FNeedsCommanderTest, "Command.NeedsCommander")
bool FNeedsCommanderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterTeamBuilder();
    C->BuilderRemove(ESkirmishSelectionType::Commander);
    C->BuilderAdd(ESkirmishSelectionType::MediumGroup);
    TestFalse(TEXT("no start without a Commander"), C->BuilderStart());
    TestTrue(TEXT("still building"), C->IsInTeamBuilder());
    C->BuilderAdd(ESkirmishSelectionType::Commander);
    TestTrue(TEXT("with one it starts"), C->BuilderStart());
    Sandbox.Tick(5);
    TestEqual(TEXT("as the Commander, wherever it was picked"), C->GetActiveGroup(), C->GetCommanderGroup());
    return true;
}

namespace
{
    FSandboxAim Aimed(ESandboxAim Kind, const FVector& Point, int32 Group = INDEX_NONE, ASandboxEnemy* Enemy = nullptr)
    {
        FSandboxAim Aim;
        Aim.Kind = Kind; Aim.Point = Point; Aim.Group = Group; Aim.Enemy = Enemy;
        return Aim;
    }

    FSandboxAim OnGround(float X, float Y) { return Aimed(ESandboxAim::Ground, FVector(X, Y, 0.f)); }

    void Select(ASandboxController* C, std::initializer_list<int32> Groups)
    {
        C->ClickRecipient(INDEX_NONE, false);
        for (const int32 Group : Groups) { C->ToggleCommandGroup(Group); }
    }

    FString OrdersText(const ASandboxController* C)
    {
        FString Out;
        for (int32 Group = 0; Group < C->GetGroupCount(); ++Group)
        {
            const FGroupOrder& Held = C->GetCommands()->GetOrder(Group);
            Out += FString::Printf(TEXT("%s %s %d|"), GroupOrderName(Held.Kind), *Held.Goal.ToString(), Held.Leader);
        }
        return Out;
    }

    constexpr EOrderVerb Verbs[] = { EOrderVerb::Smart, EOrderVerb::AttackMove, EOrderVerb::Defend, EOrderVerb::Scout };
    constexpr EGroupOrder VerbKinds[] = { EGroupOrder::Move, EGroupOrder::AttackMove, EGroupOrder::Defend, EGroupOrder::Scout };
    const TCHAR* VerbNames[] = { TEXT("Move"), TEXT("Attack-move"), TEXT("defend"), TEXT("scout") };
}

ORDER_TEST(FGestureTest, "Command.Gesture")
bool FGestureTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const auto Nobody = [this, C](const TCHAR* After)
    {
        TestEqual(FString::Printf(TEXT("%s: selection cleared"), After), C->GetRecipients().Num(), 0);
    };

    // Each verb on ground, facing as dragged.
    for (int32 i = 0; i < 4; ++i)
    {
        const FString What = VerbNames[i];
        Select(C, { 1, 2 });
        const FSandboxAim Ground = OnGround(400.f, -300.f);
        bool bValid = false;
        const FString Prompt = C->DescribeOrder(Ground, bValid, Verbs[i]);
        TestTrue(What + TEXT(": the prompt names the verb, got ") + Prompt, bValid && Prompt.Contains(VerbNames[i]));
        C->BeginOrder(Ground, Verbs[i]);
        C->DragOrder(Ground.Point + FVector(0.f, 500.f, 0.f));
        TestTrue(What + TEXT(": ordered"), C->EndOrder());
        for (const int32 Group : { 1, 2 })
        {
            const FGroupOrder& Held = C->GetCommands()->GetOrder(Group);
            TestTrue(What + TEXT(": the order"), Held.Kind == VerbKinds[i]);
            TestEqual(What + TEXT(": the facing"), Held.Yaw.Get(-999.f), 90.f, 0.5f);
        }
        TestTrue(What + TEXT(": not group 3"), Is(C, 3, EGroupOrder::Defend));
        Nobody(VerbNames[i]);
    }

    // At an enemy: Smart attacks it, the others go to the ground beside it.
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(600.f, -600.f));
    const FSandboxAim AtEnemy = Aimed(ESandboxAim::Enemy, Enemy->GetActorLocation(), INDEX_NONE, Enemy);
    Select(C, { 1 });
    C->BeginOrder(AtEnemy);
    TestFalse(TEXT("an attack is not placed"), C->IsPlacing());
    TestTrue(TEXT("attack"), C->EndOrder());
    TestTrue(TEXT("the target"), Is(C, 1, EGroupOrder::AttackTarget) && C->GetCommands()->GetOrder(1).Target == Enemy);
    Nobody(TEXT("attack"));
    for (int32 i = 1; i < 4; ++i)
    {
        const FString What = FString(VerbNames[i]) + TEXT(" at an enemy");
        Select(C, { 1 });
        bool bValid = false;
        TestTrue(What + TEXT(": prompt"), C->DescribeOrder(AtEnemy, bValid, Verbs[i]).Contains(VerbNames[i]) && bValid);
        C->BeginOrder(AtEnemy, Verbs[i]);
        TestTrue(What + TEXT(": placed"), C->IsPlacing());
        // The crosshair on a body meets the ground beyond it: resting there is not a drag.
        C->DragOrder(AtEnemy.Point + FVector(0.f, 300.f, 0.f));
        TestTrue(What + TEXT(": ordered"), C->EndOrder());
        const FGroupOrder& Held = C->GetCommands()->GetOrder(1);
        const double Away = FVector::Dist2D(Held.Goal, Enemy->GetActorLocation());
        TestTrue(What + TEXT(": the order"), Held.Kind == VerbKinds[i]);
        TestTrue(FString::Printf(TEXT("%s: beside it (%.0f cm)"), *What, Away), Away > 80.0 && Away < 500.0);
        TestTrue(What + TEXT(": on the ground"), FMath::Abs(Held.Goal.Z) < 20.0);
        TestTrue(What + TEXT(": no facing was forced"), FMath::Abs(FMath::FindDeltaAngleDegrees(Held.Yaw.Get(-999.f), 90.f)) > 20.f);
        Nobody(*What);
    }
    // Moving the pointer from there does face.
    Select(C, { 1 });
    C->BeginOrder(AtEnemy, EOrderVerb::Defend);
    C->DragOrder(AtEnemy.Point + FVector(0.f, 300.f, 0.f));
    C->DragOrder(AtEnemy.Point + FVector(0.f, 800.f, 0.f));
    TestTrue(TEXT("dragged from an enemy"), C->EndOrder());
    TestEqual(TEXT("faces the drag"), C->GetCommands()->GetOrder(1).Yaw.Get(-999.f), 90.f, 0.5f);
    Enemy->Destroy();
    Sandbox.Tick(5);

    // At a friendly group: Smart follows it, and no ring of followers.
    Select(C, { 2 });
    C->BeginOrder(Aimed(ESandboxAim::Friendly, At(C, 1), 1));
    TestTrue(TEXT("follow"), C->EndOrder());
    TestTrue(TEXT("its leader"), Follows(C, 2, 1));
    Nobody(TEXT("follow a group"));
    Select(C, { 1 });
    FString Before = OrdersText(C);
    C->BeginOrder(Aimed(ESandboxAim::Friendly, At(C, 2), 2));
    TestFalse(TEXT("a follow cycle is refused"), C->EndOrder());
    TestEqual(TEXT("and changes nothing"), OrdersText(C), Before);
    // The other verbs go to where the friend stands.
    Select(C, { 1 });
    const FVector Friend = At(C, 3);
    C->BeginOrder(Aimed(ESandboxAim::Friendly, Friend, 3), EOrderVerb::Defend);
    TestTrue(TEXT("defend by a friend"), C->EndOrder() && Is(C, 1, EGroupOrder::Defend));
    TestTrue(TEXT("near it"), FVector::Dist2D(C->GetCommands()->GetOrder(1).Goal, Friend) < 500.0);

    // Nothing selected.
    Before = OrdersText(C);
    const auto Refused = [&](const TCHAR* What, TFunctionRef<void()> Act)
    {
        Sandbox.Tick(200);   // the last notice is gone
        Before = OrdersText(C);
        Act();
        TestEqual(FString(What) + TEXT(": nothing changes"), OrdersText(C), Before);
        TestFalse(FString(What) + TEXT(": a notice says why"), C->GetNotice().IsEmpty());
    };
    Select(C, {});
    for (const EOrderVerb Verb : Verbs)
    {
        Refused(TEXT("order with nobody"), [&]() { C->BeginOrder(OnGround(0.f, 0.f), Verb); TestFalse(TEXT("nobody"), C->EndOrder()); });
    }
    Refused(TEXT("X with nobody"), [C]() { C->StopSelected(); });
    Refused(TEXT("F with nobody"), [C]() { C->FollowCommander(); });
    TestTrue(TEXT("says to select a group"), C->SelectHint().StartsWith(TEXT("Select a group first")));

    // X and F.
    Select(C, { 1, 2 });
    C->GetCommands()->Issue(3, Order(EGroupOrder::Move, FVector(800.f, 600.f, 0.f)));
    C->StopSelected();
    TestTrue(TEXT("X defends"), Is(C, 1, EGroupOrder::Defend) && Is(C, 2, EGroupOrder::Defend) && Is(C, 3, EGroupOrder::Move));
    TestTrue(TEXT("where each stands"), FVector::Dist2D(C->GetCommands()->GetOrder(2).Goal, At(C, 2)) < 1.0);
    Nobody(TEXT("X"));
    Select(C, { 1, 2 });
    C->FollowCommander();
    TestTrue(TEXT("F follows the Commander"), Follows(C, 1, 0) && Follows(C, 2, 0));
    Nobody(TEXT("F"));
    Select(C, { 1, 2 });
    C->FollowCommander();
    TestTrue(TEXT("F again keeps following"), Follows(C, 1, 0) && Follows(C, 2, 0));
    Nobody(TEXT("F again"));

    // H: the recipients, all one way.
    const UGroupCommandComponent* Commands = C->GetCommands();
    C->GetCommands()->SetHoldFire(1, true);
    Select(C, { 1, 2 });
    C->ToggleHoldFire();
    TestEqual(TEXT("H says so"), C->GetNotice(), FString(TEXT("1, 2: holding fire")));
    TestTrue(TEXT("one holding: both hold"), Commands->IsHoldingFire(1) && Commands->IsHoldingFire(2) && !Commands->IsHoldingFire(0));
    Nobody(TEXT("H"));
    Select(C, { 1, 2 });
    C->ToggleHoldFire();
    TestEqual(TEXT("and when it is off"), C->GetNotice(), FString(TEXT("1, 2: free to fire")));
    TestTrue(TEXT("again: both fire"), !Commands->IsHoldingFire(1) && !Commands->IsHoldingFire(2));
    Select(C, {});
    C->ToggleHoldFire();
    TestEqual(TEXT("H names the controlled group"), C->GetNotice(), FString(TEXT("C: holding fire")));
    TestTrue(TEXT("nobody selected: the controlled group"), Commands->IsHoldingFire(0) && !Commands->IsHoldingFire(1));
    C->ToggleHoldFire();
    TestFalse(TEXT("and back"), Commands->IsHoldingFire(0));

    // A target gone while the button is held.
    Sandbox.Tick(200);
    ASandboxEnemy* Doomed = SpawnEnemy(Sandbox, FVector2D(600.f, -600.f));
    Select(C, { 1 });
    C->BeginOrder(Aimed(ESandboxAim::Enemy, Doomed->GetActorLocation(), INDEX_NONE, Doomed));
    Doomed->Destroy();
    Refused(TEXT("target lost"), [&]() { TestFalse(TEXT("no order"), C->EndOrder()); });

    // Gestures that are dropped, and a second key while one is held.
    Select(C, { 1, 2 });
    Before = OrdersText(C);
    const auto Dropped = [&](const TCHAR* How, TFunctionRef<void()> Cancel)
    {
        C->BeginOrder(OnGround(500.f, 500.f), EOrderVerb::AttackMove);
        Cancel();
        TestFalse(FString(How) + TEXT(": release does nothing"), C->EndOrder());
        TestEqual(FString(How) + TEXT(": orders unchanged"), OrdersText(C), Before);
    };
    Dropped(TEXT("lost focus"), [C]() { C->FlushPressedKeys(); });
    Dropped(TEXT("Esc"), [C]() { C->CancelPressed(); });
    Dropped(TEXT("to tactical"), [C]() { C->TacticalPressed(0.0); });
    Dropped(TEXT("from tactical"), [C]() { C->TacticalReleased(1.0); });
    C->BeginOrder(OnGround(400.f, -300.f), EOrderVerb::Defend);
    C->BeginOrder(OnGround(-1000.f, 1000.f), EOrderVerb::Scout);
    TestTrue(TEXT("the first key's order"), C->EndOrder() && Is(C, 1, EGroupOrder::Defend));
    TestTrue(TEXT("at the first key's place"), C->GetCommands()->GetOrder(1).Goal.X > 0.0);

    // A recipient lost while the button is held.
    Select(C, { 1, 2 });
    C->BeginOrder(OnGround(400.f, -300.f), EOrderVerb::AttackMove);
    for (ASandboxDummy* Member : C->GetGroupMembers(1)) { Member->Destroy(); }
    Sandbox.Tick(5);
    TestTrue(TEXT("the other is ordered"), C->EndOrder() && Is(C, 2, EGroupOrder::AttackMove));
    return true;
}

// What an order would do stays on the screen beside a notice, and the hint to select a group goes once one is.
ORDER_TEST(FPromptBesideNoticeTest, "Command.PromptBesideNotice")
bool FPromptBesideNoticeTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    bool bValid = false;
    const TPair<const TCHAR*, TFunction<void()>> Ways[] = {
        { TEXT("a number key"), [C]() { C->TapNumber(1, false, 100.0); } },
        { TEXT("Shift and a number"), [C]() { C->TapNumber(1, true, 200.0); } },
        { TEXT("0"), [C]() { C->TapNumber(0, false, 300.0); } },
        { TEXT("a click"), [C]() { C->ClickRecipient(1, false); } },
        { TEXT("a box"), [C]() { C->BoxRecipients({ 1, 2 }, false); } } };
    for (const TPair<const TCHAR*, TFunction<void()>>& Way : Ways)
    {
        Select(C, {});
        C->StopSelected();
        TestTrue(FString(Way.Key) + TEXT(": the hint first"), C->GetNotice() == C->SelectHint());
        Way.Value();
        TestTrue(FString(Way.Key) + TEXT(" ends the hint"), C->GetRecipients().Num() > 0 && C->GetNotice().IsEmpty());
        C->StopSelected();
        TestTrue(FString(Way.Key) + TEXT(": gone for good"), C->GetRecipients().Num() == 0 && C->GetNotice().IsEmpty());
    }

    // Another notice outlasts a selection, and hides nothing.
    Select(C, { 2 });
    C->ToggleHoldFire();
    const FString Held = TEXT("2: holding fire");
    TestTrue(TEXT("nobody selected: no prompt"), C->OrderPrompt(bValid).IsEmpty());
    Select(C, { 1 });
    TestEqual(TEXT("the notice stays"), C->GetNotice(), Held);
    TestFalse(TEXT("a prompt beside it"), C->OrderPrompt(bValid).IsEmpty());
    C->BeginOrder(OnGround(400.f, -300.f), EOrderVerb::Defend);
    C->UpdateOrderPreview();
    TestEqual(TEXT("placing"), C->OrderPrompt(bValid), FString(TEXT("Release to defend; drag to face")));
    TestTrue(TEXT("can be given"), bValid);
    C->CancelPressed();
    C->BeginOrder(OnGround(9000.f, 0.f));
    C->UpdateOrderPreview();
    const FString Blocked = C->OrderPrompt(bValid);
    TestTrue(TEXT("why not: ") + Blocked, Blocked.StartsWith(TEXT("X  ")) && Blocked.Len() > 3 && !bValid);
    TestEqual(TEXT("and the notice is still there"), C->GetNotice(), Held);
    return true;
}

// Crouch is a held key. Losing the keyboard, to the match menu or another window, lets go of it like any other.
ORDER_TEST(FCrouchLetGoTest, "Command.CrouchLetGoWithTheKeys")
bool FCrouchLetGoTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->StartCrouch();
    Sandbox.Tick(5);
    TestTrue(TEXT("crouched"), C->GetGroupAnchor(0)->bIsCrouched);
    C->FlushPressedKeys();
    Sandbox.Tick(5);
    TestFalse(TEXT("stands again"), C->GetGroupAnchor(0)->bIsCrouched);
    return true;
}

// Told to attack, a group on hold fire attacks. No other order touches the switch.
ORDER_TEST(FAttackEndsHoldFireTest, "Command.AttackEndsHoldFire")
bool FAttackEndsHoldFireTest::RunTest(const FString&)
{
    for (const bool bTarget : { false, true })
    {
        const FString What = bTarget ? TEXT("attack target") : TEXT("attack-move");
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const UGroupCommandComponent* Commands = C->GetCommands();
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(600.f, -600.f));
        Select(C, { 1, 3 });
        C->ToggleHoldFire();
        Select(C, { 1, 2 });
        C->BeginOrder(bTarget ? Aimed(ESandboxAim::Enemy, Enemy->GetActorLocation(), INDEX_NONE, Enemy) : OnGround(600.f, -300.f),
            bTarget ? EOrderVerb::Smart : EOrderVerb::AttackMove);
        TestTrue(What + TEXT(": ordered"), C->EndOrder());
        TestFalse(What + TEXT(": hold fire is off"), Commands->IsHoldingFire(1));
        TestTrue(What + TEXT(": not for a group that got no order"), Commands->IsHoldingFire(3));
        TestEqual(What + TEXT(": the notice names the group released"), C->GetNotice(), FString(TEXT("1: attacking, hold fire off")));
        C->GetCommands()->SetHoldFire(2, true);   // so that any damage is group 1's
        C->GetCommands()->SetHoldFire(0, true);
        for (int32 i = 0; i < 900 && !IsGone(Enemy) && Enemy->GetHitPoints() == Enemy->GetMaxHitPoints(); ++i) { Run(Sandbox, 1); }
        TestTrue(What + TEXT(": it attacks"), IsGone(Enemy) || Enemy->GetHitPoints() < Enemy->GetMaxHitPoints());

        Sandbox.Tick(200);
        Select(C, { 1 });
        C->BeginOrder(OnGround(-600.f, -300.f), EOrderVerb::AttackMove);
        TestTrue(What + TEXT(": again"), C->EndOrder());
        TestTrue(What + TEXT(": nothing to say when it was off"), C->GetNotice().IsEmpty());
    }

    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->GetCommands()->SetHoldFire(1, true);
    const FVector Goal(500.f, -300.f, 0.f);
    for (const EGroupOrder Kind : { EGroupOrder::Move, EGroupOrder::Defend, EGroupOrder::Scout })
    {
        TestTrue(TEXT("ordered"), C->GetCommands()->Issue(1, Order(Kind, Goal)));
        TestTrue(FString(GroupOrderName(Kind)) + TEXT(" keeps hold fire"), C->GetCommands()->IsHoldingFire(1));
    }
    Select(C, { 1 });
    C->FollowCommander();
    TestTrue(TEXT("Follow keeps it"), Follows(C, 1, 0) && C->GetCommands()->IsHoldingFire(1));
    TestFalse(TEXT("a refused attack"), C->GetCommands()->Issue(1, Attack(nullptr)));
    TestTrue(TEXT("keeps it"), C->GetCommands()->IsHoldingFire(1));

    // A scout going back to its attack was not told to attack anew.
    C->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, FVector(1500.f, -600.f, 0.f)));
    C->GetCommands()->SetHoldFire(1, true);
    C->GetCommands()->Issue(1, Order(EGroupOrder::Scout, Goal));
    ASandboxEnemy* Seen = SpawnEnemy(Sandbox, FVector2D(At(C, 1).X + 800.f, At(C, 1).Y));
    Run(Sandbox, 5);
    TestTrue(TEXT("back to its attack-move"), Is(C, 1, EGroupOrder::AttackMove));
    TestTrue(TEXT("still holding fire"), C->GetCommands()->IsHoldingFire(1));
    TestTrue(TEXT("in its members too"), C->GetGroupAnchor(1)->GetFireRule() == EFireRule::None);
    TestNotNull(TEXT("the enemy seen"), Seen);
    return true;
}

// F must never stop the Commander. No key can select it, so the flag is moved onto a group already selected.
ORDER_TEST(FFollowSparesCommanderTest, "Command.FollowSparesCommander")
bool FFollowSparesCommanderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FVector Goal(800.f, 600.f, 0.f);
    Select(C, { 2 });
    C->GetCommands()->Issue(2, Order(EGroupOrder::Move, Goal));
    C->GetGroupAnchor(0)->SetCommander(false);
    C->GetGroupAnchor(2)->SetCommander(true);
    TestTrue(TEXT("only the Commander is selected"), C->GetRecipients() == TArray<int32>({ 2 }) && C->GetCommanderGroup() == 2);
    C->FollowCommander();
    TestTrue(TEXT("it keeps its move"), Is(C, 2, EGroupOrder::Move) && C->GetGroupAnchor(2)->HasMoveOrder());
    TestFalse(TEXT("and says why"), C->GetNotice().IsEmpty());

    Select(C, { 1 });
    C->ToggleCommandGroup(2);   // no effect: the Commander
    C->FollowCommander();
    TestTrue(TEXT("the others follow it"), Follows(C, 1, 2));
    TestTrue(TEXT("it still moves"), Is(C, 2, EGroupOrder::Move));
    return true;
}

// The keys themselves: each order is bound, a release only ends its own key's gesture, and the old keys do nothing.
ORDER_TEST(FOrderKeysTest, "Command.OrderKeys")
bool FOrderKeysTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    if (!TestNotNull(TEXT("input"), C->InputComponent.Get())) { return false; }
    const auto Fire = [C](const FKey& Key, EInputEvent Event)
    {
        int32 Bound = 0;
        for (FInputKeyBinding& Binding : C->InputComponent->KeyBindings)
        {
            if (Binding.Chord.Key == Key && Binding.KeyEvent == Event) { Binding.KeyDelegate.Execute(Key); ++Bound; }
        }
        return Bound;
    };
    for (const FKey& Key : { EKeys::RightMouseButton, EKeys::E, EKeys::C, EKeys::V, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_DPad_Up })
    {
        TestEqual(Key.ToString() + TEXT(" press"), Fire(Key, IE_Pressed), 1);
        TestEqual(Key.ToString() + TEXT(" release"), Fire(Key, IE_Released), 1);
    }
    for (const FKey& Key : { EKeys::X, EKeys::F, EKeys::H, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_FaceButton_Top })
    {
        TestEqual(Key.ToString() + TEXT(" is bound"), Fire(Key, IE_Pressed), 1);
    }
    for (const FKey& Key : { EKeys::Z, EKeys::G, EKeys::B, EKeys::Gamepad_DPad_Down }) { TestEqual(Key.ToString() + TEXT(" is free"), Fire(Key, IE_Pressed), 0); }
    for (const FInputActionKeyMapping& Mapping : GetDefault<UInputSettings>()->GetActionMappings())
    {
        const FString Name = Mapping.ActionName.ToString();
        TestFalse(Name + TEXT(" is gone"), Name.StartsWith(TEXT("Stance")) || Name == TEXT("MoveOrder") || Name == TEXT("ToggleFollow"));
    }

    // Look at the floor ahead, so that a key has something to aim at.
    C->SetControlRotation(FRotator(-40.f, 0.f, 0.f));
    Sandbox.Tick(30);
    C->SetControlRotation(FRotator(-40.f, 0.f, 0.f));
    if (C->PlayerCameraManager) { C->PlayerCameraManager->UpdateCamera(0.1f); }
    C->ClickRecipient(1, false);
    Fire(EKeys::E, IE_Pressed);
    if (!TestNotNull(TEXT("E holds a gesture"), C->GetPressAim())) { return false; }
    Fire(EKeys::C, IE_Pressed);
    Fire(EKeys::C, IE_Released);
    TestNotNull(TEXT("another key's release leaves it"), C->GetPressAim());
    TestTrue(TEXT("nothing issued yet"), Is(C, 1, EGroupOrder::Defend));
    Fire(EKeys::E, IE_Released);
    TestTrue(TEXT("E attack-moves"), Is(C, 1, EGroupOrder::AttackMove));

    const FString Keys = ASandboxController::ControlHints(false);
    for (const TCHAR* Part : { TEXT("Left click attack"), TEXT("Right click"), TEXT("E attack-move"), TEXT("C defend"), TEXT("V scout"), TEXT("X stop"), TEXT("F follow"), TEXT("H hold fire"), TEXT("Q tactical view"), TEXT("menu") })
    {
        TestTrue(FString::Printf(TEXT("keyboard hints name %s"), Part), Keys.Contains(Part));
    }
    const FString Pad = ASandboxController::ControlHints(true);
    for (const TCHAR* Part : { TEXT("RT / X"), TEXT("D-pad up attack-move"), TEXT("D-pad left stop"), TEXT("Y follow") })
    {
        TestTrue(FString::Printf(TEXT("pad hints name %s"), Part), Pad.Contains(Part));
    }
    return true;
}

namespace
{
    // Runs the world and counts the shots each unit fires.
    TMap<const AActor*, int32> CountShots(FSandboxTestWorld& Sandbox, int32 Frames)
    {
        TMap<const AActor*, int32> Fired;
        TSet<const ASandboxProjectile*> Seen;
        for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { Seen.Add(*It); }
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Run(Sandbox, 1);
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It)
            {
                if (!Seen.Contains(*It)) { Seen.Add(*It); ++Fired.FindOrAdd(It->GetOwner()); }
            }
        }
        return Fired;
    }

    int32 ShotsInAir(FSandboxTestWorld& Sandbox)
    {
        int32 Count = 0;
        for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { ++Count; }
        return Count;
    }

    bool IsUnhurt(const ASandboxEnemy* Enemy) { return Enemy->GetHitPoints() == Enemy->GetMaxHitPoints(); }

    // Turns the view so that the crosshair is on At.
    void LookAt(FSandboxTestWorld& Sandbox, const FVector& Where)
    {
        ASandboxController* C = Sandbox.Controller;
        for (int32 i = 0; i < 20; ++i)
        {
            FVector Eye; FRotator Look;
            C->GetPlayerViewPoint(Eye, Look);
            C->SetControlRotation((Where - Eye).Rotation());
            Run(Sandbox, 1);
            if (C->PlayerCameraManager) { C->PlayerCameraManager->UpdateCamera(1.f / 60.f); }
        }
    }
}

ORDER_TEST(FManualAttackTest, "Command.ManualAttack")
bool FManualAttackTest::RunTest(const FString&)
{
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(1, true);
        ASandboxDummy* Commander = C->GetGroupAnchor(0);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(At(C, 0).X + 600.f, At(C, 0).Y));
        Run(Sandbox, 120);
        TestTrue(TEXT("the Commander under the player's hands does not attack"), IsUnhurt(Enemy));
        TestTrue(TEXT("it has no fire rule"), Commander->GetFireRule() == EFireRule::None);
        TestTrue(TEXT("it attacks when told"), Commander->AttackToward(Enemy->GetActorLocation()));
        TestFalse(TEXT("not again within the interval"), Commander->AttackToward(Enemy->GetActorLocation()));
        Run(Sandbox, 50);
        TestEqual(TEXT("one hit"), Enemy->GetMaxHitPoints() - Enemy->GetHitPoints(), Commander->GetStats().RangedDamage);
        TestFalse(TEXT("still within it"), Commander->AttackToward(Enemy->GetActorLocation()));
        Run(Sandbox, 15);
        TestTrue(TEXT("again after it"), Commander->AttackToward(Enemy->GetActorLocation()));
        Run(Sandbox, 65);

        // Beyond the 10 m of the ranged attack the shot is spent.
        Enemy->Destroy();
        ASandboxEnemy* Far = SpawnEnemy(Sandbox, FVector2D(At(C, 0).X + 1400.f, At(C, 0).Y));
        TestTrue(TEXT("fires at a far one"), Commander->AttackToward(Far->GetActorLocation()));
        // Timers do not run in a bare test world, so read how far the shot gets before its life is over.
        for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It)
        {
            const double Reach = FVector::Dist2D(It->GetActorLocation(), At(C, 0)) + It->GetLifeSpan() * It->GetVelocity().Size();
            TestEqual(TEXT("whose shot ends at its range"), Reach, static_cast<double>(Commander->GetStats().RangedRangeCm), 60.0);
        }
        Run(Sandbox, 65);
        Far->Destroy();

        // Aimed at one that walks across, the shot meets it.
        ASandboxEnemy* Walker = SpawnEnemy(Sandbox, FVector2D(At(C, 0).X + 800.f, At(C, 0).Y));
        Walker->SetState(EEnemyState::Moving);
        Run(Sandbox, 30);
        TestTrue(TEXT("walking"), Walker->GetVelocity().Size2D() > 100.0);
        TestTrue(TEXT("fires at the walker"), Commander->AttackToward(Walker->GetActorLocation()));
        Run(Sandbox, 60);
        TestFalse(TEXT("and hits it"), IsUnhurt(Walker));
    }
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        C->SelectGroup(1);
        const ASandboxDummy* Anchor = C->GetGroupAnchor(1);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(At(C, 1).X + 500.f, At(C, 1).Y));
        const TMap<const AActor*, int32> Fired = CountShots(Sandbox, 120);
        TestFalse(TEXT("the lead unit waits for the player"), Fired.Contains(Anchor));
        TestEqual(TEXT("the other two shoot at will"), Fired.Num(), 2);
        TestFalse(TEXT("and hit"), IsUnhurt(Enemy));

        C->GetCommands()->SetHoldFire(1, true);
        Run(Sandbox, 60);
        const int32 Hp = Enemy->GetHitPoints();
        Run(Sandbox, 120);
        TestEqual(TEXT("on hold fire they do not"), Enemy->GetHitPoints(), Hp);
        TestTrue(TEXT("the player still can"), C->GetGroupAnchor(1)->AttackToward(Enemy->GetActorLocation()));
        Run(Sandbox, 60);
        TestTrue(TEXT("and hits"), Enemy->GetHitPoints() < Hp);
        TestTrue(TEXT("which does not end hold fire"), C->GetCommands()->IsHoldingFire(1));
    }
    {
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        C->SelectGroup(1);
        ASandboxDummy* Brute = C->GetGroupAnchor(1);
        const FVector Spot = Brute->GetActorLocation();
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Spot.X + 0.5f * ASandboxEnemy::BlockSizeCm + Brute->GetCapsuleComponent()->GetScaledCapsuleRadius() + 15.f, Spot.Y));
        TestTrue(TEXT("swings away from it"), Brute->AttackToward(Spot - FVector(500.f, 0.f, 0.f)));
        Run(Sandbox, 65);
        TestTrue(TEXT("and misses"), IsUnhurt(Enemy));
        TestTrue(TEXT("swings at it"), Brute->AttackToward(Spot + FVector(500.f, 0.f, 0.f)));
        Run(Sandbox, 65);
        TestEqual(TEXT("and hits once"), Enemy->GetMaxHitPoints() - Enemy->GetHitPoints(), Brute->GetStats().MeleeDamage);
        TestTrue(TEXT("facing it"), FMath::Abs(FMath::UnwindDegrees(Brute->GetActorRotation().Yaw)) < 10.f);
    }
    {
        // The left button.
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(1, true);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(At(C, 0).X + 700.f, At(C, 0).Y));
        LookAt(Sandbox, Enemy->GetActorLocation());

        C->TacticalPressed(0.0);
        Run(Sandbox, 5);
        C->SelectPressed();
        TestEqual(TEXT("tactical view: nothing is fired"), CountShots(Sandbox, 80).Num(), 0);
        C->TacticalReleased(1.0);
        TestEqual(TEXT("nor by letting go of the view first"), CountShots(Sandbox, 80).Num(), 0);
        C->SelectReleased();

        LookAt(Sandbox, Enemy->GetActorLocation());
        C->SelectPressed();
        TestEqual(TEXT("a press fires at once"), ShotsInAir(Sandbox), 1);
        C->SelectReleased();
        TestEqual(TEXT("a click fires once"), CountShots(Sandbox, 130).Num(), 0);
        TestFalse(TEXT("at what the crosshair is on"), IsUnhurt(Enemy));
        C->SelectPressed();
        const TMap<const AActor*, int32> Fired = CountShots(Sandbox, 130);
        TestEqual(TEXT("held, it repeats at the interval"), Fired.FindRef(C->GetGroupAnchor(0)), 2);
        C->TacticalPressed(0.0);
        TestEqual(TEXT("until the tactical view opens"), CountShots(Sandbox, 80).Num(), 0);
        C->TacticalReleased(1.0);
        C->SelectReleased();
        Run(Sandbox, 60);

        // A friend in the crosshair is shot past, not at.
        LookAt(Sandbox, Enemy->GetActorLocation());
        const int32 Hp = Enemy->GetHitPoints();
        C->GetGroupAnchor(1)->SetActorLocation(FMath::Lerp(At(C, 0), Enemy->GetActorLocation(), 0.5) + FVector(0.f, 0.f, 40.f));
        C->SelectPressed();
        C->SelectReleased();
        Run(Sandbox, 40);
        TestTrue(TEXT("past a friend"), Enemy->GetHitPoints() < Hp);
    }
    {
        // The button held through a death.
        FSandboxTestWorld Sandbox;
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(1, true);
        C->SelectPressed();
        Run(Sandbox, 10);
        C->GetGroupAnchor(0)->ApplyHit(1000);
        TestEqual(TEXT("control passed on by a death does not fire"), CountShots(Sandbox, 130).Num(), 0);
        TestEqual(TEXT("though it passed on"), C->GetActiveGroup(), 1);
        C->SelectReleased();
        C->SelectPressed();
        Run(Sandbox, 10);
        C->GetGroupAnchor(1)->ApplyHit(1000);
        TestTrue(TEXT("the next in line of the same group goes on firing"), CountShots(Sandbox, 130).FindRef(C->GetGroupAnchor(1)) > 0);
    }
    TestTrue(TEXT("the hints name it"), ASandboxController::ControlHints(false).Contains(TEXT("Left click attack")));
    return true;
}

ORDER_TEST(FBodyguardTest, "Command.Bodyguard")
bool FBodyguardTest::RunTest(const FString&)
{
    // The Commander attacks an enemy Away cm ahead of it (to its middle) once; the melee group is group 1.
    const auto Start = [this](FSandboxTestWorld& Sandbox, const TCHAR* Team, float Away, int32 HitPoints) -> ASandboxEnemy*
    {
        if (!TestTrue(TEXT("team"), SpawnFresh(Sandbox, Team))) { return nullptr; }
        return SpawnEnemy(Sandbox, FVector2D(At(Sandbox.Controller, 0).X + Away, At(Sandbox.Controller, 0).Y), HitPoints);
    };
    const auto Strayed = [](FSandboxTestWorld& Sandbox, const FVector& Spot, int32 Frames)
    {
        double Farthest = 0.0;
        for (int32 i = 0; i < Frames; ++i)
        {
            Run(Sandbox, 1);
            Farthest = FMath::Max(Farthest, FVector::Dist2D(At(Sandbox.Controller, 1), Spot));
        }
        return Farthest;
    };
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, TEXT("C1,L1,M1"), 700.f, 300);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FVector Melee = At(C, 1), Ranged = At(C, 2);
        TestTrue(TEXT("before the attack the melee group stays"), Strayed(Sandbox, Melee, 60) < 20.0);
        TestTrue(TEXT("attack"), C->GetGroupAnchor(0)->AttackToward(Enemy->GetActorLocation()));
        const int32 Blow = C->GetGroupAnchor(1)->GetStats().MeleeDamage;
        bool bStruck = false, bShot = false;
        double Farthest = 0.0;
        for (int32 i = 0; i < 1500 && !IsGone(Enemy); ++i)
        {
            const int32 Hp = Enemy->GetHitPoints();
            Run(Sandbox, 1);
            Farthest = FMath::Max(Farthest, FVector::Dist2D(At(C, 1), Melee));
            bStruck |= !IsGone(Enemy) && Hp - Enemy->GetHitPoints() >= Blow;
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { bShot |= C->GroupIndexOf(Cast<ASandboxDummy>(It->GetOwner())) == 2; }
        }
        TestTrue(TEXT("destroyed"), IsGone(Enemy));
        TestTrue(FString::Printf(TEXT("the melee group ran to it (%.0f cm)"), Farthest), Farthest > 300.0);
        TestTrue(TEXT("and struck it"), bStruck);
        TestTrue(TEXT("the ranged group shot it"), bShot);
        Run(Sandbox, 600);
        TestTrue(TEXT("both follow still"), Follows(C, 1, 0) && Follows(C, 2, 0));
        const double MeleeOff = FVector::Dist2D(At(C, 1), Melee), RangedOff = FVector::Dist2D(At(C, 2), Ranged);
        TestTrue(FString::Printf(TEXT("the melee group is back (%.0f cm off)"), MeleeOff), MeleeOff < 60.0);
        TestTrue(FString::Printf(TEXT("so is the ranged one (%.0f cm off)"), RangedOff), RangedOff < 60.0);
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, TEXT("C1,L1"), 900.f, 100000);
        if (!Enemy) { return false; }
        const FVector Spot = At(Sandbox.Controller, 1);
        TestTrue(TEXT("attack at 9 m"), Sandbox.Controller->GetGroupAnchor(0)->AttackToward(Enemy->GetActorLocation()));
        TestTrue(TEXT("an enemy 9 m off is not run to"), Strayed(Sandbox, Spot, 180) < 20.0);
        TestFalse(TEXT("though it was hit"), IsUnhurt(Enemy));
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, TEXT("C1,L1"), 700.f, 100000);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FVector Spot = At(C, 1);
        C->GetCommands()->SetHoldFire(1, true);
        C->GetGroupAnchor(0)->AttackToward(Enemy->GetActorLocation());
        TestTrue(TEXT("a group on hold fire stays"), Strayed(Sandbox, Spot, 180) < 20.0);
        C->GetCommands()->SetHoldFire(1, false);
        TestTrue(TEXT("let loose it goes"), Strayed(Sandbox, Spot, 120) > 100.0);
        C->GetCommands()->SetHoldFire(1, true);
        Run(Sandbox, 300);
        TestTrue(TEXT("called off it comes back"), FVector::Dist2D(At(C, 1), Spot) < 60.0);
        C->GetCommands()->SetHoldFire(1, false);
        Run(Sandbox, 60);
        // The Commander walks away from the enemy: its guards come along.
        C->GetGroupAnchor(0)->SetActorLocation(At(C, 0) - FVector(600.f, 0.f, 0.f));
        Run(Sandbox, 2);
        TestNull(TEXT("too far from the Commander, it lets go"), C->GetGroupAnchor(1)->GetPriorityTarget());
        C->GetGroupAnchor(0)->SetActorLocation(At(C, 0) + FVector(600.f, 0.f, 0.f));
        Run(Sandbox, 2);
        TestNull(TEXT("for good, until the next attack"), C->GetGroupAnchor(1)->GetPriorityTarget());
        TestTrue(TEXT("which comes"), C->GetGroupAnchor(0)->AttackToward(Enemy->GetActorLocation()));
        Run(Sandbox, 2);
        TestTrue(TEXT("and it joins again"), C->GetGroupAnchor(1)->GetPriorityTarget() == Enemy);
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, TEXT("C1,L1,M1"), 700.f, 100000);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        FGroupOrder Follow;
        Follow.Kind = EGroupOrder::Follow;
        Follow.Leader = 2;
        TestTrue(TEXT("follow a named group"), C->GetCommands()->Issue(1, Follow));
        Run(Sandbox, 300);
        const FVector Spot = At(C, 1);
        C->GetGroupAnchor(0)->AttackToward(Enemy->GetActorLocation());
        TestTrue(TEXT("a group following another does not join"), Strayed(Sandbox, Spot, 180) < 20.0);
    }
    {
        // Behind low walls: it can be shot at but not reached.
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, TEXT("C1,L1"), 400.f, 100000);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FVector Middle = Enemy->GetActorLocation();
        for (const float Side : { -1.f, 1.f })
        {
            SpawnWall(Sandbox.World, FVector(Middle.X + Side * 200.f, Middle.Y, 40.f), FVector(0.2f, 4.2f, 0.8f));
            SpawnWall(Sandbox.World, FVector(Middle.X, Middle.Y + Side * 200.f, 40.f), FVector(4.2f, 0.2f, 0.8f));
        }
        const FVector Spot = At(C, 1);
        bool bTried = false, bLetGo = false;
        for (int32 i = 0; i < 30 * 60 && !bLetGo; ++i)
        {
            C->GetGroupAnchor(0)->AttackToward(Middle);
            Run(Sandbox, 1);
            bTried |= C->GetGroupAnchor(1)->GetPriorityTarget() == Enemy;
            bLetGo = bTried && !C->GetGroupAnchor(1)->GetPriorityTarget();
        }
        TestTrue(TEXT("tries the unreachable one, then lets go"), bLetGo);
        for (int32 i = 0; i < 8 * 60; ++i)
        {
            C->GetGroupAnchor(0)->AttackToward(Middle);
            Run(Sandbox, 1);
        }
        const double Off = FVector::Dist2D(At(C, 1), Spot);
        TestTrue(FString::Printf(TEXT("and is back though the attack goes on (%.0f cm off)"), Off), Off < 60.0);
    }
    return true;
}

ORDER_TEST(FLeaveWhileFightingTest, "Command.LeaveWhileFighting")
bool FLeaveWhileFightingTest::RunTest(const FString&)
{
    // The controlled group 1 with an enemy 500 cm ahead; the Commander keeps out of it.
    const auto Start = [this](FSandboxTestWorld& Sandbox, int32 HitPoints, bool bControl = true) -> ASandboxEnemy*
    {
        if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return nullptr; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(0, true);
        if (bControl) { C->SelectGroup(1); }
        return SpawnEnemy(Sandbox, FVector2D(At(C, 1).X + 500.f, At(C, 1).Y), HitPoints);
    };
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, 200);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        TestTrue(TEXT("attack"), C->GetGroupAnchor(1)->AttackToward(Enemy->GetActorLocation()));
        Run(Sandbox, 120);
        C->TakeCommander();
        TestTrue(TEXT("left in a fight, it goes on"), Is(C, 1, EGroupOrder::AttackTarget) && C->GetCommands()->GetOrder(1).Target == Enemy);
        for (int32 i = 0; i < 1200 && !IsGone(Enemy); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("until it is won"), IsGone(Enemy));
        Run(Sandbox, 2);
        TestTrue(TEXT("then defends"), Is(C, 1, EGroupOrder::Defend));
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, 100000);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetGroupAnchor(1)->AttackToward(Enemy->GetActorLocation());
        Run(Sandbox, 240);
        const FVector Spot = At(C, 1);
        C->TakeCommander();
        TestTrue(TEXT("4 s after the last attack it defends"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("where it stands"), FVector::Dist2D(C->GetCommands()->GetOrder(1).Goal, Spot) < 1.0);
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, 10);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetGroupAnchor(1)->AttackToward(Enemy->GetActorLocation());
        for (int32 i = 0; i < 60 && !IsGone(Enemy); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("dead"), IsGone(Enemy));
        C->TakeCommander();
        TestTrue(TEXT("after it died it defends"), Is(C, 1, EGroupOrder::Defend));
    }
    {
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, 100000);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        C->GetCommands()->SetHoldFire(1, true);
        C->GetGroupAnchor(1)->AttackToward(Enemy->GetActorLocation());
        Run(Sandbox, 30);
        C->TakeCommander();
        TestTrue(TEXT("on hold fire it defends"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("still holding"), C->GetCommands()->IsHoldingFire(1));
    }
    {
        // Fired ahead of an enemy, a shot is an attack on it once it lands.
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, 100000);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        const FVector Spot = Enemy->GetActorLocation();
        Enemy->SetActorLocation(Spot + FVector(0.f, 400.f, 0.f));
        C->GetGroupAnchor(1)->AttackToward(Spot);
        Enemy->SetActorLocation(Spot);
        Run(Sandbox, 30);
        C->TakeCommander();
        TestTrue(TEXT("a led shot that lands counts"), Is(C, 1, EGroupOrder::AttackTarget));
    }
    {
        // What the group shot at before you took it over is not your attack.
        FSandboxTestWorld Sandbox;
        ASandboxEnemy* Enemy = Start(Sandbox, 100000, false);
        if (!Enemy) { return false; }
        ASandboxController* C = Sandbox.Controller;
        Run(Sandbox, 90);
        TestFalse(TEXT("shooting on its own"), IsUnhurt(Enemy));
        C->SelectGroup(1);
        Run(Sandbox, 40);
        C->TakeCommander();
        TestTrue(TEXT("passing through leaves it defending"), Is(C, 1, EGroupOrder::Defend));

        // Nor is a shot of its own that lands after you took over.
        const auto InAir = [&Sandbox, C]()
        {
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { if (It->GetOwner() == C->GetGroupAnchor(1)) { return true; } }
            return false;
        };
        for (int32 i = 0; i < 300 && !InAir(); ++i) { Run(Sandbox, 1); }
        TestTrue(TEXT("its shot is in the air"), InAir());
        C->SelectGroup(1);
        for (int32 i = 0; i < 60 && InAir(); ++i) { Run(Sandbox, 1); }
        C->TakeCommander();
        TestTrue(TEXT("a shot from before you took over changes nothing"), Is(C, 1, EGroupOrder::Defend));

        // Nor are those of the member that steps up when the lead unit falls.
        C->SelectGroup(1);
        Run(Sandbox, 90);
        C->GetGroupAnchor(1)->ApplyHit(1000);
        Run(Sandbox, 1);
        TestTrue(TEXT("the new lead unit had been shooting"), C->GetGroupAnchor(1)->GetAttackedEnemy() == Enemy);
        C->TakeCommander();
        TestTrue(TEXT("which was not you"), Is(C, 1, EGroupOrder::Defend));

        // The Commander holds where you left it.
        Enemy->SetActorLocation(At(C, 0) + FVector(500.f, 0.f, 0.f));
        C->GetGroupAnchor(0)->AttackToward(Enemy->GetActorLocation());
        Run(Sandbox, 10);
        C->SelectGroup(1);
        TestTrue(TEXT("the Commander defends"), Is(C, 0, EGroupOrder::Defend));
    }
    return true;
}

#endif
