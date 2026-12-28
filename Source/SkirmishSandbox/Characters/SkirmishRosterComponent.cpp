#include "Characters/SkirmishRosterComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SkirmishCharacter.h"
#include "Engine/World.h"

void USkirmishRosterComponent::SetCharacters(const TArray<ASkirmishCharacter*>& InCharacters)
{
    Characters.Reset();
    Groups.Reset();
    for (ASkirmishCharacter* Character : InCharacters)
    {
        if (!IsValid(Character)) { continue; }
        Characters.Add(Character);
        if (GroupIndexOf(Character) == INDEX_NONE) { Groups.AddDefaulted_GetRef().Id = Character->GetGroupId(); }
    }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        const TArray<ASkirmishCharacter*> Members = GetMembers(Group);
        Groups[Group].Unit = Members[0]->GetUnit();
        Groups[Group].Figures = Members.Num();
        Groups[Group].MaxHealth = SkirmishMaxHealth(Groups[Group].Unit.Stats, Rules.Combat);
        Groups[Group].Health = Groups[Group].MaxHealth;
        for (ASkirmishCharacter* Member : Members) { Member->GroupHealth = Member->GroupMaxHealth = Groups[Group].MaxHealth; }
    }
}

void USkirmishRosterComponent::SetReached(int32 Group, bool bReached)
{
    if (!Groups.IsValidIndex(Group) || Groups[Group].bReached == bReached) { return; }
    Groups[Group].bReached = bReached;
    OnReached.Broadcast(Group);
}

int32 USkirmishRosterComponent::GetCommanderGroup() const
{
    for (const ASkirmishCharacter* Character : Characters)
    {
        if (IsValid(Character) && Character->IsCommander()) { return GroupIndexOf(Character); }
    }
    return INDEX_NONE;
}

void USkirmishRosterComponent::DamageGroup(int32 Group, int32 Damage)
{
    if (!Groups.IsValidIndex(Group) || Damage <= 0 || Groups[Group].Health <= 0) { return; }
    FSkirmishRosterGroup& State = Groups[Group];
    State.Health = FMath::Max(0, State.Health - Damage);
    State.HurtAt = GetWorld()->GetTimeSeconds();
    if (State.Health == 0) { OnWiped.Broadcast(Group); }
    TArray<ASkirmishCharacter*> Members = GetMembers(Group);
    if (Members.Num() == 0) { return; }
    for (ASkirmishCharacter* Member : Members) { Member->GroupHealth = State.Health; }
    const int32 Standing = State.Health > 0 ? FMath::DivideAndRoundUp(State.Health * State.Figures, State.MaxHealth) : 0;
    // The one the player leads, else the anchor, outlasts the others.
    ASkirmishCharacter* const* Led = Members.FindByPredicate([](const ASkirmishCharacter* Member) { return Member->IsPlayerControlled(); });
    const ASkirmishCharacter* Last = Led ? *Led : Members[0];
    int32 Left = Members.Num();
    for (int32 i = Members.Num() - 1; i >= 0 && Left > Standing; --i)
    {
        if (Standing > 0 && Members[i] == Last) { continue; }
        Members[i]->Fall();
        --Left;
    }
}

int32 USkirmishRosterComponent::GroupIndexOf(const ASkirmishCharacter* Character) const
{
    return IsValid(Character) ? Groups.IndexOfByPredicate([Character](const FSkirmishRosterGroup& State) { return State.Id == Character->GetGroupId(); }) : INDEX_NONE;
}

TArray<ASkirmishCharacter*> USkirmishRosterComponent::GetMembers(int32 Group) const
{
    TArray<ASkirmishCharacter*> Members;
    if (!Groups.IsValidIndex(Group)) { return Members; }
    for (ASkirmishCharacter* Character : Characters)
    {
        if (IsValid(Character) && Character->GetGroupId() == Groups[Group].Id) { Members.Add(Character); }
    }
    return Members;
}

ASkirmishCharacter* USkirmishRosterComponent::GetAnchor(int32 Group) const
{
    const TArray<ASkirmishCharacter*> Members = GetMembers(Group);
    return Members.Num() > 0 ? Members[0] : nullptr;
}

double USkirmishRosterComponent::GetSecondsSinceHurt(int32 Group) const
{
    return Groups.IsValidIndex(Group) && Groups[Group].HurtAt.IsSet() ? GetWorld()->GetTimeSeconds() - Groups[Group].HurtAt.GetValue() : TNumericLimits<double>::Max();
}
