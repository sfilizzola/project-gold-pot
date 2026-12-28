#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Orders/GroupOrders.h"
#include "SkirmishOpponentComponent.generated.h"

class UGroupCommandComponent;
class USkirmishMatchComponent;

// The computer opponent. It reads what its side sees and gives that side ordinary Orders: no chance of its own and
// nothing a player could not know.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishOpponentComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Forgets the match.
    void Reset();
    // Call once a frame; it decides twice a second.
    void Think(USkirmishMatchComponent& Match, int32 Side, float DeltaSeconds);
    // Where it is going.
    FVector GetGoal() const { return Goal; }

private:
    void Decide(USkirmishMatchComponent& Match, int32 Side);
    // Issued only when it differs from what the Group is doing: reissuing starts paths again.
    static void Give(UGroupCommandComponent& Commands, int32 Group, EGroupOrder Kind, const FVector& At, int32 Leader = INDEX_NONE);
    // Where the route goes next.
    FVector RouteGoal(int32 Side, const FVector& From);

    float Waited = 0.f;
    FVector Goal = FVector::ZeroVector;
    // The fight it committed to, and the Group whose trouble started it.
    TOptional<FVector> Fight;
    int32 Starter = INDEX_NONE;
    bool bPassedMiddle = false;
};
