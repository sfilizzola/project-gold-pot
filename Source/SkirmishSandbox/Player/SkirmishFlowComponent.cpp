#include "Player/SkirmishFlowComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SkirmishCharacter.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishFieldComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishNetwork.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishSteam.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "TimerManager.h"

namespace
{
    // The engine would try for a minute.
    constexpr float ConnectSeconds = 15.f;
}

APlayerController& USkirmishFlowComponent::PC() const { return *CastChecked<APlayerController>(GetOwner()); }
USkirmishArrangeComponent& USkirmishFlowComponent::Arrange() const { return *GetOwner()->FindComponentByClass<USkirmishArrangeComponent>(); }
USkirmishTeamBuilderComponent& USkirmishFlowComponent::Builder() const { return *GetOwner()->FindComponentByClass<USkirmishTeamBuilderComponent>(); }
USkirmishGamepadComponent& USkirmishFlowComponent::Gamepad() const { return *GetOwner()->FindComponentByClass<USkirmishGamepadComponent>(); }
USkirmishLinkComponent& USkirmishFlowComponent::Link() const { return *GetOwner()->FindComponentByClass<USkirmishLinkComponent>(); }
USkirmishMatchComponent& USkirmishFlowComponent::Match() const { return *USkirmishMatchComponent::Find(GetWorld()); }
USkirmishOrderInputComponent& USkirmishFlowComponent::OrderInput() const { return *GetOwner()->FindComponentByClass<USkirmishOrderInputComponent>(); }
USkirmishSelectionComponent& USkirmishFlowComponent::Selection() const { return *GetOwner()->FindComponentByClass<USkirmishSelectionComponent>(); }
USkirmishViewComponent& USkirmishFlowComponent::View() const { return *GetOwner()->FindComponentByClass<USkirmishViewComponent>(); }

bool USkirmishFlowComponent::IsTwoPlayer() const
{
    const USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld());
    return Versus && Versus->GetPhase() > ESkirmishPhase::Waiting;
}

ESkirmishArmy USkirmishFlowComponent::GetEnemyArmy() const
{
    if (!IsTwoPlayer()) { return CurrentEnemy.Army; }
    const USkirmishVersusComponent& Versus = *USkirmishVersusComponent::Find(GetWorld());
    return Versus.GetArmy(Versus.SideOf(0) == Match().GetLocalSide() ? 1 : 0);
}

bool USkirmishFlowComponent::StartMatch()
{
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (!Field) { return false; }
    // A solo match: no guest is waited for any more.
    if (USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld())) { Versus->Leave(0); }
    if (USkirmishSteam* Steam = USkirmishSteam::Find(*this)) { Steam->Close(); }
    Step = ESkirmishStep::Arrange;
    Match().SetOutcome(ESkirmishOutcome::Ongoing);
    OnStepChanged.Broadcast();
    PC().ResetIgnoreLookInput();
    CurrentEnemy = KeptEnemy.IsSet() ? KeptEnemy.GetValue() : Field->MakeEnemyTeam();
    KeptEnemy.Reset();
    // Before the Teams: the computer's is arranged in its order of march.
    Match().SetOpponent(Field->IsOpponentEnabled() ? TOptional<int32>(1 - Match().GetLocalSide()) : TOptional<int32>());
    Field->SpawnTeams(Match(), Builder().GetTeam(), CurrentEnemy);
    Match().GetCommands()->Hold();
    Match().GetEnemyCommands()->Hold();
    // Nothing is seen until the match starts.
    for (int32 Group = 0; Group < Match().GetEnemyCommands()->GetRoster()->GetGroupCount(); ++Group)
    {
        for (ASkirmishCharacter* Member : Match().GetEnemyCommands()->GetRoster()->GetMembers(Group)) { Member->SetSeen(false); }
    }
    Arrange().Open();
    return true;
}

