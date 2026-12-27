#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "ArmySightComponent.h"
#include "Engine/TargetPoint.h"

#define SIGHT_TEST(Class, Name) ORDER_TEST(Class, "Sight." Name)

// A field with sight switched on and worked out once.
#define SIGHT_SETUP(...) \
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

SIGHT_TEST(FSightRangeTest, "RangeOfSight")
bool FSightRangeTest::RunTest(const FString&)
{
    SIGHT_SETUP({ { TEXT("Warriors"), { -1000, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestTrue(TEXT("theirs seen at 19 m"), Them->GetAnchor(0)->IsSeen());
    TestTrue(TEXT("ours seen at 19 m"), Us->GetAnchor(0)->IsSeen());
    MoveTo(Them->GetAnchor(0), { 1400, 0 });
    Sight->Refresh(0.f);
    TestFalse(TEXT("theirs hidden at 24 m"), Them->GetAnchor(0)->IsSeen());
    TestFalse(TEXT("ours hidden at 24 m"), Us->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_TEST(FSightSharedTest, "SharedSight")
bool FSightSharedTest::RunTest(const FString&)
{
    SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } }, { TEXT("Archers"), { -1500, 600 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    TestTrue(TEXT("our Archers see it for the Team"), Them->GetAnchor(0)->IsSeen());
    TestTrue(TEXT("their Warriors do not see our Archers"), !Us->GetAnchor(1)->IsSeen());
    return true;
}

SIGHT_TEST(FSightWallTest, "WallHides")
bool FSightWallTest::RunTest(const FString&)
{
    SIGHT_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    AActor* Wall = SpawnWall(Sandbox.World, FVector(500, 0, 150), FVector(1, 3, 3));
    Sight->Refresh(0.f);
    TestFalse(TEXT("behind a wall"), Them->GetAnchor(0)->IsSeen());
    Wall->Destroy();
    Sight->Refresh(0.f);
    TestTrue(TEXT("wall gone"), Them->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_TEST(FSightTreeTest, "TreesConceal")
bool FSightTreeTest::RunTest(const FString&)
{
    SIGHT_SETUP({ { TEXT("Warriors"), { 0, 0 } } }, { { TEXT("Warriors"), { 1000, 0 }, 180.f } });
    AActor* Tree = Pine(Sandbox.World, { 1000, 0 });
    Sight->Refresh(0.f);
    TestFalse(TEXT("in trees at 10 m"), Them->GetAnchor(0)->IsSeen());
    Tree->SetActorLocation(FVector(600, 0, 0));
    MoveTo(Them->GetAnchor(0), { 600, 0 });
    Sight->Refresh(0.f);
    TestTrue(TEXT("in trees at 6 m"), Them->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_TEST(FSightAttackTest, "AttackReveals")
bool FSightAttackTest::RunTest(const FString&)
{
    SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
    Sight->NoteAttack(1, 0);
    Sight->Refresh(0.f);
    TestTrue(TEXT("revealed"), Them->GetAnchor(0)->IsSeen());
    Sight->Refresh(2.9f);
    TestTrue(TEXT("still at 2.9 s"), Them->GetAnchor(0)->IsSeen());
    Sight->Refresh(0.2f);
    TestFalse(TEXT("hidden after 3 s"), Them->GetAnchor(0)->IsSeen());
    return true;
}

SIGHT_TEST(FSightMarkerTest, "Marker")
bool FSightMarkerTest::RunTest(const FString&)
{
    SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } } },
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

SIGHT_TEST(FSightQuietTest, "QuietReveal")
bool FSightQuietTest::RunTest(const FString&)
{
    SIGHT_SETUP({ { TEXT("Warriors"), { -1500, 0 } } }, { { TEXT("Warriors"), { 900, 0 }, 180.f } });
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

#endif
