#include "Player/SkirmishSteam.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "OnlineSubsystem.h"
#include "SocketSubsystem.h"

#if PLATFORM_WINDOWS || PLATFORM_MAC
THIRD_PARTY_INCLUDES_START
#include <steam/steam_api.h>
#include <steam/isteamnetworkingutils.h>
THIRD_PARTY_INCLUDES_END
#endif

namespace
{
    IOnlineSessionPtr SteamSessions()
    {
        IOnlineSubsystem* Subsystem = IOnlineSubsystem::Get(STEAM_SUBSYSTEM);
        return Subsystem ? Subsystem->GetSessionInterface() : nullptr;
    }
}

struct FSkirmishSteamRelayWatch
{
#if PLATFORM_WINDOWS || PLATFORM_MAC
    STEAM_CALLBACK(FSkirmishSteamRelayWatch, OnConnectionStatusChanged, SteamNetConnectionStatusChangedCallback_t);
#endif
};

#if PLATFORM_WINDOWS || PLATFORM_MAC
void FSkirmishSteamRelayWatch::OnConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* Changed)
{
    if (!Changed || Changed->m_info.m_eState != k_ESteamNetworkingConnectionState_Connected) { return; }
    const int32 bRelayed = (Changed->m_info.m_nFlags & k_nSteamNetworkConnectionInfoFlags_Relayed) != 0 ? 1 : 0;
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_STEAM connected relayed=%d"), bRelayed);
}
#endif

FOnlineSessionSettings SkirmishLobbySettings()
{
    FOnlineSessionSettings Settings;
    Settings.bUsesPresence = true;
    Settings.bUseLobbiesIfAvailable = true;
    Settings.bShouldAdvertise = true;
    Settings.bAllowInvites = true;
    Settings.bAllowJoinViaPresence = false;
    Settings.bAllowJoinViaPresenceFriendsOnly = false;
    Settings.bIsLANMatch = false;
    Settings.NumPublicConnections = 2;
    return Settings;
}

USkirmishSteam::USkirmishSteam() = default;
USkirmishSteam::~USkirmishSteam() = default;

void USkirmishSteam::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!HasLiveSteam()) { return; }
#if PLATFORM_WINDOWS || PLATFORM_MAC
    if (ISteamNetworkingUtils* Utils = SteamNetworkingUtils())
    {
        Utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_P2P_Transport_ICE_Enable,
            k_nSteamNetworkingConfig_P2P_Transport_ICE_Enable_Disable);
    }
    RelayWatch = MakeShared<FSkirmishSteamRelayWatch>();
#endif
    if (IOnlineSessionPtr Sessions = SteamSessions())
    {
        InviteAcceptedHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(
            FOnSessionUserInviteAcceptedDelegate::CreateWeakLambda(this,
                [this](const bool bWasSuccessful, const int32, FUniqueNetIdPtr, const FOnlineSessionSearchResult& Result)
                {
                    Receive(bWasSuccessful, Result);
                }));
        DestroyCompleteHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
            FOnDestroySessionCompleteDelegate::CreateUObject(this, &USkirmishSteam::OnDestroyComplete));
        JoinCompleteHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
            FOnJoinSessionCompleteDelegate::CreateWeakLambda(this,
                [this](FName SessionName, EOnJoinSessionCompleteResult::Type Result)
                {
                    OnJoinComplete(SessionName, static_cast<int32>(Result));
                }));
    }
}

void USkirmishSteam::Deinitialize()
{
    if (IOnlineSessionPtr Sessions = SteamSessions())
    {
        Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteAcceptedHandle);
        Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroyCompleteHandle);
        Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinCompleteHandle);
    }
    RelayWatch.Reset();
    Super::Deinitialize();
}

USkirmishSteam* USkirmishSteam::Find(const UObject& Context)
{
    const UWorld* World = Context.GetWorld();
    return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<USkirmishSteam>() : nullptr;
}

bool USkirmishSteam::HasLiveSteam() const
{
    return IOnlineSubsystem::Get(STEAM_SUBSYSTEM) != nullptr
        && ISocketSubsystem::Get(TEXT("SteamSockets")) != nullptr;
}

bool USkirmishSteam::IsAvailable() const
{
    return Pretend.IsSet() ? Pretend.GetValue() : HasLiveSteam();
}

