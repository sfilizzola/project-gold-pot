#pragma once

#include "Map/MapPlan.h"

// The planner's layers, run in order by PlanMap. All randomness comes from the one stream passed through.
namespace MapLayers
{
    // Layers 0-2: start zones, the route between them, hills, road and water.
    // Fills Heights, Flags, Route and StartZones of a plan whose sizes are already set.
    void PlanTerrain(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream);

    void PlanForests(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream);

    // Layers 3-5: blockers, slow patches and decoration. Fills Objects and adds Cell_Blocked and Cell_Slow.
    void PlanObjects(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream);

    // Per flag cell: not blocked and reachable from the middle of zone 0.
    TArray<bool> ReachableCells(const FMapPlan& Plan);

    // Marks the cells a hand-placed object closes (blockers) or slows (patches), as the scatter does.
    void StampCells(FMapPlan& Plan, const FMapObject& Object);

    // The last resort: removes blockers around cut-off ground until the plan is fully connected.
    void OpenSealedAreas(FMapPlan& Plan);
}
