#include "Combat/SkirmishNearbyRulesComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishFieldQueries.h"

namespace
{
    constexpr float HelpSeconds = 0.25f;

    double GroupGapCm(TConstArrayView<ASkirmishCharacter*> A, TConstArrayView<ASkirmishCharacter*> B)
    {
        double Gap = TNumericLimits<double>::Max();
        for (const ASkirmishCharacter* One : A)
        {
            for (const ASkirmishCharacter* Other : B) { Gap = FMath::Min(Gap, SkirmishGapCm(*One, *Other)); }
        }
        return Gap;
    }
}

void USkirmishNearbyRulesComponent::SetSides(USkirmishRosterComponent* First, USkirmishRosterComponent* Second)
{
    Sides[0] = First;
    Sides[1] = Second;
    Refresh();
}

void USkirmishNearbyRulesComponent::Advance(float DeltaSeconds)
{
    Wait -= DeltaSeconds;
    if (Wait <= 0.f) { Refresh(); }
}

void USkirmishNearbyRulesComponent::Refresh()
{
    Wait = HelpSeconds;
    if (!GetOwner()->HasAuthority()) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    for (const USkirmishRosterComponent* Side : Sides)
    {
        if (!Side) { continue; }
        TArray<TArray<ASkirmishCharacter*>> Groups;
        for (int32 Group = 0; Group < Side->GetGroupCount(); ++Group) { Groups.Add(Side->GetMembers(Group)); }
        TArray<uint64> Help;
        Help.SetNumZeroed(Groups.Num());
        for (int32 Owner = 0; Owner < Groups.Num(); ++Owner)
        {
            // Without a nearby rule of its own there is no gap to measure.
            if (Groups[Owner].Num() == 0 || ArmyHelpFrom(Rules, Groups[Owner][0]->GetWho(), 0.0) == 0) { continue; }
            for (int32 Friend = 0; Friend < Groups.Num(); ++Friend)
            {
                if (Friend == Owner || Groups[Friend].Num() == 0) { continue; }
                Help[Friend] |= ArmyHelpFrom(Rules, Groups[Owner][0]->GetWho(), GroupGapCm(Groups[Owner], Groups[Friend]));
            }
        }
        for (int32 Group = 0; Group < Groups.Num(); ++Group)
        {
            for (ASkirmishCharacter* Member : Groups[Group]) { Member->SetHelp(Help[Group]); }
        }
    }
}
