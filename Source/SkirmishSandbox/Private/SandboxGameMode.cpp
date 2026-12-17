#include "SandboxGameMode.h"
#include "EngineUtils.h"
#include "SandboxArena.h"
#include "SandboxController.h"
#include "SandboxEnemy.h"
#include "SandboxDummy.h"
#include "SandboxHUD.h"
#include "SkirmishFormation.h"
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
    SpawnEnemies();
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
                    if (Sandbox && !Sandbox->IsFollowing() && !bFollowRequested) { bFollowRequested = true; Sandbox->SelectAllForCommand(); Sandbox->ToggleFollow(); }
                }
                Player->SetControlRotation(FRotator(-5.f, 90.f, 0.f));
                Player->GetPawn()->AddMovementInput(-FVector::XAxisVector, 1.f);
            }
            return true;
        }));
    }
    // -SandboxAttack puts every AI group in the Attack stance after a second (combat checks without keyboard input).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxAttack")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (ASandboxController* Sandbox = Cast<ASandboxController>(GetWorld()->GetFirstPlayerController()))
            {
                Sandbox->SelectAllForCommand();
                Sandbox->SetStanceAttack();
            }
        }), 1.5f, false);
    }
    // -SandboxDefend does the same for the Defend stance (guard pose check).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxDefend")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (ASandboxController* Sandbox = Cast<ASandboxController>(GetWorld()->GetFirstPlayerController()))
            {
                Sandbox->SelectAllForCommand();
                Sandbox->SetStanceDefend();
            }
        }), 1.5f, false);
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

void ASandboxGameMode::SpawnEnemies()
{
    UWorld* World = GetWorld();
    if (!World || TActorIterator<ASandboxEnemy>(World)) { return; }
    const FSkirmishRules& Rules = USkirmishTeamSettings::GetRules();
    const int32 Count = Rules.EnemyCount;
    constexpr float Edge = ArenaSizeMeters * 50.f;   // half the arena, cm
    // Inner face of the +X wall is 25 cm inside the edge; leave a small gap in front of it.
    const float X = Edge - 25.f - ASandboxEnemy::BlockSizeCm * 0.5f - 15.f;
    const float Spacing = FMath::Min(400.f, (2.f * (Edge - 100.f)) / FMath::Max(Count, 1));
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Y = (Index - (Count - 1) * 0.5f) * Spacing;
        if (ASandboxEnemy* Enemy = World->SpawnActor<ASandboxEnemy>(FVector(X, Y, ASandboxEnemy::BlockSizeCm * 0.5f), FRotator::ZeroRotator, Params))
        {
            Enemy->SetHitPoints(Rules.EnemyHitPoints);
        }
    }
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
    // No builder: the original sandbox squad, four independent Medium dummies (each its own group of one).
    ClearDummies();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FSkirmishCharacterStats& Medium = USkirmishTeamSettings::GetRules().MediumGroup.Stats;
    TArray<ASandboxDummy*> Squad;
    for (int32 Index = 0; Index < 4; ++Index)
    {
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(FormationSpot(Index, 4), FRotator::ZeroRotator, Params);
        if (!Dummy) { continue; }
        Dummy->SetSlot(Index);
        Dummy->ApplySize(Medium.Size, Medium);
        Squad.Add(Dummy);
    }
    Controller->SetControlRotation(FRotator(-10, 0, 0));
    Controller->SetSquad(Squad);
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
    const float Spacing = 320.f;   // room for a group's formation beside its neighbour
    const float Y = (Index % PerRow - (InRow - 1) * 0.5f) * Spacing;
    // Rows step back toward -X from the front line, so the whole team stays inside the 40 m arena.
    return FVector(-1000.f - Row * 400.f, Y, 200.f);
}

void ASandboxGameMode::SpawnTeam(ASandboxController* Controller, const FSkirmishTeam& Team)
{
    if (!Controller || !GetWorld()) { return; }
    ClearDummies();
    const FSkirmishRules& Rules = USkirmishTeamSettings::GetRules();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    TArray<ASandboxDummy*> Squad;
    // Each selection is expanded into its characters, which form one group: they stand in the group's formation
    // around the group's anchor (its first character) and the player controls them together.
    const TArray<FSkirmishRosterEntry> Roster = Team.BuildRoster(Rules);
    TArray<int32> MemberIndex;   // each character's position within its group
    MemberIndex.Init(0, Roster.Num());
    TArray<int32> GroupSizes;
    GroupSizes.Init(0, Team.Num());
    for (int32 Index = 0; Index < Roster.Num(); ++Index) { MemberIndex[Index] = GroupSizes[Roster[Index].SelectionIndex]++; }
    for (int32 Index = 0; Index < Roster.Num(); ++Index)
    {
        const int32 Group = Roster[Index].SelectionIndex;
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(GroupSizes[Group], 240.f * ASandboxDummy::ScaleForSize(Roster[Index].Stats.Size));
        const FVector Spot = FormationSpot(Group, Team.Num()) + FVector(Offsets[MemberIndex[Index]].X, Offsets[MemberIndex[Index]].Y, 0.f);
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(Spot, FRotator::ZeroRotator, Params);
        if (!Dummy) { continue; }
        Dummy->SetSlot(Group);   // colour and number follow the group
        Dummy->SetGroupId(Group);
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
