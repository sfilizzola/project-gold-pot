#pragma once

#include "CoreMinimal.h"
#include "Combat/SkirmishCombat.h"
#include "Combat/SkirmishEngage.h"
#include "Combat/SkirmishRequest.h"
#include "Components/ActorComponent.h"
#include "SkirmishBattleComponent.generated.h"

class USkirmishRosterComponent;

// One blow that dealt damage, as Resolve struck it.
USTRUCT()
struct FSkirmishBlowReport
{
    GENERATED_BODY()

    UPROPERTY() int32 AttackerSide = 0;
    UPROPERTY() int32 AttackerGroup = 0;
    UPROPERTY() int32 TargetGroup = 0;      // on the other side
    UPROPERTY() int32 Damage = 0;
    UPROPERTY() FSkirmishBlowContext Context;
};
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSkirmishBlow, const FSkirmishBlowReport&);

// One Group striking another of the other side.
struct FSkirmishStrike
{
    int32 Side = 0;
    int32 Group = 0;
    int32 TargetGroup = 0;
};
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSkirmishStruck, TConstArrayView<FSkirmishStrike>);

// What a Group last dealt and took, for whoever shows the battle.
struct FSkirmishBattleRecord
{
    double DealtAt = -1.0e9, TakenAt = -1.0e9;   // world seconds
    int32 DealtTo = INDEX_NONE;                  // Group of the other side
    FSkirmishBlowContext Dealt, Taken;           // of the last blow each way; Taken keeps the worst side of one Resolve
};

// The fighting between two sides: who each Group strikes, each at its own rate. Blows due in the same step land together.
class ASkirmishCharacter;

// Where a Group is and which way it fronts, as a blow's side is judged.
SKIRMISHSANDBOX_API FVector SkirmishGroupCentre(TConstArrayView<ASkirmishCharacter*> Members);
SKIRMISHSANDBOX_API FVector2D SkirmishGroupFacing(const ASkirmishCharacter& Anchor, bool& bOutMoving);

UCLASS()
class SKIRMISHSANDBOX_API USkirmishBattleComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    FOnSkirmishBlow OnBlow;
    // Every strike of one Resolve, before anyone falls to it.
    FOnSkirmishStruck OnStruck;
    void SetSides(USkirmishRosterComponent* Player, USkirmishRosterComponent* Enemy);
    // New Teams took the field: forget whom anyone was fighting.
    void Reset();
    // Call once a frame: Groups that are reached stop to fight, and those whose wait is over strike.
    void Advance(float DeltaSeconds);
    // One blow from every Group that can strike now, waiting or not. Their waits do not change.
    void Resolve();
    // Whom its player wants this Group to strike. INDEX_NONE clears.
    void Pick(int32 Side, int32 Group, int32 EnemyGroup);
    // Set on a guest: Pick records here and sends it to the host.
    TFunction<void(const FSkirmishRequest&)> Send;
    int32 GetPick(int32 Side, int32 Group) const;
    // Whom the Group struck last, INDEX_NONE for nobody. Sides are 0 and 1.
    int32 GetTarget(int32 Side, int32 Group) const;
    // Defaults for an unknown Group.
    FSkirmishBattleRecord GetRecord(int32 Side, int32 Group) const;
    // Without authority: the host's pick and record of one Group.
    void Mirror(int32 Side, int32 Group, int32 Pick, const FSkirmishBattleRecord& Record);

private:
    struct FGroupFight
    {
        FSkirmishEngagement Engagement;
        int32 Pick = INDEX_NONE;
        int32 Last = INDEX_NONE;
        FSkirmishBattleRecord Record;
        // The step from which it may strike again.
        int64 ReadyAt = 0;
    };

    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> Sides[2];
    TArray<FGroupFight> Fights[2];
    double Clock = 0.0;
    int64 LastStep = 0;

    FGroupFight& FightOf(int32 Side, int32 Group);
    // The blows of one step of the clock, or of every Group with none. Who strikes waits at least until FrameEnd is over.
    void ResolveStep(TOptional<int64> Step, int64 FrameEnd = 0);
    // Tells each Group whether an enemy is in contact with it.
    void TellReached();
};
