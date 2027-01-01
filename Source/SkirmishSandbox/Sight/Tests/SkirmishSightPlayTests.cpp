#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Match/SkirmishFieldComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Sight/SkirmishSightComponent.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Engine/TargetPoint.h"
#include "UI/SkirmishHudState.h"
#include "UI/SkirmishHudWidgets.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"

#define SIGHT_PLAY_TEST(Class, Name) ORDER_TEST(Class, "Sight." Name)

// A field with sight switched on and worked out once.
#define SIGHT_PLAY_SETUP(...) \
    BATTLE_SETUP(__VA_ARGS__); \
    USkirmishSightComponent* Sight = C->GetMatch()->GetSight(); \
    Sight->bRevealAll = false; \
    Sight->SetSides(C->GetMatch()->GetCommands()->GetRoster(), C->GetMatch()->GetEnemyCommands()->GetRoster())

namespace
{
    void MoveTo(ASkirmishCharacter* Character, const FVector2D& At) { Character->SetActorLocation(FVector(At.X, At.Y, Character->GetActorLocation().Z)); }

    AActor* Pine(UWorld* World, const FVector2D& At)
    {
        AActor* Tree = World->SpawnActor<ATargetPoint>(FVector(At.X, At.Y, 0.f), FRotator::ZeroRotator);
        Tree->Tags.Add(TEXT("SkirmishPine"));
        return Tree;
    }
}

