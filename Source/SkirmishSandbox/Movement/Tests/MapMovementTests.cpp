#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Match/SkirmishFieldComponent.h"
#include "Misc/AutomationTest.h"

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

MAP_PLAY_TEST(FMapOrderCrossesTest, "Movement.Map.OrderCrossesMap")
bool FMapOrderCrossesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    const TArray<ASkirmishCharacter*> Squad = StartTeam(Skirmish, TEXT("C1,M1"), 5);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FVector2D From = Flat(Skirmish.Controller->GetSelection()->GetGroupAnchor(1)->GetActorLocation());

    // How long one path across the whole map takes, first with the grid still to be built.
    const FMapPathfinder Fresh(Plan, 0.5f);
    TArray<FVector2D> Points;
    double Start = FPlatformTime::Seconds();
    Fresh.Find(From, Plan.StartZones[1].GetCenter(), 72.f, Points);
    const double Cold = (FPlatformTime::Seconds() - Start) * 1000.0;
    Start = FPlatformTime::Seconds();
    for (int32 i = 0; i < 20; ++i) { Fresh.Find(From, Plan.StartZones[1].GetCenter(), 72.f, Points); }
    const double Warm = (FPlatformTime::Seconds() - Start) * 1000.0 / 20.0;
    AddInfo(FString::Printf(TEXT("cross-map Find: %.2f ms cold, %.2f ms warm, %d waypoints"), Cold, Warm, Points.Num()));
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH cross-map Find coldMs=%.2f warmMs=%.2f waypoints=%d"), Cold, Warm, Points.Num());

    // And how long the steering of one unit takes in a frame, far goal out of sight.
    ASkirmishCharacter* Unit = Skirmish.Controller->GetSelection()->GetGroupAnchor(1);
    const FVector Far = Map->GroundPoint(Plan.StartZones[1].GetCenter());
    Start = FPlatformTime::Seconds();
    for (int32 i = 0; i < 1000; ++i) { Unit->GetMover()->SteerPoint(Far, 0.f); }
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH steer microseconds=%.1f"), (FPlatformTime::Seconds() - Start) * 1000.0);

    Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
    const FVector2D Goal = Map->GetPathfinder().NearestOpen(Plan.StartZones[1].GetCenter() + FVector2D(-600, 0), 72.f);
    TestEqual(TEXT("one group got the order"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(Goal)), 1);
    const ASkirmishCharacter* Anchor = Skirmish.Controller->GetSelection()->GetGroupAnchor(1);
    int32 Frames = 0;
    for (; Frames < 90 * 60 && Anchor->GetMover()->HasMoveOrder(); Frames += 60) { Skirmish.Tick(60); }
    AddInfo(FString::Printf(TEXT("arrived after %d s"), Frames / 60));
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH crossing simulatedSeconds=%d"), Frames / 60);
    const double Left = FVector2D::Distance(Flat(Anchor->GetActorLocation()), Goal);
    TestTrue(FString::Printf(TEXT("anchor within 300 cm of the goal (%.0f)"), Left), Left <= 300.0);
    Skirmish.Tick(240);
    for (const ASkirmishCharacter* Member : Skirmish.Controller->GetSelection()->GetGroupMembers(1))
    {
        const double Gap = FVector2D::Distance(Flat(Member->GetActorLocation()), Goal);
        TestTrue(FString::Printf(TEXT("members arrived too (%.0f)"), Gap), Gap <= 900.0);
    }
    return true;
}

