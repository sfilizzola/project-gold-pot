#include "Army/ArmyRulesSettings.h"

UArmyRulesSettings::UArmyRulesSettings()
{
    CategoryName = TEXT("Game");
    SectionName = TEXT("Army Rules");
}

const FArmyRules& UArmyRulesSettings::GetRules()
{
    return GetDefault<UArmyRulesSettings>()->Rules;
}

#if WITH_EDITOR
void UArmyRulesSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    TArray<FString> Problems;
    if (!Rules.Validate(&Problems))
    {
        for (const FString& Problem : Problems) { UE_LOG(LogTemp, Warning, TEXT("Army Rules: %s"), *Problem); }
    }
}
#endif
