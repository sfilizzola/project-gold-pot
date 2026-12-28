#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SandboxTestWorld.h"
#include "TestSupport/SandboxOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Map/MapShapes.h"
#include "Map/MapGenSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Movement/SkirmishFormation.h"
#include "Sandbox/TestCourse.h"
#include "Map/SandboxArena.h"
#include "Characters/SandboxProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"


#include "TestSupport/MapTestHelpers.h"

// Line of sight: an Attack unit fires only at what its shot can reach.

#define SIGHT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Combat." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    // The flat arena with no enemies and the squad parked out of the way, at its standing height.
    TArray<ASandboxDummy*> ClearedArena(FSandboxTestWorld& Sandbox)
    {
        RemoveEnemies(Sandbox);   // before anyone takes a swing at them
        Sandbox.Tick(30);
        TArray<ASandboxDummy*> Squad;
        for (ASandboxDummy* Dummy : Sandbox.Controller->GetSquad())
        {
            Dummy->SetActorLocation(FVector(-1500.0, -600.0 + 300.0 * Squad.Num(), Dummy->GetActorLocation().Z));
            Squad.Add(Dummy);
        }
        return Squad;
    }

    void Put(ASandboxDummy* Dummy, double X, double Y)
    {
        Dummy->SetActorLocation(FVector(X, Y, Dummy->GetActorLocation().Z));
    }


    // A blocking box, as the map's walls and fences are.
    AActor* Cover(const FSandboxTestWorld& Sandbox, const FVector& Centre, const FVector& Extent)
    {
        AActor* Actor = Sandbox.World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Actor->SetActorLocation(Centre);
        return Actor;
    }

}

SIGHT_TEST(FSightCoverTest, "NoShotThroughCover")
bool FSightCoverTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Shooter = ClearedArena(Sandbox)[1];
    Shooter->SetOrderPosture(EGroupOrder::Move);   // on its feet: a crouched defender does not see over the fence
    Sandbox.Tick(10);
    Put(Shooter, 0, 0);
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    Shooter->SetFireRule(EFireRule::Seek);
    AActor* Wall = Cover(Sandbox, FVector(300, 0, 200), FVector(20, 150, 200));
    TestFalse(TEXT("hidden behind a wall"), Shooter->CanSee(Enemy));
    Shooter->TickAttack(0.1f, false);
    Shooter->TickAttack(0.1f, true);
    TestFalse(TEXT("no shot"), WasAttacked(Sandbox, Enemy));
    Wall->Destroy();
    TestTrue(TEXT("seen without the wall"), Shooter->CanSee(Enemy));

    // A fence blocks only up to its own height: a Medium shoots over it, a Small unit cannot.
    Cover(Sandbox, FVector(100, 0, 60), FVector(10, 150, 60));
    TestTrue(TEXT("a Medium sees over a fence"), Shooter->CanSee(Enemy));
    const double Floor = Shooter->GetActorLocation().Z - Shooter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return true;
}

SIGHT_TEST(FSightLeaderTest, "LeaderMovesToSee")
bool FSightLeaderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 0);
    ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    // Square on to the wall, so walking straight at the enemy gets nowhere.
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 150, 200));
    TestFalse(TEXT("starts without sight"), Leader->CanSee(Enemy));
    Leader->SetFireRule(EFireRule::Seek);
    int32 Frames = 0;
    for (; Frames < 15 * 60 && !WasAttacked(Sandbox, Enemy); ++Frames) { Sandbox.Tick(1); }
    if (!TestTrue(TEXT("moved until it could fire"), WasAttacked(Sandbox, Enemy))) { return false; }
    TestTrue(TEXT("sees the enemy"), Leader->CanSee(Enemy));
    // It stands where it saw: no sliding back and forth across the corner.
    const FVector At = Leader->GetActorLocation();
    int32 Lost = 0;
    for (int32 Frame = 0; Frame < 180; ++Frame) { Sandbox.Tick(1); Lost += Leader->CanSee(Enemy) ? 0 : 1; }
    TestEqual(TEXT("frames without sight afterwards"), Lost, 0);
    const double Moved = FVector::Dist2D(At, Leader->GetActorLocation());
    TestTrue(FString::Printf(TEXT("stays put (moved %.1f cm)"), Moved), Moved <= 5.0);
    return true;
}

