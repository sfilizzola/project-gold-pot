#include "MapPath.h"

namespace
{
    // A blocked cell this close to a footprint was blocked by it (thin things are widened to a cell's half diagonal).
    constexpr double ExplainedCm = 72.0;

    double PathPointGap(const FVector2D& P, const FMapFootprint& Print)
    {
        const FVector2D Local = (P - Print.Centre).GetRotated(-Print.YawDegrees);
        const FVector2D Outside(FMath::Max(FMath::Abs(Local.X) - Print.HalfExtent.X, 0.0), FMath::Max(FMath::Abs(Local.Y) - Print.HalfExtent.Y, 0.0));
        return Outside.Size();
    }
}

FMapPathfinder::FMapPathfinder(const FMapPlan& Plan, float SlowSpeedFactor)
{
    static uint32 LastSerial = 0;
    Serial = ++LastSerial;
    SlowCost = 1.0 / FMath::Clamp<double>(SlowSpeedFactor, 0.05, 1.0);
    if (Plan.FlagSide() < 1 || Plan.Flags.Num() != Plan.FlagSide() * Plan.FlagSide()) { return; }
    Side = Plan.FlagSide();
    Half = 0.5 * Plan.SizeCm;
    Cell = Plan.FlagCellCm;
    Flags = Plan.Flags;

    for (const FMapObject& Object : Plan.Objects)
    {
        if (IsBlockingKind(Object.Kind)) { Blockers.Append(MapFootprints(Object)); }
    }

    TBitArray<> Explained(false, Side * Side);
    for (const FMapFootprint& Print : Blockers)
    {
        const double Reach = Print.HalfExtent.Size() + ExplainedCm;
        const int32 Low = CellAt(Print.Centre - FVector2D(Reach, Reach)), High = CellAt(Print.Centre + FVector2D(Reach, Reach));
        for (int32 X = Low / Side; X <= High / Side; ++X)
        {
            for (int32 Y = Low % Side; Y <= High % Side; ++Y)
            {
                if (PathPointGap(CellCentre(X * Side + Y), Print) <= ExplainedCm) { Explained[X * Side + Y] = true; }
            }
        }
    }
    for (int32 i = 0; i < Flags.Num(); ++i)
    {
        if ((Flags[i] & Cell_Blocked) && !Explained[i]) { Blockers.Add({ CellCentre(i), FVector2D(0.5 * Cell, 0.5 * Cell), 0.f }); }
    }
}

FVector2D FMapPathfinder::CellCentre(int32 Index) const
{
    return FVector2D(-Half + (Index / Side + 0.5) * Cell, -Half + (Index % Side + 0.5) * Cell);
}

int32 FMapPathfinder::CellAt(FVector2D P) const
{
    const int32 X = FMath::Clamp(FMath::FloorToInt32((P.X + Half) / Cell), 0, Side - 1);
    const int32 Y = FMath::Clamp(FMath::FloorToInt32((P.Y + Half) / Cell), 0, Side - 1);
    return X * Side + Y;
}

float FMapPathfinder::GapCm(FVector2D P) const
{
    if (Side == 0) { return TNumericLimits<float>::Max(); }
    double Gap = Half - FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y));
    for (const FMapFootprint& Print : Blockers)
    {
        if (FVector2D::Distance(P, Print.Centre) - Print.HalfExtent.Size() < Gap) { Gap = FMath::Min(Gap, PathPointGap(P, Print)); }
    }
    return static_cast<float>(Gap);
}

float FMapPathfinder::ClearanceFrom(FVector2D From, float ClearanceCm) const
{
    return FMath::Clamp(GapCm(From) - 1.f, 0.5f * ClearanceCm, ClearanceCm);
}

bool FMapPathfinder::IsUnblocked(FVector2D From, FVector2D To, float Clearance) const
{
    // At least a touch, so that no clearance still means not through a blocker.
    const double Need = FMath::Max(Clearance - 0.5, 1.0);
    const double Edge = Half - Need;
    if (FMath::Max(FMath::Abs(From.X), FMath::Abs(From.Y)) > Edge || FMath::Max(FMath::Abs(To.X), FMath::Abs(To.Y)) > Edge) { return false; }

    const FVector2D Delta = To - From;
    const double Length = Delta.Size();
    const FMapFootprint Line{ (From + To) * 0.5, FVector2D(0.5 * Length, 0),
        static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X))) };
    for (const FMapFootprint& Print : Blockers)
    {
        const double Reach = Need + Print.HalfExtent.Size();
        if (FMath::PointDistToSegment(FVector(Print.Centre, 0), FVector(From, 0), FVector(To, 0)) > Reach) { continue; }
        if (FootprintGapCm(Line, Print) < Need) { return false; }
    }
    return true;
}

