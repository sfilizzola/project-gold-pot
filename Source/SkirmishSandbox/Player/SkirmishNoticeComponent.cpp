#include "Player/SkirmishNoticeComponent.h"
#include "Engine/World.h"
#include "Match/SkirmishMatchComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishSelectionComponent.h"

namespace { constexpr double NoticeSeconds = 2.5; }

USkirmishSelectionComponent& USkirmishNoticeComponent::Selection() const { return *GetOwner()->FindComponentByClass<USkirmishSelectionComponent>(); }

void USkirmishNoticeComponent::OnScoutSighting(int32 Group)
{
    Notify(*FString::Printf(TEXT("Group %s: enemy sighted"), *Selection().GroupLabel(Group)));
}

void USkirmishNoticeComponent::NoteEnemySighted(int32 Spotter)
{
    // The Commander has no number to be called by.
    if (Selection().NumberForGroup(Spotter) > 0) { OnScoutSighting(Spotter); }
    else { Notify(TEXT("Enemy sighted")); }
}

void USkirmishNoticeComponent::NotifySelectFirst()
{
    Notify(*GetOwner()->FindComponentByClass<USkirmishGamepadComponent>()->SelectHint());
    bAsksToSelect = true;
}

void USkirmishNoticeComponent::Notify(const TCHAR* Text)
{
    Notice = Text;
    bAsksToSelect = false;
    Until = GetWorld() ? GetWorld()->GetTimeSeconds() + NoticeSeconds : 0.0;
}

void USkirmishNoticeComponent::NotifyReleased(const TArray<int32>& Held)
{
    const TArray<int32> Released = Held.FilterByPredicate([this](int32 Group) { return !USkirmishMatchComponent::Find(GetWorld())->GetCommands()->IsHoldingFire(Group); });
    if (Released.Num() > 0) { Notify(*(Selection().GroupLabels(Released) + TEXT(": attacking, hold fire off"))); }
}

FString USkirmishNoticeComponent::GetNotice() const
{
    if (const USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld()))
    {
        if (Versus->IsAway())
        {
            const int32 Left = FMath::Max(0, FMath::CeilToInt(Versus->GetAwayUntil() - GetWorld()->GetRealTimeSeconds()));
            return FString::Printf(TEXT("Connection lost — waiting for the other player... (%d s)"), Left);
        }
        if (Versus->GetResumeIn() > 0)
        {
            return FString::Printf(TEXT("Resuming in %d"), Versus->GetResumeIn());
        }
    }
    return GetWorld() && GetWorld()->GetTimeSeconds() < Until ? Notice : FString();
}
