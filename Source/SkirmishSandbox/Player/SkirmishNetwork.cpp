#include "Player/SkirmishNetwork.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "IPAddress.h"
#include "Match/SkirmishVersusComponent.h"
#include "Misc/ConfigCacheIni.h"
#include "SocketSubsystem.h"

namespace
{
    const TCHAR* const AddressSection = TEXT("SkirmishSandbox.Network");
    const TCHAR* const AddressKey = TEXT("LastAddress");
    const TCHAR* const RejoinUrlKey = TEXT("RejoinUrl");
    const TCHAR* const RejoinAtKey = TEXT("RejoinAt");
    constexpr double RejoinWindowSeconds = 60.0;
}

TArray<FString> SkirmishLocalAddresses()
{
    TArray<FString> Out;
    TArray<TSharedPtr<FInternetAddr>> Found;
    ISocketSubsystem* Sockets = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!Sockets || !Sockets->GetLocalAdapterAddresses(Found)) { return Out; }
    for (const TSharedPtr<FInternetAddr>& Address : Found)
    {
        if (!Address || Address->GetProtocolType() != FNetworkProtocolTypes::IPv4) { continue; }
        const FString Text = Address->ToString(false);
        // This machine itself, and what an adapter without a network gives itself.
        if (!Text.StartsWith(TEXT("127.")) && !Text.StartsWith(TEXT("169.254.")) && Text != TEXT("0.0.0.0")) { Out.AddUnique(Text); }
    }
    return Out;
}

FString SkirmishLastAddress()
{
    FString Address;
    GConfig->GetString(AddressSection, AddressKey, Address, GGameUserSettingsIni);
    return Address;
}

void SkirmishKeepAddress(const FString& Address)
{
    GConfig->SetString(AddressSection, AddressKey, *Address, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

bool SkirmishIsAddress(const FString& Text)
{
    for (const TCHAR Each : Text)
    {
        if (!FChar::IsAlnum(Each) && Each != TEXT('.') && Each != TEXT(':') && Each != TEXT('-')) { return false; }
    }
    return Text.Contains(TEXT("."));
}

FString SkirmishUnreachableText() { return TEXT("Could not reach the host."); }
FString SkirmishCutOffText() { return TEXT("Connection to the host was lost."); }

void SkirmishKeepRejoin(const FString& Url, double SavedUnix)
{
    GConfig->SetString(AddressSection, RejoinUrlKey, *Url, GGameUserSettingsIni);
    GConfig->SetDouble(AddressSection, RejoinAtKey, SavedUnix, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

FString SkirmishRejoinUrl(double NowUnix)
{
    FString Url;
    double Saved = 0.0;
    if (!GConfig->GetString(AddressSection, RejoinUrlKey, Url, GGameUserSettingsIni) || Url.IsEmpty()) { return FString(); }
    if (!GConfig->GetDouble(AddressSection, RejoinAtKey, Saved, GGameUserSettingsIni)) { return FString(); }
    const double Age = NowUnix - Saved;
    return Age >= 0.0 && Age < RejoinWindowSeconds ? Url : FString();
}

void SkirmishForgetRejoin()
{
    GConfig->SetString(AddressSection, RejoinUrlKey, TEXT(""), GGameUserSettingsIni);
    GConfig->SetDouble(AddressSection, RejoinAtKey, 0.0, GGameUserSettingsIni);
    GConfig->Flush(false, GGameUserSettingsIni);
}

void USkirmishFarewell::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    if (!GEngine) { return; }
    GEngine->OnNetworkFailure().AddWeakLambda(this, [this](UWorld* World, UNetDriver*, ENetworkFailure::Type Type, const FString& Error)
    {
        // Before joining there is no World yet. Only the host's own words are worth showing; the engine's are not the game's.
        if (!World)
        {
            if (Type == ENetworkFailure::OutdatedClient || Type == ENetworkFailure::OutdatedServer) { Tell(*this, TEXT("The host has another version of the game.")); }
            else if (Type == ENetworkFailure::PendingConnectionFailure)
            {
                const bool bKnown = Error == SkirmishTurnedAwayText() || Error == TEXT("That match is no longer there.");
                Tell(*this, bKnown ? Error : SkirmishUnreachableText());
            }
            return;
        }
        const USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(World);
        if (Versus && World == GetGameInstance()->GetWorld() && World->GetNetMode() == NM_Client)
        {
            const ESkirmishPhase Phase = Versus->GetPhase();
            if (Phase == ESkirmishPhase::Arranging || Phase == ESkirmishPhase::Fighting) { Tell(*this, SkirmishCutOffText()); }
            else
            {
                SkirmishForgetRejoin();
                Tell(*this, SkirmishLeftText(Phase));
            }
        }
    });
}

void USkirmishFarewell::Deinitialize()
{
    if (GEngine) { GEngine->OnNetworkFailure().RemoveAll(this); }
    Super::Deinitialize();
}

USkirmishFarewell* USkirmishFarewell::Find(const UObject& Context)
{
    const UWorld* World = Context.GetWorld();
    return World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<USkirmishFarewell>() : nullptr;
}

void USkirmishFarewell::Tell(const UObject& Context, const FString& Why)
{
    USkirmishFarewell* Self = Find(Context);
    if (Self && Self->Text.IsEmpty()) { Self->Text = Why; }
}

FString USkirmishFarewell::Take(const UObject& Context)
{
    USkirmishFarewell* Self = Find(Context);
    return Self ? MoveTemp(Self->Text) : FString();
}
