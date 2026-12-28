#pragma once

#include "CoreMinimal.h"
#include "Map/MapPlan.h"

// The sandbox's fixed 50 x 50 m map: one of each thing to test. +X is north (the enemy's end), +Y east.

// The same plan every call; heights, cells and objects written by hand.
SKIRMISHSANDBOX_API FMapPlan PlanTestCourse(const FMapRules& Rules);
// Where the player's Group starts.
SKIRMISHSANDBOX_API FVector2D TestCourseStart();
// Where the Index-th of Count enemy Groups starts: one takes the middle, two the sides, three all.
SKIRMISHSANDBOX_API FVector2D TestCourseFoeSpot(int32 Index, int32 Count);
