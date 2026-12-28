#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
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

MAP_PLAY_TEST(FMapTeamSpawnTest, "Match.Map.LargestTeamsSpawnInZone")
bool FMapTeamSpawnTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    TestEqual(TEXT("no flat arena"), All<ASkirmishArena>(Skirmish.World).Num(), 0);
    int32 Seed = 11;
    // C1,M7 has the widest groups.
    for (const TCHAR* Text : { TEXT("C1,S7"), TEXT("C1,L7"), TEXT("C1,M7") })
    {
        const FArmyTeam Team = TeamOf(Text);
        Skirmish.Controller->GetBuilder()->EnterTeamBuilder();
        USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(++Seed);
        USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), Team, Team);
        AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
        if (!TestNotNull(TEXT("map"), Map)) { return false; }
        const FMapPlan& Plan = Map->GetPlan();
        TestEqual(TEXT("the next seed is used"), Plan.Seed, Seed);

        TArray<ASkirmishCharacter*> Squad;
        for (ASkirmishCharacter* Character : Skirmish.Controller->GetSelection()->GetSquad()) { Squad.Add(Character); }
        TestEqual(FString::Printf(TEXT("%s: everyone spawned"), Text), Squad.Num(), FiguresOf(Team));
        TestEqual(FString::Printf(TEXT("%s: overlapping pairs at spawn"), Text), OverlappingPairs(Squad), 0);
        Skirmish.Tick(60);
        TestEqual(FString::Printf(TEXT("%s: overlapping pairs after settling"), Text), OverlappingPairs(Squad), 0);
        for (ASkirmishCharacter* Character : Squad)
        {
            const FVector At = Character->GetActorLocation();
            const float Radius = Character->GetCapsuleComponent()->GetScaledCapsuleRadius();
            TestTrue(FString::Printf(TEXT("%s: inside zone 0 (%.0f, %.0f)"), Text, At.X, At.Y),
                Plan.StartZones[0].ExpandBy(-Radius).IsInside(FVector2D(At.X, At.Y)));
            const float Gap = At.Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Plan.HeightAt(FVector2D(At.X, At.Y));
            TestTrue(FString::Printf(TEXT("%s: rests on the ground (gap %.1f cm)"), Text, Gap),
                // A capsule resting on a slope stands clear of the point under its middle.
                Gap >= 0.f && Gap <= 3.f + Radius * 0.16f && Character->GetCharacterMovement()->IsMovingOnGround());
        }
    }
    return true;
}

// The enemy Team matches ours and stands in the far start zone.
MAP_PLAY_TEST(FMapEnemySpawnTest, "Match.Map.EnemiesInFarZone")
bool FMapEnemySpawnTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    const FArmyTeam Team = TeamOf(TEXT("C1,S1,M1,L1"));
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), Team, Team);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    int32 Ours = 0, Theirs = 0;
    for (const ASkirmishCharacter* Character : All<ASkirmishCharacter>(Skirmish.World))
    {
        const FVector2D At(Character->GetActorLocation());
        TestTrue(FString::Printf(TEXT("side %d inside its zone (%.0f, %.0f)"), Character->GetSide(), At.X, At.Y),
            Map->GetPlan().StartZones[Character->GetSide()].IsInside(At));
        ++(Character->GetSide() == 0 ? Ours : Theirs);
    }
    TestEqual(TEXT("the same number on each side"), Theirs, Ours);
    return true;
}

MAP_PLAY_TEST(FMapRestartTest, "Match.Map.RestartLeavesOneMap")
bool FMapRestartTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    // As in SkirmishArena.umap: a placed arena must be gone once a match starts.
    Skirmish.World->SpawnActor<ASkirmishArena>();
    for (int32 Round = 0; Round < 3; ++Round)
    {
        // Leftovers of the previous match: a damaged enemy and a shot in the air.
        const TArray<ASkirmishCharacter*> Old = All<ASkirmishCharacter>(Skirmish.World);
        if (Old.Num() > 0) { Old[0]->Fall(); }
        Skirmish.World->SpawnActor<ASkirmishProjectile>(FVector(0, 0, 2000), FRotator::ZeroRotator);

        Controller->GetBuilder()->EnterTeamBuilder();
        while (Controller->GetBuilder()->GetTeam().Units.Num() > 0) { Controller->GetBuilder()->BuilderRemoveLast(); }
        TestTrue(TEXT("add"), Controller->GetBuilder()->BuilderAdd(TEXT("Berserkers")));
        USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(20 + Round);
        TestTrue(TEXT("start"), Controller->GetBuilder()->BuilderStart());
        Controller->GetArrange()->BeginMatch();
        Skirmish.Tick(5);

        const TArray<AGeneratedMap*> Maps = All<AGeneratedMap>(Skirmish.World);
        if (!TestEqual(TEXT("one map"), Maps.Num(), 1)) { return false; }
        TestEqual(TEXT("this round's seed"), Maps[0]->GetPlan().Seed, 20 + Round);
        TestEqual(TEXT("no flat arena"), All<ASkirmishArena>(Skirmish.World).Num(), 0);
        TestEqual(TEXT("no projectiles"), All<ASkirmishProjectile>(Skirmish.World).Num(), 0);
        TestEqual(TEXT("commander and three berserkers, fresh"), Controller->GetSelection()->GetSquad().Num(), 4);
        for (int32 Group = 0; Group < Controller->GetSelection()->GetGroupCount(); ++Group)
        {
            TestEqual(TEXT("fresh"), Controller->GetMatch()->GetCommands()->GetRoster()->GetHealth(Group), Controller->GetMatch()->GetCommands()->GetRoster()->GetMaxHealth(Group));
        }
    }
    // Without a next seed the one used last is not kept.
    Controller->GetBuilder()->EnterTeamBuilder();
    Controller->GetBuilder()->BuilderStart();
    Controller->GetArrange()->BeginMatch();
    TestNotEqual(TEXT("a new seed for a new match"), All<AGeneratedMap>(Skirmish.World)[0]->GetPlan().Seed, 22);
    return true;
}

