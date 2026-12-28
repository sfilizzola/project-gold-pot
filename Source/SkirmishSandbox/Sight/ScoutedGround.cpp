#include "Sight/ScoutedGround.h"

void FScoutedGround::Reset(float InSizeCm)
{
    SizeCm = FMath::Max(0.f, InSizeCm);
    Side = FMath::CeilToInt32(SizeCm / CellCm);
    Seen.Init(false, Side * Side);
    ++Revision;
    ++Match;
}

FVector2D FScoutedGround::Centre(int32 Cell) const
{
    return FVector2D(Cell / Side + 0.5, Cell % Side + 0.5) * CellCm - FVector2D(0.5 * SizeCm);
}

bool FScoutedGround::IsSeen(const FVector2D& P) const
{
    if (Side == 0) { return true; }
    const int32 X = FMath::Clamp(FMath::FloorToInt32((P.X + 0.5 * SizeCm) / CellCm), 0, Side - 1);
    const int32 Y = FMath::Clamp(FMath::FloorToInt32((P.Y + 0.5 * SizeCm) / CellCm), 0, Side - 1);
    return Seen[X * Side + Y];
}

void FScoutedGround::MarkSeen(int32 Cell)
{
    if (Seen[Cell]) { return; }
    Seen[Cell] = true;
    ++Revision;
}

float FScoutedGround::Shade(const FVector2D& P) const
{
    if (Side == 0) { return 0.f; }
    // In cells, from the middle of the first one.
    const double X = FMath::Clamp((P.X + 0.5 * SizeCm) / CellCm - 0.5, 0.0, Side - 1.0);
    const double Y = FMath::Clamp((P.Y + 0.5 * SizeCm) / CellCm - 0.5, 0.0, Side - 1.0);
    const int32 X0 = static_cast<int32>(X), Y0 = static_cast<int32>(Y);
    const int32 X1 = FMath::Min(X0 + 1, Side - 1), Y1 = FMath::Min(Y0 + 1, Side - 1);
    const auto Unseen = [this](int32 I, int32 J) { return Seen[I * Side + J] ? 0.f : 1.f; };
    return FMath::BiLerp(Unseen(X0, Y0), Unseen(X1, Y0), Unseen(X0, Y1), Unseen(X1, Y1),
        static_cast<float>(X - X0), static_cast<float>(Y - Y0));
}
