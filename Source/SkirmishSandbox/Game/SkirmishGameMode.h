#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Match/SkirmishVersusComponent.h"
#include "SkirmishGameMode.generated.h"

class USkirmishFieldComponent;

// Which controller and HUD the game uses, and what a joining player gets.
UCLASS()
class SKIRMISHSANDBOX_API ASkirmishGameMode : public AGameModeBase
{
    GENERATED_BODY()

public:
    ASkirmishGameMode();
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void RestartPlayer(AController* NewPlayer) override;
    // Turns a guest away unless the host is waiting for one, or the dropped guest returns with its token.
    virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;
    // Takes a remote player in as the guest, or turns it away. PostLogin calls this.
    void AcceptGuest(APlayerController* Player);
    APlayerController* GetGuest() const { return Guest.Get(); }
    // When true (the default) a joining player first sees the team builder. Tests and `-SandboxTeam=` skip it.
    void SetTeamBuilderEnabled(bool bEnabled) { bTeamBuilderEnabled = bEnabled; }

protected:
    virtual void BeginPlay() override;

private:
    UPROPERTY(VisibleAnywhere)
    TObjectPtr<USkirmishFieldComponent> Field;
    bool bTeamBuilderEnabled = true;
    // The match no longer has a guest in it, however that came about: put them out.
    void OnVersusPhaseChanged();
    // The one whose leaving ends the two-player match.
    TWeakObjectPtr<APlayerController> Guest;
    TMap<TWeakObjectPtr<APlayerController>, FString> PendingRejoin;
    ESkirmishPhase LastPhase = ESkirmishPhase::Solo;
};