void USkirmishFlowComponent::EndMatch(ESkirmishOutcome Result)
{
    Match().SetOutcome(Result);
    View().EndPeek();
    OrderInput().DropAll();
    View().DropMiddle();
    Gamepad().CloseWheel();
    OrderInput().DropPreview();
    bMatchMenu = false;
    Selection().ClearRecipients();
    Step = ESkirmishStep::Result;
    PC().CurrentMouseCursor = EMouseCursor::Default;
    Gamepad().ForgetCursor();
    PC().bShowMouseCursor = true;
    PC().SetIgnoreLookInput(true);
    PC().SetInputMode(FInputModeUIOnly());
    const ESkirmishOutcome Mine = SkirmishOutcomeFor(Result, Match().GetLocalSide());
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MATCH over: %s"), Mine == ESkirmishOutcome::FirstWins ? TEXT("victory")
        : Mine == ESkirmishOutcome::SecondWins ? TEXT("defeat") : TEXT("draw"));
    OnStepChanged.Broadcast();
}

void USkirmishFlowComponent::GiveUp()
{
    // The host says how it ended, to both.
    if (IsTwoPlayer()) { Link().GiveUp(); }
    else if (Step == ESkirmishStep::Match) { EndMatch(SkirmishOutcomeFor(ESkirmishOutcome::SecondWins, Match().GetLocalSide())); }
}

void USkirmishFlowComponent::Rematch()
{
    if (Step != ESkirmishStep::Result) { return; }
    if (IsTwoPlayer()) { Link().Rematch(ESkirmishRematch::Swap); }
    else { StartMatch(); }
}

void USkirmishFlowComponent::NewMap()
{
    if (Step == ESkirmishStep::Result && IsTwoPlayer()) { Link().Rematch(ESkirmishRematch::NewMap); }
}

void USkirmishFlowComponent::EnterMainMenu()
{
    if (IsTwoPlayer())
    {
        // Leaving ends the match for the other player too.
        if (!PC().HasAuthority())
        {
            Link().SayGoodbye();
            GetWorld()->GetGameInstance()->ReturnToMainMenu();
            return;
        }
        USkirmishVersusComponent::Find(GetWorld())->Leave(0);
    }
    if (USkirmishSteam* Steam = USkirmishSteam::Find(*this)) { Steam->Close(); }
    KeptEnemy.Reset();
    OpenMenu(ESkirmishStep::MainMenu);
}

void USkirmishFlowComponent::OpenMenu(ESkirmishStep Menu)
{
    Step = Menu;
    LeaveMatch();
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (bCourseShown && Field)
    {
        bCourseShown = false;
        Field->NewPreviewMap();
    }
    PC().SetInputMode(FInputModeUIOnly());
    OnStepChanged.Broadcast();
}

void USkirmishFlowComponent::EnterFirstMenu()
{
    if (IsConnecting())
    {
        USkirmishFarewell* Farewell = USkirmishFarewell::Find(*this);
        const bool bRejoin = Farewell && Farewell->bRejoining;
        if (Farewell) { Farewell->bRejoining = false; }
        USkirmishFarewell::Tell(*this, SkirmishUnreachableText());   // if nothing better was said
        if (bRejoin)
        {
            SkirmishForgetRejoin();
            EndConnecting();
            EnterMainMenu();
            return;
        }
        EnterJoin();
    }
    else if (GetWorld()->GetNetMode() == NM_ListenServer) { EnterHostWait(); }
    else { EnterMainMenu(); }
}

void USkirmishFlowComponent::HostGame()
{
    if (GetWorld()->GetNetMode() == NM_ListenServer)
    {
        USkirmishVersusComponent::Find(GetWorld())->Join(0);
        EnterHostWait();
        return;
    }
    GoTo(UWorld::RemovePIEPrefix(GetWorld()->GetOutermost()->GetName()) + TEXT("?listen"));
}

void USkirmishFlowComponent::EnterHostWait()
{
    if (USkirmishSteam* Steam = USkirmishSteam::Find(*this); Steam && Steam->IsAvailable()) { Steam->Open(); }
    OpenMenu(ESkirmishStep::HostWait);
}

void USkirmishFlowComponent::EnterJoin()
{
    EndConnecting();
    OpenMenu(ESkirmishStep::Join);
}

