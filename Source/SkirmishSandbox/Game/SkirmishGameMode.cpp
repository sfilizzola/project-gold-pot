#include "Game/SkirmishGameMode.h"
#include "UI/SkirmishScreenComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Game/SkirmishLaunchOptions.h"
#include "Match/SkirmishFieldComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Game/SkirmishController.h"
#include "Game/SkirmishGameState.h"
#include "Sandbox/SandboxUnitTest.h"
#include "UI/SkirmishHUD.h"

ASkirmishGameMode::ASkirmishGameMode()
{
    PlayerControllerClass = ASkirmishController::StaticClass();
    HUDClass = ASkirmishHUD::StaticClass();
    DefaultPawnClass = nullptr;
    GameStateClass = ASkirmishGameState::StaticClass();
    Field = CreateDefaultSubobject<USkirmishFieldComponent>(TEXT("Field"));
}

void ASkirmishGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFlatArena"))) { Field->SetGeneratedMapEnabled(false); }
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxStand"))) { Field->SetOpponentEnabled(false); }
#endif
}

void ASkirmishGameMode::BeginPlay()
{
    Super::BeginPlay();
    // The models lined up in the level are for looking at in the editor (scripts/create_skirmish_map.py).
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("EditorLineup"))) { It->Destroy(); }
    }
    // On a generated map the enemies come with each match.
    if (Field->IsGeneratedMapEnabled()) { Field->EnsureMap(); }
    else { Field->CreateArena(); }
    FSkirmishLaunchOptions::Apply(*this);
}

void ASkirmishGameMode::RestartPlayer(AController* NewPlayer)
{
    ASkirmishController* Controller = Cast<ASkirmishController>(NewPlayer);
    if (!Controller || Controller->GetPawn() || Controller->GetFlow()->GetStep() != ESkirmishStep::Match) { return; }

#if !UE_BUILD_SHIPPING
    // Before the menus or the Teams: everything after is seen from this side.
    int32 Side = 0;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxSide="), Side)) { Controller->GetMatch()->SetLocalSide(Side == 1 ? 1 : 0); }
    FString Menu;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxMenu="), Menu)) { Controller->GetScreens()->OpenMenuForShot(Menu); return; }
#endif
#if !UE_BUILD_SHIPPING
    FSandboxTestSetup Setup;
    TArray<FString> Warnings;
    const bool bSandbox = ParseSandboxTest(FCommandLine::Get(), UArmyRulesSettings::GetRules(), Setup, Warnings);
    for (const FString& Warning : Warnings) { UE_LOG(LogTemp, Warning, TEXT("%s"), *Warning); }
    if (bSandbox)
    {
        Controller->GetSandbox()->StartSandboxTest(Setup);
        // For screenshots: the fight already begun, or the G view from the first frame.
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFight"))) { Controller->GetSandbox()->BeginSandboxFight(); }
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxShowHidden"))) { Controller->GetSandbox()->ToggleShowHidden(); }
        return;
    }
#endif
    FArmyTeam Team;
    if (USkirmishFieldComponent::ReadCommandLineTeam(TEXT("SandboxTeam="), Team))
    {
        USkirmishMatchComponent& Match = *Controller->GetMatch();
#if !UE_BUILD_SHIPPING
        // A flagged match is for looking at something: the enemy stands unless the computer is asked for.
        if (Field->IsOpponentEnabled() && FParse::Param(FCommandLine::Get(), TEXT("SandboxOpponent"))) { Match.SetOpponent(1 - Match.GetLocalSide()); }
#endif
        Field->SpawnTeams(Match, Team, Field->MakeEnemyTeam());
        return;
    }
    if (bTeamBuilderEnabled) { Controller->GetFlow()->EnterMainMenu(); return; }
    // No builder.
    Field->SpawnBasicSquad(*Controller->GetMatch());
}
