#include "Army/ArmySpecialRules.h"

namespace
{
    // The rule enums are the game's own with "Any" put first.
    template <typename TRule, typename TGame>
    bool Matches(TRule Rule, TGame Value) { return Rule == TRule::Any || static_cast<int32>(Rule) == static_cast<int32>(Value) + 1; }

    bool Fits(const FArmySpecialRule& Rule, const FArmyWho& Who)
    {
        return Matches(Rule.Army, Who.Army) && Matches(Rule.Role, Who.Role) && (Rule.Unit.IsNone() || Rule.Unit == Who.Unit);
    }

    bool Counts(const FArmyRules& Rules, int32 Row, const FArmyWho& Who)
    {
        const FArmySpecialRule& Rule = Rules.SpecialRules[Row];
        if (Rule.NearbyMetres <= 0) { return Fits(Rule, Who); }
        return Row < ArmyMaxSpecialRules && (Who.Help >> Row & 1) != 0;
    }

    // Validation only warns, so a table may be short or empty here.
    template <typename T>
    T Rated(const TArray<T>& Table, int32 Rating, T IfEmpty)
    {
        return Table.Num() > 0 ? Table[FMath::Clamp(Rating, 1, Table.Num()) - 1] : IfEmpty;
    }
}

int32 ArmyRuleTotal(const FArmyRules& Rules, const FArmyWho& Who, EArmyRuleEffect Effect, EArmyRole Against, EArmyRuleAttack Attack)
{
    const bool bDamage = ArmyIsDamage(Effect);
    int64 Total = 0;
    for (int32 Row = 0; Row < Rules.SpecialRules.Num(); ++Row)
    {
        const FArmySpecialRule& Rule = Rules.SpecialRules[Row];
        if (Rule.Effect != Effect || !Counts(Rules, Row, Who)) { continue; }
        if (bDamage && (!Matches(Rule.Against, Against) || (Rule.When != EArmyRuleAttack::Any && Rule.When != Attack))) { continue; }
        Total += Rule.Amount;
    }
    return static_cast<int32>(ArmyIsPercent(Effect) ? FMath::Clamp<int64>(Total, ArmyMinPercent, ArmyMaxPercent)
        : FMath::Clamp<int64>(Total, MIN_int32, MAX_int32));
}

bool ArmyIgnoresSlowGround(const FArmyRules& Rules, const FArmyWho& Who)
{
    for (int32 Row = 0; Row < Rules.SpecialRules.Num(); ++Row)
    {
        if (Rules.SpecialRules[Row].Effect == EArmyRuleEffect::IgnoresSlowGround && Counts(Rules, Row, Who)) { return true; }
    }
    return false;
}

uint64 ArmyHelpFrom(const FArmyRules& Rules, const FArmyWho& Owner, double GapCm)
{
    uint64 Help = 0;
    for (int32 Row = 0; Row < FMath::Min(Rules.SpecialRules.Num(), ArmyMaxSpecialRules); ++Row)
    {
        const FArmySpecialRule& Rule = Rules.SpecialRules[Row];
        if (Rule.NearbyMetres > 0 && GapCm <= Rule.NearbyMetres * 100.0 && Fits(Rule, Owner)) { Help |= uint64(1) << Row; }
    }
    return Help;
}

FArmyNumbers ArmyNumbersOf(const FArmyStats& Stats, const FArmyWho& Who, const FArmyRules& Rules)
{
    FArmyNumbers Numbers;
    const double Speed = Rated(Rules.Field.SpeedCm, Stats.Speed, 1) * (100.0 + ArmyRuleTotal(Rules, Who, EArmyRuleEffect::Speed)) / 100.0;
    Numbers.SpeedCm = FMath::Max(1, FMath::RoundToInt32(Speed));
    const auto Reach = [&](int32 Rating, int32 MetresPerPoint, EArmyRuleEffect Effect)
    {
        return FMath::Max(0.0, Rating * (MetresPerPoint * 100.0 + ArmyRuleTotal(Rules, Who, Effect)));
    };
    Numbers.RangeCm = Reach(Stats.Range, Rules.Sight.RangeMetresPerPoint, EArmyRuleEffect::RangePerPoint);
    Numbers.SightCm = Reach(Stats.Sight, Rules.Sight.SightMetresPerPoint, EArmyRuleEffect::SightPerPoint);
    const double Seconds = Rated(Rules.Combat.SecondsBetweenBlows, Stats.RateOfFire, 1.f) * 100.0 / (100.0 + ArmyRuleTotal(Rules, Who, EArmyRuleEffect::RateOfFire));
    Numbers.BlowSteps = FMath::Max(1, FMath::RoundToInt32(Seconds / ArmyStepSeconds));
    Numbers.bIgnoresSlow = ArmyIgnoresSlowGround(Rules, Who);
    return Numbers;
}
