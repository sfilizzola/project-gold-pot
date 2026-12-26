#pragma once

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SkirmishTeam.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"

#define ORDER_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// The team on the flat arena with no enemies, each group on its own spot along Y.
inline bool SpawnSpread(FSandboxTestWorld& Sandbox, const TCHAR* Text)
{
    if (!Sandbox.IsReady()) { return false; }
    FSkirmishTeam Team;
    FSkirmishTeam::Parse(Text, FSkirmishRules(), Team);
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
    for (TActorIterator<ASandboxDummy> It(Sandbox.World); It; ++It)
    {
        if (It->GetSide() != 0) { It->Destroy(); }
    }
    Sandbox.Controller->SetEnemySquad({});
    ASandboxController* C = Sandbox.Controller;
    for (int32 Group = 0; Group < C->GetGroupCount(); ++Group)
    {
        const FVector Delta = FVector(-600.f, -1200.f + 600.f * Group, 0.f) - FVector(1, 1, 0) * C->GetGroupAnchor(Group)->GetActorLocation();
        for (ASandboxDummy* Member : C->GetGroupMembers(Group)) { Member->SetActorLocation(Member->GetActorLocation() + Delta); }
        // Moved by hand: this is where it defends.
        FGroupOrder Hold;
        Hold.Goal = C->GetGroupAnchor(Group)->GetActorLocation();
        C->GetCommands()->Issue(Group, Hold);
    }
    Sandbox.Tick(30);
    return C->GetGroupCount() == Team.Num();
}

// A one-figure enemy Group that stands there and does not fight.
inline ASandboxDummy* SpawnEnemy(FSandboxTestWorld& Sandbox, const FVector2D& At, int32 HitPoints = 100000)
{
    const FTransform Spot(FRotator(0.f, 180.f, 0.f), FVector(At.X, At.Y, 98.f));
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ASandboxDummy* Enemy = Sandbox.World->SpawnActor<ASandboxDummy>(ASandboxDummy::StaticClass(), Spot, Params);
    if (!Enemy) { return nullptr; }
    static int32 NextGroup = 100;
    Enemy->SetSide(1);
    Enemy->SetGroupId(NextGroup++);
    FSkirmishCharacterStats Stats = Enemy->GetStats();
    Stats.HitPoints = HitPoints;
    Enemy->ApplySize(ESkirmishSize::Medium, Stats);
    return Enemy;
}

// Whether any of the player's figures has struck or swung at it lately.
inline bool WasAttacked(const FSandboxTestWorld& Sandbox, const ASandboxDummy* Enemy)
{
    for (const ASandboxDummy* Dummy : Sandbox.Controller->GetSquad())
    {
        if (IsValid(Dummy) && Enemy && Dummy->GetAttackedEnemy() == Enemy) { return true; }
    }
    return false;
}

inline AActor* SpawnWall(UWorld* World, const FVector& At, const FVector& Scale)
{
    AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
    Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->SetActorScale3D(Scale);
    return Wall;
}

inline FVector At(const ASandboxController* C, int32 Group) { return C->GetGroupAnchor(Group)->GetActorLocation(); }

#endif
