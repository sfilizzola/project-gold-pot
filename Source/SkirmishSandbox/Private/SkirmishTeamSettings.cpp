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