MAP_PLAY_TEST(FMapOrderBlockedTest, "Movement.Map.OrderOntoBlockers")
bool FMapOrderBlockedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    const TArray<ASkirmishCharacter*> Squad = StartTeam(Skirmish, TEXT("C1,M1,M1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FMapObject* Boulder = Lonely(Plan, EMapObjectKind::Boulder);
    const FMapObject* Wall = OpenWall(Plan, 600.0);
    if (!TestTrue(TEXT("the map has a lone boulder and an open wall"), Boulder && Wall)) { return false; }
    Skirmish.Controller->GetSelection()->SelectAllForCommand();

    // Far off the map is beyond any adjustment.
    TestEqual(TEXT("an unreachable goal is refused"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(FVector2D(10800, Boulder->Position.Y))), 0);
    for (const ASkirmishCharacter* Character : Squad) { TestFalse(TEXT("and nobody moves"), Character->GetMover()->HasMoveOrder()); }

    const FVector2D Goals[] = { Boulder->Position, Wall->Position, FVector2D(10000, Boulder->Position.Y) };
    for (const FVector2D& Goal : Goals)
    {
        // Start both groups a short walk away, so each case takes seconds.
        const FVector2D Near = Map->GetPathfinder().NearestOpen(Goal * 0.9, 93.f);
        TArray<ASkirmishCharacter*> Anchors = { Skirmish.Controller->GetSelection()->GetGroupAnchor(1), Skirmish.Controller->GetSelection()->GetGroupAnchor(2) };
        for (int32 Group = 1; Group <= 2; ++Group)
        {
            int32 i = 0;
            for (ASkirmishCharacter* Member : Skirmish.Controller->GetSelection()->GetGroupMembers(Group))
            {
                Place(Map, Member, Map->GetPathfinder().NearestOpen(Near + FVector2D(220.0 * (i % 3), 400.0 * Group + 220.0 * (i / 3)), 93.f));
                ++i;
            }
        }
        TestEqual(TEXT("two groups got the order"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(Goal)), 2);
        for (const ASkirmishCharacter* Anchor : Anchors)
        {
            TestTrue(TEXT("the goal is an open spot"), StandsOpen(Plan, Flat(Anchor->GetMover()->GetMoveGoal()), Anchor->GetCapsuleComponent()->GetScaledCapsuleRadius()));
            TestTrue(TEXT("near what was asked"), FVector2D::Distance(Flat(Anchor->GetMover()->GetMoveGoal()), Goal) <= 1400.0);
        }
        TestTrue(TEXT("the two goals are apart"), FVector::Dist2D(Anchors[0]->GetMover()->GetMoveGoal(), Anchors[1]->GetMover()->GetMoveGoal()) >= 100.0);
        for (int32 Second = 0; Second < 90 && (Anchors[0]->GetMover()->HasMoveOrder() || Anchors[1]->GetMover()->HasMoveOrder()); ++Second) { Skirmish.Tick(60); }
        for (const ASkirmishCharacter* Anchor : Anchors)
        {
            const double Left = FVector2D::Distance(Flat(Anchor->GetActorLocation()), Flat(Anchor->GetMover()->GetMoveGoal()));
            TestFalse(TEXT("the order ended"), Anchor->GetMover()->HasMoveOrder());
            TestTrue(FString::Printf(TEXT("at the goal (%.0f, %.0f): %.0f left"), Goal.X, Goal.Y, Left), Left <= 100.0);
        }
        // Both groups come to rest around their goals without two units wanting one spot.
        Skirmish.Tick(360);
        TArray<ASkirmishCharacter*> Both = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
        Both.Append(Skirmish.Controller->GetSelection()->GetGroupMembers(2));
        TArray<FVector> Before;
        for (const ASkirmishCharacter* Member : Both) { Before.Add(Member->GetActorLocation()); }
        Skirmish.Tick(60);
        int32 Restless = 0;
        for (int32 i = 0; i < Both.Num(); ++i) { Restless += FVector::Dist2D(Before[i], Both[i]->GetActorLocation()) > 20.0 ? 1 : 0; }
        TestEqual(FString::Printf(TEXT("still pushing at (%.0f, %.0f)"), Goal.X, Goal.Y), Restless, 0);
        TestEqual(TEXT("nobody overlaps"), OverlappingPairs(Both), 0);
        int32 Pushing = 0;
        for (const ASkirmishCharacter* Member : Both) { Pushing += Member->GetCharacterMovement()->GetCurrentAcceleration().Size2D() > 1.0 ? 1 : 0; }
        TestEqual(FString::Printf(TEXT("units still walking into something at (%.0f, %.0f), of %d"), Goal.X, Goal.Y, Both.Num()), Pushing, 0);
    }
    return true;
}

MAP_PLAY_TEST(FMapPinnedUnitTest, "Movement.Map.PinnedUnitGetsOut")
bool FMapPinnedUnitTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    StartTeam(Skirmish, TEXT("C1,L1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FMapObject* Wall = OpenWall(Plan, 600.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
    ASkirmishCharacter* Unit = Skirmish.Controller->GetSelection()->GetGroupAnchor(1);
    const double Radius = Unit->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    for (const double Side : { -1.0, 1.0 })
    {
        // Touching one face of the wall, ordered to the far side.
        Place(Map, Unit, Wall->Position + Across * (Side * (0.5 * Wall->Size.Y + Radius + 1.0)));
        Skirmish.Tick(10);
        const FVector2D Goal = Map->GetPathfinder().NearestOpen(Wall->Position - Across * (Side * 500.0), 93.f);
        Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(Goal));
        for (int32 Second = 0; Second < 30 && Unit->GetMover()->HasMoveOrder(); ++Second) { Skirmish.Tick(60); }
        const double Left = FVector2D::Distance(Flat(Unit->GetActorLocation()), Goal);
        TestTrue(FString::Printf(TEXT("got round the wall (%.0f left)"), Left), Left <= 100.0);
    }

    // Shut in by something the planner knows nothing of: the order is given up, not walked forever.
    const FVector Here = Unit->GetActorLocation();
    for (int32 i = 0; i < 4; ++i)
    {
        const FVector Out = FRotator(0, 90 * i, 0).RotateVector(FVector::XAxisVector);
        AActor* Cage = Skirmish.World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Cage);
        Cage->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(20, 150, 300));
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Cage->SetActorLocationAndRotation(Here + Out * 110.0, FRotator(0, 90 * i, 0));
    }
    Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(Flat(Here) + FVector2D(1500, 0)));
    for (int32 Second = 0; Second < 15 && Unit->GetMover()->HasMoveOrder(); ++Second) { Skirmish.Tick(60); }
    TestFalse(TEXT("a hopeless order ends"), Unit->GetMover()->HasMoveOrder());
    return true;
}