double FMapPathfinder::SlowCm(FVector2D From, FVector2D To) const
{
    // Cell by cell along the line: T runs 0..1 and stops at every grid line.
    const FVector2D Delta = To - From;
    const auto FirstCrossing = [this](double Start, double Move)
    {
        if (FMath::IsNearlyZero(Move)) { return TNumericLimits<double>::Max(); }
        const double Grid = (Start + Half) / Cell;
        const double Line = (Move > 0 ? FMath::FloorToDouble(Grid) + 1.0 : FMath::CeilToDouble(Grid) - 1.0) * Cell - Half;
        return (Line - Start) / Move;
    };
    double NextX = FirstCrossing(From.X, Delta.X), NextY = FirstCrossing(From.Y, Delta.Y);
    const double StepX = FMath::IsNearlyZero(Delta.X) ? 0.0 : Cell / FMath::Abs(Delta.X);
    const double StepY = FMath::IsNearlyZero(Delta.Y) ? 0.0 : Cell / FMath::Abs(Delta.Y);
    double Slow = 0.0;
    for (double T = 0.0; T < 1.0;)
    {
        const double Next = FMath::Min3(NextX, NextY, 1.0);
        if (IsSlow(CellAt(From + Delta * (0.5 * (T + Next))))) { Slow += Next - T; }
        if (NextX <= Next) { NextX += StepX; }
        if (NextY <= Next) { NextY += StepY; }
        T = Next;
    }
    return Slow * Delta.Size();
}

bool FMapPathfinder::IsLineClear(FVector2D From, FVector2D To, float ClearanceCm) const
{
    return Side == 0 || (IsUnblocked(From, To, ClearanceCm) && SlowCm(From, To) <= 0.0);
}

