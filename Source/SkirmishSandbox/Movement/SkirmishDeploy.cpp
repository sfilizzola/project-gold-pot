#include "Movement/SkirmishDeploy.h"

double FSkirmishFootprint::RadiusCm() const
{
    double Reach = 0.0;
    for (const FVector2D& Offset : Offsets) { Reach = FMath::Max(Reach, Offset.Size()); }
    return Reach + BodyRadiusCm;
}

ESkirmishDrop SkirmishCheckDrop(const FBox2D& Area, TConstArrayView<FSkirmishSpot> Spots, int32 Index, const FSkirmishFootprint& Group, float Yaw,
    TFunctionRef<bool(const FVector2D&, float)> Open)
{
    switch (SkirmishCheckSpot(Area, Spots, Index))
    {
    case ESkirmishSpotResult::Outside: return ESkirmishDrop::Outside;
    case ESkirmishSpotResult::Overlaps: return ESkirmishDrop::Overlaps;
    default: break;
    }
    for (const FVector2D& Offset : Group.Offsets)
    {
        if (!Open(Spots[Index].Position + Offset.GetRotated(Yaw), Group.BodyRadiusCm)) { return ESkirmishDrop::Blocked; }
    }
    return ESkirmishDrop::Ok;
}

TArray<FVector2D> SkirmishStartLayout(const FBox2D& Area, TConstArrayView<FSkirmishFootprint> Groups, TConstArrayView<FVector2D> Packed,
    TFunctionRef<bool(const FVector2D&, float)> Open, TFunctionRef<bool(const FVector2D&)> Wet)
{
    constexpr double StepCm = 50.0;
    const int32 Rings = FMath::CeilToInt32(Area.GetSize().Size() / StepCm);
    TArray<FVector2D> Out;
    TArray<FSkirmishSpot> Spots;
    for (int32 i = 0; i < Groups.Num() && i < Packed.Num(); ++i)
    {
        const FSkirmishFootprint& Group = Groups[i];
        Spots.Add({ Packed[i], Group.RadiusCm() });
        const auto Fits = [&](const FVector2D& P, bool bDry)
        {
            Spots[i].Position = P;
            if (SkirmishCheckDrop(Area, Spots, i, Group, 0.f, Open) != ESkirmishDrop::Ok) { return false; }
            return !bDry || !Group.Offsets.ContainsByPredicate([&](const FVector2D& Offset) { return Wet(P + Offset); });
        };
        // Outward rings, so that the first spot found is the nearest.
        const auto Nearest = [&](bool bDry) -> TOptional<FVector2D>
        {
            if (Fits(Packed[i], bDry)) { return Packed[i]; }
            for (int32 Ring = 1; Ring <= Rings; ++Ring)
            {
                const double Radius = Ring * StepCm;
                const int32 Turns = FMath::CeilToInt32(UE_TWO_PI * Radius / StepCm);
                for (int32 Turn = 0; Turn < Turns; ++Turn)
                {
                    const double Angle = UE_TWO_PI * Turn / Turns;
                    const FVector2D P = Packed[i] + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius;
                    if (Fits(P, bDry)) { return P; }
                }
            }
            return {};
        };
        TOptional<FVector2D> Found = Nearest(true);
        if (!Found) { Found = Nearest(false); }
        Spots[i].Position = Found.Get(Packed[i]);
        Out.Add(Spots[i].Position);
    }
    return Out;
}