MAP_PLAY_TEST(FMapFollowersInWallTest, "Movement.Map.FollowSpotsStayApart")
bool FMapFollowersInWallTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    const TArray<ASkirmishCharacter*> Squad = StartTeam(Skirmish, TEXT("C1,M1"), SeedWithOpenWall(1100.0));
    DefendAll(Skirmish.Controller);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FMapObject* Wall = OpenWall(Plan, 1100.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
    ASkirmishCharacter* Anchor = Members[0];

    // The anchor stands with its back to the wall, so the spots behind it are inside the wall.
    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    Place(Map, Anchor, Wall->Position + Across * (0.5 * Wall->Size.Y + 100.0));
    Anchor->SetActorRotation(FRotator(0, Wall->YawDegrees + 90.f, 0));
    for (int32 i = 1; i < Members.Num(); ++i) { Place(Map, Members[i], Map->GetPathfinder().NearestOpen(Wall->Position + Across * (700.0 + 150.0 * i), 72.f)); }
    Skirmish.Tick(600);
    TestEqual(TEXT("nobody overlaps"), OverlappingPairs(Members), 0);
    TArray<FVector> Before;
    for (const ASkirmishCharacter* Member : Members) { Before.Add(Member->GetActorLocation()); }
    Skirmish.Tick(60);
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        const double Moved = FVector::Dist2D(Before[i], Members[i]->GetActorLocation());
        const double Away = FVector::Dist2D(Anchor->GetActorLocation(), Members[i]->GetActorLocation());
        TestTrue(FString::Printf(TEXT("member %d has settled (moved %.0f cm in a second)"), i, Moved), Moved <= 20.0);
        TestTrue(FString::Printf(TEXT("member %d is with its group (%.0f cm)"), i, Away), Away <= 800.0);
    }
    return true;
}

// Another group's leader standing on a formation spot is no reason to move the spot: the ground there is open.
MAP_PLAY_TEST(FMapSpotKeptTest, "Movement.Map.FollowSpotKeptWhenStandable")
bool FMapSpotKeptTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Controller->GetBuilder()->EnterTeamBuilder();
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(5);
    const FArmyTeam Elves = TeamFrom(TEXT("C1,M2"), ESkirmishArmy::Elves);
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), Elves, Elves);
    Skirmish.Tick(30);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const TArray<ASkirmishCharacter*> First = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
    const TArray<ASkirmishCharacter*> Second = Skirmish.Controller->GetSelection()->GetGroupMembers(2);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(First.Num(),
        SkirmishSpacingCm * First[0]->StandingScale(First[0]->GetUnit().Role));
    const FVector2D At = Map->GetPlan().StartZones[1].GetCenter() + FVector2D(-300, 600);
    Place(Map, First[0], At);
    Place(Map, Second[0], At + Offsets[1]);
    First[0]->SetActorRotation(FRotator::ZeroRotator);
    for (int32 i = 1; i < First.Num(); ++i) { Place(Map, First[i], At + FVector2D(-900.0 - 200.0 * i, 0)); }
    for (int32 i = 1; i < Second.Num(); ++i) { Place(Map, Second[i], At + FVector2D(-900.0 - 200.0 * i, 900)); }
    // Next to the enemy line: nobody is to turn and shoot.
    for (ASkirmishCharacter* Character : Skirmish.Controller->GetSelection()->GetSquad()) { Character->GetAttack()->SetFireRule(EFireRule::None); }
    Skirmish.Tick(5);
    for (int32 i = 1; i < First.Num(); ++i)
    {
        const FVector2D Spot = Flat(First[0]->GetActorLocation()) + Offsets[i].GetRotated(First[0]->GetActorRotation().Yaw);
        const double Off = FVector2D::Distance(First[i]->GetMover()->GetFollowSpot(), Spot);
        TestTrue(FString::Printf(TEXT("member %d keeps its formation spot (%.0f cm off)"), i, Off), Off <= 1.0);
    }
    return true;
}

// The player walks a group straight over a slow patch: the others hold their spots and never turn back.
MAP_PLAY_TEST(FMapSlowFollowTest, "Movement.Map.FollowersKeepSpotsOnSlowGround")
bool FMapSlowFollowTest::RunTest(const FString&)
{
    // A slow patch with room to walk 9 m either side of it, on the first seed that has one.
    int32 Seed = 5;
    FVector2D Patch = FVector2D::ZeroVector;
    bool bFound = false;
    for (; Seed < 60 && !bFound; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, UMapGenSettings::GetRules());
        for (const FMapObject& Object : Plan.Objects)
        {
            if (!IsSlowingKind(Object.Kind) || FMath::Min(Object.Size.X, Object.Size.Y) < 500.0) { continue; }
            bool bOpen = true;
            for (double X = -1300.0; X <= 1100.0 && bOpen; X += 100.0)
            {
                for (double Y = -500.0; Y <= 500.0 && bOpen; Y += 100.0) { bOpen = StandsOpen(Plan, Object.Position + FVector2D(X, Y), 100.0); }
            }
            if (bOpen) { Patch = Object.Position; bFound = true; break; }
        }
        if (bFound) { break; }
    }
    if (!TestTrue(TEXT("some map has a slow patch in open ground"), bFound)) { return false; }

    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    StartTeam(Skirmish, TEXT("C1,M1"), Seed);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    Skirmish.Controller->GetSelection()->SelectGroup(1);
    const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f);
    const FVector2D Start = Patch - FVector2D(900, 0);
    for (int32 i = 0; i < Members.Num(); ++i)
    {
        Place(Map, Members[i], Start + Offsets[i]);
        Members[i]->SetActorRotation(FRotator::ZeroRotator);
    }

    int32 Reversing = 0;
    double Worst = 0.0;
    // Long enough to cross at the halved speed.
    for (int32 Frame = 0; Frame < 330; ++Frame)
    {
        Members[0]->AddMovementInput(FVector::XAxisVector, 1.f);
        Skirmish.Tick(1);
        if (Frame < 60) { continue; }   // time to get going
        for (int32 i = 1; i < Members.Num(); ++i)
        {
            const FVector2D Spot = Flat(Members[0]->GetActorLocation()) + Offsets[i].GetRotated(Members[0]->GetActorRotation().Yaw);
            Worst = FMath::Max(Worst, FVector2D::Distance(Flat(Members[i]->GetActorLocation()), Spot));
            Reversing += Members[i]->GetVelocity().X < -20.0 ? 1 : 0;
        }
    }
    TestTrue(TEXT("the leader crossed the patch"), Members[0]->GetActorLocation().X > Patch.X + 400.0);
    TestEqual(TEXT("frames a follower walked backwards"), Reversing, 0);
    TestTrue(FString::Printf(TEXT("followers stay at their spots (worst %.0f cm)"), Worst), Worst <= 100.0);
    return true;
}

