#pragma once

#include "CoreMinimal.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Components/ActorComponent.h"
#include "Match/SkirmishSideView.h"
#include "Orders/GroupCommandComponent.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SkirmishLinkComponent.generated.h"

class APlayerController;
class USkirmishMatchComponent;
class USkirmishVersusComponent;
enum class ESkirmishPhase : uint8;
enum class ESkirmishRematch : uint8;

// Why a two-player match ended or never began, kept until a screen says it: a guest is back on a new map by then.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishFarewell : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    // The first reason stands: a connection lost after a kick says nothing new.
    static void Tell(const UObject& Context, const FString& Why);
    // The reason, once; empty for none.
    static FString Take(const UObject& Context);

private:
    FString Text;
};

// What passes between the two machines of a two-player match for one player: its requests to the host, and what only it
// may know back. It sits on a player controller, which only its own player's machine receives. On the player's machine,
// host or guest, it also takes the screens through the match's phases.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishLinkComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USkirmishLinkComponent();
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    // On the host, for the guest's controller: leads its figure and tells it what it may know.
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    // On the host: this connection is the guest's, or no longer is. Until Welcome nothing it asks for is done.
    void Welcome();
    void Dismiss();
    void SetSide(int32 InSide);

    // For the player at this machine, once there is a match.
    void Setup();
    // Each frame: goes where the match has gone.
    void Follow();
    void SubmitTeam(const FString& Team);
    void Ready();
    void GiveUp();
    void Rematch(ESkirmishRematch Vote);
    // A guest's: the host possesses the Group's figure for it, or puts a Group there while arranging.
    void Control(int32 Group);
    void Place(int32 Group, const FVector2D& Anchor, float Yaw);

    // 0 the host, 1 the guest, INDEX_NONE nobody. Set by the host, never by what a message says.
    UPROPERTY(Replicated) int32 Player = INDEX_NONE;
    UPROPERTY(Replicated) int32 Side = 0;
    UPROPERTY(ReplicatedUsing = OnRep_View) FSkirmishSideView View;
    UFUNCTION() void OnRep_View() { bViewWaits = true; }

    UFUNCTION(Server, Reliable) void ServerSubmitTeam(const FString& Team);
    UFUNCTION(Server, Reliable) void ServerReady();
    UFUNCTION(Server, Reliable) void ServerGiveUp();
    UFUNCTION(Server, Reliable) void ServerRematch(uint8 Vote);
    UFUNCTION(Server, Reliable) void ServerMapReady(uint32 Checksum);
    UFUNCTION(Server, Reliable) void ServerRequest(const FSkirmishRequest& Request);
    UFUNCTION(Server, Reliable) void ServerControl(int32 Group);
    // Where the Group now stands, moved or refused.
    UFUNCTION(Client, Reliable) void ClientPlaced(int32 Group, FVector2D Anchor, float Yaw);
    UFUNCTION(Client, Reliable) void ClientBlow(const FSkirmishBlowReport& Blow);
    UFUNCTION(Client, Reliable) void ClientWiped(int32 OfSide, int32 Group);
    UFUNCTION(Client, Reliable) void ClientSighting(const FScoutSighting& Sighting);
    UFUNCTION(Client, Reliable) void ClientSpotted(int32 Spotter);

private:
    template <class T> T& Sibling() const { return *GetOwner()->FindComponentByClass<T>(); }
    APlayerController& PC() const;
    USkirmishMatchComponent& Match() const;
    USkirmishVersusComponent& Versus() const;
    bool IsGuest() const { return !GetOwner()->HasAuthority(); }
    // Phases in which figures stand on the field and orders count.
    bool IsFielded() const;
    // On the guest: there is a match here to tell of.
    bool HasField() const;

    // On the host, of its guest.
    void Lead(int32 Group);
    void OnBlow(const FSkirmishBlowReport& Blow);
    void OnWiped(int32 Group, int32 OfSide);
    void OnSighting(int32 Group, int32 OfSide);
    void OnNewEnemy(int32 Viewer, int32 Spotter);
    int32 Led = INDEX_NONE;
    int32 Answered = 0;
    float SinceView = 0.f;

    // On the guest.
    void BuildMap();
    bool AreFiguresHere() const;
    void TakeField();
    void SendPlace();
    TOptional<int32> BuiltSeed;
    int32 MatchNumber = 0;
    // What was asked of the host. A view that does not count it all is older than what is shown here.
    int32 Asked = 0;
    bool bViewWaits = false;
    TOptional<FSkirmishRequest> Placing;
    double PlacedAt = 0.0;

    // On either machine.
    bool bFielded = false;
    ESkirmishPhase Shown;
};
