#include "Player/SkirmishSelectionComponent.h"
#include "Misc/AutomationTest.h"
#include "Combat/SkirmishFieldQueries.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishTestWorld.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Map/MapShapes.h"
#include "Map/MapGenSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Movement/SkirmishFormation.h"
#include "Sandbox/TestCourse.h"
#include "Map/SkirmishArena.h"
#include "Characters/SkirmishProjectile.h"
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
    TArray<ASkirmishCharacter*> ClearedArena(FSkirmishTestWorld& Skirmish)
    {
        RemoveEnemies(Skirmish);   // before anyone takes a swing at them
        Skirmish.Tick(30);
        TArray<ASkirmishCharacter*> Squad;
        for (ASkirmishCharacter* Character : Skirmish.Controller->GetSelection()->GetSquad())
        {
            Character->SetActorLocation(FVector(-1500.0, -600.0 + 300.0 * Squad.Num(), Character->GetActorLocation().Z));
            Squad.Add(Character);
        }
        return Squad;
    }

    void Put(ASkirmishCharacter* Character, double X, double Y)
    {
        Character->SetActorLocation(FVector(X, Y, Character->GetActorLocation().Z));
    }


    // A blocking box, as the map's walls and fences are.
    AActor* Cover(const FSkirmishTestWorld& Skirmish, const FVector& Centre, const FVector& Extent)
    {
        AActor* Actor = Skirmish.World->SpawnActor<AActor>();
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
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Shooter = ClearedArena(Skirmish)[1];
    Shooter->SetPosture(ESkirmishPosture::Ready);   // on its feet: a crouched defender does not see over the fence
    Skirmish.Tick(10);
    Put(Shooter, 0, 0);
    const ASkirmishCharacter* Enemy = EnemyAt(Skirmish, FVector(600, 0, 60));
    Shooter->GetAttack()->SetFireRule(EFireRule::Seek);
    AActor* Wall = Cover(Skirmish, FVector(300, 0, 200), FVector(20, 150, 200));
    TestFalse(TEXT("hidden behind a wall"), Shooter->GetAttack()->CanSee(Enemy));
    Shooter->GetAttack()->TickAttack(0.1f, false);
    Shooter->GetAttack()->TickAttack(0.1f, true);
    TestFalse(TEXT("no shot"), WasAttacked(Skirmish, Enemy));
    Wall->Destroy();
    TestTrue(TEXT("seen without the wall"), Shooter->GetAttack()->CanSee(Enemy));

    // A fence blocks only up to its own height: a Medium shoots over it, a Small unit cannot.
    Cover(Skirmish, FVector(100, 0, 60), FVector(10, 150, 60));
    TestTrue(TEXT("a Medium sees over a fence"), Shooter->GetAttack()->CanSee(Enemy));
    const double Floor = Shooter->GetActorLocation().Z - Shooter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return true;
}

SIGHT_TEST(FSightLeaderTest, "LeaderMovesToSee")
bool FSightLeaderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Leader = ClearedArena(Skirmish)[1];
    Put(Leader, 0, 0);
    ASkirmishCharacter* Enemy = EnemyAt(Skirmish, FVector(600, 0, 60));
    // Square on to the wall, so walking straight at the enemy gets nowhere.
    Cover(Skirmish, FVector(300, 0, 200), FVector(20, 150, 200));
    TestFalse(TEXT("starts without sight"), Leader->GetAttack()->CanSee(Enemy));
    Leader->GetAttack()->SetFireRule(EFireRule::Seek);
    int32 Frames = 0;
    for (; Frames < 15 * 60 && !WasAttacked(Skirmish, Enemy); ++Frames) { Skirmish.Tick(1); }
    if (!TestTrue(TEXT("moved until it could fire"), WasAttacked(Skirmish, Enemy))) { return false; }
    TestTrue(TEXT("sees the enemy"), Leader->GetAttack()->CanSee(Enemy));
    // It stands where it saw: no sliding back and forth across the corner.
    const FVector At = Leader->GetActorLocation();
    int32 Lost = 0;
    for (int32 Frame = 0; Frame < 180; ++Frame) { Skirmish.Tick(1); Lost += Leader->GetAttack()->CanSee(Enemy) ? 0 : 1; }
    TestEqual(TEXT("frames without sight afterwards"), Lost, 0);
    const double Moved = FVector::Dist2D(At, Leader->GetActorLocation());
    TestTrue(FString::Printf(TEXT("stays put (moved %.1f cm)"), Moved), Moved <= 5.0);
    return true;
}

