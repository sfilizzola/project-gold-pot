#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "SandboxProjectile.h"
#include "GeneratedMap.h"
#include "MapPath.h"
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

    // One Medium group, idle, and one enemy of the given state Away cm ahead of its anchor.
    ASandboxEnemy* Face(FSandboxTestWorld& Sandbox, EEnemyState State, float Away = 600.f)
    {
        if (!SpawnSpread(Sandbox, TEXT("M1"))) { return nullptr; }
        const FVector Anchor = At(Sandbox.Controller, 0);
        ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Anchor.X + Away, Anchor.Y));
        if (Enemy) { Enemy->SetState(State); }
        return Enemy;
    }

    void Defend(ASandboxController* C, int32 Group)
    {
        C->ClickRecipient(INDEX_NONE, false);
        C->ToggleCommandGroup(Group);
        C->SetStanceDefend();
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
    TestEqual(TEXT("three left"), C->GetGroupMembers(1).Num(), 3);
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

#endif
