#include "UI/SkirmishBuilderDetails.h"
#include "Combat/SkirmishForecast.h"

FSkirmishUnitFacts UnitFacts(const FArmyUnitType& Unit, const FArmyRules& Rules)
{
    const FArmyStats& Stats = Unit.Stats;
    FSkirmishUnitFacts Facts;
    Facts.Id = Unit.Id;
    Facts.Name = Unit.Name;
    Facts.Role = Unit.Role;
    Facts.Cost = Unit.Cost;
    Facts.Health = SkirmishMaxHealth(Stats, Rules.Combat);
    Facts.DefensePercent = Stats.Defense * Rules.Combat.DefensePercentPerPoint;
    Facts.Melee = SkirmishBaseDamage(Stats, true, Rules.Combat);
    Facts.Shot = SkirmishBaseDamage(Stats, false, Rules.Combat);
    Facts.RangeM = SkirmishRangeCm(Stats, Rules.Sight) / 100.0;
    Facts.SightM = SkirmishSpotCm(Stats, false, false, Rules.Sight) / 100.0;
    Facts.SpeedMs = ArmySpeedCm(Stats, Rules.Field) / 100.0;

    const FString Speed = FString::SanitizeFloat(Facts.SpeedMs, 0);
    if (Facts.DefensePercent >= 40)
    {
        Facts.Summary = FString::Printf(TEXT("Absorbs %d%% of incoming damage and moves at %s m/s."), Facts.DefensePercent, *Speed);
    }
    else if (Facts.Shot > 0 && Facts.RangeM > Facts.SightM)
    {
        Facts.Summary = FString::Printf(TEXT("Shoots %.0f m but sees %.0f m: a spotter helps."), Facts.RangeM, Facts.SightM);
    }
    else if (Facts.Shot > 0)
    {
        Facts.Summary = FString::Printf(TEXT("Shoots for %d at up to %.0f m."), Facts.Shot, Facts.RangeM);
    }
    else
    {
        Facts.Summary = FString::Printf(TEXT("Fights up close for %d a hit at %s m/s."), Facts.Melee, *Speed);
    }
    return Facts;
}