void USkirmishSteam::Open()
{
    IOnlineSessionPtr Sessions = HasLiveSteam() ? SteamSessions() : nullptr;
    if (!Sessions) { return; }
    JoiningInvite.Reset();
    if (Sessions->GetNamedSession(NAME_GameSession))
    {
        bPendingOpen = true;
        Sessions->DestroySession(NAME_GameSession);
        return;
    }
    bPendingOpen = false;
    Sessions->CreateSession(0, NAME_GameSession, SkirmishLobbySettings());
}

void USkirmishSteam::Invite()
{
    if (!HasLiveSteam()) { return; }
    IOnlineSubsystem* Subsystem = IOnlineSubsystem::Get(STEAM_SUBSYSTEM);
    IOnlineExternalUIPtr ExternalUI = Subsystem ? Subsystem->GetExternalUIInterface() : nullptr;
    if (ExternalUI) { ExternalUI->ShowInviteUI(0, NAME_GameSession); }
}

void USkirmishSteam::Close()
{
    bPendingOpen = false;
    HeldInvite.Reset();
    JoiningInvite.Reset();
    IOnlineSessionPtr Sessions = HasLiveSteam() ? SteamSessions() : nullptr;
    if (Sessions && Sessions->GetNamedSession(NAME_GameSession)) { Sessions->DestroySession(NAME_GameSession); }
}

void USkirmishSteam::Receive(bool bWasSuccessful, const FOnlineSessionSearchResult& Result)
{
    HeldInvite.Reset();
    PendingUrl.Reset();
    PendingWhy.Reset();
    if (!bWasSuccessful)
    {
        PendingWhy = TEXT("That match is no longer there.");
        return;
    }
    if (!Result.IsValid())
    {
        PendingWhy = TEXT("The host has another version of the game.");
        return;
    }
    HeldInvite = Result;
}

void USkirmishSteam::AcceptInvite()
{
    if (!HeldInvite.IsSet()) { return; }
    FOnlineSessionSearchResult Target = MoveTemp(*HeldInvite);
    HeldInvite.Reset();
    IOnlineSessionPtr Sessions = HasLiveSteam() ? SteamSessions() : nullptr;
    if (!Sessions) { return; }
    bPendingOpen = false;
    if (Sessions->GetNamedSession(NAME_GameSession))
    {
        JoiningInvite = MoveTemp(Target);
        Sessions->DestroySession(NAME_GameSession);
        return;
    }
    StartJoin(Target);
}

void USkirmishSteam::StartJoin(const FOnlineSessionSearchResult& Result)
{
    IOnlineSessionPtr Sessions = HasLiveSteam() ? SteamSessions() : nullptr;
    if (!Sessions) { return; }
    if (!Sessions->JoinSession(0, NAME_GameSession, Result))
    {
        PendingWhy = TEXT("That match is no longer there.");
    }
}

void USkirmishSteam::OnDestroyComplete(FName SessionName, bool)
{
    if (SessionName != NAME_GameSession) { return; }
    if (JoiningInvite.IsSet())
    {
        FOnlineSessionSearchResult Target = MoveTemp(*JoiningInvite);
        JoiningInvite.Reset();
        StartJoin(Target);
        return;
    }
    if (bPendingOpen)
    {
        bPendingOpen = false;
        if (IOnlineSessionPtr Sessions = SteamSessions()) { Sessions->CreateSession(0, NAME_GameSession, SkirmishLobbySettings()); }
    }
}

void USkirmishSteam::OnJoinComplete(FName SessionName, int32 ResultCode)
{
    if (SessionName != NAME_GameSession) { return; }
    FString Url;
    IOnlineSessionPtr Sessions = SteamSessions();
    if (ResultCode == static_cast<int32>(EOnJoinSessionCompleteResult::Success)
        && Sessions && Sessions->GetResolvedConnectString(NAME_GameSession, Url))
    {
        PendingUrl = MoveTemp(Url);
        PendingWhy.Reset();
    }
    else
    {
        PendingUrl.Reset();
        PendingWhy = TEXT("That match is no longer there.");
    }
}

bool USkirmishSteam::TakeInvite(FString& OutUrl, FString& OutWhy)
{
    OutUrl.Reset();
    OutWhy.Reset();
    if (PendingUrl.IsSet())
    {
        OutUrl = MoveTemp(*PendingUrl);
        PendingUrl.Reset();
        return true;
    }
    if (PendingWhy.IsSet())
    {
        OutWhy = MoveTemp(*PendingWhy);
        PendingWhy.Reset();
        return true;
    }
    return false;
}
