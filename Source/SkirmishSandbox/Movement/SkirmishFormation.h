#pragma once

#include "CoreMinimal.h"

// Distance between neighbours in a group of Medium bodies; scale it by the body scale.
constexpr float SkirmishSpacingCm = 240.f;

// Where each member of a group stands relative to the group's anchor (member 0), in the anchor's
// facing frame: X forward, Y right, in cm. Pure maths, no actors. Spacing is the distance between neighbours.
// Shapes follow the current member count, so a group that loses a member closes its gaps:
// 4 = square, 3 = triangle with the anchor at the apex, 2 = side by side, 1 = alone, more = a grid.
SKIRMISHSANDBOX_API TArray<FVector2D> SkirmishFormationOffsets(int32 MemberCount, float Spacing);
