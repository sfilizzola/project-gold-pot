#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "ArmySightComponent.h"
#include "GeneratedMap.h"
#include "MapPath.h"
#include "Engine/TargetPoint.h"

#define ARMY_SIGHT_TEST(Class, Name) ORDER_TEST(Class, "Sight." Name)

// A field with sight switched on and worked out once.
#define ARMY_SIGHT_SETUP(...) \
    BATTLE_SETUP(__VA_ARGS__); \
    UArmySightComponent* Sight = C->GetSight(); \
    Sight->bRevealAll = false; \
    Sight->SetSides(C->GetCommands(), C->GetEnemyCommands())

namespace
{
    void MoveTo(ASandboxDummy* Dummy, const FVector2D& At) { Dummy->SetActorLocation(FVector(At.X, At.Y, Dummy->GetActorLocation().Z)); }

    AActor* Pine(UWorld* World, const FVector2D& At)
    {
        AActor* Tree = World->SpawnActor<ATargetPoint>(FVector(At.X, At.Y, 0.f), FRotator::ZeroRotator);
        Tree->Tags.Add(TEXT("SandboxPine"));
        return Tree;
    }
}

ARMY_SIGHT_TEST(FSightRangeTest, "RangeOfSight")
bool FSightRangeTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { -1000, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestTrue(TEXT("theirs seen at 19 m"), Them->GetAnchor(0)->IsSeen());
    TestTrue(TEXT("ours seen at 19 m"), Us->GetAnchor(0)->IsSeen());
    MoveTo(Them->GetAnchor(0), { 1400, 0 });
    Sight->Refresh(0.f);
    TestFalse(TEXT("theirs hidden at 24 m"), Them->GetAnchor(0)->IsSeen());
    TestFalse(TEXT("ours hidden at 24 m"), Us->GetAnchor(0)->IsSeen());
    return true;
}

ARMY_SIGHT_TEST(FSightSharedTest, "SharedSight")
bool FSightSharedTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } }, { TEXT("Archers"), { -1500, 600 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestTrue(TEXT("our Archers see it for the Team"), Them->GetAnchor(0)->IsSeen());
    TestTrue(TEXT("their Warriors do not see our Archers"), !Us->GetAnchor(1)->IsSeen());
    return true;
}

ARMY_SIGHT_TEST(FSightWallTest, "WallHides")
bool FSightWallTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    AActor* Wall = SpawnWall(Sandbox.World, FVector(500, 0, 150), FVector(1, 3, 3));
    Sight->Refresh(0.f);
    TestFalse(TEXT("behind a wall"), Them->GetAnchor(0)->IsSeen());
    Wall->Destroy();
    Sight->Refresh(0.f);
    TestTrue(TEXT("wall gone"), Them->GetAnchor(0)->IsSeen());
    return true;
}

ARMY_SIGHT_TEST(FSightTreeTest, "TreesConceal")
bool FSightTreeTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    AActor* Tree = Pine(Sandbox.World, { 1000, 0 });
    Sight->Refresh(0.f);
    TestFalse(TEXT("in trees at 10 m"), Them->GetAnchor(0)->IsSeen());
    Tree->SetActorLocation(FVector(600, 0, 0));
    MoveTo(Them->GetAnchor(0), { 600, 0 });
    Sight->Refresh(0.f);
    TestTrue(TEXT("in trees at 6 m"), Them->GetAnchor(0)->IsSeen());
    return true;
}

ARMY_SIGHT_TEST(FSightAttackTest, "AttackReveals")
bool FSightAttackTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    Sight->NoteAttack(1, 0);
    Sight->Refresh(0.f);
    TestTrue(TEXT("revealed"), Them->GetAnchor(0)->IsSeen());
    Sight->Refresh(2.9f);
    TestTrue(TEXT("still at 2.9 s"), Them->GetAnchor(0)->IsSeen());
    Sight->Refresh(0.2f);
    TestFalse(TEXT("hidden after 3 s"), Them->GetAnchor(0)->IsSeen());
    return true;
}