bool USkirmishFlowComponent::JoinGame(const FString& Address)
{
    const FString Host = Address.TrimStartAndEnd();
    if (!USkirmishFarewell::Find(*this) || !SkirmishIsAddress(Host)) { return false; }
    SkirmishKeepAddress(Host);
    Connect(Host);
    return true;
}

bool USkirmishFlowComponent::RejoinGame()
{
    USkirmishFarewell* Farewell = USkirmishFarewell::Find(*this);
    const FString Url = SkirmishRejoinUrl(static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp()));
    if (!Farewell || Url.IsEmpty()) { return false; }
    Farewell->bRejoining = true;
    Connect(Url);
    return true;
}

void USkirmishFlowComponent::Connect(const FString& Url)
{
    USkirmishFarewell* Farewell = USkirmishFarewell::Find(*this);
    if (!Farewell) { return; }
    USkirmishFarewell::Take(*this);   // nothing from before
    Farewell->bJoining = true;
    GetWorld()->GetTimerManager().SetTimer(Connecting, this, &USkirmishFlowComponent::StopConnecting, ConnectSeconds);
    GoTo(Url);
}

void USkirmishFlowComponent::FollowInvite()
{
    USkirmishSteam* Steam = USkirmishSteam::Find(*this);
    if (!Steam) { return; }
    if (!Steam->HasInvite()) { bInviteAsked = false; }
    else if (!bInviteAsked)
    {
        if (IsTwoPlayer())
        {
            bInviteAsked = true;
            OnInviteAsks.Broadcast();
        }
        else { Steam->AcceptInvite(); }
    }
    FString Url, Why;
    if (!Steam->TakeInvite(Url, Why)) { return; }
    if (!Why.IsEmpty())
    {
        OnInviteNote.Broadcast(Why);
        return;
    }
    if (IsConnecting())
    {
        GEngine->CancelPending(GetWorld());
        EndConnecting();
    }
    if (PC().HasAuthority())
    {
        if (USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld())) { Versus->Leave(0); }
    }
    else if (IsTwoPlayer()) { Link().SayGoodbye(); }
    Connect(Url);
}

void USkirmishFlowComponent::AnswerInvite(bool bJoin)
{
    bInviteAsked = false;
    USkirmishSteam* Steam = USkirmishSteam::Find(*this);
    if (!Steam) { return; }
    if (bJoin) { Steam->AcceptInvite(); }
    else { Steam->DeclineInvite(); }
}

bool USkirmishFlowComponent::IsConnecting() const
{
    const USkirmishFarewell* Farewell = USkirmishFarewell::Find(*this);
    return Farewell && Farewell->bJoining;
}

void USkirmishFlowComponent::StopConnecting()
{
    if (!IsConnecting()) { return; }
    GEngine->CancelPending(GetWorld());
    USkirmishFarewell* Farewell = USkirmishFarewell::Find(*this);
    const bool bRejoin = Farewell && Farewell->bRejoining;
    if (Farewell) { Farewell->bRejoining = false; }
    USkirmishFarewell::Tell(*this, SkirmishUnreachableText());
    if (bRejoin)
    {
        SkirmishForgetRejoin();
        EndConnecting();
        EnterMainMenu();
        return;
    }
    EnterJoin();
}

void USkirmishFlowComponent::CancelNetwork()
{
    if (IsConnecting())
    {
        GEngine->CancelPending(GetWorld());
        EndConnecting();
    }
    // The port stays open, but whoever comes is turned away.
    if (USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld())) { Versus->Leave(0); }
    if (USkirmishSteam* Steam = USkirmishSteam::Find(*this)) { Steam->Close(); }
    EnterMainMenu();
}

void USkirmishFlowComponent::EndConnecting()
{
    if (USkirmishFarewell* Farewell = USkirmishFarewell::Find(*this))
    {
        Farewell->bJoining = false;
        Farewell->bRejoining = false;
    }
    GetWorld()->GetTimerManager().ClearTimer(Connecting);
}

void USkirmishFlowComponent::GoTo(const FString& Url)
{
    if (Travel) { Travel(Url); }
    else { GEngine->SetClientTravel(GetWorld(), *Url, TRAVEL_Absolute); }
}

