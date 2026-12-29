#include "Combat/SkirmishCombat.h"

ESkirmishSide SkirmishSideOf(const FVector2D& TargetFacing, const FVector2D& TargetToAttacker)
{
    const FVector2D Facing = TargetFacing.GetSafeNormal();
    const FVector2D To = TargetToAttacker.GetSafeNormal();
    if (Facing.IsZero() || To.IsZero()) { return ESkirmishSide::Front; }
    // cos 45 degrees; the tolerance keeps exactly 45 in front and exactly 135 at the side.
    constexpr double Edge = UE_DOUBLE_HALF_SQRT_2;
    const double Cos = FVector2D::DotProduct(Facing, To);
    if (Cos >= Edge - UE_KINDA_SMALL_NUMBER) { return ESkirmishSide::Front; }
    return Cos < -Edge - UE_KINDA_SMALL_NUMBER ? ESkirmishSide::Behind : ESkirmishSide::Side;
}

FSkirmishBonus SkirmishBonusFor(const FArmyRules& Rules, const FArmyWho& Attacker, const FArmyWho& Target, bool bContact)
{
    const EArmyRuleAttack Attack = bContact ? EArmyRuleAttack::Melee : EArmyRuleAttack::Shooting;
    return { ArmyRuleTotal(Rules, Attacker, EArmyRuleEffect::DamageDealt, Target.Role, Attack),
        ArmyRuleTotal(Rules, Target, EArmyRuleEffect::DamageTaken, Attacker.Role, Attack) };
}

int32 SkirmishBlowDamage(const FArmyStats& Attacker, const FArmyStats& Target,
    const FSkirmishBlowContext& Context, const FArmyCombatRules& Rules, FSkirmishBonus Bonus)
{
    const bool bCanShoot = Attacker.Range > 0 && Context.bInRange && !Context.bShotBlocked;
    const int32 Rating = Context.bContact ? Attacker.Melee : (bCanShoot ? Attacker.Ranged : 0);
    if (Rating <= 0) { return 0; }

    const int32 Side = Context.Side == ESkirmishSide::Side ? Rules.SidePercent
        : Context.Side == ESkirmishSide::Behind ? Rules.RearPercent : 0;
    const int32 Height = Context.bHigherGround ? Rules.HigherGroundPercent : 0;
    const int32 Trees = !Context.bContact && Context.bTargetInTrees ? Rules.TreeCoverPercent : 0;

    // Integers only, so every machine gets the same result; rounded half up once.
    const int64 Num = int64(Rating) * Rules.DamagePerPoint
        * (100 - Target.Defense * Rules.DefensePercentPerPoint) * (100 + Side) * (100 + Height) * (100 - Trees)
        * (100 + Bonus.Dealt) * (100 + Bonus.Taken);
    constexpr int64 Den = 100LL * 100 * 100 * 100 * 100 * 100;
    return static_cast<int32>(FMath::Max<int64>(1, (Num + Den / 2) / Den));
}

void SkirmishResolveBlows(TArray<FSkirmishFighter>& Fighters, TConstArrayView<FSkirmishBlow> Blows, const FArmyCombatRules& Rules)
{
    TArray<int64> Taken;
    Taken.SetNumZeroed(Fighters.Num());
    TArray<bool> bStruck;
    bStruck.SetNumZeroed(Fighters.Num());

    for (const FSkirmishBlow& Blow : Blows)
    {
        if (!Fighters.IsValidIndex(Blow.Attacker) || !Fighters.IsValidIndex(Blow.Target) || Blow.Attacker == Blow.Target) { continue; }
        const FSkirmishFighter& Attacker = Fighters[Blow.Attacker];
        const FSkirmishFighter& Target = Fighters[Blow.Target];
        if (bStruck[Blow.Attacker] || Attacker.Health <= 0 || Target.Health <= 0) { continue; }

        const int32 Damage = SkirmishBlowDamage(Attacker.Stats, Target.Stats, Blow.Context, Rules, Blow.Bonus);
        if (Damage <= 0) { continue; }
        bStruck[Blow.Attacker] = true;
        Taken[Blow.Target] += Damage;
    }

    for (int32 i = 0; i < Fighters.Num(); ++i)
    {
        Fighters[i].Health = static_cast<int32>(FMath::Max<int64>(0, Fighters[i].Health - Taken[i]));
    }
}
