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
#include "Kismet/GameplayStatics.h"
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
    if (!ErrorMessage.IsEmpty()) { return; }
    const USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    if (!Versus) { ErrorMessage = SkirmishTurnedAwayText(); return; }
    const FString Token = UGameplayStatics::ParseOption(Options, TEXT("Rejoin"));
    if (!Token.IsEmpty())
    {
        const bool bMatch = Versus->IsAway()
            && (Versus->GetPhase() == ESkirmishPhase::Arranging || Versus->GetPhase() == ESkirmishPhase::Fighting)
            && !Versus->GetRejoinToken().IsEmpty()
            && Token == Versus->GetRejoinToken();
        if (!bMatch)
        {
            ErrorMessage = (Versus->GetPhase() == ESkirmishPhase::Waiting || Versus->GetPhase() == ESkirmishPhase::Solo)
                ? FString(TEXT("That match is no longer there.")) : SkirmishTurnedAwayText();
        }
        return;
    }
    if (Versus->GetPhase() != ESkirmishPhase::Waiting) { ErrorMessage = SkirmishTurnedAwayText(); }
}

FString ASkirmishGameMode::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
    if (NewPlayerController) { PendingRejoin.Add(NewPlayerController, UGameplayStatics::ParseOption(Options, TEXT("Rejoin"))); }
    return Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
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
    FString Token;
    PendingRejoin.RemoveAndCopyValue(Player, Token);
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    if (Versus && Token.IsEmpty() && Versus->GetPhase() == ESkirmishPhase::Waiting)
    {
        Guest = Player;
        USkirmishLinkComponent* Link = Player->FindComponentByClass<USkirmishLinkComponent>();
        if (Link) { Link->Welcome(); }
        Versus->Join(1);
        if (Link) { Link->ClientRejoinToken(Versus->GetRejoinToken()); }
        return;
    }
    const bool bReturning = Versus && !Token.IsEmpty() && Versus->IsAway()
        && (Versus->GetPhase() == ESkirmishPhase::Arranging || Versus->GetPhase() == ESkirmishPhase::Fighting)
        && !Versus->GetRejoinToken().IsEmpty() && Token == Versus->GetRejoinToken();
    if (bReturning)
    {
        Guest = Player;
        if (ASkirmishController* Controller = Cast<ASkirmishController>(Player)) { Controller->SetViewSide(Versus->SideOf(1)); }
        if (USkirmishLinkComponent* Link = Player->FindComponentByClass<USkirmishLinkComponent>())
        {
            Link->Welcome();
            Link->SetSide(Versus->SideOf(1));
            Link->ClientRejoinToken(Versus->GetRejoinToken());
        }
        return;
    }
    // Two can pass PreLogin before either has joined, or the 60 s ended in between.
    if (GameSession)
    {
        const FString Why = Token.IsEmpty() ? SkirmishTurnedAwayText() : FString(TEXT("That match is no longer there."));
        GameSession->KickPlayer(Player, FText::FromString(Why));
    }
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
    if (APlayerController* PC = Cast<APlayerController>(Exiting)) { PendingRejoin.Remove(PC); }
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    if (Versus && Exiting && Exiting == Guest.Get())
    {
        USkirmishLinkComponent* Link = Exiting->FindComponentByClass<USkirmishLinkComponent>();
        const bool bLeaving = Link && Link->IsLeaving();
        if (Link) { Link->Dismiss(); }
        // Gone already: nobody to kick.
        Guest.Reset();
        if (bLeaving) { Versus->Leave(1); }
        else { Versus->Drop(GetWorld()->GetRealTimeSeconds()); }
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