const FMapPathfinder::FGrid& FMapPathfinder::GridFor(int32 Clearance) const
{
    if (const TUniquePtr<FGrid>* Found = Grids.Find(Clearance)) { return **Found; }
    FGrid& Grid = *Grids.Add(Clearance, MakeUnique<FGrid>());
    const int32 Count = Side * Side;
    Grid.Open.Init(true, Count);

    // Clearance 0 is the planner's own grid, which it guarantees to be connected.
    for (int32 i = 0; i < Count; ++i)
    {
        const FVector2D P = CellCentre(i);
        if (Half - FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) < Clearance || (Clearance == 0 && (Flags[i] & Cell_Blocked))) { Grid.Open[i] = false; }
    }
    for (const FMapFootprint& Print : Blockers)
    {
        const double Reach = Print.HalfExtent.Size() + Clearance;
        const int32 Low = CellAt(Print.Centre - FVector2D(Reach, Reach)), High = CellAt(Print.Centre + FVector2D(Reach, Reach));
        for (int32 X = Low / Side; X <= High / Side; ++X)
        {
            for (int32 Y = Low % Side; Y <= High % Side; ++Y)
            {
                const double Gap = PathPointGap(CellCentre(X * Side + Y), Print);
                if (Gap < Clearance || Gap <= 0.0) { Grid.Open[X * Side + Y] = false; }
            }
        }
    }

    // A blocker whose closed strip is narrower than a cell can lie between two open cells.
    Grid.CutX.Init(false, Count);
    Grid.CutY.Init(false, Count);
    for (const FMapFootprint& Print : Blockers)
    {
        if (2.0 * (FMath::Min(Print.HalfExtent.X, Print.HalfExtent.Y) + Clearance) >= Cell + 2.0) { continue; }
        const double Reach = Print.HalfExtent.Size() + Cell;
        const int32 Low = CellAt(Print.Centre - FVector2D(Reach, Reach)), High = CellAt(Print.Centre + FVector2D(Reach, Reach));
        for (int32 X = Low / Side; X <= High / Side; ++X)
        {
            for (int32 Y = Low % Side; Y <= High % Side; ++Y)
            {
                const int32 Index = X * Side + Y;
                const FVector2D P = CellCentre(Index);
                const FMapFootprint AlongX{ P + FVector2D(0.5 * Cell, 0), FVector2D(0.5 * Cell, 0), 0.f };
                const FMapFootprint AlongY{ P + FVector2D(0, 0.5 * Cell), FVector2D(0.5 * Cell, 0), 90.f };
                if (FootprintGapCm(AlongX, Print) < 1.f) { Grid.CutX[Index] = true; }
                if (FootprintGapCm(AlongY, Print) < 1.f) { Grid.CutY[Index] = true; }
            }
        }
    }

    // Without corner cutting, cells joined along X and Y are all there is to reach.
    Grid.Area.Init(INDEX_NONE, Count);
    TArray<int32> Queue;
    int32 Areas = 0, Largest = 0;
    for (int32 Start = 0; Start < Count; ++Start)
    {
        if (!Grid.Open[Start] || Grid.Area[Start] != INDEX_NONE) { continue; }
        Queue.Reset();
        Queue.Add(Start);
        Grid.Area[Start] = Areas;
        for (int32 Read = 0; Read < Queue.Num(); ++Read)
        {
            const int32 X = Queue[Read] / Side, Y = Queue[Read] % Side;
            const int32 Neighbours[] = { X > 0 ? Queue[Read] - Side : INDEX_NONE, X + 1 < Side ? Queue[Read] + Side : INDEX_NONE,
                Y > 0 ? Queue[Read] - 1 : INDEX_NONE, Y + 1 < Side ? Queue[Read] + 1 : INDEX_NONE };
            for (const int32 Next : Neighbours)
            {
                if (Next == INDEX_NONE || !Grid.Open[Next] || Grid.Area[Next] != INDEX_NONE) { continue; }
                if (!CanStep(Grid, Queue[Read], Next / Side - X, Next % Side - Y)) { continue; }
                Grid.Area[Next] = Areas;
                Queue.Add(Next);
            }
        }
        if (Queue.Num() > Largest)
        {
            Largest = Queue.Num();
            Grid.Main = Areas;
        }
        ++Areas;
    }
    return Grid;
}

bool FMapPathfinder::CanStep(const FGrid& Grid, int32 Index, int32 DX, int32 DY) const
{
    if (DY == 0) { return !Grid.CutX[DX > 0 ? Index : Index - Side]; }
    if (DX == 0) { return !Grid.CutY[DY > 0 ? Index : Index - 1]; }
    // Diagonally: both cells beside the step are open, and no side of the square is crossed.
    const int32 ByX = Index + DX * Side, ByY = Index + DY;
    return Grid.Open[ByX] && Grid.Open[ByY] && CanStep(Grid, Index, DX, 0) && CanStep(Grid, Index, 0, DY)
        && CanStep(Grid, ByX, 0, DY) && CanStep(Grid, ByY, DX, 0);
}

int32 FMapPathfinder::NearestCell(FVector2D P, TFunctionRef<bool(int32)> Passes) const
{
    const int32 Centre = CellAt(P);
    const int32 CentreX = Centre / Side, CentreY = Centre % Side;
    int32 Best = INDEX_NONE;
    double BestDistance = TNumericLimits<double>::Max();
    // Square rings outward, until no farther ring can hold anything closer.
    for (int32 Ring = 0; Ring < Side && (Ring - 1) * Cell < BestDistance; ++Ring)
    {
        for (int32 X = CentreX - Ring; X <= CentreX + Ring; ++X)
        {
            if (X < 0 || X >= Side) { continue; }
            const int32 Step = (X == CentreX - Ring || X == CentreX + Ring) ? 1 : FMath::Max(2 * Ring, 1);
            for (int32 Y = CentreY - Ring; Y <= CentreY + Ring; Y += Step)
            {
                if (Y < 0 || Y >= Side) { continue; }
                const int32 Index = X * Side + Y;
                const double Distance = FVector2D::Distance(P, CellCentre(Index));
                if (Distance < BestDistance && Passes(Index))
                {
                    Best = Index;
                    BestDistance = Distance;
                }
            }
        }
    }
    return Best;
}

