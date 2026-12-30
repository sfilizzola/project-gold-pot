#include "Map/MapLayers.h"

namespace
{
    struct FWood
    {
        FVector2D Centre;
        double Radius;
    };

    // Reserve room for each wood before growing its outline.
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

    struct FLobe
    {
        FVector2D At;
        double Width;
    };

    // Score the ground along a bent spine of overlapping lobes. Grow from the middle
    // so a river or road can bend the outline but never split off an isolated island.
    void Plant(FMapPlan& Plan, FRandomStream& Stream, const FWood& Wood, const TArray<FWood>& Woods,
        double Edge, int32 Target)
    {
        const int32 Style = Stream.RandRange(0, 99);
        const bool Irregular = Style < 40;
        const bool Linked = Style >= 65 && Style < 85;
        const bool Crescent = Style >= 85;
        const int32 Count = Stream.RandRange(5, 8);
        const double Bend = Stream.FRandRange(-.35, .35);
        const double Angle = Stream.FRandRange(0., 360.);
        const FVector2D Axis = FVector2D(1., 0.).GetRotated(Angle);
        const FVector2D Across(-Axis.Y, Axis.X);
        TArray<FLobe, TInlineAllocator<8>> Lobes;
        for (int32 I = 0; I < Count; ++I)
        {
            const double T = 2. * I / (Count - 1) - 1.;
            const double X = T * (Irregular ? .78 : 1.14);
            double Y = Bend * FMath::Sin(T * UE_DOUBLE_PI);
            if (Irregular) { Y = Stream.FRandRange(-.65, .65); }
            if (Crescent) { Y = 1.12 * T * T - .4; }
            Y += Stream.FRandRange(-.12, .12);
            const double Width = Linked ? .26 + .55 * FMath::Abs(T) : Stream.FRandRange(.48, .8);
            Lobes.Add({ Axis * X + Across * Y, Width });
        }

        // Some large woods wrap around a small opening well away from the starting cell.
        const bool Clearing = Wood.Radius > 1800. && !Crescent && Stream.FRand() < .35f;
        const FVector2D Glade = Lobes[1].At * .8;
        const double GladeRadius = Stream.FRandRange(.21, .29);
        const int32 Side = Plan.FlagSide();
        const double Half = Plan.SizeCm * .5;
        const double Unit = Wood.Radius - 60.;
        const double Elevation = Plan.HeightAt(Wood.Centre);
        struct FSite
        {
            double Cost;
            int32 Index;
            bool operator<(const FSite& Other) const
            {
                return Cost == Other.Cost ? Index < Other.Index : Cost < Other.Cost;
            }
        };
        TArray<FSite> Frontier;
        TBitArray<> Seen(false, Plan.Flags.Num());
        TArray<int32> Cells;
        const auto Offer = [&](int32 X, int32 Y)
        {
            if (X < 0 || Y < 0 || X >= Side || Y >= Side) { return; }
            const int32 K = X * Side + Y;
            if (Seen[K] || Plan.Flags[K]) { return; }
            Seen[K] = true;
            const FVector2D At = Plan.CellCentre(X, Y);
            if (FMath::Max(FMath::Abs(At.X), FMath::Abs(At.Y)) > Half - Edge) { return; }
            const FVector2D D = (At - Wood.Centre) / Unit;
            const double Distance = D.Size() * Unit;
            if (Distance > Wood.Radius * 1.85) { return; }
            if (Clearing && FVector2D::Distance(D, Glade) < GladeRadius && D.Size() > .12) { return; }
            // Share the available space between neighbouring woods, leaving a lane.
            if (Distance > Wood.Radius)
            {
                for (const FWood& Other : Woods)
                {
                    if (&Other == &Wood) { continue; }
                    if (FVector2D::Distance(At, Other.Centre) - Other.Radius < Distance - Wood.Radius + 300.) { return; }
                }
            }
            double Cost = 10.;
            for (const FLobe& Lobe : Lobes)
            {
                Cost = FMath::Min(Cost, FVector2D::Distance(D, Lobe.At) - Lobe.Width);
            }
            const double Ripple = .09 * FMath::Sin(9. * D.X + Angle) * FMath::Sin(8. * D.Y - Angle);
            // Favour the same hillside contour without excluding higher ground.
            const double Hill = FMath::Min(.18, FMath::Abs(Plan.HeightAt(At) - Elevation) / Unit);
            Frontier.HeapPush(FSite{ Cost + Ripple + Hill, K });
        };
        Offer(FMath::FloorToInt32((Wood.Centre.X + Half) / Plan.FlagCellCm),
            FMath::FloorToInt32((Wood.Centre.Y + Half) / Plan.FlagCellCm));
        while (!Frontier.IsEmpty() && Cells.Num() < Target)
        {
            FSite Next;
            Frontier.HeapPop(Next, EAllowShrinking::No);
            const int32 X = Next.Index / Side, Y = Next.Index % Side;
            Cells.Add(Next.Index);
            Plan.Flags[Next.Index] |= Cell_Forest | Cell_Slow;
            Offer(X - 1, Y);
            Offer(X + 1, Y);
            Offer(X, Y - 1);
            Offer(X, Y + 1);
        }

        // Stagger the trees. Thin the fringe only when a nearby tree already
        // covers the far corner of this cell under the existing 2 m proximity rule.
        TBitArray<> Covered(false, Plan.Flags.Num());
        const auto Tree = [&](FVector2D At, double Crown)
        {
            const float Yaw = Stream.FRandRange(0.f, 360.f);
            Plan.Objects.Add({ EMapObjectKind::ForestTree, At, Yaw, FVector(Crown, Crown, Stream.FRandRange(550.f, 900.f)) });
            const double Reach = 200. + Crown * .5 - Plan.FlagCellCm * .707107;
            const int32 X = FMath::FloorToInt32((At.X + Half) / Plan.FlagCellCm);
            const int32 Y = FMath::FloorToInt32((At.Y + Half) / Plan.FlagCellCm);
            const int32 Span = FMath::CeilToInt32(Reach / Plan.FlagCellCm);
            for (int32 I = FMath::Max(0, X - Span); I <= FMath::Min(Side - 1, X + Span); ++I)
            {
                for (int32 J = FMath::Max(0, Y - Span); J <= FMath::Min(Side - 1, Y + Span); ++J)
                {
                    if (FVector2D::Distance(At, Plan.CellCentre(I, J)) <= Reach) { Covered[I * Side + J] = true; }
                }
            }
        };
        const int32 N = FMath::CeilToInt32(Wood.Radius / 200.) + 1;
        for (const int32 K : Cells)
        {
            const int32 X = K / Side, Y = K % Side;
            const FVector2D Centre = Plan.CellCentre(X, Y);
            const FVector2D Offset = Centre - Wood.Centre;
            const double Row = FMath::RoundToDouble((Offset | Across) / 200.);
            const double Shift = FMath::Fmod(Row, 2.) * 115.;
            const double Col = FMath::RoundToDouble(((Offset | Axis) - Shift) / 230.);
            const FVector2D Base = Wood.Centre + Axis * (Col * 230. + Shift) + Across * (Row * 200.);
            if (FMath::Abs(Base.X - Centre.X) >= Plan.FlagCellCm * .5 ||
                FMath::Abs(Base.Y - Centre.Y) >= Plan.FlagCellCm * .5) { continue; }
            bool Fringe = false;
            for (const FVector2D Step : { Axis, -Axis, Across, -Across })
            {
                if (!(Plan.FlagsAt(Centre + Step * 240.) & Cell_Forest)) { Fringe = true; break; }
            }
            if (Fringe && Covered[K] && Stream.FRand() < .3f) { continue; }
            const double Jitter = Stream.FRandRange(-32., 32.);
            const FVector2D At = Base + FVector2D(Jitter, Stream.FRandRange(-32., 32.));
            Tree((Plan.FlagsAt(At) & Cell_Forest) ? At : Centre, Stream.FRandRange(270., Fringe ? 305. : 340.));
        }
        for (const int32 K : Cells)
        {
            if (!Covered[K]) { Tree(Plan.CellCentre(K / Side, K % Side), 280.); }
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
    }

    // Preserve the area of each former round footprint, irrespective of shape.
    double Area = 0.;
    for (const FWood& Wood : Woods) { Area += UE_DOUBLE_PI * FMath::Square(Wood.Radius - 60.); }
    if (Area <= 0.) { return; }
    const double Fraction = Area / FMath::Square(double(Plan.SizeCm));
    const double Scale = Count >= 9 && Count <= 14 && Plan.SizeCm == 20000.f
        ? FMath::Clamp(Fraction, .155, .245) / Fraction : 1.;
    for (const FWood& Wood : Woods)
    {
        const int32 Target = FMath::RoundToInt32(Scale * UE_DOUBLE_PI * FMath::Square((Wood.Radius - 60.) / Plan.FlagCellCm));
        Plant(Plan, Stream, Wood, Woods, Rules.EdgeMarginCm, Target);
    }
}