// Water and brush halve a unit's speed, and a group goes at its slowest member's pace only while someone is in them.
MAP_PLAY_TEST(FMapSlowGroundTest, "Movement.Map.SlowGroundHalvesSpeed")
bool FMapSlowGroundTest::RunTest(const FString&)
{
    // A spot with Flag under every cell within Reach of it, and room for a unit.
    const auto Deep = [](const FMapPlan& Plan, uint8 Flag, int32 Reach, FVector2D& Out)
    {
        for (int32 X = Reach; X < Plan.FlagSide() - Reach; ++X)
        {
            for (int32 Y = Reach; Y < Plan.FlagSide() - Reach; ++Y)
            {
                const FVector2D P = Plan.CellCentre(X, Y);
                bool bAll = StandsOpen(Plan, P, 150.0);
                for (int32 DX = -Reach; DX <= Reach && bAll; ++DX)
                {
                    for (int32 DY = -Reach; DY <= Reach && bAll; ++DY) { bAll = (Plan.FlagsAt(Plan.CellCentre(X + DX, Y + DY)) & Flag) != 0; }
                }
                if (bAll) { Out = P; return true; }
            }
        }
        return false;
    };
    int32 Seed = 1;
    FVector2D Wet = FVector2D::ZeroVector, Brush = FVector2D::ZeroVector;
    bool bFound = false;
    for (; Seed < 80; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, UMapGenSettings::GetRules());
        if (Deep(Plan, Cell_Water, 2, Wet) && Deep(Plan, Cell_Slow, 1, Brush)) { bFound = true; break; }
    }
    if (!TestTrue(TEXT("some map has open water and brush"), bFound)) { return false; }

    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    StartTeam(Skirmish, TEXT("C1,M1"), Seed);
    DefendAll(Skirmish.Controller);
    AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
    if (!TestTrue(TEXT("a group of several"), Members.Num() > 2)) { return false; }
    const FVector2D Zone = Map->GetPlan().StartZones[0].GetCenter();
    const auto Dry = [&]()
    {
        for (int32 i = 0; i < Members.Num(); ++i) { Place(Map, Members[i], Zone + FVector2D(200.0 * (i % 3), 200.0 * (i / 3))); }
        Skirmish.Tick(3);
    };
    const auto Speed = [](const ASkirmishCharacter* Character) { return Character->GetCharacterMovement()->MaxWalkSpeed; };
    const auto All = [&](const TCHAR* What, float Expected)
    {
        for (int32 i = 0; i < Members.Num(); ++i)
        {
            // A follower out of place may add its catch-up boost.
            const bool bOk = FMath::IsNearlyEqual(Speed(Members[i]), Expected, 0.5f) || (i > 0 && FMath::IsNearlyEqual(Speed(Members[i]), Expected * 1.3f, 0.5f));
            TestTrue(FString::Printf(TEXT("%s: member %d at %.1f, expected %.1f"), What, i, Speed(Members[i]), Expected), bOk);
        }
    };

    TestEqual(TEXT("water factor"), Map->SpeedFactorAt(Map->GroundPoint(Wet)), 0.5f);
    TestEqual(TEXT("brush factor"), Map->SpeedFactorAt(Map->GroundPoint(Brush)), 0.5f);
    TestEqual(TEXT("dry factor"), Map->SpeedFactorAt(Map->GroundPoint(Zone)), 1.f);
    TestEqual(TEXT("off the map"), Map->SpeedFactorAt(FVector(30000, 0, 0)), 1.f);

    for (const bool bPossessed : { false, true })
    {
        Skirmish.Controller->GetSelection()->SelectGroup(bPossessed ? 1 : 0);
        const TCHAR* Who = bPossessed ? TEXT("controlled") : TEXT("not controlled");
        Dry();
        All(*FString::Printf(TEXT("%s, dry"), Who), 450.f);
        Place(Map, Members[0], Wet);
        Skirmish.Tick(3);
        TestEqual(FString::Printf(TEXT("%s: anchor in water"), Who), Speed(Members[0]), 225.f, 0.5f);
        All(*FString::Printf(TEXT("%s, anchor in water"), Who), 225.f);
        Dry();
        All(*FString::Printf(TEXT("%s, out of the water"), Who), 450.f);
        Place(Map, Members.Last(), Brush);
        Skirmish.Tick(3);
        All(*FString::Printf(TEXT("%s, one member in brush"), Who), 225.f);
        Dry();
        All(*FString::Printf(TEXT("%s, out of the brush"), Who), 450.f);
    }

    // The body really goes slower, and so does a crouch.
    Place(Map, Members[0], Wet);
    Skirmish.Tick(3);
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        Members[0]->AddMovementInput(FVector::XAxisVector, 1.f);
        Skirmish.Tick(1);
    }
    const double Walked = Members[0]->GetVelocity().Size2D();
    TestTrue(FString::Printf(TEXT("walks through water at %.0f cm/s"), Walked), Walked > 200.0 && Walked <= 226.0);
    TestEqual(TEXT("crouched in water"), Members[0]->GetCharacterMovement()->MaxWalkSpeedCrouched, 100.f, 0.5f);

    // A follower hurrying through water gets the usual boost on its slowed speed, no more.
    Dry();
    Place(Map, Members[1], Wet);
    Skirmish.Tick(3);
    TestEqual(TEXT("catch-up in water"), Speed(Members[1]), 225.f * 1.3f, 0.5f);

    // A move order on a group the player does not control, ordered to hold: the same rule.
    Dry();
    Skirmish.Controller->GetSelection()->SelectGroup(0);
    Place(Map, Members[0], Wet);
    Members[0]->GetMover()->SetMoveOrder(Map->GroundPoint(Zone));
    Skirmish.Tick(3);
    TestEqual(TEXT("move order in water"), Speed(Members[0]), 225.f, 0.5f);
    Members[0]->GetMover()->ClearMoveOrder();
    Skirmish.Tick(3);
    TestEqual(TEXT("crouched after the order, in water"), Members[0]->GetCharacterMovement()->MaxWalkSpeedCrouched, 100.f, 0.5f);

    // A new map under the same units: nothing of the old ground is remembered.
    int32 Other = Seed + 1;
    while (PlanMap(Other, UMapGenSettings::GetRules()).FlagsAt(Wet) & (Cell_Water | Cell_Slow | Cell_Blocked)) { ++Other; }
    Map->Generate(Other);
    Place(Map, Members[0], Wet);
    for (int32 i = 1; i < Members.Num(); ++i) { Place(Map, Members[i], Map->GetPlan().StartZones[0].GetCenter() + FVector2D(200.0 * i, 0)); }
    Skirmish.Tick(3);
    All(TEXT("after a new map"), 450.f);

    // The flat arena has no ground to slow anyone.
    FSkirmishTestWorld Flat2;
    if (!TestTrue(TEXT("flat world is ready"), Flat2.IsReady())) { return false; }
    Flat2.Tick(3);
    for (const ASkirmishCharacter* Character : Flat2.Controller->GetSelection()->GetSquad())
    {
        TestEqual(TEXT("flat arena factor"), Character->GetMover()->GetTerrainFactor(), 1.f);
        TestEqual(TEXT("flat arena speed"), Speed(Character), Character->GetReach().SpeedCmPerSecond);
    }
    return true;
}

