#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SkirmishNetwork.generated.h"

// This machine's addresses on its networks (IPv4), for another player to type. Empty without a network.
SKIRMISHSANDBOX_API TArray<FString> SkirmishLocalAddresses();
// The address last joined, kept from one run of the game to the next.
SKIRMISHSANDBOX_API FString SkirmishLastAddress();
SKIRMISHSANDBOX_API void SkirmishKeepAddress(const FString& Address);
// An address or a name with a dot in it, and perhaps a port. The engine takes anything else for a map to open.
SKIRMISHSANDBOX_API bool SkirmishIsAddress(const FString& Text);
SKIRMISHSANDBOX_API FString SkirmishUnreachableText();
SKIRMISHSANDBOX_API FString SkirmishCutOffText();
// The match a dropped guest may return to, kept for 60 s across a crash or disconnect.
SKIRMISHSANDBOX_API void SkirmishKeepRejoin(const FString& Url, double SavedUnix);
SKIRMISHSANDBOX_API FString SkirmishRejoinUrl(double NowUnix);
SKIRMISHSANDBOX_API void SkirmishForgetRejoin();

// Why a two-player match ended or never began, kept until a screen says it, and whether this machine is on its way to a
// host: the engine loads the main map again after either.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishFarewell : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    static USkirmishFarewell* Find(const UObject& Context);
    // The first reason stands: a connection lost after a kick says nothing new.
    static void Tell(const UObject& Context, const FString& Why);
    // The reason, once; empty for none.
    static FString Take(const UObject& Context);

    bool bJoining = false;
    bool bRejoining = false;

private:
    FString Text;
};
