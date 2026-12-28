#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Characters/SkirmishArmyBodies.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishTestWorld.h"
#include "Player/SkirmishController.h"
#include "Characters/SkirmishCharacter.h"
#include "Map/SkirmishArena.h"
#include "Characters/SkirmishProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Match/SkirmishFieldComponent.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishSpawnTest, "SkirmishSandbox.Match.Spawn.FourCharactersInsideArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishSpawnTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Tick(30);

    const auto& Squad = Skirmish.Controller->GetSelection()->GetSquad();
    TestEqual(TEXT("character count"), Squad.Num(), 4);
    const float HalfArenaCm = ASkirmishArena::ArenaSizeMeters * 100.f / 2.f;
    for (const ASkirmishCharacter* Character : Squad)
    {
        const FVector Location = Character->GetActorLocation();
        TestTrue(FString::Printf(TEXT("slot %d inside arena"), Character->GetSlot()),
            FMath::Abs(Location.X) < HalfArenaCm && FMath::Abs(Location.Y) < HalfArenaCm);
    }

    // The arena's light keeps its component names, which the actor placed in the level is saved under.
    const TActorIterator<ASkirmishArena> Arena(Skirmish.World);
    if (!TestTrue(TEXT("an arena exists"), static_cast<bool>(Arena))) { return false; }
    TArray<UActorComponent*> Components;
    Arena->GetComponents(Components);
    for (const TCHAR* Name : { TEXT("Sun"), TEXT("Atmosphere"), TEXT("Sky") })
    {
        TestTrue(Name, Components.ContainsByPredicate([Name](const UActorComponent* Component) { return Component->GetName() == Name; }));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishFormationTest, "SkirmishSandbox.Match.Team.BiggestTeamsFitTheArena",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishFormationTest::RunTest(const FString&)
{
    const float HalfArenaCm = ASkirmishArena::ArenaSizeMeters * 100.f / 2.f - 100.f;   // keep clear of the walls
    for (const int32 Count : {1, 7, 8})
    {
        TArray<FVector> Spots;
        for (int32 i = 0; i < Count; ++i)
        {
            const FVector Spot = USkirmishFieldComponent::FormationSpot(i, Count);
            TestTrue(FString::Printf(TEXT("spot %d of %d is inside the arena"), i, Count), FMath::Abs(Spot.X) < HalfArenaCm && FMath::Abs(Spot.Y) < HalfArenaCm);
            for (const FVector& Other : Spots) { TestTrue(TEXT("no two spots closer than 200 cm"), FVector::Dist2D(Spot, Other) >= 200.f); }
            Spots.Add(Spot);
        }
    }

    // The biggest team (a Commander and seven Small Groups, 29 characters) really spawns, and every one is selectable and in the command group.
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    Skirmish.Controller->GetBuilder()->SetArmy(ESkirmishArmy::Elves); // The four-member stand-in formation.
    SpawnCodes(Skirmish, TEXT("C1,S7"));
    Skirmish.Tick(30);
    TestEqual(TEXT("29 characters"), Skirmish.Controller->GetSelection()->GetSquad().Num(), 29);
    TestEqual(TEXT("in eight groups"), Skirmish.Controller->GetSelection()->GetGroupCount(), 8);
    Skirmish.Controller->GetSelection()->SelectGroup(7);
    TestEqual(TEXT("the last group can be selected"), Skirmish.Controller->GetSelection()->GetActiveGroup(), 7);
    TestFalse(TEXT("the controlled group is never in the command selection"), Skirmish.Controller->GetSelection()->IsInCommandGroup(7));
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(3);
    TestTrue(TEXT("another group can be selected for command"), Skirmish.Controller->GetSelection()->IsInCommandGroup(3));
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(3);
    TestFalse(TEXT("and deselected"), Skirmish.Controller->GetSelection()->IsInCommandGroup(3));
    return true;
}

#endif
