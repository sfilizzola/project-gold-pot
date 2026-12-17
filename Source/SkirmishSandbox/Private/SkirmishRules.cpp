#include "SkirmishRules.h"

namespace
{
    FSkirmishSelectionDefinition MakeDefinition(int32 Count, ESkirmishSize Size, int32 Ranged, int32 Melee, int32 Defense, float SpeedMetersPerSecond, int32 HitPoints,
        bool bRanged, int32 Damage)
    {
        FSkirmishSelectionDefinition Def;
        Def.CharacterCount = Count;
        Def.Cost = 150;
        Def.CommandSlots = 1;
        Def.Stats.Size = Size;
        Def.Stats.RangedAttack = Ranged;
        Def.Stats.MeleeAttack = Melee;
        Def.Stats.Defense = Defense;
        Def.Stats.SpeedCmPerSecond = SpeedMetersPerSecond * 100.f;
        Def.Stats.HitPoints = HitPoints;
        // Small, Medium and Commander start ranged only; Large starts melee only.
        Def.Stats.bRangedEnabled = bRanged;
        Def.Stats.bMeleeEnabled = !bRanged;
        Def.Stats.RangedDamage = Damage;
        Def.Stats.MeleeDamage = Damage;
        return Def;
    }
}

FSkirmishRules::FSkirmishRules()
    : SmallGroup(MakeDefinition(4, ESkirmishSize::Small, 2, 3, 5, 6.0f, 12, true, 5))
    , MediumGroup(MakeDefinition(3, ESkirmishSize::Medium, 3, 4, 12, 4.5f, 18, true, 10))
    , LargeUnit(MakeDefinition(1, ESkirmishSize::Large, 8, 12, 18, 3.0f, 54, false, 25))
    , Commander(MakeDefinition(1, ESkirmishSize::Medium, 8, 12, 18, 4.5f, 54, true, 10))
{
}

const FSkirmishSelectionDefinition& FSkirmishRules::GetDefinition(ESkirmishSelectionType Type) const
{
    switch (Type)
    {
    case ESkirmishSelectionType::MediumGroup: return MediumGroup;
    case ESkirmishSelectionType::LargeUnit: return LargeUnit;
    case ESkirmishSelectionType::Commander: return Commander;
    default: return SmallGroup;
    }
}

ESkirmishSize FSkirmishRules::RequiredSize(ESkirmishSelectionType Type)
{
    switch (Type)
    {
    case ESkirmishSelectionType::LargeUnit: return ESkirmishSize::Large;
    case ESkirmishSelectionType::SmallGroup: return ESkirmishSize::Small;
    default: return ESkirmishSize::Medium;   // Medium Group and Commander
    }
}

bool FSkirmishRules::Validate(TArray<FString>* OutProblems) const
{
    TArray<FString> Problems;
    if (PointBudget <= 0) { Problems.Add(FString::Printf(TEXT("Point budget is %d; it must be positive."), PointBudget)); }
    if (MaxCommandSlots <= 0) { Problems.Add(FString::Printf(TEXT("Max command slots is %d; it must be positive."), MaxCommandSlots)); }

    for (int32 i = 0; i < SkirmishSelectionTypeCount; ++i)
    {
        const ESkirmishSelectionType Type = static_cast<ESkirmishSelectionType>(i);
        const FSkirmishSelectionDefinition& Def = GetDefinition(Type);
        const TCHAR* Name = LexToString(Type);
        if (Def.Cost <= 0) { Problems.Add(FString::Printf(TEXT("%s cost is %d; it must be positive."), Name, Def.Cost)); }
        if (Def.CommandSlots <= 0) { Problems.Add(FString::Printf(TEXT("%s command slots is %d; it must be positive."), Name, Def.CommandSlots)); }
        if (Def.CharacterCount <= 0) { Problems.Add(FString::Printf(TEXT("%s has %d characters; it needs at least 1."), Name, Def.CharacterCount)); }
        if (Def.Stats.HitPoints <= 0) { Problems.Add(FString::Printf(TEXT("%s hit points is %d; it must be positive."), Name, Def.Stats.HitPoints)); }
        if (Def.Stats.SpeedCmPerSecond <= 0.f) { Problems.Add(FString::Printf(TEXT("%s speed is %.1f cm/s; it must be positive."), Name, Def.Stats.SpeedCmPerSecond)); }
        if (Def.Stats.RangedAttack < 0 || Def.Stats.MeleeAttack < 0 || Def.Stats.Defense < 0)
        {
            Problems.Add(FString::Printf(TEXT("%s attack and defense values cannot be negative."), Name));
        }
        if (Def.Stats.Size != RequiredSize(Type))
        {
            Problems.Add(FString::Printf(TEXT("%s characters must be %s size, not %s."), Name, LexToString(RequiredSize(Type)), LexToString(Def.Stats.Size)));
        }
    }
    if (EnemyCount < 0) { Problems.Add(TEXT("Enemy count cannot be negative.")); }
    if (EnemyHitPoints <= 0) { Problems.Add(TEXT("Enemy hit points must be positive.")); }
    if (ProjectileSpeedCmPerSecond <= 0.f) { Problems.Add(TEXT("Projectile speed must be positive.")); }
    if (Commander.CharacterCount != 1) { Problems.Add(TEXT("The Commander is a single character; its character count must be 1.")); }

    const bool bValid = Problems.Num() == 0;
    if (OutProblems) { *OutProblems = MoveTemp(Problems); }
    return bValid;
}

const TCHAR* LexToString(ESkirmishSize Size)
{
    switch (Size)
    {
    case ESkirmishSize::Medium: return TEXT("Medium");
    case ESkirmishSize::Large: return TEXT("Large");
    default: return TEXT("Small");
    }
}

const TCHAR* LexToString(ESkirmishSelectionType Type)
{
    switch (Type)
    {
    case ESkirmishSelectionType::SmallGroup: return TEXT("Small Group");
    case ESkirmishSelectionType::MediumGroup: return TEXT("Medium Group");
    case ESkirmishSelectionType::LargeUnit: return TEXT("Large Unit");
    case ESkirmishSelectionType::Commander: return TEXT("Commander");
    default: return TEXT("Invalid");
    }
}
