#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishNoticeComponent.generated.h"

class USkirmishSelectionComponent;

// The short message about what just happened or could not be done. It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishNoticeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    void Notify(const TCHAR* Text);
    // Empty after a moment.
    FString GetNotice() const;
    // Nothing was selected for an order: says how to, until something is.
    void NotifySelectFirst();
    // Something was selected, which ends a notice that asked for that.
    void DismissSelectPrompt() { if (bAsksToSelect) { Until = 0.0; } }
    // Ends this message if it is the one showing: it is no longer true.
    void Dismiss(const TCHAR* Text) { if (Notice == Text) { Until = 0.0; } }
    // After an order to groups that held fire: names those it set free, if any.
    void NotifyReleased(const TArray<int32>& Held);
    // An enemy Group was seen for the first time, spotted by that Group of ours (INDEX_NONE if none spotted it).
    void NoteEnemySighted(int32 Spotter);
    void OnScoutSighting(int32 Group);

private:
    USkirmishSelectionComponent& Selection() const;

    FString Notice;
    double Until = 0.0;
    bool bAsksToSelect = false;
};
