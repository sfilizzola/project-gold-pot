#include "SandboxGameMode.h"
#include "EngineUtils.h"
#include "SandboxArena.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
#include "SandboxHUD.h"
#include "SkirmishTeamSettings.h"
#include "Camera/CameraActor.h"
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
    // -SandboxOverview views the squad from the fixed builder camera (screenshots of sizes side by side).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxOverview")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            FocusBuilderCamera(Cast<ASandboxController>(GetWorld()->GetFirstPlayerController()));
        }), 1.5f, false);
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

bool ASandboxGameMode::ReadCommandLineTeam(FSkirmishTeam& OutTeam) const
{
    FString Text;
    return FParse::Value(FCommandLine::Get(), TEXT("SandboxTeam="), Text, /*bShouldStopOnSeparator=*/ false)
        && FSkirmishTeam::Parse(Text, USkirmishTeamSettings::GetRules(), OutTeam) && OutTeam.Num() > 0;
}

void ASandboxGameMode::RestartPlayer(AController* NewPlayer)
{
    ASandboxController* Controller = Cast<ASandboxController>(NewPlayer);
    if (!Controller || Controller->GetPawn() || Controller->IsInTeamBuilder()) { return; }

    FSkirmishTeam Team;
    if (ReadCommandLineTeam(Team)) { SpawnTeam(Controller, Team); return; }
    if (bTeamBuilderEnabled) { Controller->EnterTeamBuilder(); return; }
    // No builder: four Mediums, the original sandbox squad.
    // A Medium Group plus the Commander: four Medium characters, as before.
    Team.TryAdd(USkirmishTeamSettings::GetRules(), ESkirmishSelectionType::Commander);
    Team.TryAdd(USkirmishTeamSettings::GetRules(), ESkirmishSelectionType::MediumGroup);
    SpawnTeam(Controller, Team);
}

void ASandboxGameMode::ClearDummies()
{
    if (!GetWorld()) { return; }
    TArray<ASandboxDummy*> All;
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It) { All.Add(*It); }
    for (ASandboxDummy* Dummy : All) { Dummy->Destroy(); }
}

FVector ASandboxGameMode::FormationSpot(int32 Index, int32 Count)
{
    const int32 PerRow = 8;
    const int32 Row = Index / PerRow;
    const int32 InRow = FMath::Min(Count - Row * PerRow, PerRow);
    const float Spacing = 220.f;
    const float Y = (Index % PerRow - (InRow - 1) * 0.5f) * Spacing;
    // Rows step back toward -X from the front line, so the whole team stays inside the 40 m arena.
    return FVector(-1000.f - Row * 260.f, Y, 200.f);
}

void ASandboxGameMode::SpawnTeam(ASandboxController* Controller, const FSkirmishTeam& Team)
{
    if (!Controller || !GetWorld()) { return; }
    ClearDummies();
    const FSkirmishRules& Rules = USkirmishTeamSettings::GetRules();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    TArray<ASandboxDummy*> Squad;
    // The sandbox still controls characters one by one: each selection is expanded into its characters.
    const TArray<FSkirmishRosterEntry> Roster = Team.BuildRoster(Rules);
    for (int32 Index = 0; Index < Roster.Num(); ++Index)
    {
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(FormationSpot(Index, Roster.Num()), FRotator::ZeroRotator, Params);
        if (!Dummy) { continue; }
        Dummy->SetSlot(Index);
        Dummy->ApplySize(Roster[Index].Stats.Size, Roster[Index].Stats);
        Squad.Add(Dummy);
    }
    Controller->SetTeam(Team);
    Controller->SetControlRotation(FRotator(-10, 0, 0));
    Controller->SetSquad(Squad);
}

void ASandboxGameMode::FocusBuilderCamera(ASandboxController* Controller)
{
    if (!Controller || !GetWorld()) { return; }
    if (!BuilderCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        BuilderCamera = GetWorld()->SpawnActor<ACameraActor>(FVector(-1900.f, 0.f, 650.f), FRotator(-22.f, 0.f, 0.f), Params);
    }
    if (BuilderCamera) { Controller->SetViewTarget(BuilderCamera); }
}
