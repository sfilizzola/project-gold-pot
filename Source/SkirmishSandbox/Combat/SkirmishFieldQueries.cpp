#include "Combat/SkirmishFieldQueries.h"
#include "Map/GeneratedMap.h"
#include "Characters/SkirmishCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

namespace
{
    // A tree placed by hand hides this much ground round it.
    constexpr double PlacedPineCm = 50.0;
}

double SkirmishBodyRadiusCm(const ASkirmishCharacter& Character) { return Character.GetCapsuleComponent()->GetScaledCapsuleRadius(); }
double SkirmishGapCm(const ASkirmishCharacter& A, const ASkirmishCharacter& B)
{
    return FMath::Max(0.0, FVector::Dist2D(A.GetActorLocation(), B.GetActorLocation()) - SkirmishBodyRadiusCm(A) - SkirmishBodyRadiusCm(B));
}
double SkirmishFeetZ(const ASkirmishCharacter& Character) { return Character.GetActorLocation().Z - Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }

TArray<FSkirmishPine> SkirmishGatherPines(UWorld* World)
{
    TArray<FSkirmishPine> Pines;
    if (const AGeneratedMap* Map = AGeneratedMap::Find(World))
    {
        for (const FMapObject& Object : Map->GetPlan().Objects)
        {
            if (IsTreeKind(Object.Kind)) { Pines.Add({ Object.Position, 0.5 * FMath::Min(Object.Size.X, Object.Size.Y) }); }
        }
    }
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (It->ActorHasTag(TEXT("SkirmishPine"))) { Pines.Add({ FVector2D(It->GetActorLocation()), PlacedPineCm }); }
    }
    return Pines;
}

bool SkirmishInTrees(TConstArrayView<FSkirmishPine> Pines, const FVector& From, const FVector& Target, double NearCm)
{
    const FVector A(From.X, From.Y, 0.0), B(Target.X, Target.Y, 0.0);
    // Reject distant trees cheaply before the segment test on densely wooded maps.
    const double MinX = FMath::Min(A.X, B.X - NearCm), MaxX = FMath::Max(A.X, B.X + NearCm);
    const double MinY = FMath::Min(A.Y, B.Y - NearCm), MaxY = FMath::Max(A.Y, B.Y + NearCm);
    for (const FSkirmishPine& Pine : Pines)
    {
        if (Pine.At.X < MinX - Pine.RadiusCm || Pine.At.X > MaxX + Pine.RadiusCm ||
            Pine.At.Y < MinY - Pine.RadiusCm || Pine.At.Y > MaxY + Pine.RadiusCm) { continue; }
        const FVector At(Pine.At.X, Pine.At.Y, 0.0);
        if (FMath::PointDistToSegment(At, A, B) <= Pine.RadiusCm || FVector::Dist(At, B) <= NearCm + Pine.RadiusCm) { return true; }
    }
    return false;
}

bool SkirmishEyeBlocked(UWorld* World, const ASkirmishCharacter& From, const FVector& Point, FHitResult& Hit)
{
    const FVector Eye = From.GetActorLocation() + FVector(0, 0, 0.5 * From.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    return World->LineTraceSingleByChannel(Hit, Eye, Point, ECC_Visibility,
        FCollisionQueryParams(SCENE_QUERY_STAT(SkirmishShot), false, &From));
}

bool SkirmishShotBlocked(UWorld* World, const ASkirmishCharacter& From, const ASkirmishCharacter& Target)
{
    FHitResult Hit;
    return SkirmishEyeBlocked(World, From, Target.GetActorLocation(), Hit);
}
