#include "Combat/SkirmishForecast.h"

FSkirmishForecast SkirmishForecastFight(const FSkirmishForecastSide& Mine, const FSkirmishForecastSide& Theirs,
    const FArmyCombatRules& Rules)
{
    FSkirmishForecast Forecast;
    Forecast.Deal = SkirmishBlowDamage(Mine.Stats, Theirs.Stats, Mine.Blow, Rules, Mine.Bonus);
    Forecast.Take = SkirmishBlowDamage(Theirs.Stats, Mine.Stats, Theirs.Blow, Rules, Theirs.Bonus);

    // Blows until the other side falls; MAX_int32 means never.
    const auto Needed = [](int32 Health, int32 Damage) { return Health <= 0 ? 0 : Damage > 0 ? FMath::DivideAndRoundUp(Health, Damage) : MAX_int32; };
    const int32 ToKill = Mine.Health > 0 ? Needed(Theirs.Health, Forecast.Deal) : MAX_int32;
    const int32 ToFall = Needed(Mine.Health, Forecast.Take);
    if (ToKill == MAX_int32 && ToFall == MAX_int32) { return Forecast; }
    if (ToKill == ToFall)
    {
        Forecast.Result = ESkirmishForecast::BothFall;
        return Forecast;
    }

    const bool bWin = ToKill < ToFall;
    Forecast.Result = bWin ? ESkirmishForecast::Win : ESkirmishForecast::Lose;
    const int64 Left = bWin ? Mine.Health - int64(ToKill) * Forecast.Take : Theirs.Health - int64(ToFall) * Forecast.Deal;
    Forecast.bBarely = Left * 4 < SkirmishMaxHealth((bWin ? Mine : Theirs).Stats, Rules);
    return Forecast;
}

int32 SkirmishBaseDamage(const FArmyStats& Attacker, bool bContact, const FArmyCombatRules& Rules)
{
    FSkirmishBlowContext Context;
    Context.bContact = bContact;
    Context.bInRange = !bContact;
    FArmyStats Target;
    Target.Defense = 0;
    return SkirmishBlowDamage(Attacker, Target, Context, Rules);
}