SIGHT_TEST(FSightMemberTest, "BlockedMemberHoldsFire")
bool FSightMemberTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    const TArray<ASkirmishCharacter*> Squad = ClearedArena(Skirmish);
    ASkirmishCharacter* Leader = Squad[1];
    ASkirmishCharacter* Member = Squad[2];
    // One group of two: the controller keeps the member at its formation spot, which is put at the origin.
    const FVector2D Offset = SkirmishFormationOffsets(2, 240.f)[1];
    Member->SetGroupId(Leader->GetGroupId());
    Put(Leader, -Offset.X, -Offset.Y);
    Leader->SetActorRotation(FRotator::ZeroRotator);
    Leader->GetAttack()->SetFireRule(EFireRule::None);
    Put(Member, 0, 0);
    const ASkirmishCharacter* Enemy = EnemyAt(Skirmish, FVector(600, 0, 60));
    Cover(Skirmish, FVector(300, 0, 200), FVector(20, 100, 200));
    TestFalse(TEXT("hidden from the member"), Member->GetAttack()->CanSee(Enemy));
    Member->GetAttack()->SetFireRule(EFireRule::Seek);
    Skirmish.Tick(180);
    TestTrue(TEXT("still following"), Member->GetMover()->IsFollowing());
    // The rest of its Group may shoot round the wall; this one does not throw through it.
    TestNull(TEXT("no shot"), Member->GetAttack()->GetAttackedEnemy());
    const double Off = FVector::Dist2D(Member->GetActorLocation(), FVector::ZeroVector);
    TestTrue(FString::Printf(TEXT("keeps its formation spot (%.0f cm off)"), Off), Off <= 30.0);
    return true;
}

SIGHT_TEST(FSightPreferTest, "PrefersVisibleEnemy")
bool FSightPreferTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Shooter = ClearedArena(Skirmish)[1];
    Put(Shooter, 0, 0);
    const ASkirmishCharacter* Hidden = EnemyAt(Skirmish, FVector(500, 0, 60));
    const ASkirmishCharacter* Seen = EnemyAt(Skirmish, FVector(0, 800, 60));
    Cover(Skirmish, FVector(250, 0, 200), FVector(20, 150, 200));
    Shooter->GetAttack()->SetFireRule(EFireRule::Seek);
    TestTrue(TEXT("the hidden one is nearer"), Shooter->GetAttack()->FindClosestEnemy() == Hidden);
    Shooter->GetAttack()->TickAttack(0.1f, true);
    Skirmish.Controller->GetMatch()->GetBattle()->Resolve();
    TestTrue(TEXT("it shoots the one it sees"), Shooter->GetAttack()->GetAttackedEnemy() == Seen);
    return true;
}

