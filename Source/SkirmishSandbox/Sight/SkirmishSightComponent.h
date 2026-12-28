#pragma once

#include "CoreMinimal.h"
#include "Sight/SkirmishQuietClock.h"
#include "Sight/SkirmishSight.h"
#include "Sight/ScoutedGround.h"
#include "Components/ActorComponent.h"
#include "SkirmishSightComponent.generated.h"

class ASkirmishCharacter;
class USkirmishRosterComponent;

// Where an enemy was last seen, and how much of the marker is left (1 new, 0 gone).
struct FSkirmishMarker
{
    FVector At = FVector::ZeroVector;
    float Fade = 1.f;
};

// What each of two Teams sees of the other. It marks every figure seen or hidden; whatever picks, draws or avoids an
// enemy reads the mark.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishSightComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // New Teams took the field: forget everything and look at once. 
    void SetSides(USkirmishRosterComponent* First, USkirmishRosterComponent* Second);
    // The side watching at this machine: whose ground is scouted and whose paths follow its sightings.
    int32 ViewSide = 0;
    // Call once a frame; it looks several times a second.
    void Advance(float DeltaSeconds);
    // The part of Advance that is this machine's own: graying off the ground ViewSide has seen.
    void AdvanceScouting();
    void Refresh(float DeltaSeconds);
    // That Group struck: the other Team sees it for a while.
    void NoteAttack(int32 Side, int32 Group);
    // A blow landed, which restarts the quiet spell.
    void NoteBlow() { bBlowLanded = true; }
    // The markers of the other side's Groups that ViewerSide has lost.
    TArray<FSkirmishMarker> GetMarkers(int32 ViewerSide) const;
    // A bit for each Group of the other side that ViewerSide has seen at any time in this fight.
    uint8 GetEverSeen(int32 ViewerSide) const;
    // Without authority: what the host says ViewerSide knows, until the next SetSides.
    void Mirror(int32 ViewerSide, const TArray<FSkirmishMarker>& Markers, uint8 EverSeen);

    // The ground ViewSide has seen since SetSides: where one of its Groups would have spotted a figure standing.
    const FScoutedGround& GetScouted() const { return Scouted; }
    // Looks at ground not seen yet, going on from where the last call stopped, with at most MaxTraces lines traced.
    // Returns how many it traced.
    int32 ScoutGround(int32 MaxTraces);

    // Everyone sees everyone (tests, and the -SandboxRevealAll flag).
    bool bRevealAll = false;
    // Set while a unit is being placed: the scouting starts with the fight.
    bool bHoldScouting = false;
    // ViewerSide saw an enemy Group for the first time, spotted by that Group of its own (INDEX_NONE if none spotted it).
    DECLARE_MULTICAST_DELEGATE_TwoParams(FOnNewEnemy, int32, int32);
    FOnNewEnemy OnNewEnemy;
    // Whether that enemy Group has been seen at any time in this fight.
    bool HasEverSeen(int32 EnemyGroup) const { return Watched[1 - ViewSide].IsValidIndex(EnemyGroup) && Watched[1 - ViewSide][EnemyGroup].bEverSeen; }
    // That Group of that side is first to see an enemy, there.
    DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnSpotted, int32, int32, const FVector&);
    FOnSpotted OnSpotted;
    // The unit sandbox: a long quiet spell reveals nobody.
    bool bNoQuietReveal = false;
    const FSkirmishQuietClock& GetQuiet() const { return Quiet; }

private:
    struct FWatched
    {
        FSkirmishKnowledge Knowledge;
        bool bAttacked = false;
        bool bEverSeen = false;
        // How high it stood when last seen: a marker must not tell where it has climbed since.
        double SeenZ = 0.0;
    };

    UPROPERTY()
    TObjectPtr<USkirmishRosterComponent> Sides[2];
    // By side and Group: what the other Team knows of it.
    TArray<FWatched> Watched[2];
    // By viewer side, on a machine that is told its markers instead of working them out.
    TOptional<TArray<FSkirmishMarker>> Mirrored[2];
    FSkirmishQuietClock Quiet;
    bool bBlowLanded = false;
    float SinceRefresh = 0.f;
    FScoutedGround Scouted;
    int32 ScoutCursor = 0;

    FWatched& WatchedOf(int32 Side, int32 Group);
};