MAP_PLAY_TEST(FMapIgnoresSlowTest, "Movement.Map.BrutesIgnoreSlowGroundButNotWater")
bool FMapIgnoresSlowTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    GetMutableDefault<UArmyRulesSettings>()->Rules.SpecialRules = FArmyRules().SpecialRules;
    StartTeam(Skirmish, TEXT("C1,L1,S1"), 5);
    DefendAll(Skirmish.Controller);
    AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const auto Speed = [&](int32 Group) { return Skirmish.Controller->GetSelection()->GetGroupAnchor(Group)->GetCharacterMovement()->MaxWalkSpeed; };
    struct FGround { const TCHAR* Name; uint8 Flags; float Brute; float Guards; };
    for (const FGround& Ground : { FGround{ TEXT("dry"), 0, 1.f, 1.f }, FGround{ TEXT("brush"), Cell_Slow, 1.f, .5f },
        FGround{ TEXT("forest"), Cell_Forest | Cell_Slow, 1.f, .5f },
        FGround{ TEXT("water"), Cell_Water, .5f, .5f }, FGround{ TEXT("brush in water"), Cell_Water | Cell_Slow, .5f, .5f } })
    {
        FMapPlan Plan = Map->GetPlan();
        for (uint8& Cell : Plan.Flags) { Cell = Ground.Flags; }
        Map->Build(Plan, UMapGenSettings::GetRules());
        Skirmish.Tick(3);
        TestEqual(FString::Printf(TEXT("%s: factor"), Ground.Name), Map->SpeedFactorAt(FVector::ZeroVector, true), Ground.Brute);
        TestEqual(FString::Printf(TEXT("%s: brute"), Ground.Name), Speed(1), 300.f * Ground.Brute, 0.5f);
        TestEqual(FString::Printf(TEXT("%s: guards"), Ground.Name), Speed(2), 300.f * Ground.Guards, 0.5f);
    }
    return true;
}

