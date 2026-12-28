#include "Combat/ArmyCombat.h"

int32 ArmyMaxHealth(const FArmyStats& Stats, const FArmyCombatRules& Rules)
{
    return Stats.Health * Rules.HealthPerPoint;
}

EArmySide ArmySideOf(const FVector2D& TargetFacing, const FVector2D& TargetToAttacker)
{
    const FVector2D Facing = TargetFacing.GetSafeNormal();
    const FVector2D To = TargetToAttacker.GetSafeNormal();
    if (Facing.IsZero() || To.IsZero()) { return EArmySide::Front; }
    // cos 45 degrees; the tolerance keeps exactly 45 in front and exactly 135 at the side.
    constexpr double Edge = UE_DOUBLE_HALF_SQRT_2;
    const double Cos = FVector2D::DotProduct(Facing, To);
    if (Cos >= Edge - UE_KINDA_SMALL_NUMBER) { return EArmySide::Front; }
    return Cos < -Edge - UE_KINDA_SMALL_NUMBER ? EArmySide::Behind : EArmySide::Side;
}

int32 ArmyBlowDamage(const FArmyStats& Attacker, const FArmyStats& Target,
    const FArmyBlowContext& Context, const FArmyCombatRules& Rules)
{
    const bool bCanShoot = Attacker.Range > 0 && Context.bInRange && !Context.bShotBlocked;
    const int32 Rating = Context.bContact ? Attacker.Melee : (bCanShoot ? Attacker.Ranged : 0);
    if (Rating <= 0) { return 0; }

    const int32 Side = Context.Side == EArmySide::Side ? Rules.SidePercent
        : Context.Side == EArmySide::Behind ? Rules.RearPercent : 0;
    const int32 Height = Context.bHigherGround ? Rules.HigherGroundPercent : 0;
    const int32 Trees = !Context.bContact && Context.bTargetInTrees ? Rules.TreeCoverPercent : 0;

    // Integers only, so every machine gets the same result; rounded half up once.
    const int64 Num = int64(Rating) * Rules.DamagePerPoint
        * (100 - Target.Defense * Rules.DefensePercentPerPoint) * (100 + Side) * (100 + Height) * (100 - Trees);
    constexpr int64 Den = 100LL * 100 * 100 * 100;
    return static_cast<int32>(FMath::Max<int64>(1, (Num + Den / 2) / Den));
}

void ArmyResolveBlows(TArray<FArmyFighter>& Fighters, TConstArrayView<FArmyBlow> Blows, const FArmyCombatRules& Rules)
{
    TArray<int64> Taken;
    Taken.SetNumZeroed(Fighters.Num());
    TArray<bool> bStruck;
    bStruck.SetNumZeroed(Fighters.Num());

    for (const FArmyBlow& Blow : Blows)
    {
        if (!Fighters.IsValidIndex(Blow.Attacker) || !Fighters.IsValidIndex(Blow.Target) || Blow.Attacker == Blow.Target) { continue; }
        const FArmyFighter& Attacker = Fighters[Blow.Attacker];
        const FArmyFighter& Target = Fighters[Blow.Target];
        if (bStruck[Blow.Attacker] || Attacker.Health <= 0 || Target.Health <= 0) { continue; }

        const int32 Damage = ArmyBlowDamage(Attacker.Stats, Target.Stats, Blow.Context, Rules);
        if (Damage <= 0) { continue; }
        bStruck[Blow.Attacker] = true;
        Taken[Blow.Target] += Damage;
    }

    for (int32 i = 0; i < Fighters.Num(); ++i)
    {
        Fighters[i].Health = static_cast<int32>(FMath::Max<int64>(0, Fighters[i].Health - Taken[i]));
    }
}
