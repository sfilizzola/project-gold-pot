#pragma once

#include "CoreMinimal.h"
#include "ArmyMatch.h"
#include "ArmySight.h"
#include "Components/ActorComponent.h"
#include "ArmySightComponent.generated.h"

class ASandboxDummy;
class UGroupCommandComponent;

// Where an enemy was last seen, and how much of the marker is left (1 new, 0 gone).
struct FArmyMarker
{
    FVector At = FVector::ZeroVector;
    float Fade = 1.f;
};

// What each of two Teams sees of the other. It marks every figure seen or hidden; whatever picks, draws or avoids an
// enemy reads the mark.
UCLASS()
class SKIRMISHSANDBOX_API UArmySightComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // New Teams took the field: forget everything and look at once. Side 0 is the player's.
    void SetSides(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy);
    // Call once a frame; it looks several times a second.
    void Advance(float DeltaSeconds);
    void Refresh(float DeltaSeconds);
    // That Group struck: the other Team sees it for a while.
    void NoteAttack(int32 Side, int32 Group);
    // A blow landed, which restarts the quiet spell.
    void NoteBlow() { bBlowLanded = true; }
    // The markers of the other side's Groups that ViewerSide has lost.
    TArray<FArmyMarker> GetMarkers(int32 ViewerSide) const;

    // Everyone sees everyone (tests, and the -SandboxRevealAll flag).
    bool bRevealAll = false;
    // The unit sandbox: a long quiet spell reveals nobody.
    bool bNoQuietReveal = false;
    const FArmyQuietClock& GetQuiet() const { return Quiet; }

private:
    struct FWatched
    {
        FArmyKnowledge Knowledge;
        bool bAttacked = false;
        bool bEverSeen = false;
    };

    UPROPERTY()
    TObjectPtr<UGroupCommandComponent> Sides[2];
    // By side and Group: what the other Team knows of it.
    TArray<FWatched> Watched[2];
    FArmyQuietClock Quiet;
    bool bBlowLanded = false;
    float SinceRefresh = 0.f;

    FWatched& WatchedOf(int32 Side, int32 Group);
};