FVector2D FMapPathfinder::NearestOpen(FVector2D P, float ClearanceCm) const
{
    if (Side == 0) { return P; }
    const double Limit = FMath::Max(Half - ClearanceCm, 0.0);
    const FVector2D Inside(FMath::Clamp(P.X, -Limit, Limit), FMath::Clamp(P.Y, -Limit, Limit));
    // The tightest grid says what can be reached at all; a free point cut off even there is no place to send anyone.
    const FGrid& Base = GridFor(0);
    const auto Reachable = [&Base](int32 Index) { return Base.Area[Index] == Base.Main; };
    const int32 At = CellAt(Inside);
    if (GapCm(Inside) >= ClearanceCm - 0.5f && (Reachable(At) || !Base.Open[At])) { return Inside; }
    const FGrid& Grid = GridFor(FMath::CeilToInt32(ClearanceCm));
    const int32 Found = NearestCell(Inside, [&Grid, &Reachable](int32 Index) { return Grid.Open[Index] && Reachable(Index); });
    return Found == INDEX_NONE ? Inside : CellCentre(Found);
}

FVector2D FMapPathfinder::OpenSpot(FVector2D P, float ClearanceCm, TConstArrayView<FVector> Taken) const
{
    const FVector2D Wanted = NearestOpen(P, ClearanceCm);
    const auto IsFree = [&Taken](const FVector2D& Spot)
    {
        for (const FVector& Other : Taken)
        {
            if (FVector2D::DistSquared(Spot, FVector2D(Other.X, Other.Y)) < FMath::Square(Other.Z)) { return false; }
        }
        return true;
    };
    if (IsFree(Wanted)) { return Wanted; }
    for (int32 Ring = 1; Ring <= 8; ++Ring)
    {
        for (int32 Turn = 0; Turn < 12; ++Turn)
        {
            const FVector2D Spot = Wanted + FVector2D(100.0 * Ring, 0).GetRotated(30.0 * Turn);
            if (IsFree(Spot) && NearestOpen(Spot, ClearanceCm).Equals(Spot, 0.1)) { return Spot; }
        }
    }
    return Wanted;
}

bool FMapPathfinder::Find(FVector2D From, FVector2D To, float ClearanceCm, TArray<FVector2D>& OutPoints) const
{
    OutPoints.Reset();
    if (Side == 0)
    {
        OutPoints.Add(To);
        return true;
    }
    const FVector2D Goal = NearestOpen(To, ClearanceCm);
    if (IsLineClear(From, Goal, ClearanceFrom(From, ClearanceCm)))
    {
        OutPoints.Add(Goal);
        return true;
    }
    // The full clearance, then less margin, then the planner's grid.
    const int32 Full = FMath::CeilToInt32(ClearanceCm);
    for (const int32 Clearance : { Full, FMath::Max(Full - 30, 0), 0 })
    {
        if (FindAt(From, Goal, Clearance, OutPoints)) { return true; }
    }
    return false;
}

