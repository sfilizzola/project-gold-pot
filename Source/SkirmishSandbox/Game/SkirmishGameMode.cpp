#include "Game/SkirmishGameMode.h"
#include "UI/SkirmishScreenComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Engine/World.h"
#include "Game/SkirmishLaunchOptions.h"
#include "Match/SkirmishFieldComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "GameFramework/GameSession.h"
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
    USkirmishFieldComponent::RemoveEditorLineup(GetWorld());
    if (USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld())) { Versus->OnPhaseChanged.AddUObject(this, &ASkirmishGameMode::OnVersusPhaseChanged); }
    // On a generated map the enemies come with each match.
    if (Field->IsGeneratedMapEnabled()) { Field->EnsureMap(); }
    else { Field->CreateArena(); }
    FSkirmishLaunchOptions::Apply(*this);
}

void ASkirmishGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
    Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
    const USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    if (ErrorMessage.IsEmpty() && (!Versus || Versus->GetPhase() != ESkirmishPhase::Waiting)) { ErrorMessage = SkirmishTurnedAwayText(); }
}

void ASkirmishGameMode::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    if (!Versus) { return; }
    if (NewPlayer->IsLocalController())
    {
        if (GetNetMode() == NM_ListenServer) { Versus->Join(0); }
    }
    else { AcceptGuest(NewPlayer); }
}

void ASkirmishGameMode::AcceptGuest(APlayerController* Player)
{
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    if (Versus && Versus->GetPhase() == ESkirmishPhase::Waiting)
    {
        Guest = Player;
        if (USkirmishLinkComponent* Link = Player->FindComponentByClass<USkirmishLinkComponent>()) { Link->Welcome(); }
        Versus->Join(1);
    }
    // Two can pass PreLogin before either has joined.
    else if (GameSession) { GameSession->KickPlayer(Player, FText::FromString(SkirmishTurnedAwayText())); }
}

void ASkirmishGameMode::OnVersusPhaseChanged()
{
    const USkirmishVersusComponent& Versus = *USkirmishVersusComponent::Find(GetWorld());
    const ESkirmishPhase Phase = Versus.GetPhase();
    const ESkirmishPhase Was = LastPhase;
    LastPhase = Phase;
    APlayerController* Player = Guest.Get();
    if (!Player) { return; }
    USkirmishLinkComponent* Link = Player->FindComponentByClass<USkirmishLinkComponent>();
    if (Phase != ESkirmishPhase::Solo && Phase != ESkirmishPhase::Waiting)
    {
        // What its machine is sent goes by its side: set as it joins, before there are figures.
        if (ASkirmishController* Controller = Cast<ASkirmishController>(Player)) { Controller->SetViewSide(Versus.SideOf(1)); }
        if (Link) { Link->SetSide(Versus.SideOf(1)); }
        return;
    }
    // It can still send while it is being put out.
    if (Link) { Link->Dismiss(); }
    // First, so that the kick's own Logout does not count as the guest leaving.
    Guest.Reset();
    // A guest still here in Waiting is one whose rules or map did not match.
    const FString Why = Phase == ESkirmishPhase::Solo ? SkirmishLeftText(Was)
        : !Versus.GetRefusal().IsEmpty() ? Versus.GetRefusal() : FString(TEXT("Your map differs from the host's."));
    if (GameSession) { GameSession->KickPlayer(Player, FText::FromString(Why)); }
}

void ASkirmishGameMode::Logout(AController* Exiting)
{
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    if (Versus && Exiting && Exiting == Guest.Get())
    {
        if (USkirmishLinkComponent* Link = Exiting->FindComponentByClass<USkirmishLinkComponent>()) { Link->Dismiss(); }
        // Gone already: nobody to kick.
        Guest.Reset();
        Versus->Leave(1);
    }
    Super::Logout(Exiting);
}

void ASkirmishGameMode::RestartPlayer(AController* NewPlayer)
{
    ASkirmishController* Controller = Cast<ASkirmishController>(NewPlayer);
    // A guest's screens and figures are not set up from here: this is the host's match.
    if (!Controller || !Controller->IsLocalController() || Controller->GetPawn() || Controller->GetFlow()->GetStep() != ESkirmishStep::Match) { return; }

#if !UE_BUILD_SHIPPING
    // Before the menus or the Teams: everything after is seen from this side.
    int32 Side = 0;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxSide="), Side)) { Controller->GetMatch()->SetLocalSide(Side == 1 ? 1 : 0); }
    FString Menu;
    // Not again when the join it asked for has failed.
    if (!Controller->GetFlow()->IsConnecting() && FParse::Value(FCommandLine::Get(), TEXT("SandboxMenu="), Menu)) { Controller->GetScreens()->OpenMenuForShot(Menu); return; }
#endif
#if !UE_BUILD_SHIPPING
    FSandboxTestSetup Setup;
    TArray<FString> Warnings;
    const bool bSandbox = ParseSandboxTest(FCommandLine::Get(), UArmyRulesSettings::GetRules(), Setup, Warnings);
    for (const FString& Warning : Warnings) { UE_LOG(LogTemp, Warning, TEXT("%s"), *Warning); }
    if (bSandbox)
    {
        Controller->GetSandbox()->StartSandboxTest(Setup);
        // For screenshots: the fight already begun, or the G view or every range circle from the first frame.
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxCircles"))) { Controller->GetSandbox()->ShowCircles(ESandboxCircles::All); }
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFight"))) { Controller->GetSandbox()->BeginSandboxFight(); }
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxShowHidden"))) { Controller->GetSandbox()->ToggleShowHidden(); }
        return;
    }
#endif
    FArmyTeam Team;
    // Against another player the Team is handed in once both are there (FSkirmishLaunchOptions::TickNet).
    bool bAgainstPlayer = GetNetMode() == NM_ListenServer;
#if !UE_BUILD_SHIPPING
    bAgainstPlayer |= FParse::Param(FCommandLine::Get(), TEXT("SandboxNetAuto"));
#endif
    if (!bAgainstPlayer && USkirmishFieldComponent::ReadCommandLineTeam(TEXT("SandboxTeam="), Team))
    {
        USkirmishMatchComponent& Match = *Controller->GetMatch();
#if !UE_BUILD_SHIPPING
        // A flagged match is for looking at something: the enemy stands unless the computer is asked for.
        if (Field->IsOpponentEnabled() && FParse::Param(FCommandLine::Get(), TEXT("SandboxOpponent"))) { Match.SetOpponent(1 - Match.GetLocalSide()); }
#endif
        Field->SpawnTeams(Match, Team, Field->MakeEnemyTeam());
        return;
    }
    if (bTeamBuilderEnabled) { Controller->GetFlow()->EnterFirstMenu(); return; }
    // No builder.
    Field->SpawnBasicSquad(*Controller->GetMatch());
}