SIGHT_TEST(FSightMemberTest, "BlockedMemberHoldsFire")
bool FSightMemberTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    const TArray<ASandboxDummy*> Squad = ClearedArena(Sandbox);
    ASandboxDummy* Leader = Squad[1];
    ASandboxDummy* Member = Squad[2];
    // One group of two: the controller keeps the member at its formation spot, which is put at the origin.
    const FVector2D Offset = SkirmishFormationOffsets(2, 240.f)[1];
    Member->SetGroupId(Leader->GetGroupId());
    Put(Leader, -Offset.X, -Offset.Y);
    Leader->SetActorRotation(FRotator::ZeroRotator);
    Leader->SetFireRule(EFireRule::None);
    Put(Member, 0, 0);
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 100, 200));
    TestFalse(TEXT("hidden from the member"), Member->CanSee(Enemy));
    Member->SetFireRule(EFireRule::Seek);
    Sandbox.Tick(180);
    TestTrue(TEXT("still following"), Member->IsFollowing());
    // The rest of its Group may shoot round the wall; this one does not throw through it.
    TestNull(TEXT("no shot"), Member->GetAttackedEnemy());
    const double Off = FVector::Dist2D(Member->GetActorLocation(), FVector::ZeroVector);
    TestTrue(FString::Printf(TEXT("keeps its formation spot (%.0f cm off)"), Off), Off <= 30.0);
    return true;
}

SIGHT_TEST(FSightPreferTest, "PrefersVisibleEnemy")
bool FSightPreferTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Shooter = ClearedArena(Sandbox)[1];
    Put(Shooter, 0, 0);
    const ASandboxDummy* Hidden = EnemyAt(Sandbox, FVector(500, 0, 60));
    const ASandboxDummy* Seen = EnemyAt(Sandbox, FVector(0, 800, 60));
    Cover(Sandbox, FVector(250, 0, 200), FVector(20, 150, 200));
    Shooter->SetFireRule(EFireRule::Seek);
    TestTrue(TEXT("the hidden one is nearer"), Shooter->FindClosestEnemy() == Hidden);
    Shooter->TickAttack(0.1f, true);
    Sandbox.Controller->GetBattle()->Resolve();
    TestTrue(TEXT("it shoots the one it sees"), Shooter->GetAttackedEnemy() == Seen);
    return true;
}

// The first spot that sees lies right at the edge of the cover: it must be walked all the way to, not given up short.
SIGHT_TEST(FSightCornerTest, "LeaderRoundsACorner")
bool FSightCornerTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 0);
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 206, 200));
    Leader->SetFireRule(EFireRule::Seek);
    for (int32 Frame = 0; Frame < 15 * 60 && !WasAttacked(Sandbox, Enemy); ++Frame) { Sandbox.Tick(1); }
    if (!TestTrue(TEXT("moved until it could fire"), WasAttacked(Sandbox, Enemy))) { return false; }
    TestTrue(TEXT("sees the enemy"), Leader->CanSee(Enemy));
    TestEqual(TEXT("one search was enough"), Leader->GetVantageSearches(), 1);
    const FVector At = Leader->GetActorLocation();
    TestTrue(FString::Printf(TEXT("fires from just past the corner (%.0f, %.0f)"), At.X, At.Y), At.X < 300.0 && FMath::Abs(At.Y) < 450.0);
    return true;
}

// Two hidden enemies about as far off as each other: the leader settles on one.
SIGHT_TEST(FSightKeepTargetTest, "LeaderKeepsBlindTarget")
bool FSightKeepTargetTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 10);
    const ASandboxDummy* Upper = EnemyAt(Sandbox, FVector(600, 150, 60));
    const ASandboxDummy* Lower = EnemyAt(Sandbox, FVector(600, -150, 60));
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 500, 200));
    Leader->SetFireRule(EFireRule::Seek);
    Leader->TickAttack(0.1f, true);
    TestTrue(TEXT("first the closest"), Leader->GetAttackTarget() == Upper);
    Put(Leader, 0, -10);
    Leader->TickAttack(0.1f, true);
    TestTrue(TEXT("a little closer is no reason to switch"), Leader->GetAttackTarget() == Upper);
    Put(Leader, 0, -600);
    Leader->TickAttack(0.1f, true);
    TestTrue(TEXT("clearly closer is"), Leader->GetAttackTarget() == Lower);
    return true;
}

