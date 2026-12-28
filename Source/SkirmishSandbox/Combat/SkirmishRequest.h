#pragma once

#include "CoreMinimal.h"
#include "SkirmishRequest.generated.h"

class ASkirmishCharacter;

enum class ESkirmishRequest : uint8 { Order, HoldFire, Pick, Place };

// A change one player asks the host for. It comes from the other machine: every field is checked (see
// Match/SkirmishRequests.h). Declared here because the command and battle components send it.
USTRUCT()
struct FSkirmishRequest
{
    GENERATED_BODY()

    UPROPERTY() uint8 Kind = 0;                 // ESkirmishRequest
    UPROPERTY() int32 Group = INDEX_NONE;       // of the sender's own side
    UPROPERTY() uint8 Order = 0;                // EGroupOrder
    UPROPERTY() FVector Goal = FVector::ZeroVector;     // Place: where the anchor goes
    UPROPERTY() bool bHasYaw = false;
    UPROPERTY() float Yaw = 0.f;
    UPROPERTY() int32 Leader = INDEX_NONE;
    UPROPERTY() TObjectPtr<ASkirmishCharacter> Target;
    UPROPERTY() int32 EnemyGroup = INDEX_NONE;  // Pick; INDEX_NONE clears
    UPROPERTY() bool bOn = false;               // HoldFire
};
