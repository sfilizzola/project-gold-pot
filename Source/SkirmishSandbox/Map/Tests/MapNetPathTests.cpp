#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/MapTestHelpers.h"
#include "ProceduralMeshComponent.h"
#include "Sight/SkirmishSightComponent.h"

// Paths in a two-player match: each side walks round only what it sees.

namespace
{
    // One figure per side, both seen, well apart on open ground. False if the world is missing.
    bool SpawnPair(FSkirmishTestWorld& Skirmish, AGeneratedMap*& Map, ASkirmishCharacter* (&Figures)[2])
    {
        Map = SpawnBareMap(Skirmish);
        if (!Map) { return false; }
        Map->Generate(5);
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const FVector2D At = Map->GetPathfinder().NearestOpen(FVector2D(Side ? 1500.0 : -1500.0, 0.0), 200.f);
            Figures[Side] = EnemyAt(Skirmish, Map->GroundPoint(At));
            Figures[Side]->SetSide(Side);
            Figures[Side]->SetSeen(true);
        }
        AGeneratedMap::UpdateBlocks(Skirmish.World);
        return true;
    }

    // Whether Side's paths may stand where Figure does.
    bool Open(const AGeneratedMap& Map, int32 Side, const FVector& Figure)
    {
        return Map.GetPathfinder(Side).IsOpen(FVector2D(Figure), 40.0, nullptr, 1.0);
    }
}

// A guest cannot find the host's map by name, so a correction given relative to it is dropped and its figure never put right.
MAP_PLAY_TEST(FMapIsNoMovingBaseTest, "Map.CorrectionsAreNotRelativeToTheMap")
bool FMapIsNoMovingBaseTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = SpawnBareMap(Skirmish);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    Map->Generate(5);
    int32 Checked = 0;
    for (const UActorComponent* Component : Map->GetComponents())
    {
        const UProceduralMeshComponent* Mesh = Cast<UProceduralMeshComponent>(Component);
        if (!Mesh || !Mesh->IsCollisionEnabled()) { continue; }
        ++Checked;
        TestFalse(*FString::Printf(TEXT("%s counts as moving"), *Mesh->GetName()), Mesh->Mobility == EComponentMobility::Movable);
    }
    TestEqual(TEXT("ground, objects and trees"), Checked, 3);
    return true;
}

MAP_PLAY_TEST(FMapTwoViewersTest, "Map.TwoViewersEachBlockedByWhatTheySee")
bool FMapTwoViewersTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = nullptr;
    ASkirmishCharacter* Figures[2] = {};
    if (!TestTrue(TEXT("pair"), SpawnPair(Skirmish, Map, Figures))) { return false; }
    const FVector Zero = Figures[0]->GetActorLocation(), One = Figures[1]->GetActorLocation();
    TestTrue(TEXT("one viewer: the other side plans on the bare map"), Open(*Map, 1, Zero));

    Map->SetTwoViewers(true);
    TestFalse(TEXT("side 0 walks round side 1"), Open(*Map, 0, One));
    TestFalse(TEXT("side 1 walks round side 0"), Open(*Map, 1, Zero));

    Figures[0]->SetSeen(false);
    AGeneratedMap::UpdateBlocks(Skirmish.World);
    TestTrue(TEXT("a hidden figure takes no room for side 1"), Open(*Map, 1, Zero));
    TestFalse(TEXT("side 0 still walks round side 1"), Open(*Map, 0, One));

    Figures[0]->SetSeen(true);
    AGeneratedMap::UpdateBlocks(Skirmish.World);
    Figures[0]->Destroy();
    TestTrue(TEXT("a fallen figure of the viewer's side takes no room"), Open(*Map, 1, Zero));

    Map->SetTwoViewers(false);
    TestFalse(TEXT("one viewer again: its blocks stay"), Open(*Map, 0, One));
    return true;
}

MAP_PLAY_TEST(FMapOneViewerAgainTest, "Map.OneViewerAgainClearsTheOtherSide")
bool FMapOneViewerAgainTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = nullptr;
    ASkirmishCharacter* Figures[2] = {};
    if (!TestTrue(TEXT("pair"), SpawnPair(Skirmish, Map, Figures))) { return false; }
    Map->SetTwoViewers(true);
    Map->SetTwoViewers(false);
    TestTrue(TEXT("side 1 is back on the bare map"), Open(*Map, 1, Figures[0]->GetActorLocation()));
    return true;
}

MAP_PLAY_TEST(FMapSightBlocksBothTest, "Map.ViewersOwnSideSeenOrLostUpdatesTheOtherPaths")
bool FMapSightBlocksBothTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    SpawnCodes(Skirmish, TEXT("C1,M1"));
    AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestTrue(TEXT("map"), Map != nullptr)) { return false; }
    Map->SetTwoViewers(true);
    Match->GetSight()->bRevealAll = false;
    Match->ResetSight();
    // A figure of the viewer's own side, where no plan blocker is in the way of the question.
    ASkirmishCharacter* Mine = Match->GetCommands()->GetRoster()->GetAnchor(0);
    const FVector2D At = Map->GetPathfinder(1).NearestOpen(FVector2D(Mine->GetActorLocation()), 60.f);
    Place(Map, Mine, At);
    Match->GetSight()->Refresh(0.f);
    TestTrue(TEXT("hidden: side 1 walks through"), !Mine->IsSeen() && Open(*Map, 1, Mine->GetActorLocation()));
    Match->GetSight()->bRevealAll = true;
    Match->GetSight()->Refresh(0.f);
    TestFalse(TEXT("seen: side 1 walks round"), Open(*Map, 1, Mine->GetActorLocation()));
    // Only the viewer's own figure changes from here.
    Mine->SetSeen(false);
    AGeneratedMap::UpdateBlocks(Skirmish.World);
    Match->GetSight()->Refresh(0.f);
    TestFalse(TEXT("seen again, alone: side 1 walks round"), Open(*Map, 1, Mine->GetActorLocation()));
    return true;
}

#endif
