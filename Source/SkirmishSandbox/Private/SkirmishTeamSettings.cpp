#include "SkirmishTeamSettings.h"

USkirmishTeamSettings::USkirmishTeamSettings()
{
    CategoryName = TEXT("Game");
    SectionName = TEXT("Skirmish Team Rules");
}

const FSkirmishRules& USkirmishTeamSettings::GetRules()
{
    return GetDefault<USkirmishTeamSettings>()->Rules;
}

#if WITH_EDITOR
void USkirmishTeamSettings::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
    Super::PostEditChangeProperty(PropertyChangedEvent);
    TArray<FString> Problems;
    if (!Rules.Validate(&Problems))
    {
        for (const FString& Problem : Problems) { UE_LOG(LogTemp, Warning, TEXT("Skirmish Team Rules: %s"), *Problem); }
    }
}
#endif