// The first spot that sees lies right at the edge of the cover: it must be walked all the way to, not given up short.
SIGHT_TEST(FSightCornerTest, "LeaderRoundsACorner")
bool FSightCornerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Leader = ClearedArena(Skirmish)[1];
    Put(Leader, 0, 0);
    const ASkirmishCharacter* Enemy = EnemyAt(Skirmish, FVector(600, 0, 60));
    Cover(Skirmish, FVector(300, 0, 200), FVector(20, 206, 200));
    Leader->GetAttack()->SetFireRule(EFireRule::Seek);
    for (int32 Frame = 0; Frame < 15 * 60 && !WasAttacked(Skirmish, Enemy); ++Frame) { Skirmish.Tick(1); }
    if (!TestTrue(TEXT("moved until it could fire"), WasAttacked(Skirmish, Enemy))) { return false; }
    TestTrue(TEXT("sees the enemy"), Leader->GetAttack()->CanSee(Enemy));
    TestEqual(TEXT("one search was enough"), Leader->GetAttack()->GetVantageSearches(), 1);
    const FVector At = Leader->GetActorLocation();
    TestTrue(FString::Printf(TEXT("fires from just past the corner (%.0f, %.0f)"), At.X, At.Y), At.X < 300.0 && FMath::Abs(At.Y) < 450.0);
    return true;
}

// Two hidden enemies about as far off as each other: the leader settles on one.
SIGHT_TEST(FSightKeepTargetTest, "LeaderKeepsBlindTarget")
bool FSightKeepTargetTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Leader = ClearedArena(Skirmish)[1];
    Put(Leader, 0, 10);
    const ASkirmishCharacter* Upper = EnemyAt(Skirmish, FVector(600, 150, 60));
    const ASkirmishCharacter* Lower = EnemyAt(Skirmish, FVector(600, -150, 60));
    Cover(Skirmish, FVector(300, 0, 200), FVector(20, 500, 200));
    Leader->GetAttack()->SetFireRule(EFireRule::Seek);
    Leader->GetAttack()->TickAttack(0.1f, true);
    TestTrue(TEXT("first the closest"), Leader->GetAttack()->GetAttackTarget() == Upper);
    Put(Leader, 0, -10);
    Leader->GetAttack()->TickAttack(0.1f, true);
    TestTrue(TEXT("a little closer is no reason to switch"), Leader->GetAttack()->GetAttackTarget() == Upper);
    Put(Leader, 0, -600);
    Leader->GetAttack()->TickAttack(0.1f, true);
    TestTrue(TEXT("clearly closer is"), Leader->GetAttack()->GetAttackTarget() == Lower);
    return true;
}

// An enemy walled in on all sides: the leader gives up, stands, and only now and then looks again.
SIGHT_TEST(FSightEnclosedTest, "LeaderRestsAtHiddenEnemy")
bool FSightEnclosedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Leader = ClearedArena(Skirmish)[1];
    Put(Leader, 0, 0);
    EnemyAt(Skirmish, FVector(600, 0, 60));
    for (const double Side : { -1.0, 1.0 })
    {
        Cover(Skirmish, FVector(600 + 90 * Side, 0, 200), FVector(10, 100, 200));
        Cover(Skirmish, FVector(600, 90 * Side, 200), FVector(100, 10, 200));
    }
    Leader->GetAttack()->SetFireRule(EFireRule::Seek);
    Skirmish.Tick(25 * 60);
    const FVector At = Leader->GetActorLocation();
    int32 Pushing = 0;
    for (int32 Frame = 0; Frame < 3 * 60; ++Frame)
    {
        Skirmish.Tick(1);
        Pushing += Leader->GetCharacterMovement()->GetCurrentAcceleration().Size2D() > 1.0 ? 1 : 0;
    }
    TestEqual(TEXT("frames still walking into something"), Pushing, 0);
    TestTrue(TEXT("at rest"), FVector::Dist2D(At, Leader->GetActorLocation()) <= 5.0);
    TestTrue(FString::Printf(TEXT("%d searches in 28 s"), Leader->GetAttack()->GetVantageSearches()), Leader->GetAttack()->GetVantageSearches() <= 4);
    TestEqual(TEXT("no projectile"), CountProjectiles(Skirmish.World), 0);
    return true;
}

