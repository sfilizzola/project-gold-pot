#include "Characters/SandboxArmyBodies.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SandboxTestWorld.h"
#include "Player/SandboxController.h"
#include "Characters/SandboxDummy.h"
#include "Map/SandboxArena.h"
#include "Characters/SandboxProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Match/SandboxGameMode.h"
#include "Movement/SkirmishFormation.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxSpawnTest, "SkirmishSandbox.Match.Spawn.FourDummiesInsideArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxSpawnTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Tick(30);

    const auto& Squad = Sandbox.Controller->GetSquad();
    TestEqual(TEXT("dummy count"), Squad.Num(), 4);
    const float HalfArenaCm = ASandboxGameMode::ArenaSizeMeters * 100.f / 2.f;
    for (const ASandboxDummy* Dummy : Squad)
    {
        const FVector Location = Dummy->GetActorLocation();
        TestTrue(FString::Printf(TEXT("slot %d inside arena"), Dummy->GetSlot()),
            FMath::Abs(Location.X) < HalfArenaCm && FMath::Abs(Location.Y) < HalfArenaCm);
    }

    // The arena's light keeps its component names, which the actor placed in the level is saved under.
    const TActorIterator<ASandboxArena> Arena(Sandbox.World);
    if (!TestTrue(TEXT("an arena exists"), static_cast<bool>(Arena))) { return false; }
    TArray<UActorComponent*> Components;
    Arena->GetComponents(Components);
    for (const TCHAR* Name : { TEXT("Sun"), TEXT("Atmosphere"), TEXT("Sky") })
    {
        TestTrue(Name, Components.ContainsByPredicate([Name](const UActorComponent* Component) { return Component->GetName() == Name; }));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxFormationTest, "SkirmishSandbox.Match.Team.BiggestTeamsFitTheArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxFormationTest::RunTest(const FString&)
{
    const float HalfArenaCm = ASandboxGameMode::ArenaSizeMeters * 100.f / 2.f - 100.f;   // keep clear of the walls
    for (const int32 Count : {1, 7, 8})
    {
        TArray<FVector> Spots;
        for (int32 i = 0; i < Count; ++i)
        {
            const FVector Spot = ASandboxGameMode::FormationSpot(i, Count);
            TestTrue(FString::Printf(TEXT("spot %d of %d is inside the arena"), i, Count), FMath::Abs(Spot.X) < HalfArenaCm && FMath::Abs(Spot.Y) < HalfArenaCm);
            for (const FVector& Other : Spots) { TestTrue(TEXT("no two spots closer than 200 cm"), FVector::Dist2D(Spot, Other) >= 200.f); }
            Spots.Add(Spot);
        }
    }

    // The biggest team (a Commander and seven Small Groups, 29 characters) really spawns, and every one is selectable and in the command group.
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Controller->SetArmy(ESandboxArmy::Elves); // The four-member stand-in formation.
    SpawnCodes(Sandbox, TEXT("C1,S7"));
    Sandbox.Tick(30);
    TestEqual(TEXT("29 dummies"), Sandbox.Controller->GetSquad().Num(), 29);
    TestEqual(TEXT("in eight groups"), Sandbox.Controller->GetGroupCount(), 8);
    Sandbox.Controller->SelectGroup(7);
    TestEqual(TEXT("the last group can be selected"), Sandbox.Controller->GetActiveGroup(), 7);
    TestFalse(TEXT("the controlled group is never in the command selection"), Sandbox.Controller->IsInCommandGroup(7));
    Sandbox.Controller->ToggleCommandGroup(3);
    TestTrue(TEXT("another group can be selected for command"), Sandbox.Controller->IsInCommandGroup(3));
    Sandbox.Controller->ToggleCommandGroup(3);
    TestFalse(TEXT("and deselected"), Sandbox.Controller->IsInCommandGroup(3));
    return true;
}

#endif
