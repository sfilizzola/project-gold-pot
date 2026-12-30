#include "Map/MapLayers.h"

namespace
{
    struct FWood
    {
        FVector2D Centre;
        double Radius;
    };

    // Check whole discs before scalloping their edges. Leave open ground between woods.
    bool Fits(const FMapPlan& Plan, const TArray<FWood>& Woods, const FWood& Wood)
    {
        for (const FWood& Other : Woods)
        {
            if (FVector2D::Distance(Wood.Centre, Other.Centre) < Wood.Radius + Other.Radius + 400.) { return false; }
        }
        const int32 Side = Plan.FlagSide();
        const int32 X = FMath::FloorToInt32((Wood.Centre.X + Plan.SizeCm * .5) / Plan.FlagCellCm);
        const int32 Y = FMath::FloorToInt32((Wood.Centre.Y + Plan.SizeCm * .5) / Plan.FlagCellCm);
        const int32 N = FMath::CeilToInt32(Wood.Radius / Plan.FlagCellCm);
        for (int32 I = FMath::Max(0, X - N); I <= FMath::Min(Side - 1, X + N); ++I)
        {
            for (int32 J = FMath::Max(0, Y - N); J <= FMath::Min(Side - 1, Y + N); ++J)
            {
                if (Plan.Flags[I * Side + J] && FVector2D::Distance(Plan.CellCentre(I, J), Wood.Centre) <= Wood.Radius) { return false; }
            }
        }
        return true;
    }

    void Plant(FMapPlan& Plan, FRandomStream& Stream, const FWood& Wood)
    {
        const double Phase = Stream.FRandRange(0.f, 6.28f);
        const int32 Side = Plan.FlagSide();
        for (int32 I = 0; I < Side; ++I)
        {
            for (int32 J = 0; J < Side; ++J)
            {
                const FVector2D D = Plan.CellCentre(I, J) - Wood.Centre;
                if (D.SizeSquared() > Wood.Radius * Wood.Radius) { continue; }
                const double Angle = FMath::Atan2(D.Y, D.X);
                const double Rim = Wood.Radius - 60. + 36. * FMath::Sin(5. * Angle + Phase) + 24. * FMath::Sin(9. * Angle);
                if (D.Size() <= Rim) { Plan.Flags[I * Side + J] |= Cell_Forest | Cell_Slow; }
            }
        }

        // Stagger the rows so a Group can hide even between trunks.
        const int32 N = FMath::CeilToInt32(Wood.Radius / 200.) + 1;
        for (int32 Row = -N; Row <= N; ++Row)
        {
            for (int32 Col = -N; Col <= N; ++Col)
            {
                const double X = Col * 230. + (Row & 1) * 115. + Stream.FRandRange(-18.f, 18.f);
                const double Y = Row * 200. + Stream.FRandRange(-18.f, 18.f);
                const FVector2D At = Wood.Centre + FVector2D(X, Y);
                if (!(Plan.FlagsAt(At) & Cell_Forest)) { continue; }
                const double Crown = Stream.FRandRange(270.f, 340.f);
                Plan.Objects.Add({ EMapObjectKind::ForestTree, At, static_cast<float>(Stream.FRandRange(0.f, 360.f)),
                    FVector(Crown, Crown, Stream.FRandRange(550.f, 900.f)) });
            }
        }
        for (int32 I = 0; I < N / 2; ++I)
        {
            const float Yaw = Stream.FRandRange(0.f, 360.f);
            const FVector2D At = Wood.Centre + FVector2D(Wood.Radius * .55, 0).GetRotated(Yaw);
            if (Plan.FlagsAt(At) & Cell_Forest)
            {
                Plan.Objects.Add({ EMapObjectKind::FallenLog, At, Yaw + 75.f, FVector(320, 52, 52) });
            }
        }
    }
}

void MapLayers::PlanForests(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)
{
    if (!Rules.MaxForests) { return; }
    const int32 Count = Stream.RandRange(Rules.MinForests, Rules.MaxForests);
    const int32 Large = Count >= 11 ? 3 : 2;
    const int32 Medium = FMath::Clamp(Count - Large - 5, 3, 5);
    const double Half = Plan.SizeCm * .5;
    const double Flank = Stream.RandRange(0, 1) ? 1. : -1.;
    TArray<FWood> Woods;
    for (int32 I = 0; I < Count; ++I)
    {
        const bool Big = I < Large;
        const bool Mid = !Big && I < Large + Medium;
        const float Minimum = Big ? 1810.f : Mid ? 1160.f : 660.f;
        const float Maximum = Big ? 2500.f : Mid ? 1750.f : 1000.f;
        // Fewer woods need larger footprints to keep similar map coverage.
        const float Spread = Count <= 10 ? 140.f : Count <= 12 ? 280.f : 440.f;
        const double Radius = Stream.FRandRange(FMath::Max(Minimum, Maximum - Spread), Maximum);
        // Opposite approaches first, then midfield and the two remaining quadrants.
        const FVector2D Aims[] = { {-0.58, .48 * Flank}, {.58, -.48 * Flank}, {0., 0.},
            {-.56, -.5 * Flank}, {.56, .5 * Flank} };
        FWood Best{};
        double Score = -1.;
        for (int32 Trial = 0; Trial < 600; ++Trial)
        {
            const double R = Trial < 200 ? Radius : Trial < 400 ? (Minimum + Radius) * .5 : Minimum;
            const float Limit = static_cast<float>(Half - Rules.EdgeMarginCm - R);
            if (Limit <= 0.f) { continue; }
            const double X = Stream.FRandRange(-Limit, Limit);
            const FVector2D At(X, Stream.FRandRange(-Limit, Limit));
            double Value = 4. * Half;
            if (I < static_cast<int32>(UE_ARRAY_COUNT(Aims))) { Value -= FVector2D::Distance(At, Aims[I] * Half); }
            else
            {
                for (const FWood& Other : Woods)
                {
                    Value = FMath::Min(Value, FVector2D::Distance(At, Other.Centre) - Other.Radius);
                }
            }
            if (Value > Score && Fits(Plan, Woods, { At, R }))
            {
                Best = { At, R };
                Score = Value;
            }
            if (Trial % 200 == 199 && Score >= 0.) { break; }
        }
        if (Score < 0.) { continue; }
        Woods.Add(Best);
        Plant(Plan, Stream, Best);
    }
}
