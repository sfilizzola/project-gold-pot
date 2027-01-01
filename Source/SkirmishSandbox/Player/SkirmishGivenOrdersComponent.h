#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Orders/GroupOrders.h"
#include "SkirmishGivenOrdersComponent.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API USkirmishGivenOrdersComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    static constexpr double AtSpotCm = 200.0;
    // Move, AttackMove or Scout to a spot the player chose. Flag is the middle of the formation, on the ground.
    void Went(int32 Group, EGroupOrder Kind, const FVector2D& Goal, const FVector& Flag);
    void Aimed(int32 Group);    // at an enemy: a line, no flag
    void Left(int32 Group);     // Follow, Stop, Charge: neither
    void Replay();              // the match begins: every line shown again
    void Reset();
    TOptional<float> LineAge(int32 Group) const;   // seconds; unset without a line
    TOptional<FVector> FlagFor(int32 Group, const FGroupOrder& Order, const FVector& AnchorAt, bool bMoving) const;

private:
    struct FSpot { FVector2D Goal; FVector Flag; };
    struct FRecord { double At = 0; TArray<FSpot> Spots; };
    TMap<int32, FRecord> Records;
};