// An enemy walled in on all sides: the leader gives up, stands, and only now and then looks again.
SIGHT_TEST(FSightEnclosedTest, "LeaderRestsAtHiddenEnemy")
bool FSightEnclosedTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 0);
    EnemyAt(Sandbox, FVector(600, 0, 60));
    for (const double Side : { -1.0, 1.0 })
    {
        Cover(Sandbox, FVector(600 + 90 * Side, 0, 200), FVector(10, 100, 200));
        Cover(Sandbox, FVector(600, 90 * Side, 200), FVector(100, 10, 200));
    }
    Leader->SetFireRule(EFireRule::Seek);
    Sandbox.Tick(25 * 60);
    const FVector At = Leader->GetActorLocation();
    int32 Pushing = 0;
    for (int32 Frame = 0; Frame < 3 * 60; ++Frame)
    {
        Sandbox.Tick(1);
        Pushing += Leader->GetCharacterMovement()->GetCurrentAcceleration().Size2D() > 1.0 ? 1 : 0;
    }
    TestEqual(TEXT("frames still walking into something"), Pushing, 0);
    TestTrue(TEXT("at rest"), FVector::Dist2D(At, Leader->GetActorLocation()) <= 5.0);
    TestTrue(FString::Printf(TEXT("%d searches in 28 s"), Leader->GetVantageSearches()), Leader->GetVantageSearches() <= 4);
    TestEqual(TEXT("no projectile"), CountProjectiles(Sandbox.World), 0);
    return true;
}

SIGHT_TEST(FSightMeleeTest, "NoMeleeThroughCover")
bool FSightMeleeTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Brute = ClearedArena(Sandbox)[1];
    Become(Brute, TEXT("Brute"));
    // Within reach of the block, with a thin wall in the gap.
    Put(Brute, 452, 0);
    Brute->SetActorLocation(FVector(452, 0, Brute->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(580, 0, 60));
    AActor* Wall = Cover(Sandbox, FVector(528, 0, 200), FVector(5, 150, 200));
    Brute->SetFireRule(EFireRule::Seek);
    Sandbox.Controller->GetBattle()->Resolve();
    TestFalse(TEXT("no swing through the wall"), WasAttacked(Sandbox, Enemy));
    Wall->Destroy();
    Sandbox.Controller->GetBattle()->Resolve();
    TestTrue(TEXT("swings without it"), WasAttacked(Sandbox, Enemy));
    return true;
}

// On a generated map: a group behind a ruin wall gets to where it sees the enemy and damages it.
MAP_PLAY_TEST(FMapSightAttackTest, "Combat.Map.AttackersFindSight")
bool FMapSightAttackTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,M1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const FMapObject* Wall = OpenWall(Map->GetPlan(), 600.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    RemoveEnemies(Sandbox);

    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    ASandboxDummy* Enemy = EnemyAt(Sandbox, Map->GroundPoint(Wall->Position + Across * 300.0) + FVector(0, 0, 60));
    const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f);
    const FVector2D Behind = Wall->Position - Across * 350.0;
    Members[0]->SetActorRotation(FRotator(0, Wall->YawDegrees + 90.f, 0));
    for (int32 i = 0; i < Members.Num(); ++i)
    {
        Place(Map, Members[i], Map->GetPathfinder().NearestOpen(Behind + Offsets[i].GetRotated(Wall->YawDegrees + 90.f), 93.f));
    }
    Sandbox.Tick(2);
    if (!TestFalse(TEXT("the leader starts without sight"), Members[0]->CanSee(Enemy))) { return false; }
    DefendAll(Sandbox.Controller);   // nobody is walking home, and only a Group that stands can strike
    for (ASandboxDummy* Member : Members) { Member->SetFireRule(EFireRule::Seek); }

    int32 Frames = 0;
    for (; Frames < 30 * 60 && !WasAttacked(Sandbox, Enemy); ++Frames) { Sandbox.Tick(1); }
    TestTrue(TEXT("the enemy is attacked"), WasAttacked(Sandbox, Enemy));
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_SIGHT attack after simulatedSeconds=%.1f"), Frames / 60.0);
    if (IsValid(Enemy))
    {
        TestTrue(TEXT("the leader sees it"), Members[0]->CanSee(Enemy));
        const double Start = FPlatformTime::Seconds();
        for (int32 i = 0; i < 1000; ++i) { Members[0]->CanSee(Enemy); }
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_SIGHT CanSee microseconds=%.1f"), (FPlatformTime::Seconds() - Start) * 1000.0);
    }
    return true;
}

#endif