MAP_PLAY_TEST(FMapRepathRateTest, "Movement.Map.PathsSearchedTwiceASecondAtMost")
bool FMapRepathRateTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    StartTeam(Skirmish, TEXT("C1,L1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const FMapObject* Wall = OpenWall(Map->GetPlan(), 600.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    ASkirmishCharacter* Unit = Skirmish.Controller->GetSelection()->GetGroupAnchor(1);
    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    const FVector Goal = Map->GroundPoint(Wall->Position + Across * 500.0);

    // The line flickers between clear and blocked.
    int32 Before = Unit->GetMover()->GetPathSearches();
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Place(Map, Unit, Wall->Position + Across * (Frame % 2 == 0 ? 300.0 : -400.0));
        Unit->GetMover()->SteerPoint(Goal, 1.f / 60.f);
    }
    TestTrue(FString::Printf(TEXT("flickering line: %d searches in a second"), Unit->GetMover()->GetPathSearches() - Before), Unit->GetMover()->GetPathSearches() - Before <= 3);

    // Off the map there is no way anywhere, so every search fails.
    Place(Map, Unit, FVector2D(10600, 0));
    Before = Unit->GetMover()->GetPathSearches();
    for (int32 Frame = 0; Frame < 60; ++Frame) { Unit->GetMover()->SteerPoint(Goal, 1.f / 60.f); }
    TestTrue(FString::Printf(TEXT("failing search: %d searches in a second"), Unit->GetMover()->GetPathSearches() - Before), Unit->GetMover()->GetPathSearches() - Before <= 3);
    return true;
}

// Enemy blocks are in the way of everyone who walks.

namespace
{
    ASkirmishCharacter* BlockAt(const FSkirmishTestWorld& Skirmish, const AGeneratedMap* Map, FVector2D P)
    {
        return EnemyAt(Skirmish, Map->GroundPoint(P) + FVector(0, 0, 0.5 * EnemySizeCm));
    }

    // Puts a group in formation at P, facing Yaw.
    void PlaceGroup(const AGeneratedMap* Map, const TArray<ASkirmishCharacter*>& Members, FVector2D P, float Yaw)
    {
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f * Members[0]->GetBodyScale());
        for (int32 i = 0; i < Members.Num(); ++i)
        {
            Place(Map, Members[i], P + Offsets[i].GetRotated(Yaw));
            Members[i]->SetActorRotation(FRotator(0, Yaw, 0));
            Members[i]->GetCharacterMovement()->StopMovementImmediately();
        }
    }

    // Units still trying to walk although their group has long arrived.
    int32 StillPushing(const TArray<ASkirmishCharacter*>& Members)
    {
        int32 Pushing = 0;
        for (const ASkirmishCharacter* Member : Members) { Pushing += Member->GetCharacterMovement()->GetCurrentAcceleration().Size2D() > 1.0 ? 1 : 0; }
        return Pushing;
    }

    // How far the member farthest from its leader is.
    double Spread(const TArray<ASkirmishCharacter*>& Members)
    {
        double Worst = 0.0;
        for (const ASkirmishCharacter* Member : Members) { Worst = FMath::Max(Worst, FVector::Dist2D(Member->GetActorLocation(), Members[0]->GetActorLocation())); }
        return Worst;
    }
}

MAP_PLAY_TEST(FMapPastBlockTest, "Movement.Map.OrderPastEnemyBlock")
bool FMapPastBlockTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    for (const TCHAR* Text : { TEXT("C1,M1"), TEXT("C1,L1") })
    {
        StartTeam(Skirmish, Text, 5);
        const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
        RemoveEnemies(Skirmish);
        const FVector2D Block = Map->GetPlan().StartZones[1].GetCenter();
        BlockAt(Skirmish, Map, Block);
        // Arrived, it would go back for the enemy it sees.
        Skirmish.Controller->GetMatch()->GetCommands()->SetHoldFire(1, true);
        Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
        const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
        for (const double Way : { 1.0, -1.0 })
        {
            for (const double Aside : { 0.0, 30.0, 60.0 })
            {
                PlaceGroup(Map, Members, Block + FVector2D(-500.0 * Way, Aside), Way > 0 ? 0.f : 180.f);
                Skirmish.Tick(5);
                const FVector2D Goal = Block + FVector2D(500.0 * Way, Aside);
                Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(Goal));
                for (int32 Second = 0; Second < 20 && Members[0]->GetMover()->HasMoveOrder(); ++Second) { Skirmish.Tick(60); }
                Skirmish.Tick(240);
                const FString Case = FString::Printf(TEXT("%s, way %.0f, %.0f aside"), Text, Way, Aside);
                const double Left = FVector2D::Distance(Flat(Members[0]->GetActorLocation()), Goal);
                TestTrue(FString::Printf(TEXT("%s: arrived (%.0f left)"), *Case, Left), Left <= 100.0);
                TestTrue(FString::Printf(TEXT("%s: the group is together (%.0f)"), *Case, Spread(Members)), Spread(Members) <= 400.0);
                TestEqual(FString::Printf(TEXT("%s: units still pushing"), *Case), StillPushing(Members), 0);
            }
        }
    }
    return true;
}

// Start areas are ordinary map, so a test that needs open ground takes a map that happens to have it.
static bool IsOpenBox(const FMapPlan& Plan, const FBox2D& Box)
{
    for (int32 X = 0; X < Plan.FlagSide(); ++X)
    {
        for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
        {
            const FVector2D P = Plan.CellCentre(X, Y);
            if (Box.IsInside(P) && (Plan.FlagsAt(P) & Cell_Blocked)) { return false; }
        }
    }
    return true;
}