MAP_PLAY_TEST(FMapParseSeedTest, "Match.Map.ParseSeed")
bool FMapParseSeedTest::RunTest(const FString&)
{
    int32 Seed = 123;
    TestTrue(TEXT("zero"), USkirmishFieldComponent::ParseSeed(TEXT("-game -SandboxSeed=0 -log"), Seed) && Seed == 0);
    TestTrue(TEXT("negative"), USkirmishFieldComponent::ParseSeed(TEXT("-SandboxSeed=-4"), Seed) && Seed == -4);
    TestTrue(TEXT("positive"), USkirmishFieldComponent::ParseSeed(TEXT("-SandboxSeed=17"), Seed) && Seed == 17);
    for (const TCHAR* Junk : { TEXT("-SandboxSeed=abc"), TEXT("-SandboxSeed=12abc"), TEXT("-SandboxSeed="), TEXT("-SandboxSeed=-"),
        TEXT("-SandboxSeed=99999999999"), TEXT("-game -log"), TEXT("") })
    {
        TestFalse(Junk, USkirmishFieldComponent::ParseSeed(Junk, Seed));
    }
    return true;
}

// The first builder screen has a map behind it, and only the match takes the seed that was asked for.
MAP_PLAY_TEST(FMapBackdropTest, "Match.Map.BuilderHasBackdrop")
bool FMapBackdropTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* Controller = Skirmish.Controller;
    // As at launch: no map yet when the builder opens.
    const auto OpenAtLaunch = [&]()
    {
        for (AGeneratedMap* Map : All<AGeneratedMap>(Skirmish.World)) { Map->Destroy(); }
        RemoveEnemies(Skirmish);
        Controller->GetBuilder()->EnterTeamBuilder();
    };
    const auto TheMap = [&]() -> const AGeneratedMap*
    {
        const TArray<AGeneratedMap*> Maps = All<AGeneratedMap>(Skirmish.World);
        TestEqual(TEXT("one map"), Maps.Num(), 1);
        return Maps.Num() > 0 ? Maps[0] : nullptr;
    };

    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(77);
    OpenAtLaunch();
    const AGeneratedMap* Map = TheMap();
    if (!TestNotNull(TEXT("backdrop"), Map)) { return false; }
    TestTrue(TEXT("the backdrop is a real map"), Map->GetPlan().Objects.Num() > 0);
    TestNotEqual(TEXT("the backdrop does not take the next seed"), Map->GetPlan().Seed, 77);
    TestTrue(TEXT("add"), Controller->GetBuilder()->BuilderAdd(TEXT("Berserkers")));
    TestTrue(TEXT("start"), Controller->GetBuilder()->BuilderStart());
    Controller->GetArrange()->BeginMatch();
    Map = TheMap();
    if (!Map) { return false; }
    TestEqual(TEXT("the match gets the next seed"), Map->GetPlan().Seed, 77);

    // Back in the builder the last match's map stays.
    Controller->GetBuilder()->EnterTeamBuilder();
    Map = TheMap();
    TestTrue(TEXT("the last map stays behind the builder"), Map && Map->GetPlan().Seed == 77);

    // The launch flag decides the match, whatever the backdrop was.
    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=31")));
    OpenAtLaunch();
    Map = TheMap();
    TestTrue(TEXT("a backdrop with the flag"), Map && Map->GetPlan().Objects.Num() > 0);
    TestTrue(TEXT("start with the flag"), Controller->GetBuilder()->BuilderStart());
    Controller->GetArrange()->BeginMatch();
    Map = TheMap();
    TestTrue(TEXT("the flag seeds the match"), Map && Map->GetPlan().Seed == 31);
    FCommandLine::Set(*Launch);
    return true;
}

#endif
