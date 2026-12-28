#include "Combat/ArmyFieldQueries.h"
#include "Map/GeneratedMap.h"
#include "Characters/SandboxDummy.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    // A tree placed by hand hides this much ground round it.
    constexpr double PlacedPineCm = 50.0;
}

double ArmyBodyRadiusCm(const ASandboxDummy& Dummy) { return Dummy.GetCapsuleComponent()->GetScaledCapsuleRadius(); }
double ArmyFeetZ(const ASandboxDummy& Dummy) { return Dummy.GetActorLocation().Z - Dummy.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }

TArray<FArmyPine> ArmyGatherPines(UWorld* World)
{
    TArray<FArmyPine> Pines;
    if (const AGeneratedMap* Map = AGeneratedMap::Find(World))
    {
        for (const FMapObject& Object : Map->GetPlan().Objects)
        {
            if (Object.Kind == EMapObjectKind::Pine) { Pines.Add({ Object.Position, 0.5 * FMath::Min(Object.Size.X, Object.Size.Y) }); }
        }
    }
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (It->ActorHasTag(TEXT("SandboxPine"))) { Pines.Add({ FVector2D(It->GetActorLocation()), PlacedPineCm }); }
    }
    return Pines;
}

bool ArmyInTrees(TConstArrayView<FArmyPine> Pines, const FVector& From, const FVector& Target, double NearCm)
{
    const FVector A(From.X, From.Y, 0.0), B(Target.X, Target.Y, 0.0);
    for (const FArmyPine& Pine : Pines)
    {
        const FVector At(Pine.At.X, Pine.At.Y, 0.0);
        if (FMath::PointDistToSegment(At, A, B) <= Pine.RadiusCm || FVector::Dist(At, B) <= NearCm + Pine.RadiusCm) { return true; }
    }
    return false;
}

bool ArmyEyeBlocked(UWorld* World, const ASandboxDummy& From, const FVector& Point, FHitResult& Hit)
{
    const FVector Eye = From.GetActorLocation() + FVector(0, 0, 0.5 * From.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    return World->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(ArmyShot), false, &From));
}

bool ArmyShotBlocked(UWorld* World, const ASandboxDummy& From, const ASandboxDummy& Target)
{
    FHitResult Hit;
    return ArmyEyeBlocked(World, From, Target.GetActorLocation(), Hit);
}
