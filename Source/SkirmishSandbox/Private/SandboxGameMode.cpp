#include "SandboxGameMode.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
#include "SandboxHUD.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "SandboxDebug.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

ASandboxGameMode::ASandboxGameMode()
{
    PlayerControllerClass = ASandboxController::StaticClass();
    HUDClass = ASandboxHUD::StaticClass();
    DefaultPawnClass = nullptr;
}

void ASandboxGameMode::BeginPlay()
{
    Super::BeginPlay();
    CreateArena();
#if !UE_BUILD_SHIPPING
    // Agent tooling: -SandboxDumpAfter=<seconds> logs the game state once the squad has spawned.
    float DumpAfterSeconds = 0.f;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxDumpAfter="), DumpAfterSeconds) && DumpAfterSeconds > 0.f)
    {
        GetWorldTimerManager().SetTimer(DebugDumpTimer, FTimerDelegate::CreateLambda([this]()
        {
            SandboxDebug::DumpState(GetWorld());
        }), DumpAfterSeconds, false);
    }
    // -SandboxShotAfter=<seconds> requests a screenshot (saved under Saved/Screenshots).
    float ShotAfterSeconds = 0.f;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxShotAfter="), ShotAfterSeconds) && ShotAfterSeconds > 0.f)
    {
        GetWorldTimerManager().SetTimer(DebugShotTimer, FTimerDelegate::CreateLambda([this]()
        {
            if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
            {
                Player->ConsoleCommand(TEXT("HighResShot 1280x720"));
            }
        }), ShotAfterSeconds, false);
    }
#endif
}

void ASandboxGameMode::CreateArena()
{
    UWorld* World = GetWorld();
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!World || !Cube) { return; }

    auto AddBlock = [World, Cube](const FVector& Location, const FVector& Scale)
    {
        AStaticMeshActor* Block = World->SpawnActor<AStaticMeshActor>(Location, FRotator::ZeroRotator);
        if (!Block) { return; }
        UStaticMeshComponent* Mesh = Block->GetStaticMeshComponent();
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Cube);
        Block->SetActorScale3D(Scale);
    };

    // The engine cube is 100 cm wide. The top of the floor is at Z = 0.
    AddBlock(FVector(0, 0, -50), FVector(20, 20, 1));
    AddBlock(FVector(0, 1000, 75), FVector(20, 0.5, 1.5));
    AddBlock(FVector(0, -1000, 75), FVector(20, 0.5, 1.5));
    AddBlock(FVector(1000, 0, 75), FVector(0.5, 20, 1.5));
    AddBlock(FVector(-1000, 0, 75), FVector(0.5, 20, 1.5));

    FActorSpawnParameters LightParams;
    LightParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    if (ADirectionalLight* Sun = World->SpawnActor<ADirectionalLight>(FVector(0, 0, 1200), FRotator(-55, -35, 0), LightParams))
    {
        Sun->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        Sun->GetLightComponent()->SetIntensity(5.f);
    }
    if (ASkyLight* Sky = World->SpawnActor<ASkyLight>(FVector(0, 0, 1300), FRotator::ZeroRotator, LightParams))
    {
        Sky->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        Sky->GetLightComponent()->SetRealTimeCapture(true);
        Sky->GetLightComponent()->SetIntensity(1.f);
    }
}

void ASandboxGameMode::RestartPlayer(AController* NewPlayer)
{
    ASandboxController* Controller = Cast<ASandboxController>(NewPlayer);
    if (!Controller || Controller->GetPawn()) { return; }

    const FVector Positions[] = {
        FVector(-350, -250, 110), FVector(-350, 250, 110),
        FVector(150, -250, 110), FVector(150, 250, 110)
    };
    TArray<ASandboxDummy*> Squad;
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Positions); ++Index)
    {
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(Positions[Index], FRotator::ZeroRotator, Params);
        if (Dummy)
        {
            Dummy->SetSlot(Index);
            Squad.Add(Dummy);
        }
    }
    Controller->SetControlRotation(FRotator(-10, 0, 0));
    Controller->SetSquad(Squad);
}