void USkirmishFlowComponent::EnterNewGame()
{
    // From the main menu the map is new; coming back from the builder keeps the one shown.
    const bool bFresh = Step == ESkirmishStep::MainMenu;
    Step = ESkirmishStep::NewGame;
    LeaveMatch();
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (bFresh && Field && !IsTwoPlayer()) { Field->NewPreviewMap(); }
    PC().SetInputMode(FInputModeUIOnly());
    OnStepChanged.Broadcast();
}

void USkirmishFlowComponent::ContinueToBuilder()
{
    if (Step != ESkirmishStep::NewGame) { return; }
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (Field && GetPreviewSeed() != 0) { Field->SetNextSeed(GetPreviewSeed()); }
    Builder().EnterTeamBuilder();
}

void USkirmishFlowComponent::RegenerateMap()
{
    if (Step != ESkirmishStep::NewGame || !CanRegenerate()) { return; }
    USkirmishFieldComponent::Find(GetWorld())->NewPreviewMap();
}

bool USkirmishFlowComponent::CanRegenerate() const
{
    const USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    return Field && !IsTwoPlayer() && !Field->HasFixedSeed() && GetPreviewSeed() != 0;
}

int32 USkirmishFlowComponent::GetPreviewSeed() const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    return Map && Map->GetPlan().SizeCm > 0.f ? Map->GetPlan().Seed : 0;
}

void USkirmishFlowComponent::MenuBack()
{
    if (Step == ESkirmishStep::NewGame) { EnterMainMenu(); }
    else if (Step == ESkirmishStep::HostWait || Step == ESkirmishStep::Join) { CancelNetwork(); }
    else if (Step == ESkirmishStep::Builder)
    {
        if (IsTwoPlayer()) { Link().WithdrawTeam(); }
        EnterNewGame();
    }
    else if (Step == ESkirmishStep::SandboxSetup) { EnterMainMenu(); }
}

void USkirmishFlowComponent::OpenMatchMenu()
{
    // Between two players arranging cannot be gone back from, so the menu is how to leave it.
    if (!IsPlaying() && (bMatchMenu || !IsArranging() || !IsTwoPlayer())) { return; }
    // The releases of keys held now go to the menu, so nothing may wait for one.
    View().EndPeek();
    OrderInput().DropAll();
    View().DropMiddle();
    Gamepad().CloseWheel();
    Selection().ForgetTap();
    bMatchMenu = true;
    PC().CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    Gamepad().ForgetCursor();
    PC().bShowMouseCursor = true;
    PC().SetInputMode(FInputModeUIOnly());
    OnStepChanged.Broadcast();
}

void USkirmishFlowComponent::CloseMatchMenu()
{
    if (!bMatchMenu) { return; }
    bMatchMenu = false;
    OnStepChanged.Broadcast();
    View().SetCursorMode(View().IsTacticalView() || IsArranging());
}

void USkirmishFlowComponent::LeaveMatch()
{
    PC().CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    Gamepad().ForgetCursor();
    Match().SetOutcome(ESkirmishOutcome::Ongoing);
    Match().SetOpponent({});
    OnLeavingMatch.Broadcast();
    if (USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld()))
    {
        Field->ClearCharacters();
        Field->EnsureBackdrop();
        Field->FocusBuilderCamera(&PC());
    }
    else { Arrange().ShowArrangeView(); }   // a guest looks at its start area
    Match().GetCommands()->SetCharacters({});
    Match().GetEnemyCommands()->SetCharacters({});
    Gamepad().CloseWheel();
    OrderInput().DropAll();
    OrderInput().DropPreview();
    bMatchMenu = false;
    Selection().Clear();
    View().StopRecentering();
    View().ResetViewMode();
    PC().UnPossess();
    // The engine counts these calls; screens follow one another, so start from none.
    PC().ResetIgnoreLookInput();
    PC().SetIgnoreLookInput(true);
    PC().bShowMouseCursor = true;
}

void USkirmishFlowComponent::OnMatchOver(ESkirmishOutcome Result)
{
    // A sandbox fight has no result screen: the sandbox says how to go again.
    if (Step == ESkirmishStep::Match && !Selection().bOneUnit) { EndMatch(Result); }
}
