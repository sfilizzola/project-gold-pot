#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishAlertComponent.generated.h"

struct FSkirmishBlowReport;

enum class ESkirmishAlert : uint8 { UnderAttack, Flanked, AttackedBehind, Lost, EnemyDestroyed, Sighted };

struct FSkirmishAlertEntry
{
    ESkirmishAlert Kind = ESkirmishAlert::Sighted;
    FString Text;
    FVector At = FVector::ZeroVector;
    double Time = 0.0;   // world seconds
};

// The things worth telling a player who is looking elsewhere. It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishAlertComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    static constexpr int32 MaxAlerts = 3;
    static constexpr double AlertSeconds = 8.0;

    // Newest first.
    TArray<FSkirmishAlertEntry> GetAlerts() const;
    void NoteBlow(const FSkirmishBlowReport& Blow);
    void NoteWiped(int32 Side, int32 Group);
    // Once a frame: notices enemy Groups seen for the first time.
    void Advance();
    // Turns the view towards the newest alert.
    void LookAtLatest();
    void Reset();

private:
    void Add(ESkirmishAlert Kind, const FString& Text, const FVector& At);

    TArray<FSkirmishAlertEntry> Entries;
    TMap<int32, double> LastStruck;    // your Group -> when a blow last landed on it
    TMap<int32, double> LastFlanked;   // your Group -> when you were last told
    TSet<int32> Announced;             // enemy Groups already sighted
};
