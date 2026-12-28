#include "Player/SkirmishCamera.h"
#include "Movement/SkirmishFormation.h"

namespace
{
    float Zoomed(const FSkirmishCameraShotRules& Shot, float Default, float Zoom)
    {
        Zoom = FMath::Clamp(Zoom, -1.f, 1.f);
        return FMath::Lerp(Default, Zoom > 0.f ? Shot.MaxDistance : Shot.MinDistance, FMath::Abs(Zoom));
    }
}

float SkirmishTacticalDistance(const FSkirmishCameraRules& Rules, float Zoom)
{
    return Zoomed(Rules.Tactical, FMath::Clamp(Rules.Tactical.Distance, Rules.Tactical.MinDistance, Rules.Tactical.MaxDistance), Zoom);
}

FSkirmishCameraFraming SkirmishCameraFraming(const FSkirmishCameraRules& Rules, int32 Members, float Scale, float Zoom)
{
    const bool bLone = Members <= 1;
    const FSkirmishCameraShotRules& Shot = bLone ? Rules.Lone : Rules.Formation;

    float Default = Shot.Distance;
    if (bLone)
    {
        Default *= 0.7f + 0.3f * Scale;   // a bigger body sits a little farther
    }
    else
    {
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members, SkirmishSpacingCm * Scale);
        FVector2D Centre = FVector2D::ZeroVector;
        for (const FVector2D& Offset : Offsets) { Centre += Offset / Offsets.Num(); }
        double Radius = 0.0;
        for (const FVector2D& Offset : Offsets) { Radius = FMath::Max(Radius, FVector2D::Distance(Offset, Centre)); }
        Default += 0.9f * static_cast<float>(Radius);
    }
    Default = FMath::Clamp(Default, Shot.MinDistance, Shot.MaxDistance);

    FSkirmishCameraFraming Framing;
    Framing.Distance = Zoomed(Shot, Default, Zoom);
    Framing.PitchDeg = Shot.PitchDeg;
    Framing.SocketOffset = FVector(0.0, Shot.ShoulderCm * Scale, Shot.Lift * Framing.Distance);
    return Framing;
}

FVector SkirmishCameraFocus(const FSkirmishCameraRules& Rules, const TArray<FVector>& Members, float Scale)
{
    if (Members.Num() <= 1) { return FVector::ZeroVector; }
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Scale);
    FVector Focus = FVector::ZeroVector;
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        // Measured by distance alone, so turning the anchor does not move the limit.
        const FVector FromAnchor = (Members[i] - Members[0]) * FVector(1.0, 1.0, 0.0);
        Focus += FromAnchor.GetClampedToMaxSize(Offsets[i].Size() + Rules.StragglerSlackCm) / Members.Num();
    }
    return Focus;
}
