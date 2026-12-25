#pragma once

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SandboxEnemy.h"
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
    for (TActorIterator<ASandboxEnemy> It(Sandbox.World); It; ++It) { It->Destroy(); }
    FSkirmishTeam Team;
    FSkirmishTeam::Parse(Text, FSkirmishRules(), Team);
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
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

inline ASandboxEnemy* SpawnEnemy(FSandboxTestWorld& Sandbox, const FVector2D& At, int32 HitPoints = 100000)
{
    ASandboxEnemy* Enemy = Sandbox.World->SpawnActor<ASandboxEnemy>(FVector(At.X, At.Y, 60.f), FRotator::ZeroRotator);
    if (Enemy) { Enemy->SetHitPoints(HitPoints); }
    return Enemy;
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
