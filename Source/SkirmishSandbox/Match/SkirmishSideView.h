#pragma once

#include "CoreMinimal.h"
#include "SkirmishSideView.generated.h"

class ASkirmishCharacter;
class USkirmishMatchComponent;

// One Group of the side's own, as the host has it.
USTRUCT()
struct FSkirmishOwnGroup
{
    GENERATED_BODY()

    UPROPERTY() FName UnitId;
    UPROPERTY() int32 Health = 0;
    UPROPERTY() int32 MaxHealth = 0;
    UPROPERTY() int32 Figures = 0;
    UPROPERTY() uint8 Order = 0;                // EGroupOrder
    UPROPERTY() FVector Goal = FVector::ZeroVector;
    UPROPERTY() bool bHasYaw = false;
    UPROPERTY() float Yaw = 0.f;
    UPROPERTY() int32 Leader = INDEX_NONE;
    UPROPERTY() bool bExplicit = false;         // somebody gave the order
    // Whom it is ordered onto, or has joined against while following; only while seen.
    UPROPERTY() TObjectPtr<ASkirmishCharacter> Target;
    UPROPERTY() bool bHoldFire = false;
    UPROPERTY() int32 Pick = INDEX_NONE;
    UPROPERTY() bool bMoving = false;           // under a move order
    UPROPERTY() TArray<FVector2D> Corners;
    // The battle record. Ages in seconds, not times: the two machines' clocks differ.
    UPROPERTY() int32 DealtTo = INDEX_NONE;
    UPROPERTY() float DealtAge = 0.f;
    UPROPERTY() float TakenAge = 0.f;
    UPROPERTY() uint8 Dealt = 0;                // FSkirmishBlowContext, packed
    UPROPERTY() uint8 Taken = 0;
};

USTRUCT()
struct FSkirmishMarkerView
{
    GENERATED_BODY()

    UPROPERTY() FVector At = FVector::ZeroVector;
    UPROPERTY() float Fade = 1.f;
};

// What one side alone may know beyond the figures it has.
USTRUCT()
struct FSkirmishSideView
{
    GENERATED_BODY()

    UPROPERTY() TArray<FSkirmishOwnGroup> Groups;
    UPROPERTY() int32 Controlled = INDEX_NONE;
    UPROPERTY() bool bControlledInHand = true;
    UPROPERTY() TArray<FSkirmishMarkerView> Markers;
    UPROPERTY() uint8 EverSeen = 0;             // a bit for each enemy Group
    UPROPERTY() int32 MatchNumber = 0;         // USkirmishVersusComponent's, of the match this tells of
    UPROPERTY() int32 Answered = 0;             // requests the host has dealt with, the refused ones too
};

SKIRMISHSANDBOX_API FSkirmishSideView SkirmishExportSide(const USkirmishMatchComponent& Match, int32 Side);
// Onto the side's components as they stand after MirrorFigures. Nothing is carried out.
SKIRMISHSANDBOX_API void SkirmishApplySide(USkirmishMatchComponent& Match, int32 Side, const FSkirmishSideView& View);
