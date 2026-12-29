#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishNearbyRulesComponent.generated.h"

class USkirmishRosterComponent;

// Which nearby special rules help each Group: those of the other living Groups of its side that are close enough.
// Only the host decides; the figures carry it to a guest.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishNearbyRulesComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    void SetSides(USkirmishRosterComponent* First, USkirmishRosterComponent* Second);
    // Call once a frame: refreshes four times a second.
    void Advance(float DeltaSeconds);
    void Refresh();

private:
    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> Sides[2];
    float Wait = 0.f;
};
