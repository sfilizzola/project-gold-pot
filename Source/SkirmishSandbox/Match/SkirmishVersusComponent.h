#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyTeam.h"
#include "Components/ActorComponent.h"
#include "Match/SkirmishMatch.h"
#include "SkirmishVersusComponent.generated.h"

class USkirmishMatchComponent;
struct FMapPlan;

// Solo: nobody is waited for. Waiting: the host is open to a guest.
UENUM()
enum class ESkirmishPhase : uint8 { Solo, Waiting, Choosing, Arranging, Fighting, Result };

// What the player left behind reads, by the phase the other one left in.
SKIRMISHSANDBOX_API FString SkirmishLeftText(ESkirmishPhase Was);
// The same on two machines whose maps are the same.
SKIRMISHSANDBOX_API uint32 SkirmishPlanChecksum(const FMapPlan& Plan);

// The two-player match as the host runs it: who is in, their Teams, and the phase. It sits on the game state and
// replicates; only the host calls what changes it. Player 0 is the host, 1 the guest, as known from the connection.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishVersusComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    USkirmishVersusComponent();
    static USkirmishVersusComponent* Find(const UWorld* World);
    void Setup(USkirmishMatchComponent* InMatch);
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

    void Join(int32 Player);
    // The guest leaving ends the match with no result; the host leaving stops waiting for one.
    void Leave(int32 Player);
    bool SubmitTeam(int32 Player, const FString& Team);
    void Ready(int32 Player);
    void GiveUp(int32 Player);
    // Ends arranging when its time is up. Now is the host's world time. (UActorComponent has a final Tick.)
    void AdvanceTime(float Now);
    // False if the player's map is not the host's: the match is dropped.
    bool CheckMap(int32 Player, uint32 Checksum);

    ESkirmishPhase GetPhase() const { return Phase; }
    int32 GetMapSeed() const { return MapSeed; }
    float GetArrangeEndsAt() const { return ArrangeEndsAt; }
    // In side terms: FirstWins is side 0's victory.
    ESkirmishOutcome GetOutcome() const { return static_cast<ESkirmishOutcome>(Outcome); }
    // Known from Arranging on.
    ESkirmishArmy GetArmy(int32 Player) const { return Armies[Player]; }
    int32 SideOf(int32 Player) const { return Sides[Player]; }
    bool HasSubmitted(int32 Player) const { return bSubmitted[Player] != 0; }
    bool IsReady(int32 Player) const { return bReady[Player] != 0; }
    FSimpleMulticastDelegate OnPhaseChanged;

private:
    static bool IsPlayer(int32 Player) { return Player == 0 || Player == 1; }
    void SetPhase(ESkirmishPhase InPhase);
    void Arrange();
    void Fight();
    void Finish(ESkirmishOutcome Result);
    // Forgets the Teams and takes their figures off the field.
    void Clear();
    void OnMatchOver(ESkirmishOutcome Result);
    UFUNCTION()
    void OnRep_Phase() { OnPhaseChanged.Broadcast(); }

    UPROPERTY()
    TObjectPtr<USkirmishMatchComponent> Match;
    // The host's alone: a Team is never sent to the other player.
    FArmyTeam Teams[2];

    UPROPERTY(ReplicatedUsing = OnRep_Phase)
    ESkirmishPhase Phase = ESkirmishPhase::Solo;
    UPROPERTY(Replicated)
    int32 MapSeed = 0;
    UPROPERTY(Replicated)
    float ArrangeEndsAt = 0.f;
    UPROPERTY(Replicated)
    uint8 Outcome = 0;
    UPROPERTY(Replicated)
    ESkirmishArmy Armies[2];
    UPROPERTY(Replicated)
    int32 Sides[2];
    UPROPERTY(Replicated)
    uint8 bSubmitted[2];   // Unreal replicates no bool array
    UPROPERTY(Replicated)
    uint8 bReady[2];
};
