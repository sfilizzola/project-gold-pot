#pragma once

#include "CoreMinimal.h"
#include "Containers/StaticArray.h"
#include "Map/MapPlan.h"

// Paths over a planned map: plain data, no actors. Clearance is how far (cm) a unit's centre keeps from blockers and
// the map edge, measured against the blockers' true footprints, so a passage of G cm stays open while
// G - 2 x clearance is at least a grid cell's diagonal (141 cm).
// Besides the plan's own blockers there are blocks (SetBlocks), which come and go during a match. Unlike the planner's
// gaps, those between blocks may be too narrow for a unit, so no path squeezes past a block closer than the body allows.
//
// Beside, where a function takes it, is the centre of a block the unit means to walk right up to: only the body's own
// radius is kept from that one.
class SKIRMISHSANDBOX_API FMapPathfinder
{
public:
    // The part of a clearance that is spare room rather than the body's radius.
    static constexpr float MarginCm = 30.f;

    // Copies what it needs, so it does not depend on Plan afterwards. For a unit that ignores slow ground only water is slow.
    FMapPathfinder(const FMapPlan& Plan, float SlowSpeedFactor, bool bIgnoresSlow = false);
    FMapPathfinder(const FMapPathfinder&) = delete;
    FMapPathfinder& operator=(const FMapPathfinder&) = delete;

    // Replaces all blocks. The plan's grids are kept; what depends on the blocks is redone when next asked for.
    void SetBlocks(TArray<FMapFootprint> InBlocks);

    // No blocked and no slow cell on the way.
    bool IsLineClear(FVector2D From, FVector2D To, float ClearanceCm, const FVector2D* Beside = nullptr) const;
    // No blocker on the way; slow ground does not count.
    bool IsWayOpen(FVector2D From, FVector2D To, float ClearanceCm, const FVector2D* Beside = nullptr) const
    {
        return Side == 0 || IsUnblocked(From, To, { ClearanceCm, ClearanceCm }, Beside);
    }
    // P itself if a unit can stand there and some route leads to it, else the closest spot where one can. Always
    // inside the map.
    FVector2D NearestOpen(FVector2D P, float ClearanceCm, const FVector2D* Beside = nullptr) const;
    // Whether NearestOpen leaves P where it is, to within ToleranceCm on each axis.
    bool IsOpen(const FVector2D& P, float ClearanceCm, const FVector2D* Beside, double ToleranceCm) const
    {
        return NearestOpen(P, ClearanceCm, Beside).Equals(P, ToleranceCm);
    }
    // Waypoints after From, ending at NearestOpen(To). Where the clearance closes the only way, a tighter route to the
    // same goal is given. False only if the goal cannot be reached at all.
    bool Find(FVector2D From, FVector2D To, float ClearanceCm, TArray<FVector2D>& OutPoints, const FVector2D* Beside = nullptr) const;

    // Distance from P to the nearest blocker, block or map edge (0 or less inside one).
    float GapCm(FVector2D P) const;
    // The clearance to test a line from From with: a unit already inside its margin may move along or away from a blocker.
    float ClearanceFrom(FVector2D From, float ClearanceCm, const FVector2D* Beside = nullptr) const;
    // NearestOpen(P), moved aside as needed to keep each taken spot's distance. Taken: X, Y and that distance.
    FVector2D OpenSpot(FVector2D P, float ClearanceCm, TConstArrayView<FVector> Taken) const;
    // Different for every pathfinder ever made, so that cached paths can tell that the map changed.
    uint32 GetSerial() const { return Serial; }

private:
    // How far to keep from the plan's blockers (and the map edge) and from blocks. The first may be less than the body
    // needs, where only the planner's own grid connects; the second never is.
    struct FRoom
    {
        float Walls;
        float Blocks;
    };

    struct FGrid
    {
        TBitArray<> Open;
        // Which connected open area each cell is in, INDEX_NONE where closed, and the largest of them.
        TArray<int32> Area;
        int32 Main = INDEX_NONE;
        // Steps to the next cell along X or Y that would cross a blocker too thin to close a cell.
        TBitArray<> CutX, CutY;
    };

    // The open cells with the plan's blockers alone, and with the blocks as well (this one has its areas filled in).
    const FGrid& PlanGrid(int32 Clearance) const;
    const FGrid& GridFor(FRoom Room) const;
    // Closes what a blocker and Clearance round it cover.
    void Stamp(FGrid& Grid, const FMapFootprint& Print, int32 Clearance) const;
    void FillAreas(FGrid& Grid) const;
    // The search levels for a clearance, roomiest first: all of it, no spare room, then the planner's grid.
    static TStaticArray<FRoom, 3> Levels(float ClearanceCm);
    double WallGap(FVector2D P) const;
    double BlockGap(FVector2D P, const FVector2D* Beside) const;
    // Room, or what is left of it at From: a unit already inside a margin may move along or away.
    FRoom RoomFrom(FVector2D From, FRoom Room, const FVector2D* Beside) const;
    FVector2D CellCentre(int32 Index) const;
    int32 CellAt(FVector2D P) const;
    // True if the step from the open cell Index to its neighbour crosses no thin blocker and, diagonally, cuts no corner.
    bool CanStep(const FGrid& Grid, int32 Index, int32 DX, int32 DY) const;
    bool IsSlow(int32 Index) const { return (Flags[Index] & SlowFlags) != 0; }
    // Nothing within Room of the segment.
    bool IsUnblocked(FVector2D From, FVector2D To, FRoom Room, const FVector2D* Beside) const;
    // How much of the segment lies on slow ground.
    double SlowCm(FVector2D From, FVector2D To) const;
    // The closest cell to P that passes, or INDEX_NONE.
    int32 NearestCell(FVector2D P, TFunctionRef<bool(int32)> Passes) const;
    bool FindAt(FVector2D From, FVector2D To, FRoom Room, TArray<FVector2D>& OutPoints, const FVector2D* Beside) const;

    int32 Side = 0;
    double Half = 0.0;
    double Cell = 0.0;
    double SlowCost = 1.0;
    uint8 SlowFlags = 0;
    uint32 Serial = 0;
    TArray<uint8> Flags;
    // Footprints of the blocking objects, plus a square for any blocked cell no object explains.
    TArray<FMapFootprint> Blockers;
    TArray<FMapFootprint> Blocks;
    // One dilated grid per clearance, built when first asked for. Those with the blocks in are keyed by both parts of
    // the room and dropped when the blocks change.
    mutable TMap<int32, TUniquePtr<FGrid>> PlanGrids;
    mutable TMap<FIntPoint, TUniquePtr<FGrid>> Grids;
    // A* working memory, kept between calls. A cell's values count only if its stamp matches the search.
    mutable TArray<double> Costs;
    mutable TArray<int32> Parents;
    mutable TArray<uint32> Seen, Closed;
    mutable uint32 Search = 0;
};