SIGHT_TEST(FSightMeleeTest, "NoMeleeThroughCover")
bool FSightMeleeTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishCharacter* Brute = ClearedArena(Skirmish)[1];
    Become(Brute, TEXT("Brute"));
    // Within reach of the block, with a thin wall in the gap.
    Put(Brute, 452, 0);
    Brute->SetActorLocation(FVector(452, 0, Brute->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
    const ASkirmishCharacter* Enemy = EnemyAt(Skirmish, FVector(580, 0, 60));
    AActor* Wall = Cover(Skirmish, FVector(528, 0, 200), FVector(5, 150, 200));
    Brute->GetAttack()->SetFireRule(EFireRule::Seek);
    Skirmish.Controller->GetMatch()->GetBattle()->Resolve();
    TestFalse(TEXT("no swing through the wall"), WasAttacked(Skirmish, Enemy));
    Wall->Destroy();
    Skirmish.Controller->GetMatch()->GetBattle()->Resolve();
    TestTrue(TEXT("swings without it"), WasAttacked(Skirmish, Enemy));
    return true;
}

// On a generated map: a group behind a ruin wall gets to where it sees the enemy and damages it.
MAP_PLAY_TEST(FMapSightAttackTest, "Combat.Map.AttackersFindSight")
bool FMapSightAttackTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    StartTeam(Skirmish, TEXT("C1,M1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const FMapObject* Wall = OpenWall(Map->GetPlan(), 600.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    RemoveEnemies(Skirmish);

    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    ASkirmishCharacter* Enemy = EnemyAt(Skirmish, Map->GroundPoint(Wall->Position + Across * 300.0) + FVector(0, 0, 60));
    const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f);
    const FVector2D Behind = Wall->Position - Across * 350.0;
    Members[0]->SetActorRotation(FRotator(0, Wall->YawDegrees + 90.f, 0));
    for (int32 i = 0; i < Members.Num(); ++i)
    {
        Place(Map, Members[i], Map->GetPathfinder().NearestOpen(Behind + Offsets[i].GetRotated(Wall->YawDegrees + 90.f), 93.f));
    }
    Skirmish.Tick(2);
    if (!TestFalse(TEXT("the leader starts without sight"), Members[0]->GetAttack()->CanSee(Enemy))) { return false; }
    DefendAll(Skirmish.Controller);   // nobody is walking home, and only a Group that stands can strike
    for (ASkirmishCharacter* Member : Members) { Member->GetAttack()->SetFireRule(EFireRule::Seek); }

    int32 Frames = 0;
    for (; Frames < 30 * 60 && !WasAttacked(Skirmish, Enemy); ++Frames) { Skirmish.Tick(1); }
    TestTrue(TEXT("the enemy is attacked"), WasAttacked(Skirmish, Enemy));
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_SIGHT attack after simulatedSeconds=%.1f"), Frames / 60.0);
    if (IsValid(Enemy))
    {
        TestTrue(TEXT("the leader sees it"), Members[0]->GetAttack()->CanSee(Enemy));
        const double Start = FPlatformTime::Seconds();
        for (int32 i = 0; i < 1000; ++i) { Members[0]->GetAttack()->CanSee(Enemy); }
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_SIGHT CanSee microseconds=%.1f"), (FPlatformTime::Seconds() - Start) * 1000.0);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishGapTest, "SkirmishSandbox.Combat.GapBetweenBodies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishGapTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    const auto Spawn = [&Skirmish](int32 Side, double X)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ASkirmishCharacter* Body = Skirmish.World->SpawnActor<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), FTransform(FVector(X, 900.0, 98.0)), Params);
        if (Body) { Body->SetSide(Side); }
        return Body;
    };
    const ASkirmishCharacter* A = Spawn(0, 0.0);
    const ASkirmishCharacter* B = Spawn(1, 500.0);
    if (!TestTrue(TEXT("two figures"), A && B)) { return false; }
    const double Bodies = SkirmishBodyRadiusCm(*A) + SkirmishBodyRadiusCm(*B);
    TestEqual(TEXT("centres less both bodies"), SkirmishGapCm(*A, *B), 500.0 - Bodies, 0.01);
    TestEqual(TEXT("never negative"), SkirmishGapCm(*A, *A), 0.0);
    return true;
}

#endif
