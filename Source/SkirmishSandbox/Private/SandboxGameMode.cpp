#include "SandboxGameMode.h"
#include "EngineUtils.h"
#include "SandboxArena.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
#include "SandboxHUD.h"
#include "Engine/World.h"
#include "SandboxDebug.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Containers/Ticker.h"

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
    // -SandboxAutoWalk makes the possessed dummy walk along -X (clear of the other dummies) with a side-on camera, so a screenshot shows the walk cycle.
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxAutoWalk")))
    {
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
        {
            APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
            if (Player && Player->GetPawn() && GetWorld()->GetTimeSeconds() > 1.f)
            {
                if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFollow")))
                {
                    ASandboxController* Sandbox = Cast<ASandboxController>(Player);
                    if (Sandbox && !Sandbox->IsFollowing() && !bFollowRequested) { bFollowRequested = true; Sandbox->ToggleFollow(); }
                }
                Player->SetControlRotation(FRotator(-5.f, 90.f, 0.f));
                Player->GetPawn()->AddMovementInput(-FVector::XAxisVector, 1.f);
            }
            return true;
        }));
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
    if (!World) { return; }
    // A level that already contains an arena (placed in the editor) is used as is.
    if (TActorIterator<ASandboxArena>(World)) { return; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    World->SpawnActor<ASandboxArena>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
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
    // Dummies placed in the level take priority, ordered by their Slot property.
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It) { Squad.Add(*It); }
    if (Squad.Num() > 0)
    {
        Squad.Sort([](const ASandboxDummy& A, const ASandboxDummy& B) { return A.GetSlot() < B.GetSlot(); });
        Controller->SetControlRotation(FRotator(-10, 0, 0));
        Controller->SetSquad(Squad);
        return;
    }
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