static TArray<int32> SeedsWithOpen(TConstArrayView<FBox2D> Boxes, int32 Count)
{
    TArray<int32> Seeds;
    for (int32 Seed = 1; Seed < 2000 && Seeds.Num() < Count; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, GetDefault<UMapGenSettings>()->Rules);
        bool bOpen = true;
        for (const FBox2D& Box : Boxes) { bOpen &= IsOpenBox(Plan, Box); }
        if (bOpen) { Seeds.Add(Seed); }
    }
    return Seeds;
}

MAP_PLAY_TEST(FMapBehindLineTest, "Movement.Map.OrdersBehindEnemyLine")
bool FMapBehindLineTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.bFight = false;
    const FBox2D Ground[] = { FBox2D(FVector2D(8900, -1200), FVector2D(9900, 1600)), FBox2D(FVector2D(-9300, -1200), FVector2D(-8300, 1600)) };
    const TArray<int32> Seeds = SeedsWithOpen(Ground, 5);
    TestEqual(TEXT("maps with open ground at both ends"), Seeds.Num(), 5);
    for (const int32 Seed : Seeds)
    {
        StartTeam(Skirmish, TEXT("C1,M1,M1,L1"), Seed);
        const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
        // This is about walking there: neither side turns on what it sees.
        for (UGroupCommandComponent* Commands : { Skirmish.Controller->GetMatch()->GetCommands(), Skirmish.Controller->GetMatch()->GetEnemyCommands() })
        {
            for (int32 Group = 0; Group < Commands->GetRoster()->GetGroupCount(); ++Group) { Commands->SetHoldFire(Group, true); }
        }
        for (const bool bThere : { true, false })
        {
            // Each group its own spot; the Small Group's is the reviewer's (9400, 200).
            const FVector2D Goals[] = { FVector2D(9400, 200), FVector2D(9400, -700), FVector2D(9400, 1100) };
            TArray<FVector2D> Wanted;
            for (int32 Group = 1; Group <= 3; ++Group)
            {
                Wanted.Add(bThere ? Goals[Group - 1] : FVector2D(-Goals[Group - 1].X + 600.0, Goals[Group - 1].Y));
                Skirmish.Controller->GetSelection()->ToggleCommandGroup(Group);
                Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(Wanted.Last()));
                Skirmish.Controller->GetSelection()->ToggleCommandGroup(Group);
            }
            const auto Walking = [&]()
            {
                bool bAny = false;
                for (int32 Group = 1; Group <= 3; ++Group) { bAny |= Skirmish.Controller->GetSelection()->GetGroupAnchor(Group)->GetMover()->HasMoveOrder(); }
                return bAny;
            };
            for (int32 Second = 0; Second < 180 && Walking(); ++Second) { Skirmish.Tick(60); }
            Skirmish.Tick(480);   // followers ease into their spots
            for (int32 Group = 1; Group <= 3; ++Group)
            {
                const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(Group);
                const FString Case = FString::Printf(TEXT("seed %d, group %d, %s"), Seed, Group, bThere ? TEXT("there") : TEXT("back"));
                const double Left = FVector2D::Distance(Flat(Members[0]->GetActorLocation()), Wanted[Group - 1]);
                TestTrue(FString::Printf(TEXT("%s: arrived (%.0f left)"), *Case, Left), Left <= 100.0);
                TestTrue(FString::Printf(TEXT("%s: the group is together (%.0f)"), *Case, Spread(Members)), Spread(Members) <= 500.0);
                TestEqual(FString::Printf(TEXT("%s: units still pushing"), *Case), StillPushing(Members), 0);
            }
        }
    }
    return true;
}

// The player walks a group past a block so that a member's straight way to its spot leads through it.
MAP_PLAY_TEST(FMapFollowPastBlockTest, "Movement.Map.FollowersRoundEnemyBlock")
bool FMapFollowPastBlockTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    for (const TCHAR* Text : { TEXT("C1,S1"), TEXT("C1,M1") })
    {
        const FBox2D Ground[] = { FBox2D(FVector2D(8100, -600), FVector2D(9900, 600)) };
        const TArray<int32> Seeds = SeedsWithOpen(Ground, 1);
        if (!TestEqual(TEXT("a map with open ground"), Seeds.Num(), 1)) { return false; }
        StartTeam(Skirmish, Text, Seeds[0]);
        const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
        RemoveEnemies(Skirmish);
        Skirmish.Controller->GetSelection()->SelectGroup(1);
        const TArray<ASkirmishCharacter*> Members = Skirmish.Controller->GetSelection()->GetGroupMembers(1);
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f * Members[0]->GetBodyScale());
        const FVector2D Start = Map->GetPlan().StartZones[1].GetCenter() - FVector2D(500, 0);
        for (int32 i = 1; i < Members.Num(); ++i)
        {
            RemoveEnemies(Skirmish);
            // Square in the way of member i, and clear of the leader's.
            const double Y = Offsets[i].Y + (FMath::Abs(Offsets[i].Y) < 1.0 ? 90.0 : 0.0);
            PlaceGroup(Map, Members, Start, 0.f);
            const ASkirmishCharacter* Block = BlockAt(Skirmish, Map, Start + FVector2D(400, Y));
            for (int32 Frame = 0; Frame < 10 * 60 && Members[0]->GetActorLocation().X < Start.X + 1000.0; ++Frame)
            {
                Members[0]->AddMovementInput(FVector::XAxisVector, 1.f);
                Skirmish.Tick(1);
            }
            const FString Case = FString::Printf(TEXT("%s, block before member %d"), Text, i);
            TestTrue(*(Case + TEXT(": the leader got past")), Members[0]->GetActorLocation().X >= Block->GetActorLocation().X + 300.0);
            Skirmish.Tick(5 * 60);
            for (int32 j = 1; j < Members.Num(); ++j)
            {
                const FVector2D Spot = Flat(Members[0]->GetActorLocation()) + Offsets[j].GetRotated(Members[0]->GetActorRotation().Yaw);
                const double Off = FVector2D::Distance(Flat(Members[j]->GetActorLocation()), Spot);
                TestTrue(FString::Printf(TEXT("%s: member %d is at its spot (%.0f cm off)"), *Case, j, Off), Off <= 60.0);
            }
            TestEqual(*(Case + TEXT(": units still pushing")), StillPushing(Members), 0);
        }
    }
    return true;
}