SIGHT_PLAY_TEST(FSightRangeTest, "RangeOfSight")
bool FSightRangeTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1000, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestTrue(TEXT("theirs seen at 19 m"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    TestTrue(TEXT("ours seen at 19 m"), Us->GetRoster()->GetAnchor(0)->IsSeen());
    MoveTo(Them->GetRoster()->GetAnchor(0), { 1400, 0 });
    Sight->Refresh(0.f);
    TestFalse(TEXT("theirs hidden at 24 m"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    TestFalse(TEXT("ours hidden at 24 m"), Us->GetRoster()->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_PLAY_TEST(FSightSharedTest, "SharedSight")
bool FSightSharedTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } }, { TEXT("Archers"), { -1500, 600 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestTrue(TEXT("our Archers see it for the Team"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    TestTrue(TEXT("their Warriors do not see our Archers"), !Us->GetRoster()->GetAnchor(1)->IsSeen());
    return true;
}

SIGHT_PLAY_TEST(FSightWallTest, "WallHides")
bool FSightWallTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    AActor* Wall = SpawnWall(Skirmish.World, FVector(500, 0, 150), FVector(1, 3, 3));
    Sight->Refresh(0.f);
    TestFalse(TEXT("behind a wall"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Wall->Destroy();
    Sight->Refresh(0.f);
    TestTrue(TEXT("wall gone"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_PLAY_TEST(FSightTreeTest, "TreesConceal")
bool FSightTreeTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    AActor* Tree = Pine(Skirmish.World, { 1000, 0 });
    Sight->Refresh(0.f);
    TestFalse(TEXT("in trees at 10 m"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Tree->SetActorLocation(FVector(600, 0, 0));
    MoveTo(Them->GetRoster()->GetAnchor(0), { 600, 0 });
    Sight->Refresh(0.f);
    TestTrue(TEXT("in trees at 6 m"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_PLAY_TEST(FSightBruteTreesTest, "BrutesInTrees")
bool FSightBruteTreesTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Brute"), { 1000, 0 }, 180.f } });
    Pine(Skirmish.World, { 1000, 0 });
    Sight->Refresh(0.f);
    const ASkirmishCharacter* Brute = Them->GetRoster()->GetAnchor(0);
    TestTrue(TEXT("trees do not hide a Brute at 10 m"), Brute->IsSeen());
    TestTrue(TEXT("tested a Brute"), Brute->GetWho().Role == EArmyRole::Brute);
    return true;
}

SIGHT_PLAY_TEST(FSightBruteCardTest, "BruteCardInTrees")
bool FSightBruteCardTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Brute"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    Pine(Skirmish.World, { 0, 0 });
    Sight->Refresh(0.f);
    TestFalse(TEXT("no concealment on the Brute card"), BuildHudState(*C).Groups[0].bConcealed);
    return true;
}

SIGHT_PLAY_TEST(FSightGeneratedForestTest, "GeneratedForest")
bool FSightGeneratedForestTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(7);
    SpawnCodes(Skirmish, TEXT("C1,M1"));
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    const FMapPlan& Plan = Map->GetPlan();
    const FMapObject* Log = Plan.Objects.FindByPredicate([](const FMapObject& Item) { return Item.Kind == EMapObjectKind::FallenLog; });
    if (!TestNotNull(TEXT("log inside a forest"), Log)) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    ASkirmishCharacter* Unit = C->GetMatch()->GetCommands()->GetRoster()->GetAnchor(0);
    const FVector At(Log->Position, Plan.HeightAt(Log->Position) + 100.);
    Unit->SetActorLocation(At);
    TestTrue(TEXT("forest conceals the commander"), BuildHudState(*C).Groups[0].bConcealed);
    TestEqual(TEXT("forest speed"), Map->SpeedFactorAt(At, false), .5f);
    TestEqual(TEXT("Brute speed"), Map->SpeedFactorAt(At, true), 1.f);
    return true;
}

SIGHT_PLAY_TEST(FSightAttackTest, "AttackReveals")
bool FSightAttackTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    Sight->NoteAttack(1, 0);
    Sight->Refresh(0.f);
    TestTrue(TEXT("revealed"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Sight->Refresh(2.9f);
    TestTrue(TEXT("still at 2.9 s"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Sight->Refresh(0.2f);
    TestFalse(TEXT("hidden after 3 s"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_PLAY_TEST(FSightMarkerTest, "Marker")
bool FSightMarkerTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } },
        { { TEXT("Warriors"), { -500, 0 }, 180.f }, { TEXT("Warriors"), { 1500, 1500 }, 180.f } });
    TestEqual(TEXT("none for one never seen"), Sight->GetMarkers(0).Num(), 0);
    MoveTo(Them->GetRoster()->GetAnchor(0), { 1500, 0 });
    Sight->Refresh(0.1f);
    const TArray<FSkirmishMarker> Markers = Sight->GetMarkers(0);
    TestEqual(TEXT("one marker"), Markers.Num(), 1);
    TestTrue(TEXT("where last seen"), Markers.Num() == 1 && FVector::Dist2D(Markers[0].At, FVector(-500, 0, 0)) < 10.0);
    Sight->Refresh(5.1f);
    TestEqual(TEXT("gone after 5 s"), Sight->GetMarkers(0).Num(), 0);
    MoveTo(Them->GetRoster()->GetAnchor(0), { -500, 0 });
    Sight->Refresh(0.1f);
    Them->GetRoster()->GetAnchor(0)->Destroy();
    Sight->Refresh(0.1f);
    TestEqual(TEXT("none for the wiped out"), Sight->GetMarkers(0).Num(), 0);
    return true;
}

SIGHT_PLAY_TEST(FSightQuietTest, "QuietReveal")
bool FSightQuietTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    Sight->Refresh(600.f);
    TestFalse(TEXT("nothing before the first hit"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Sight->NoteBlow();
    Sight->Refresh(0.f);
    Sight->Refresh(299.f);
    TestFalse(TEXT("not at 299 s"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Sight->Refresh(1.f);
    TestTrue(TEXT("at 300 s"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Sight->NoteBlow();
    Sight->Refresh(0.1f);
    TestFalse(TEXT("a hit hides again"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    TestEqual(TEXT("leaving a marker"), Sight->GetMarkers(0).Num(), 1);
    return true;
}

SIGHT_PLAY_TEST(FSightNoShotTest, "NoShotAtUnseen")
bool FSightNoShotTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Archers"), { -1500, 0 } }, { TEXT("Riders"), { 0, 1500 } } }, { { TEXT("Warriors"), { 0, 0 }, 180.f } });
    Pine(Skirmish.World, { 0, 0 });
    Sight->Refresh(0.f);
    Battle->Resolve();
    TestEqual(TEXT("nobody shoots what nobody sees"), Lost(Them, 0), 0);
    TestTrue(TEXT("nobody turns on it"), Us->GetRoster()->GetAnchor(0)->GetAttack()->FindSeenEnemy(5000.f) == nullptr);
    MoveTo(Us->GetRoster()->GetAnchor(1), { 0, 400 });
    Sight->Refresh(0.f);
    Battle->Resolve();
    TestTrue(TEXT("a spotter lets the Archers shoot"), Lost(Them, 0) > 0);
    return true;
}

SIGHT_PLAY_TEST(FSightCannotPickTest, "CannotOrderUnseen")
bool FSightCannotPickTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } }, { TEXT("Warriors"), { -1500, 600 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    ASkirmishCharacter* Enemy = Them->GetRoster()->GetAnchor(0);
    const FSkirmishAim Aim = C->GetOrderInput()->ResolveAim(Enemy->GetActorLocation() + FVector(0, 0, 800), FVector(0, 0, -1));
    TestTrue(TEXT("the crosshair finds only ground"), Aim.Kind == ESkirmishAim::Ground);
    C->GetSelection()->SelectAllForCommand();
    FSkirmishAim Forged;
    Forged.Kind = ESkirmishAim::Enemy;
    Forged.Enemy = Enemy;
    Forged.Point = Enemy->GetActorLocation();
    TestFalse(TEXT("cannot be ordered against"), C->GetOrderInput()->OrderContext(Forged));
    return true;
}

SIGHT_PLAY_TEST(FSightOrderEndsTest, "AttackOrderEndsWhereLastSeen")
bool FSightOrderEndsTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 1500 } }, { TEXT("Warriors"), { -500, 0 } } }, { { TEXT("Guards"), { 500, 0 }, 180.f } });
    FGroupOrder Attack;
    Attack.Kind = EGroupOrder::AttackTarget;
    Attack.Target = Them->GetRoster()->GetAnchor(0);
    TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, Attack));
    MoveTo(Them->GetRoster()->GetAnchor(0), { 1800, -1800 });
    Sight->Refresh(0.1f);
    TestFalse(TEXT("gone"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Skirmish.Tick(480);
    TestTrue(TEXT("the attack is over"), Us->GetOrder(1).Kind == EGroupOrder::Attack);
    const FVector At = Us->GetRoster()->GetAnchor(1)->GetActorLocation();
    TestTrue(FString::Printf(TEXT("at the last-seen spot (%s)"), *At.ToString()), FVector::Dist2D(At, FVector(500, 0, 0)) < 200.0);
    return true;
}

SIGHT_PLAY_TEST(FSightBodyguardTest, "BodyguardLetsGo")
bool FSightBodyguardTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Commander"), { -1500, 0 } }, { TEXT("Warriors"), { -1500, 600 } } }, { { TEXT("Guards"), { -720, 0 }, 180.f } });
    Skirmish.bFight = false;
    FGroupOrder Follow;
    Follow.Kind = EGroupOrder::Follow;
    Follow.Leader = 0;
    TestTrue(TEXT("follows"), C->GetMatch()->GetCommands()->Issue(1, Follow));
    Us->GetRoster()->GetAnchor(0)->GetAttack()->NoteAttack(Them->GetRoster()->GetAnchor(0));
    Skirmish.Tick(2);
    TestTrue(TEXT("joins in"), Us->GetRoster()->GetAnchor(1)->GetAttack()->GetPriorityTarget() == Them->GetRoster()->GetAnchor(0));
    Pine(Skirmish.World, { -720, 0 });
    Sight->Refresh(0.1f);
    TestFalse(TEXT("gone into the trees"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    Skirmish.Tick(2);
    TestTrue(TEXT("lets go"), Us->GetRoster()->GetAnchor(1)->GetAttack()->GetPriorityTarget() == nullptr);
    return true;
}

SIGHT_PLAY_TEST(FSightPathTest, "HiddenBlocksNothing")
bool FSightPathTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const AGeneratedMap* Map = nullptr;
    FVector2D At = FVector2D::ZeroVector;
    // Start areas are ordinary map: take one with nothing solid around the enemy.
    bool bOpen = false;
    for (int32 Seed = 1; Seed < 200 && !bOpen; ++Seed)
    {
        USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(Seed);
        SpawnCodes(Skirmish, TEXT("C1,M1"));
        Map = AGeneratedMap::Find(Skirmish.World);
        if (!TestTrue(TEXT("map"), Map != nullptr)) { return false; }
        At = FVector2D(C->GetMatch()->GetEnemyCommands()->GetRoster()->GetAnchor(0)->GetActorLocation());
        const FBox2D Around(At - FVector2D(400, 400), At + FVector2D(400, 400));
        bOpen = true;
        const FMapPlan& Plan = Map->GetPlan();
        for (int32 X = 0; X < Plan.FlagSide(); ++X)
        {
            for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
            {
                if (Around.IsInside(Plan.CellCentre(X, Y)) && (Plan.FlagsAt(Plan.CellCentre(X, Y)) & Cell_Blocked)) { bOpen = false; }
            }
        }
    }
    if (!TestTrue(TEXT("open ground around the enemy"), bOpen)) { return false; }
    USkirmishSightComponent* Sight = C->GetMatch()->GetSight();
    Sight->bRevealAll = false;
    Sight->SetSides(C->GetMatch()->GetCommands()->GetRoster(), C->GetMatch()->GetEnemyCommands()->GetRoster());
    const FVector2D From = At - FVector2D(200, 0), To = At + FVector2D(200, 0);
    TestTrue(TEXT("the way runs straight through a hidden enemy"), Map->GetPathfinder(0).IsWayOpen(From, To, 60.0));
    Sight->bRevealAll = true;
    Sight->Refresh(0.f);
    TestFalse(TEXT("and goes round a seen one"), Map->GetPathfinder(0).IsWayOpen(From, To, 60.0));
    return true;
}

SIGHT_PLAY_TEST(FSightNotDrawnTest, "HiddenNotDrawn")
bool FSightNotDrawnTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestFalse(TEXT("hidden enemy"), Them->GetRoster()->GetAnchor(0)->IsDrawn());
    TestTrue(TEXT("ours, though they cannot see it"), Us->GetRoster()->GetAnchor(0)->IsDrawn());
    MoveTo(Them->GetRoster()->GetAnchor(0), { -500, 0 });
    Sight->Refresh(0.1f);
    TestTrue(TEXT("drawn once seen"), Them->GetRoster()->GetAnchor(0)->IsDrawn());
    return true;
}

SIGHT_PLAY_TEST(FSightMarkerHudTest, "MarkerInHud")
bool FSightMarkerHudTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { -500, 0 }, 180.f } });
    TestEqual(TEXT("no marker while seen"), BuildHudState(*C).Sightings.Num(), 0);
    MoveTo(Them->GetRoster()->GetAnchor(0), { 1500, 0 });
    Sight->Refresh(0.1f);
    const FSkirmishHudState State = BuildHudState(*C);
    if (!TestEqual(TEXT("one marker"), State.Sightings.Num(), 1)) { return false; }
    TestFalse(TEXT("not a scout's report"), State.Sightings[0].bEnemySeen);
    TestTrue(TEXT("where last seen"), FVector::Dist2D(State.Sightings[0].At, FVector(-500, 0, 0)) < 10.0);
    Sight->Refresh(5.1f);
    TestEqual(TEXT("gone after 5 s"), BuildHudState(*C).Sightings.Num(), 0);
    return true;
}

SIGHT_PLAY_TEST(FSightPlateTest, "ConcealedPlate")
bool FSightPlateTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { -900, 0 }, 180.f } });
    TestFalse(TEXT("open ground"), BuildHudState(*C).Groups[0].bConcealed);
    AActor* Tree = Pine(Skirmish.World, { -1500, 150 });
    const FSkirmishHudState State = BuildHudState(*C);
    TestTrue(TEXT("among trees, whoever is near"), State.Groups[0].bConcealed);
    UClass* CardClass = LoadClass<USkirmishCardWidget>(nullptr, TEXT("/Game/UI/WBP_UnitCard.WBP_UnitCard_C"));
    USkirmishCardWidget* Card = CardClass ? CreateWidget<USkirmishCardWidget>(Skirmish.World, CardClass) : nullptr;
    if (!TestNotNull(TEXT("card"), Card)) { return false; }
    Card->Show(State.Groups[0], State.Army);
    const UWidget* Chip = Card->WidgetTree->FindWidget(TEXT("ConcealedChip"));
    if (!TestNotNull(TEXT("the card has the plate"), Chip)) { return false; }
    TestTrue(TEXT("shown"), Chip->GetVisibility() != ESlateVisibility::Collapsed);
    // A second figure of the Group, out of the trees.
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ASkirmishCharacter* Second = Skirmish.World->SpawnActor<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), FVector(-1500, 700, 98), FRotator::ZeroRotator, Params);
    Second->SetSide(0);
    Second->SetGroupId(0);
    Second->SetSlot(0);
    Become(Second, TEXT("Warriors"));
    C->GetSelection()->SetSquad({ Us->GetRoster()->GetAnchor(0), Second });
    TestFalse(TEXT("one figure outside"), BuildHudState(*C).Groups[0].bConcealed);
    Tree->Destroy();
    return true;
}

SIGHT_PLAY_TEST(FSightNoticeTest, "FirstSeenNotice")
bool FSightNoticeTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } },
        { { TEXT("Warriors"), { 900, 0 }, 180.f }, { TEXT("Warriors"), { 1500, 1500 }, 180.f } });
    TestTrue(TEXT("nothing seen, nothing said"), C->GetNotices()->GetNotice().IsEmpty());
    MoveTo(Them->GetRoster()->GetAnchor(0), { -500, 0 });
    Sight->Refresh(0.1f);
    TestEqual(TEXT("first seen"), C->GetNotices()->GetNotice(), FString(TEXT("Group 1: enemy sighted")));
    MoveTo(Them->GetRoster()->GetAnchor(0), { 900, 0 });
    Sight->Refresh(0.1f);
    Skirmish.Tick(600);
    TestTrue(TEXT("the notice has gone"), C->GetNotices()->GetNotice().IsEmpty());
    MoveTo(Them->GetRoster()->GetAnchor(0), { -500, 0 });
    Sight->Refresh(0.1f);
    TestTrue(TEXT("not said twice"), C->GetNotices()->GetNotice().IsEmpty());
    Sight->NoteAttack(1, 1);
    Sight->Refresh(0.f);
    TestEqual(TEXT("revealed by attacking"), C->GetNotices()->GetNotice(), FString(TEXT("Enemy sighted")));
    Sight->SetSides(C->GetMatch()->GetCommands()->GetRoster(), C->GetMatch()->GetEnemyCommands()->GetRoster());
    TestEqual(TEXT("a new match notices anew"), C->GetNotices()->GetNotice(), FString(TEXT("Group 1: enemy sighted")));
    return true;
}

