#include "Player/SkirmishAlertComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Sight/SkirmishSightComponent.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"

namespace
{
    USkirmishMatchComponent& MatchOf(const UActorComponent& Self) { return *USkirmishMatchComponent::Find(Self.GetWorld()); }
}

TArray<FSkirmishAlertEntry> USkirmishAlertComponent::GetAlerts() const
{
    const double Now = GetWorld()->GetTimeSeconds();
    return Entries.FilterByPredicate([Now](const FSkirmishAlertEntry& Entry) { return Now - Entry.Time < AlertSeconds; });
}

void USkirmishAlertComponent::Add(ESkirmishAlert Kind, const FString& Text, const FVector& At)
{
    Entries.Insert({ Kind, Text, At, GetWorld()->GetTimeSeconds() }, 0);
    if (Entries.Num() > MaxAlerts) { Entries.SetNum(MaxAlerts); }
}

void USkirmishAlertComponent::NoteBlow(const FSkirmishBlowReport& Blow)
{
    if (Blow.AttackerSide == MatchOf(*this).GetLocalSide()) { return; }
    const int32 Group = Blow.TargetGroup;
    const USkirmishRosterComponent& Roster = *MatchOf(*this).GetCommands()->GetRoster();
    const ASkirmishCharacter* Anchor = Roster.GetAnchor(Group);
    const USkirmishSelectionComponent& Selection = *GetOwner()->FindComponentByClass<USkirmishSelectionComponent>();
    if (!Anchor) { return; }

    const double Now = GetWorld()->GetTimeSeconds();
    const double* Struck = LastStruck.Find(Group);
    const bool bNewFight = !Struck || Now - *Struck >= AlertSeconds;
    LastStruck.Add(Group, Now);
    const int32 Number = Selection.NumberForGroup(Group);
    const FString Who = Number > 0 ? FString::Printf(TEXT("%d %s"), Number, *Anchor->GetUnit().Name) : Anchor->GetUnit().Name;

    if (Blow.Context.Side != ESkirmishSide::Front)
    {
        const double* Told = LastFlanked.Find(Group);
        if (Told && Now - *Told < AlertSeconds) { return; }
        LastFlanked.Add(Group, Now);
        // Says more than the "under attack" a blow of the same moment may have raised.
        Entries.RemoveAll([&](const FSkirmishAlertEntry& Entry) { return Entry.Kind == ESkirmishAlert::UnderAttack && Entry.Time == Now && Entry.Text.StartsWith(Who + TEXT(":")); });
        const bool bBehind = Blow.Context.Side == ESkirmishSide::Behind;
        Add(bBehind ? ESkirmishAlert::AttackedBehind : ESkirmishAlert::Flanked, Who + (bBehind ? TEXT(": attacked from behind") : TEXT(": flanked")), Anchor->GetActorLocation());
    }
    else if (bNewFight && (Group != Selection.GetActiveGroup() || Selection.IsControlReleased()))
    {
        Add(ESkirmishAlert::UnderAttack, Who + TEXT(": under attack"), Anchor->GetActorLocation());
    }
}

void USkirmishAlertComponent::NoteWiped(int32 Side, int32 Group)
{
    const UGroupCommandComponent* Commands = MatchOf(*this).GetSideCommands(Side);
    const USkirmishRosterComponent& Roster = *Commands->GetRoster();
    const ASkirmishCharacter* Anchor = Roster.GetAnchor(Group);
    const FArmyUnitType* Unit = Roster.GetUnit(Group);
    if (!Unit) { return; }
    const FVector At = Anchor ? Anchor->GetActorLocation() : FVector::ZeroVector;
    if (Side != MatchOf(*this).GetLocalSide())
    {
        // A guest has no name for one it never saw.
        Add(ESkirmishAlert::EnemyDestroyed, (Unit->Name.IsEmpty() ? FString(TEXT("Enemy group")) : Unit->Name) + TEXT(" destroyed"), At);
        return;
    }
    const int32 Number = GetOwner()->FindComponentByClass<USkirmishSelectionComponent>()->NumberForGroup(Group);
    Add(ESkirmishAlert::Lost, (Number > 0 ? FString::Printf(TEXT("%d %s"), Number, *Unit->Name) : Unit->Name) + TEXT(" wiped out"), At);
}

void USkirmishAlertComponent::Advance()
{
    const USkirmishMatchComponent& Match = MatchOf(*this);
    const UGroupCommandComponent* Enemy = Match.GetEnemyCommands();
    // With everyone shown there is nothing to report.
    if (Match.GetSight()->bRevealAll) { return; }
    for (int32 Group = 0; Enemy && Group < Enemy->GetRoster()->GetGroupCount(); ++Group)
    {
        const ASkirmishCharacter* Anchor = Enemy->GetRoster()->GetAnchor(Group);
        if (!Anchor || Announced.Contains(Group) || !Match.GetSight()->HasEverSeen(Group)) { continue; }
        // Seen once and gone again: saying it now would point at where it hides.
        if (!Enemy->GetRoster()->GetMembers(Group).ContainsByPredicate([](const ASkirmishCharacter* Member) { return Member->IsSeen(); })) { continue; }
        Announced.Add(Group);
        Add(ESkirmishAlert::Sighted, Anchor->GetUnit().Name + TEXT(" sighted"), Anchor->GetActorLocation());
    }
}

void USkirmishAlertComponent::LookAtLatest()
{
    APlayerController* Controller = Cast<APlayerController>(GetOwner());
    const TArray<FSkirmishAlertEntry> Alerts = GetAlerts();
    if (!Controller || Alerts.Num() == 0) { return; }
    if (USkirmishViewComponent* View = Controller->FindComponentByClass<USkirmishViewComponent>()) { View->StopRecentering(); }
    // From the Group the camera follows.
    const USkirmishSelectionComponent& Selection = *Controller->FindComponentByClass<USkirmishSelectionComponent>();
    const ASkirmishCharacter* Followed = Selection.GetGroupAnchor(Selection.GetActiveGroup());
    FVector From;
    FRotator Unused;
    if (Followed) { From = Followed->GetActorLocation(); }
    else { Controller->GetPlayerViewPoint(From, Unused); }
    const FVector Way = Alerts[0].At - From;
    if (Way.Size2D() < 1.0) { return; }
    FRotator Control = Controller->GetControlRotation();
    Control.Yaw = Way.Rotation().Yaw;
    Controller->SetControlRotation(Control);
}

void USkirmishAlertComponent::Reset()
{
    Entries.Reset();
    LastStruck.Reset();
    LastFlanked.Reset();
    Announced.Reset();
}
