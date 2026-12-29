#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// Sight under the new army rules, with no world or actors: the caller measures the map.

// What the caller knows about one observer and one enemy Group.
struct FSkirmishSightContext
{
    double DistanceCm = 0.0;
    bool bBlocked = false;        // a wall, rock or hill between them
    bool bTrees = false;          // the target is among trees, or trees are in the way
    bool bObserverHigher = false;
    bool bContact = false;        // close combat
};

// Whether one that sees SightCm in the open spots it. A Team sees an enemy if any of its Groups does.
SKIRMISHSANDBOX_API bool SkirmishSpots(double SightCm, const FSkirmishSightContext& Context,
    const FArmySightRules& Rules);

// What one Team knows about one enemy Group. The caller keeps one per enemy and drops it when the Group dies.
struct SKIRMISHSANDBOX_API FSkirmishKnowledge
{
    bool bVisible = false;
    float RevealLeft = 0.f;
    float MarkerLeft = 0.f;
    FVector2D LastSeen = FVector2D::ZeroVector;

    bool HasMarker() const { return !bVisible && MarkerLeft > 0.f; }

    // bSpotted: any Group of the Team spots it now. bAttacked: it struck since the last update.
    void Update(float DeltaSeconds, bool bSpotted, bool bAttacked, const FVector2D& Position, const FArmySightRules& Rules);
};
