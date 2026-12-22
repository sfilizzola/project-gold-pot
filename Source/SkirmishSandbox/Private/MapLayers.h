#pragma once

#include "MapPlan.h"

// The planner's layers, run in order by PlanMap. All randomness comes from the one stream passed through.
namespace MapLayers
{
    // Layers 0-2: start zones, the route between them, hills, road and water.
    // Fills Heights, Flags, Route and StartZones of a plan whose sizes are already set.
    void PlanTerrain(FMapPlan& Plan, const FMapRules& Rules, FRandomStream& Stream);
}
