#pragma once

#include "CoreMinimal.h"
#include "OnlineSessionSettings.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SkirmishSteam.generated.h"

struct FSkirmishSteamRelayWatch;

// Invite-only two-player Steam lobby settings.
SKIRMISHSANDBOX_API FOnlineSessionSettings SkirmishLobbySettings();

// Steam networking availability, relay-only setup, lobby and invites.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishSteam : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    USkirmishSteam();
    virtual ~USkirmishSteam() override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    static USkirmishSteam* Find(const UObject& Context);
    bool IsAvailable() const;

    // Host: create the lobby, open Steam's invite dialog, or end any session (hosted or joined).
    void Open();
    void Invite();
    void Close();

    // Bound to Steam's invite callback: holds a valid result without touching any session yet.
    void Receive(bool bWasSuccessful, const FOnlineSessionSearchResult& Result);
    bool HasInvite() const { return HeldInvite.IsSet(); }
    void AcceptInvite();
    void DeclineInvite() { HeldInvite.Reset(); }
    // Once, when an accepted invite resolved to an address or failed; sets exactly one of OutUrl or OutWhy.
    bool TakeInvite(FString& OutUrl, FString& OutWhy);

    // Tests only: overrides IsAvailable() without touching Steam.
    TOptional<bool> Pretend;
    TOptional<FString> PendingUrl;
    TOptional<FString> PendingWhy;

private:
    bool HasLiveSteam() const;
    void StartJoin(const FOnlineSessionSearchResult& Result);
    void OnDestroyComplete(FName SessionName, bool bWasSuccessful);
    void OnJoinComplete(FName SessionName, int32 ResultCode);

    TSharedPtr<FSkirmishSteamRelayWatch> RelayWatch;
    TOptional<FOnlineSessionSearchResult> HeldInvite;
    TOptional<FOnlineSessionSearchResult> JoiningInvite;
    bool bPendingOpen = false;
    FDelegateHandle InviteAcceptedHandle;
    FDelegateHandle DestroyCompleteHandle;
    FDelegateHandle JoinCompleteHandle;
};