SIGHT_PLAY_TEST(FSightNewMatchTest, "NewMatchClean")
bool FSightNewMatchTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { -500, 0 }, 180.f } });
    Sight->NoteBlow();
    MoveTo(Them->GetRoster()->GetAnchor(0), { 1500, 0 });
    Sight->Refresh(100.f);
    Sight->Refresh(1.f);
    TestEqual(TEXT("a marker"), Sight->GetMarkers(0).Num(), 1);
    TestTrue(TEXT("the clock runs"), Sight->GetQuiet().QuietSeconds > 0.f);
    Sight->SetSides(C->GetMatch()->GetCommands()->GetRoster(), C->GetMatch()->GetEnemyCommands()->GetRoster());
    TestEqual(TEXT("no marker left over"), Sight->GetMarkers(0).Num(), 0);
    TestTrue(TEXT("the clock is back at zero"), Sight->GetQuiet().QuietSeconds == 0.f && !Sight->GetQuiet().bStruck);
    return true;
}

SIGHT_PLAY_TEST(FSightAttackMoveTest, "AttackMoveLetsGo")
bool FSightAttackMoveTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { 1800, -1800 } }, { TEXT("Archers"), { -1500, 0 } } }, { { TEXT("Guards"), { 200, 0 }, 180.f } });
    // Neither melee group may go for what it sees: the Warriors would keep the Guards in view, the Guards would charge.
    C->GetMatch()->GetCommands()->SetHoldFire(0, true);
    C->GetMatch()->GetEnemyCommands()->SetHoldFire(0, true);
    FGroupOrder March;
    March.Kind = EGroupOrder::AttackMove;
    March.Goal = FVector(-1500, 1500, 0);
    TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, March));
    Skirmish.Tick(30);
    const FVector Halt = Us->GetRoster()->GetAnchor(1)->GetActorLocation();
    TestTrue(TEXT("halts to shoot"), FVector::Dist2D(Halt, FVector(-1500, 0, 0)) < 100.0);
    Pine(Skirmish.World, { 200, 0 });
    Skirmish.Tick(120);
    TestFalse(TEXT("hidden"), Them->GetRoster()->GetAnchor(0)->IsSeen());
    TestTrue(TEXT("marches on"), FVector::Dist2D(Us->GetRoster()->GetAnchor(1)->GetActorLocation(), Halt) > 200.0);
    return true;
}

SIGHT_PLAY_TEST(FSightScoutShotTest, "ScoutReportsItsAttacker")
bool FSightScoutShotTest::RunTest(const FString&)
{
    SIGHT_PLAY_SETUP({ { TEXT("Warriors"), { 1800, -1800 } }, { TEXT("Riders"), { -1500, 0 } } },
        { { TEXT("Guards"), { -1500, 700 }, -90.f }, { TEXT("Archers"), { 200, 0 }, 180.f } });
    FGroupOrder Scout;
    Scout.Kind = EGroupOrder::Scout;
    Scout.Goal = FVector(-1500, -1500, 0);
    TestTrue(TEXT("sent"), C->GetMatch()->GetCommands()->Issue(1, Scout));
    Battle->Resolve();
    TestTrue(TEXT("shot"), Lost(Us, 1) > 0);
    Skirmish.Tick(2);
    if (!TestEqual(TEXT("reported"), Us->GetSightings().Num(), 1)) { return false; }
    TestTrue(TEXT("where the attacker is, not the nearest enemy"), FVector::Dist2D(Us->GetSightings()[0].At, FVector(200, 0, 0)) < 50.0);
    return true;
}

#endif
