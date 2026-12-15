#include "SkirmishRules.h"

namespace
{
    FSkirmishSizeStats MakeStats(int32 Ranged, int32 Melee, int32 Defense, float SpeedMetersPerSecond, int32 HitPoints, int32 Cost)
    {
        FSkirmishSizeStats Stats;
        Stats.RangedAttack = Ranged;
        Stats.MeleeAttack = Melee;
        Stats.Defense = Defense;
        Stats.SpeedCmPerSecond = SpeedMetersPerSecond * 100.f;
        Stats.HitPoints = HitPoints;
        Stats.Cost = Cost;
        return Stats;
    }
}

// Initial values from the design brief (docs/game-design.md). Not validated through play.
FSkirmishRules::FSkirmishRules()
    : Small(MakeStats(2, 3, 5, 6.0f, 12, 50))
    , Medium(MakeStats(4, 6, 12, 4.5f, 27, 100))
    , Large(MakeStats(8, 12, 18, 3.0f, 54, 200))
{
}

const FSkirmishSizeStats& FSkirmishRules::GetStats(ESkirmishSize Size) const
{
    switch (Size)
    {
    case ESkirmishSize::Medium: return Medium;
    case ESkirmishSize::Large: return Large;
    default: return Small;
    }
}

int32 FSkirmishRules::GetMaxPerTeam(ESkirmishSize Size) const
{
    const int32 Cost = GetCost(Size);
    return Cost > 0 ? FMath::Max(PointBudget, 0) / Cost : 0;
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