ARMY_SIGHT_TEST(FSightMarkerTest, "Marker")
bool FSightMarkerTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } } },
        { { TEXT("Warriors"), { -500, 0 }, 180.f }, { TEXT("Warriors"), { 1500, 1500 }, 180.f } });
    TestEqual(TEXT("none for one never seen"), Sight->GetMarkers(0).Num(), 0);
    MoveTo(Them->GetAnchor(0), { 1500, 0 });
    Sight->Refresh(0.1f);
    const TArray<FArmyMarker> Markers = Sight->GetMarkers(0);
    TestEqual(TEXT("one marker"), Markers.Num(), 1);
    TestTrue(TEXT("where last seen"), Markers.Num() == 1 && FVector::Dist2D(Markers[0].At, FVector(-500, 0, 0)) < 10.0);
    Sight->Refresh(5.1f);
    TestEqual(TEXT("gone after 5 s"), Sight->GetMarkers(0).Num(), 0);
    MoveTo(Them->GetAnchor(0), { -500, 0 });
    Sight->Refresh(0.1f);
    Them->GetAnchor(0)->Destroy();
    Sight->Refresh(0.1f);
    TestEqual(TEXT("none for the wiped out"), Sight->GetMarkers(0).Num(), 0);
    return true;
}

ARMY_SIGHT_TEST(FSightQuietTest, "QuietReveal")
bool FSightQuietTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    Sight->Refresh(600.f);
    TestFalse(TEXT("nothing before the first hit"), Them->GetAnchor(0)->IsSeen());
    Sight->NoteBlow();
    Sight->Refresh(0.f);
    Sight->Refresh(299.f);
    TestFalse(TEXT("not at 299 s"), Them->GetAnchor(0)->IsSeen());
    Sight->Refresh(1.f);
    TestTrue(TEXT("at 300 s"), Them->GetAnchor(0)->IsSeen());
    Sight->NoteBlow();
    Sight->Refresh(0.1f);
    TestFalse(TEXT("a hit hides again"), Them->GetAnchor(0)->IsSeen());
    TestEqual(TEXT("leaving a marker"), Sight->GetMarkers(0).Num(), 1);
    return true;
}

ARMY_SIGHT_TEST(FSightNoShotTest, "NoShotAtUnseen")
bool FSightNoShotTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Archers"), { -1500, 0 } }, { TEXT("Riders"), { 0, 1500 } } }, { { TEXT("Warriors"), { 0, 0 }, 180.f } });
    Pine(Sandbox.World, { 0, 0 });
    Sight->Refresh(0.f);
    Battle->Resolve();
    TestEqual(TEXT("nobody shoots what nobody sees"), Lost(Them, 0), 0);
    TestTrue(TEXT("nobody turns on it"), Us->GetAnchor(0)->FindSeenEnemy(5000.f) == nullptr);
    MoveTo(Us->GetAnchor(1), { 0, 400 });
    Sight->Refresh(0.f);
    Battle->Resolve();
    TestTrue(TEXT("a spotter lets the Archers shoot"), Lost(Them, 0) > 0);
    return true;
}

ARMY_SIGHT_TEST(FSightCannotPickTest, "CannotPickOrOrderUnseen")
bool FSightCannotPickTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } }, { TEXT("Warriors"), { -1500, 600 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    ASandboxDummy* Enemy = Them->GetAnchor(0);
    TestFalse(TEXT("cannot be picked"), C->PickEnemy(Enemy));
    const FSandboxAim Aim = C->ResolveAim(Enemy->GetActorLocation() + FVector(0, 0, 800), FVector(0, 0, -1));
    TestTrue(TEXT("the crosshair finds only ground"), Aim.Kind == ESandboxAim::Ground);
    C->SelectAllForCommand();
    FSandboxAim Forged;
    Forged.Kind = ESandboxAim::Enemy;
    Forged.Enemy = Enemy;
    Forged.Point = Enemy->GetActorLocation();
    TestFalse(TEXT("cannot be ordered against"), C->OrderContext(Forged));
    return true;
}

ARMY_SIGHT_TEST(FSightOrderEndsTest, "AttackOrderEndsWhereLastSeen")
bool FSightOrderEndsTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 1500 } }, { TEXT("Warriors"), { -500, 0 } } }, { { TEXT("Guards"), { 500, 0 }, 180.f } });
    FGroupOrder Attack;
    Attack.Kind = EGroupOrder::AttackTarget;
    Attack.Target = Them->GetAnchor(0);
    TestTrue(TEXT("ordered"), C->GetCommands()->Issue(1, Attack));
    MoveTo(Them->GetAnchor(0), { 1800, -1800 });
    Sight->Refresh(0.1f);
    TestFalse(TEXT("gone"), Them->GetAnchor(0)->IsSeen());
    Sandbox.Tick(480);
    TestTrue(TEXT("the attack is over"), Us->GetOrder(1).Kind == EGroupOrder::Defend);
    const FVector At = Us->GetAnchor(1)->GetActorLocation();
    TestTrue(FString::Printf(TEXT("at the last-seen spot (%s)"), *At.ToString()), FVector::Dist2D(At, FVector(500, 0, 0)) < 200.0);
    return true;
}

