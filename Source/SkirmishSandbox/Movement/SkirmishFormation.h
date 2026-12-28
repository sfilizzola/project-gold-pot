#pragma once

#include "CoreMinimal.h"

class USkirmishMoveComponent;

// Distance between neighbours in a group of Medium bodies; scale it by the body scale.
constexpr float SkirmishSpacingCm = 240.f;

// Where each member of a group stands relative to the group's anchor (member 0), in the anchor's
// facing frame: X forward, Y right, in cm. Pure maths, no actors. Spacing is the distance between neighbours.
// Shapes follow the current member count, so a group that loses a member closes its gaps:
// 4 = square, 3 = triangle with the anchor at the apex, 2 = side by side, 1 = alone, more = a grid.
SKIRMISHSANDBOX_API TArray<FVector2D> SkirmishFormationOffsets(int32 MemberCount, float Spacing);

// A group to lay out. Members[0] is its anchor; none is a group with nobody left.
struct FFormationGroup
{
    TArray<USkirmishMoveComponent*> Members;
    int32 Leader = INDEX_NONE;   // index of the group it lines up behind
    float BodyScale = 1.f;
    TArray<float> Speeds;        // each member's own speed on flat ground
};

// Puts every member on its anchor, holds each group to the pace of its slowest, and lines following anchors up behind
// their leader's.
SKIRMISHSANDBOX_API void SkirmishLayFormations(TConstArrayView<FFormationGroup> Groups);
