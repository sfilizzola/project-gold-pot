#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SkirmishSteam.generated.h"

struct FSkirmishSteamRelayWatch;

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

    // Tests only: overrides IsAvailable() without touching Steam.
    TOptional<bool> Pretend;

private:
    bool HasLiveSteam() const;

    TSharedPtr<FSkirmishSteamRelayWatch> RelayWatch;
};
