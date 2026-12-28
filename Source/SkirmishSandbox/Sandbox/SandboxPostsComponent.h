#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Sandbox/SandboxUnitTest.h"
#include "SandboxPostsComponent.generated.h"

class ASkirmishCharacter;
class UGroupCommandComponent;

// How the unit sandbox's foes treat their spots, layered over their orders.
UCLASS()
class SKIRMISHSANDBOX_API USandboxPostsComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // The orders of the side that takes posts. Call once.
    void Setup(UGroupCommandComponent* InOrders);
    // How the Group treats Spot: No never leaves it, Patrol walks to and fro beside it, Advance walks to Goal and
    // after whatever it sees. Forgotten when the side gets a new army.
    void SetPost(int32 Group, const FVector& Spot, ESandboxMove Move, const FVector& Goal);
    // Where an advancing Group is bound.
    FVector GetPostGoal(int32 Group) const { return Posts.IsValidIndex(Group) ? Posts[Group].Goal : FVector::ZeroVector; }
    static constexpr float PatrolCm = 500.f;
    static constexpr float StepOutCm = 800.f;

private:
    struct FPost
    {
        ESandboxMove Move = ESandboxMove::Random;  // Random: no post
        FVector Spot = FVector::ZeroVector;
        FVector Goal = FVector::ZeroVector;     // Advance: the player's spot, then where an enemy was last seen
        double PatrolSide = 1.0;
    };
    TArray<FPost> Posts;
    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> Orders;

    void TickPost(int32 Group);
    void TickPatrol(int32 Group, ASkirmishCharacter& Anchor);
    void TickAdvance(int32 Group, ASkirmishCharacter& Anchor);
    // The enemy this side sees nearest From, or nullptr.
    const ASkirmishCharacter* FindSeenFoe(const ASkirmishCharacter& Anchor, const FVector& From) const;
};
