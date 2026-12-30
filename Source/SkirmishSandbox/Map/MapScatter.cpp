#include "Map/MapLayers.h"

// Layers 3-5 of the plan. Sizes and mixes of objects are looks, not game rules, so they are constants here.
// Random numbers are drawn one per statement: the order of function arguments is not fixed by C++.
namespace
{
    constexpr int32 TriesPerObject = 8;
    constexpr double BucketCm = 1000.0;
    constexpr double WallThickCm = 150.0;
    constexpr double ArchPillarCm = 150.0;
    // The opening is at least the big-object gap, and never narrower than this.
    constexpr double ArchMinOpeningCm = 400.0;
    constexpr double ClusterSpreadCm = 1200.0;

    // Calls Visit(Index) for every cell whose centre lies inside the footprint.
    void ForEachCell(const FMapPlan& Plan, const FMapFootprint& Print, TFunctionRef<void(int32)> Visit)
    {
        const int32 Side = Plan.FlagSide();
        const double Half = 0.5 * Plan.SizeCm;
        const double Reach = Print.HalfExtent.Size();
        const auto Index = [&Plan, Side, Half](double V) { return FMath::Clamp(FMath::FloorToInt32((V + Half) / Plan.FlagCellCm), 0, Side - 1); };
        for (int32 X = Index(Print.Centre.X - Reach); X <= Index(Print.Centre.X + Reach); ++X)
        {
            for (int32 Y = Index(Print.Centre.Y - Reach); Y <= Index(Print.Centre.Y + Reach); ++Y)
            {
                const FVector2D Local = (Plan.CellCentre(X, Y) - Print.Centre).GetRotated(-Print.YawDegrees);
                if (FMath::Abs(Local.X) <= Print.HalfExtent.X && FMath::Abs(Local.Y) <= Print.HalfExtent.Y) { Visit(X * Side + Y); }
            }
        }
    }

    // The cells a blocker closes. Thin things are widened to a cell's half diagonal,
    // so that a fence at any angle is an unbroken barrier in the grid.
    void ForEachBlockedCell(const FMapPlan& Plan, FMapFootprint Print, TFunctionRef<void(int32)> Visit)
    {
        const double Least = Plan.FlagCellCm / UE_DOUBLE_SQRT_2;
        Print.HalfExtent.X = FMath::Max(Print.HalfExtent.X, Least);
        Print.HalfExtent.Y = FMath::Max(Print.HalfExtent.Y, Least);
        ForEachCell(Plan, Print, Visit);
    }

    // Half size of the upright box around a turned footprint.
    FVector2D BoundsOf(const FMapFootprint& Print)
    {
        const double Radians = FMath::DegreesToRadians(Print.YawDegrees);
        const double Cos = FMath::Abs(FMath::Cos(Radians));
        const double Sin = FMath::Abs(FMath::Sin(Radians));
        return FVector2D(Cos * Print.HalfExtent.X + Sin * Print.HalfExtent.Y, Sin * Print.HalfExtent.X + Cos * Print.HalfExtent.Y);
    }

