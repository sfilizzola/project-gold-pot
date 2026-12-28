#pragma once

#include "CoreMinimal.h"

class ASkirmishCharacter;
struct FHitResult;

// What the fighting and the sight both ask of the battlefield.
struct FSkirmishPine
{
    FVector2D At;
    double RadiusCm;
};

double SkirmishBodyRadiusCm(const ASkirmishCharacter& Character);
// Between the edges of two bodies, over the ground; 0 when they touch.
double SkirmishGapCm(const ASkirmishCharacter& A, const ASkirmishCharacter& B);
double SkirmishFeetZ(const ASkirmishCharacter& Character);
// The map's pines, and any actor tagged "SkirmishPine".
TArray<FSkirmishPine> SkirmishGatherPines(UWorld* World);
// A pine on the line between them, or close to the one aimed at.
bool SkirmishInTrees(TConstArrayView<FSkirmishPine> Pines, const FVector& From, const FVector& Target, double NearCm);
// Whether something solid stands between the figure's eyes and Point; Hit is where.
bool SkirmishEyeBlocked(UWorld* World, const ASkirmishCharacter& From, const FVector& Point, FHitResult& Hit);
// Bodies and pines ignore this trace, so only what stops a shot, and hides, is left.
bool SkirmishShotBlocked(UWorld* World, const ASkirmishCharacter& From, const ASkirmishCharacter& Target);