bool FMapPathfinder::FindAt(FVector2D From, FVector2D To, int32 Clearance, TArray<FVector2D>& OutPoints) const
{
    const FGrid& Grid = GridFor(Clearance);

    // The cell standing for a point: its own if open and in view of it, else the nearest open one that is (the way
    // there is short, so far cells are not worth testing).
    const auto CellFor = [this, &Grid, Clearance](FVector2D P, TFunctionRef<bool(int32)> Wanted)
    {
        const int32 Own = CellAt(P);
        if (Wanted(Own) && IsUnblocked(P, CellCentre(Own), 0.f)) { return Own; }
        const float Need = ClearanceFrom(P, static_cast<float>(Clearance));
        return NearestCell(P, [this, &Wanted, P, Need](int32 Index)
        {
            return Wanted(Index) && FVector2D::Distance(P, CellCentre(Index)) < 500.0 && IsUnblocked(P, CellCentre(Index), Need);
        });
    };

    const int32 Goal = CellFor(To, [&Grid](int32 Index) { return static_cast<bool>(Grid.Open[Index]); });
    if (Goal == INDEX_NONE) { return false; }
    const int32 Area = Grid.Area[Goal];
    const auto Joined = [&Grid, Area](int32 Index) { return Grid.Area[Index] == Area; };
    int32 Start = CellFor(From, Joined);
    // A unit overlapping a blocker sees no cell: leave by the nearest.
    if (Start == INDEX_NONE && FMath::Max(FMath::Abs(From.X), FMath::Abs(From.Y)) <= Half && GapCm(From) <= 0.f) { Start = NearestCell(From, Joined); }
    if (Start == INDEX_NONE) { return false; }

    const int32 Count = Side * Side;
    if (Seen.Num() != Count)
    {
        Costs.SetNumUninitialized(Count);
        Parents.SetNumUninitialized(Count);
        Seen.Init(0, Count);
        Closed.Init(0, Count);
    }
    ++Search;

    struct FNode
    {
        double Total;
        int32 Index;
        bool operator<(const FNode& Other) const { return Total < Other.Total; }
    };
    const int32 GoalX = Goal / Side, GoalY = Goal % Side;
    const auto Remaining = [this, GoalX, GoalY](int32 X, int32 Y)
    {
        const int32 DX = FMath::Abs(X - GoalX), DY = FMath::Abs(Y - GoalY);
        return Cell * (FMath::Max(DX, DY) + (UE_DOUBLE_SQRT_2 - 1.0) * FMath::Min(DX, DY));
    };

    TArray<FNode> Heap;
    Heap.Reserve(1024);
    Costs[Start] = 0.0;
    Parents[Start] = INDEX_NONE;
    Seen[Start] = Search;
    Heap.HeapPush({ Remaining(Start / Side, Start % Side), Start });
    while (Heap.Num() > 0)
    {
        FNode Node;
        Heap.HeapPop(Node, EAllowShrinking::No);
        if (Node.Index == Goal) { break; }
        if (Closed[Node.Index] == Search) { continue; }
        Closed[Node.Index] = Search;
        const int32 X = Node.Index / Side, Y = Node.Index % Side;
        for (int32 DX = -1; DX <= 1; ++DX)
        {
            for (int32 DY = -1; DY <= 1; ++DY)
            {
                if ((DX == 0 && DY == 0) || X + DX < 0 || X + DX >= Side || Y + DY < 0 || Y + DY >= Side) { continue; }
                const int32 Next = (X + DX) * Side + Y + DY;
                if (!Grid.Open[Next] || Closed[Next] == Search) { continue; }
                if (!CanStep(Grid, Node.Index, DX, DY)) { continue; }
                const double Length = Cell * (DX != 0 && DY != 0 ? UE_DOUBLE_SQRT_2 : 1.0);
                const double Weight = 0.5 * ((IsSlow(Node.Index) ? SlowCost : 1.0) + (IsSlow(Next) ? SlowCost : 1.0));
                const double Cost = Costs[Node.Index] + Length * Weight;
                if (Seen[Next] == Search && Costs[Next] <= Cost) { continue; }
                Seen[Next] = Search;
                Costs[Next] = Cost;
                Parents[Next] = Node.Index;
                Heap.HeapPush({ Cost + Remaining(X + DX, Y + DY), Next });
            }
        }
    }
    if (Seen[Goal] != Search) { return false; }

    TArray<FVector2D> Walk;
    for (int32 Index = Goal; Index != INDEX_NONE; Index = Parents[Index]) { Walk.Add(CellCentre(Index)); }
    Algo::Reverse(Walk);
    Walk.Add(To);

    // String pull: from each corner, skip ahead while the straight line wades no farther than the walk it replaces
    // (being straight, it is never longer).
    TArray<double> Along;   // slow distance walked from From to each point
    Along.Reserve(Walk.Num());
    FVector2D Previous = From;
    double Total = 0.0;
    for (const FVector2D& P : Walk)
    {
        Total += SlowCm(Previous, P);
        Along.Add(Total);
        Previous = P;
    }
    OutPoints.Reset();
    FVector2D Corner = From;
    double CornerSlow = 0.0;
    for (int32 i = 0; i < Walk.Num();)
    {
        const float Need = ClearanceFrom(Corner, static_cast<float>(Clearance));
        int32 j = i;
        while (j + 1 < Walk.Num() && IsUnblocked(Corner, Walk[j + 1], Need) && SlowCm(Corner, Walk[j + 1]) <= Along[j + 1] - CornerSlow + 1.0) { ++j; }
        Corner = Walk[j];
        CornerSlow = Along[j];
        OutPoints.Add(Corner);
        i = j + 1;
    }
    return true;
}