    class FScatter
    {
    public:
        FScatter(FMapPlan& InPlan, const FMapRules& InRules, FRandomStream& InStream)
            : Plan(InPlan), Rules(InRules), Stream(InStream), Half(0.5 * InRules.SizeCm)
        {
            BucketSide = FMath::Max(1, FMath::CeilToInt32(Plan.SizeCm / BucketCm));
            Buckets.SetNum(BucketSide * BucketSide);

            for (int32 i = 0; i + 1 < Plan.Route.Num(); ++i)
            {
                const FVector2D Delta = Plan.Route[i + 1] - Plan.Route[i];
                // A segment is a footprint without depth.
                RouteLine.Add({ (Plan.Route[i] + Plan.Route[i + 1]) * 0.5, FVector2D(0.5 * Delta.Size(), 0),
                    static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X))) });
            }
        }

        void Run()
        {
            PlanRing();
            const int32 Interior = FMath::RoundToInt32((Rules.MaxBigObjects - Blockers) * Stream.FRandRange(0.6f, 1.f));
            const int32 Target = Blockers + Interior;
            PlanRuins(Target);
            const int32 Left = FMath::Max(Target - Blockers, 0);
            const int32 Pines = FMath::RoundToInt32(Left * Stream.FRandRange(0.3f, 0.7f));
            const int32 Fences = FMath::RoundToInt32(Left * Stream.FRandRange(0.03f, 0.12f));
            PlanGroves(Pines, Target);
            PlanBoulders(Left - Pines - Fences, Target);
            PlanFences(Fences, Target);

            // Forests replace obstacles. Re-rolling them elsewhere crowds the open approaches
            // and changes the rest of the layout for the same map seed.
            Plan.Objects.RemoveAll([this](const FMapObject& Object)
            {
                if (!IsBlockingKind(Object.Kind)) { return false; }
                for (const FMapFootprint& Print : MapFootprints(Object))
                {
                    if (!CellsFree(Print, Cell_Forest, true))
                    {
                        Torches.Remove(Object.Position);
                        return true;
                    }
                }
                MapLayers::StampCells(Plan, Object);
                return false;
            });
            PlanSlowPatches();
            PlanSmall();
        }

    private:
        struct FPlaced
        {
            FMapFootprint Print;
            int32 Owner;
        };

        double Range(double Low, double High) { return Stream.FRandRange(static_cast<float>(Low), static_cast<float>(High)); }

        FVector2D PointWithin(const FVector2D& Centre, double Reach)
        {
            const double X = Range(-Reach, Reach);
            const double Y = Range(-Reach, Reach);
            return Centre + FVector2D(X, Y);
        }

        FMapObject Boulder(const FVector2D& Position)
        {
            const double Width = Range(150, 350);
            const double Depth = Range(150, 350);
            const double Height = Range(120, 250);
            const float Yaw = Stream.FRandRange(0.f, 180.f);
            return { EMapObjectKind::Boulder, Position, Yaw, FVector(Width, Depth, Height) };
        }

        FMapObject Pine(const FVector2D& Position)
        {
            const double Width = Range(130, 200);
            const double Height = Range(500, 900);
            const float Yaw = Stream.FRandRange(0.f, 180.f);
            return { EMapObjectKind::Pine, Position, Yaw, FVector(Width, Width, Height) };
        }

        // Calls Visit(Bucket) for the buckets under the box of half size Reach around Centre.
        void ForEachBucket(const FVector2D& Centre, const FVector2D& Reach, TFunctionRef<void(TArray<int32>&)> Visit)
        {
            const auto Index = [this](double V) { return static_cast<int32>(FMath::Clamp((V + Half) / BucketCm, 0.0, BucketSide - 1.0)); };
            for (int32 X = Index(Centre.X - Reach.X); X <= Index(Centre.X + Reach.X); ++X)
            {
                for (int32 Y = Index(Centre.Y - Reach.Y); Y <= Index(Centre.Y + Reach.Y); ++Y) { Visit(Buckets[X * BucketSide + Y]); }
            }
        }

        // The map edge is a wall too: a blocker stays inside it and either touches it or leaves a full gap.
        bool FitsEdges(const FMapFootprint& Print) const
        {
            const FVector2D Bounds = BoundsOf(Print);
            const double Gaps[] = { Half - Bounds.X - Print.Centre.X, Half - Bounds.X + Print.Centre.X,
                Half - Bounds.Y - Print.Centre.Y, Half - Bounds.Y + Print.Centre.Y };
            for (const double Gap : Gaps)
            {
                if (Gap < -0.001 || (Gap > 0.001 && Gap < Rules.MinGapCm)) { return false; }
            }
            return true;
        }

        // The cell flags only sample cell centres, so the zones and the route corridor are also measured exactly.
        bool OffReserved(const FMapFootprint& Print) const
        {
            const double Clear = 0.5 * Rules.RouteWidthCm;
            const double Reach = Clear + Print.HalfExtent.Size();
            for (const FMapFootprint& Segment : RouteLine)
            {
                if (FVector2D::Distance(Print.Centre, Segment.Centre) > Reach + Segment.HalfExtent.X) { continue; }
                if (FootprintGapCm(Print, Segment) < Clear) { return false; }
            }
            return true;
        }

        bool CellsFree(const FMapFootprint& Print, uint8 Taken, bool bBlocking) const
        {
            bool bFree = true;
            const auto Check = [this, Taken, &bFree](int32 Index) { bFree &= !(Plan.Flags[Index] & Taken); };
            if (bBlocking) { ForEachBlockedCell(Plan, Print, Check); }
            else { ForEachCell(Plan, Print, Check); }
            return bFree;
        }

        // Adds the blocker if it keeps off reserved ground, water and road and leaves no squeeze point.
        // Partner is the index of an object this one is built against, which it may touch.
        bool TryBlocker(const FMapObject& Object, int32 Partner = INDEX_NONE)
        {
            if (Blockers >= Rules.MaxBigObjects) { return false; }
            const TArray<FMapFootprint> Prints = MapFootprints(Object);
            for (const FMapFootprint& Print : Prints)
            {
                if (!FitsEdges(Print) || !OffReserved(Print) || !CellsFree(Print, Cell_Route | Cell_Road | Cell_Water, true)) { return false; }
                // Without a minimum gap anything may stand anywhere, and comparing would only cost time.
                if (Rules.MinGapCm <= 0.f) { continue; }
                bool bClear = true;
                const FVector2D Reach = BoundsOf(Print) + FVector2D(Rules.MinGapCm, Rules.MinGapCm);
                ForEachBucket(Print.Centre, Reach, [this, &Print, Partner, &bClear](TArray<int32>& Bucket)
                {
                    for (const int32 i : Bucket)
                    {
                        if (!bClear) { return; }
                        if (Placed[i].Owner != Partner && FootprintGapCm(Print, Placed[i].Print) < Rules.MinGapCm) { bClear = false; }
                    }
                });
                if (!bClear) { return false; }
            }

            const int32 Owner = Plan.Objects.Add(Object);
            ++Blockers;
            for (const FMapFootprint& Print : Prints)
            {
                const int32 i = Placed.Add({ Print, Owner });
                ForEachBucket(Print.Centre, BoundsOf(Print), [i](TArray<int32>& Bucket) { Bucket.Add(i); });
            }
            return true;
        }

        // Interior objects keep off the strip along the edge that the ring dresses.
        bool TryInner(const FMapObject& Object, int32 Partner = INDEX_NONE)
        {
            const double Limit = Half - FMath::Max(Rules.EdgeMarginCm, Rules.MinGapCm);
            for (const FMapFootprint& Print : MapFootprints(Object))
            {
                const FVector2D Bounds = BoundsOf(Print);
                if (FMath::Abs(Print.Centre.X) + Bounds.X > Limit || FMath::Abs(Print.Centre.Y) + Bounds.Y > Limit) { return false; }
            }
            return TryBlocker(Object, Partner);
        }

        // Rocks and pines standing against the edge wall, all the way round.
        void PlanRing()
        {
            for (int32 Edge = 0; Edge < 4; ++Edge)
            {
                const bool bAlongY = Edge < 2;
                const double Sign = Edge % 2 == 0 ? -1.0 : 1.0;
                for (double Along = -Half + Range(0, 500); Along < Half && Blockers < Rules.MaxBigObjects;)
                {
                    FMapObject Object = Stream.FRand() < 0.5f ? Boulder(FVector2D::ZeroVector) : Pine(FVector2D::ZeroVector);
                    const FVector2D Bounds = BoundsOf(MapFootprints(Object)[0]);
                    const double AlongExtent = bAlongY ? Bounds.Y : Bounds.X;
                    const double AcrossExtent = bAlongY ? Bounds.X : Bounds.Y;
                    const double Across = Sign * (Half - AcrossExtent);
                    const double Middle = Along + AlongExtent;
                    Object.Position = bAlongY ? FVector2D(Across, Middle) : FVector2D(Middle, Across);
                    if (2.0 * AcrossExtent <= Rules.EdgeMarginCm) { TryBlocker(Object); }
                    Along += 2.0 * AlongExtent + Rules.MinGapCm + Range(50, 500);
                }
            }
        }

        // Up to MaxRuinClusters groups of walls, some joined into corners, some with an arch.
        void PlanRuins(int32 Target)
        {
            const int32 Clusters = Stream.RandRange(0, Rules.MaxRuinClusters);
            for (int32 Cluster = 0; Cluster < Clusters; ++Cluster)
            {
                const FVector2D Centre = PointWithin(FVector2D::ZeroVector, FMath::Max(Half - 2000.0, 0.0));
                const float ClusterYaw = Stream.FRandRange(0.f, 180.f);
                const int32 Pieces = Stream.RandRange(3, 7);
                bool bArch = Stream.FRand() < 0.6f;
                int32 Built = 0;
                for (int32 Try = 0; Try < Pieces * TriesPerObject && Built < Pieces && Blockers < Target; ++Try)
                {
                    const FVector2D Position = PointWithin(Centre, ClusterSpreadCm);
                    const float Yaw = ClusterYaw + 90.f * Stream.RandRange(0, 1);
                    if (bArch)
                    {
                        const double Width = FMath::Max<double>(Rules.MinGapCm, ArchMinOpeningCm) + 2.0 * ArchPillarCm + 20.0;
                        const double Height = Range(450, 550);
                        if (TryInner({ EMapObjectKind::RuinArch, Position, Yaw, FVector(Width, ArchPillarCm, Height) }))
                        {
                            bArch = false;
                            ++Built;
                            Torches.Add(Position);
                        }
                        continue;
                    }
                    const double Length = Range(300, 700);
                    const double Height = Range(200, 350);
                    const int32 Wall = Plan.Objects.Num();
                    if (!TryInner({ EMapObjectKind::RuinWall, Position, Yaw, FVector(Length, WallThickCm, Height) })) { continue; }
                    ++Built;
                    Torches.Add(Position);
                    if (Stream.FRand() < 0.5f && Blockers < Target)
                    {
                        // A second wall leaving one end of the first at a right angle.
                        const double Wing = Range(300, 600);
                        const double WingHeight = Range(200, 350);
                        const FVector2D Offset(0.5 * (Length - WallThickCm), 0.5 * (WallThickCm + Wing));
                        if (TryInner({ EMapObjectKind::RuinWall, Position + Offset.GetRotated(Yaw), Yaw + 90.f, FVector(Wing, WallThickCm, WingHeight) }, Wall))
                        {
                            ++Built;
                        }
                    }
                }
            }
        }

        void PlanGroves(int32 Count, int32 Target)
        {
            int32 Built = 0;
            for (int32 Tries = 0; Tries < Count * TriesPerObject && Built < Count && Blockers < Target;)
            {
                const FVector2D Centre = PointWithin(FVector2D::ZeroVector, Half);
                const int32 Grove = Stream.RandRange(4, 12);
                for (int32 i = 0; i < Grove * 3 && Built < Count && Blockers < Target; ++i, ++Tries)
                {
                    const FVector2D Position = PointWithin(Centre, ClusterSpreadCm);
                    if (TryInner(Pine(Position))) { ++Built; }
                }
            }
        }

        void PlanBoulders(int32 Count, int32 Target)
        {
            int32 Built = 0;
            for (int32 Try = 0; Try < Count * TriesPerObject && Built < Count && Blockers < Target; ++Try)
            {
                if (TryInner(Boulder(PointWithin(FVector2D::ZeroVector, Half)))) { ++Built; }
            }
        }

        void PlanFences(int32 Count, int32 Target)
        {
            int32 Built = 0;
            for (int32 Try = 0; Try < Count * TriesPerObject && Built < Count && Blockers < Target; ++Try)
            {
                const FVector2D Position = PointWithin(FVector2D::ZeroVector, Half);
                const double Length = Range(400, 900);
                const float Yaw = Stream.FRandRange(0.f, 180.f);
                if (TryInner({ EMapObjectKind::Fence, Position, Yaw, FVector(Length, 40, 120) })) { ++Built; }
            }
        }

        void PlanSlowPatches()
        {
            const int32 Count = Stream.RandRange(Rules.MaxSlowPatches / 2, Rules.MaxSlowPatches);
            int32 Built = 0;
            for (int32 Try = 0; Try < Count * TriesPerObject && Built < Count; ++Try)
            {
                const EMapObjectKind Kind = Stream.FRand() < 0.6f ? EMapObjectKind::Brush : EMapObjectKind::Rubble;
                const FVector2D Position = PointWithin(FVector2D::ZeroVector, Half);
                const double Width = Range(300, 900);
                const double Depth = Range(300, 900);
                const float Yaw = Stream.FRandRange(0.f, 180.f);
                const FMapObject Patch{ Kind, Position, Yaw, FVector(Width, Depth, Kind == EMapObjectKind::Brush ? 100 : 40) };
                const FMapFootprint Print = MapFootprints(Patch)[0];
                const FVector2D Bounds = BoundsOf(Print);
                if (FMath::Abs(Position.X) + Bounds.X > Half || FMath::Abs(Position.Y) + Bounds.Y > Half) { continue; }
                if (!OffReserved(Print) || !CellsFree(Print, Cell_Route | Cell_Road | Cell_Water | Cell_Slow | Cell_Blocked, false)) { continue; }
                Plan.Objects.Add(Patch);
                ForEachCell(Plan, Print, [this](int32 Index) { Plan.Flags[Index] |= Cell_Slow; });
                ++Built;
            }
        }

        // Decoration without collision, never on blocked ground: torches by the ruins, grass and pebbles anywhere.
        void PlanSmall()
        {
            int32 Built = 0;
            for (const FVector2D& Ruin : Torches)
            {
                const FVector2D Position = PointWithin(Ruin, 500);
                if (Built < Rules.MaxSmallObjects && !(Plan.FlagsAt(Position) & (Cell_Blocked | Cell_Water)))
                {
                    Plan.Objects.Add({ EMapObjectKind::Torch, Position, 0.f, FVector(30, 30, 180) });
                    ++Built;
                }
            }

            const int32 Count = FMath::RoundToInt32(Rules.MaxSmallObjects * Stream.FRandRange(0.6f, 1.f));
            for (int32 Try = 0; Try < Count * 2 && Built < Count; ++Try)
            {
                const bool bGrass = Stream.FRand() < 0.7f;
                const FVector2D Position = PointWithin(FVector2D::ZeroVector, Half);
                const float Yaw = Stream.FRandRange(0.f, 360.f);
                const double Scale = Range(0.7, 1.4);
                const uint8 Taken = bGrass ? Cell_Blocked | Cell_Water | Cell_Road : Cell_Blocked;
                if (Plan.FlagsAt(Position) & Taken) { continue; }
                Plan.Objects.Add({ bGrass ? EMapObjectKind::GrassTuft : EMapObjectKind::Pebble, Position, Yaw,
                    (bGrass ? FVector(40, 40, 35) : FVector(30, 30, 15)) * Scale });
                ++Built;
            }
        }

        FMapPlan& Plan;
        const FMapRules& Rules;
        FRandomStream& Stream;
        const double Half;
        int32 Blockers = 0;
        int32 BucketSide = 1;
        TArray<TArray<int32>> Buckets;
        TArray<FPlaced> Placed;
        TArray<FMapFootprint> RouteLine;
        TArray<FVector2D> Torches;
    };
}

