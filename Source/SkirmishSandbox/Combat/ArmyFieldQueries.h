#pragma once

#include "CoreMinimal.h"

class ASandboxDummy;
struct FHitResult;

// What the fighting and the sight both ask of the battlefield.
struct FArmyPine
{
    FVector2D At;
    double RadiusCm;
};

double ArmyBodyRadiusCm(const ASandboxDummy& Dummy);
double ArmyFeetZ(const ASandboxDummy& Dummy);
// The map's pines, and any actor tagged "SandboxPine".
TArray<FArmyPine> ArmyGatherPines(UWorld* World);
// A pine on the line between them, or close to the one aimed at.
bool ArmyInTrees(TConstArrayView<FArmyPine> Pines, const FVector& From, const FVector& Target, double NearCm);
// Whether something solid stands between the figure's eyes and Point; Hit is where.
bool ArmyEyeBlocked(UWorld* World, const ASandboxDummy& From, const FVector& Point, FHitResult& Hit);
// Bodies and pines ignore this trace, so only what stops a shot, and hides, is left.
bool ArmyShotBlocked(UWorld* World, const ASandboxDummy& From, const ASandboxDummy& Target);
