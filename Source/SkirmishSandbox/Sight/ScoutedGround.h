#pragma once

#include "CoreMinimal.h"

// Which ground a Team has seen this match, in 2 m cells over a square map centred on the origin. No world, no actors.
struct SKIRMISHSANDBOX_API FScoutedGround
{
    static constexpr double CellCm = 200.0;

    // All unseen again; 0 means there is no map.
    void Reset(float InSizeCm);
    // The number of cells, 0 with no map.
    int32 Num() const { return Seen.Num(); }
    float GetSizeCm() const { return SizeCm; }
    FVector2D Centre(int32 Cell) const;
    bool IsCellSeen(int32 Cell) const { return Seen[Cell]; }
    // P is clamped into the map. With no map there is nothing to hide.
    bool IsSeen(const FVector2D& P) const;
    void MarkSeen(int32 Cell);
    // 0 seen to 1 unseen, blended between cell centres and clamped at the edges.
    float Shade(const FVector2D& P) const;
    // Goes up with every Reset and every newly seen cell, and never goes back.
    uint32 GetRevision() const { return Revision; }
    // Goes up with every Reset only, so a new match can be told from newly seen ground.
    uint32 GetMatch() const { return Match; }

private:
    // Side x Side, indexed X * Side + Y.
    TBitArray<> Seen;
    int32 Side = 0;
    float SizeCm = 0.f;
    uint32 Revision = 0;
    uint32 Match = 0;
};
