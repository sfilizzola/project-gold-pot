#include "Combat/SkirmishForecast.h"

FSkirmishForecast SkirmishForecastFight(const FArmyStats& Mine, int32 MyHealth, const FSkirmishBlowContext& MyBlow,
    const FArmyStats& Theirs, int32 TheirHealth, const FSkirmishBlowContext& TheirBlow, const FArmyCombatRules& Rules)
{
    FSkirmishForecast Forecast;
    Forecast.Deal = SkirmishBlowDamage(Mine, Theirs, MyBlow, Rules);
    Forecast.Take = SkirmishBlowDamage(Theirs, Mine, TheirBlow, Rules);

    // Blows until the other side falls; MAX_int32 means never.
    const auto Needed = [](int32 Health, int32 Damage) { return Health <= 0 ? 0 : Damage > 0 ? FMath::DivideAndRoundUp(Health, Damage) : MAX_int32; };
    const int32 ToKill = MyHealth > 0 ? Needed(TheirHealth, Forecast.Deal) : MAX_int32;
    const int32 ToFall = Needed(MyHealth, Forecast.Take);
    if (ToKill == MAX_int32 && ToFall == MAX_int32) { return Forecast; }
    if (ToKill == ToFall)
    {
        Forecast.Result = ESkirmishForecast::BothFall;
        return Forecast;
    }

    const bool bWin = ToKill < ToFall;
    Forecast.Result = bWin ? ESkirmishForecast::Win : ESkirmishForecast::Lose;
    const int64 Left = bWin ? MyHealth - int64(ToKill) * Forecast.Take : TheirHealth - int64(ToFall) * Forecast.Deal;
    Forecast.bBarely = Left * 4 < SkirmishMaxHealth(bWin ? Mine : Theirs, Rules);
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