void MapLayers::PlanObjects(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream)
{
    FScatter(Plan, Rules, Stream).Run();
}

void MapLayers::StampCells(FMapPlan& Plan, const FMapObject& Object)
{
    for (const FMapFootprint& Print : MapFootprints(Object))
    {
        if (IsBlockingKind(Object.Kind)) { ForEachBlockedCell(Plan, Print, [&Plan](int32 Index) { Plan.Flags[Index] |= Cell_Blocked; }); }
        else if (IsSlowingKind(Object.Kind)) { ForEachCell(Plan, Print, [&Plan](int32 Index) { Plan.Flags[Index] |= Cell_Slow; }); }
    }
}

void MapLayers::OpenSealedAreas(FMapPlan& Plan)
{
    const int32 Side = Plan.FlagSide();
    // Every round removes at least one blocker, so this ends.
    for (;;)
    {
        const TArray<bool> Reached = ReachableCells(Plan);
        TArray<int32> Breaching, Bordering;
        for (int32 i = 0; i < Plan.Objects.Num(); ++i)
        {
            if (!IsBlockingKind(Plan.Objects[i].Kind)) { continue; }
            bool bSealed = false, bReached = false;
            for (const FMapFootprint& Print : MapFootprints(Plan.Objects[i]))
            {
                ForEachBlockedCell(Plan, Print, [&Plan, &Reached, &bSealed, &bReached, Side](int32 Index)
                {
                    const int32 X = Index / Side;
                    const int32 Y = Index % Side;
                    const int32 Neighbours[] = { X > 0 ? Index - Side : Index, X + 1 < Side ? Index + Side : Index,
                        Y > 0 ? Index - 1 : Index, Y + 1 < Side ? Index + 1 : Index };
                    for (const int32 Next : Neighbours)
                    {
                        if (Plan.Flags[Next] & Cell_Blocked) { continue; }
                        (Reached[Next] ? bReached : bSealed) = true;
                    }
                });
            }
            if (bSealed) { (bReached ? Breaching : Bordering).Add(i); }
        }

        // Prefer the blockers that stand between cut-off and open ground; otherwise eat into the cut-off side.
        const TArray<int32>& Remove = Breaching.Num() > 0 ? Breaching : Bordering;
        if (Remove.Num() == 0) { return; }
        for (int32 i = Remove.Num() - 1; i >= 0; --i) { Plan.Objects.RemoveAt(Remove[i]); }

        for (uint8& Cell : Plan.Flags) { Cell &= ~Cell_Blocked; }
        for (const FMapObject& Object : Plan.Objects)
        {
            if (!IsBlockingKind(Object.Kind)) { continue; }
            for (const FMapFootprint& Print : MapFootprints(Object))
            {
                ForEachBlockedCell(Plan, Print, [&Plan](int32 Index) { Plan.Flags[Index] |= Cell_Blocked; });
            }
        }
    }
}