ARMY_SIGHT_TEST(FSightPickKeptTest, "PickIsRemembered")
bool FSightPickKeptTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Archers"), { -1500, 0 } } }, { { TEXT("Warriors"), { -1500, 900 }, -90.f }, { TEXT("Warriors"), { 0, 0 }, 180.f } });
    TestTrue(TEXT("picked"), C->PickEnemy(Them->GetAnchor(1)));
    AActor* Tree = Pine(Sandbox.World, { 0, 0 });
    Sight->Refresh(0.f);
    Battle->Resolve();
    TestEqual(TEXT("not while hidden"), Lost(Them, 1), 0);
    Tree->Destroy();
    Sight->Refresh(0.f);
    Battle->Resolve();
    TestTrue(TEXT("again once seen"), Lost(Them, 1) > 0);
    return true;
}

ARMY_SIGHT_TEST(FSightBodyguardTest, "BodyguardLetsGo")
bool FSightBodyguardTest::RunTest(const FString&)
{
    ARMY_SIGHT_SETUP({ { TEXT("Commander"), { -1500, 0 } }, { TEXT("Warriors"), { -1500, 600 } } }, { { TEXT("Guards"), { -720, 0 }, 180.f } });
    Sandbox.bFight = false;
    FGroupOrder Follow;
    Follow.Kind = EGroupOrder::Follow;
    Follow.Leader = 0;
    TestTrue(TEXT("follows"), C->GetCommands()->Issue(1, Follow));
    Us->GetAnchor(0)->NoteAttack(Them->GetAnchor(0));
    Sandbox.Tick(2);
    TestTrue(TEXT("joins in"), Us->GetAnchor(1)->GetPriorityTarget() == Them->GetAnchor(0));
    Pine(Sandbox.World, { -720, 0 });
    Sight->Refresh(0.1f);
    TestFalse(TEXT("gone into the trees"), Them->GetAnchor(0)->IsSeen());
    Sandbox.Tick(2);
    TestTrue(TEXT("lets go"), Us->GetAnchor(1)->GetPriorityTarget() == nullptr);
    return true;
}

ARMY_SIGHT_TEST(FSightPathTest, "HiddenBlocksNothing")
bool FSightPathTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Sandbox.IsReady())) { return false; }
    SpawnCodes(Sandbox, TEXT("C1,M1"));
    ASandboxController* C = Sandbox.Controller;
    UArmySightComponent* Sight = C->GetSight();
    Sight->bRevealAll = false;
    Sight->SetSides(C->GetCommands(), C->GetEnemyCommands());
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    if (!TestTrue(TEXT("map"), Map != nullptr)) { return false; }
    const FVector2D At(C->GetEnemyCommands()->GetAnchor(0)->GetActorLocation());
    const FVector2D From = At - FVector2D(200, 0), To = At + FVector2D(200, 0);
    TestTrue(TEXT("the way runs straight through a hidden enemy"), Map->GetPathfinder(0).IsWayOpen(From, To, 60.0));
    Sight->bRevealAll = true;
    Sight->Refresh(0.f);
    TestFalse(TEXT("and goes round a seen one"), Map->GetPathfinder(0).IsWayOpen(From, To, 60.0));
    return true;
}

#endif
