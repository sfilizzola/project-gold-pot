#include "Combat/SkirmishForecast.h"

FSkirmishForecast SkirmishForecastFight(const FSkirmishForecastSide& Mine, const FSkirmishForecastSide& Theirs,
    const FArmyCombatRules& Rules)
{
    FSkirmishForecast Forecast;
    Forecast.Deal = SkirmishBlowDamage(Mine.Stats, Theirs.Stats, Mine.Blow, Rules, Mine.Bonus);
    Forecast.Take = SkirmishBlowDamage(Theirs.Stats, Mine.Stats, Theirs.Blow, Rules, Theirs.Bonus);

    // The step in which the other side falls, the first blows landing at 0. Before that it had fallen already.
    constexpr int64 Never = MAX_int64;
    const auto FallsAt = [](int32 Health, int32 Damage, int32 Steps)
    {
        return Health <= 0 ? int64(-1) : Damage > 0 ? int64(FMath::DivideAndRoundUp(Health, Damage) - 1) * Steps : Never;
    };
    const int64 ToKill = Mine.Health > 0 ? FallsAt(Theirs.Health, Forecast.Deal, Mine.BlowSteps) : Never;
    const int64 ToFall = FallsAt(Mine.Health, Forecast.Take, Theirs.BlowSteps);
    if (ToKill == Never && ToFall == Never) { return Forecast; }
    if (ToKill == ToFall)
    {
        Forecast.Result = ESkirmishForecast::BothFall;
        return Forecast;
    }

    const bool bWin = ToKill < ToFall;
    Forecast.Result = bWin ? ESkirmishForecast::Win : ESkirmishForecast::Lose;
    // A side strikes at 0 and after each of its waits, up to and in the step that ends it.
    const auto Blows = [](int64 End, int32 Steps) { return End < 0 ? 0 : End / Steps + 1; };
    const int64 Left = bWin ? Mine.Health - Blows(ToKill, Theirs.BlowSteps) * Forecast.Take : Theirs.Health - Blows(ToFall, Mine.BlowSteps) * Forecast.Deal;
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
