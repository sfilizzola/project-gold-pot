#include "Player/SkirmishSteam.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "OnlineSubsystem.h"
#include "SocketSubsystem.h"

#if PLATFORM_WINDOWS || PLATFORM_MAC
THIRD_PARTY_INCLUDES_START
#include <steam/steam_api.h>
#include <steam/isteamnetworkingutils.h>
THIRD_PARTY_INCLUDES_END
#endif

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
}

void USkirmishSteam::Deinitialize()
{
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