// A block counts from the moment it stands until it is destroyed, also on a new map.
MAP_PLAY_TEST(FMapDeadBlockTest, "Movement.Map.DeadBlockIsNoObstacle")
bool FMapDeadBlockTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    StartTeam(Skirmish, TEXT("C1,L1"), 5);
    AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    RemoveEnemies(Skirmish);
    const FVector2D At = Map->GetPlan().StartZones[1].GetCenter();
    const FVector2D From = At - FVector2D(500, 0), To = At + FVector2D(500, 0);
    TArray<FVector2D> Points;
    const auto Check = [&](const TCHAR* When, bool bBlocked)
    {
        const FMapPathfinder& Paths = Map->GetPathfinder();
        TestEqual(FString::Printf(TEXT("%s: line blocked"), When), !Paths.IsLineClear(From, To, 93.f), bBlocked);
        TestEqual(FString::Printf(TEXT("%s: spot moved"), When), !Paths.NearestOpen(At, 93.f).Equals(At, 1.0), bBlocked);
        TestTrue(FString::Printf(TEXT("%s: a way exists"), When), Paths.Find(From, To, 93.f, Points));
        TestEqual(FString::Printf(TEXT("%s: the way bends"), When), Points.Num() > 1, bBlocked);
    };
    Check(TEXT("before"), false);
    ASkirmishCharacter* Block = BlockAt(Skirmish, Map, At);
    Check(TEXT("standing"), true);
    Map->Generate(6);
    Check(TEXT("standing on a new map"), true);
    Block->Fall();
    Check(TEXT("dead"), false);

    // What the units pay for a block that dies: the next search of each size, all grids to be redone.
    StartTeam(Skirmish, TEXT("C1,S1"), 5);
    const FMapPathfinder& Paths = Map->GetPathfinder();
    const FVector2D Home = Map->GetPlan().StartZones[0].GetCenter(), Behind(9400, 200);
    for (const TCHAR* Round : { TEXT("first"), TEXT("after a death"), TEXT("unchanged") })
    {
        if (FCString::Strcmp(Round, TEXT("after a death")) == 0) { EnemiesIn(Skirmish)[0]->Destroy(); }
        double Ms[3];
        int32 i = 0;
        for (const float Clearance : { 51.f, 72.f, 93.f })
        {
            const double Start = FPlatformTime::Seconds();
            TestTrue(TEXT("a way behind the line"), Paths.Find(Home, Behind, Clearance, Points));
            Ms[i++] = (FPlatformTime::Seconds() - Start) * 1000.0;
        }
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH behind the line, %s: S %.2f ms, M %.2f ms, L %.2f ms"), Round, Ms[0], Ms[1], Ms[2]);
    }
    return true;
}

MAP_PLAY_TEST(FMapNarrowLineTest, "Movement.Map.LargeGoesRoundNarrowLine")
bool FMapNarrowLineTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    StartTeam(Skirmish, TEXT("C1,L1"), 5);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    RemoveEnemies(Skirmish);
    const FVector2D Centre = Map->GetPlan().StartZones[1].GetCenter();
    // Gaps of 100 cm: a Large unit is 126 cm wide.
    for (int32 i = 0; i < 9; ++i) { BlockAt(Skirmish, Map, Centre + FVector2D(0, 220.0 * (i - 4))); }
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
    ASkirmishCharacter* Unit = Skirmish.Controller->GetSelection()->GetGroupAnchor(1);
    for (const double Way : { 1.0, -1.0 })
    {
        Place(Map, Unit, Centre - FVector2D(500.0 * Way, 110));
        Skirmish.Tick(5);
        const FVector2D Goal = Centre + FVector2D(500.0 * Way, -110);
        Skirmish.Controller->GetOrderInput()->OrderMoveTo(Map->GroundPoint(Goal));
        double Widest = 0.0;
        for (int32 Frame = 0; Frame < 40 * 60 && Unit->GetMover()->HasMoveOrder(); ++Frame)
        {
            Skirmish.Tick(1);
            Widest = FMath::Max(Widest, FMath::Abs(Unit->GetActorLocation().Y));
        }
        const double Left = FVector2D::Distance(Flat(Unit->GetActorLocation()), Goal);
        TestTrue(FString::Printf(TEXT("way %.0f: arrived (%.0f left)"), Way, Left), Left <= 100.0);
        TestTrue(FString::Printf(TEXT("way %.0f: round the end of the line (%.0f)"), Way, Widest), Widest > 940.0);
    }
    return true;
}

#endif
