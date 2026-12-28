#pragma once

#include "CoreMinimal.h"
#include "Combat/SkirmishRequest.h"
#include "Movement/SkirmishDeploy.h"

class USkirmishMatchComponent;
class USkirmishRosterComponent;

// Does what a player asked for, or returns false and changes nothing. Side is the sender's, taken from its
// connection, never from the request.
SKIRMISHSANDBOX_API bool SkirmishApplyRequest(USkirmishMatchComponent& Match, int32 Side, const FSkirmishRequest& Request, bool bArranging);

// Arranging, on a generated map. Spots are by Group; a Group with no figure is out of everyone's way.
SKIRMISHSANDBOX_API FSkirmishFootprint SkirmishFootprintOf(const USkirmishRosterComponent& Roster, int32 Group);
SKIRMISHSANDBOX_API TArray<FSkirmishSpot> SkirmishArrangedSpots(const USkirmishRosterComponent& Roster);
// Whether the Group may stand with its anchor at To, facing Yaw.
SKIRMISHSANDBOX_API ESkirmishDrop SkirmishCheckPlace(const USkirmishMatchComponent& Match, int32 Side, int32 Group, const FVector2D& To, float Yaw);
// Whether the Group has room to turn to Yaw where it stands.
SKIRMISHSANDBOX_API bool SkirmishCanFace(const USkirmishMatchComponent& Match, int32 Side, int32 Group, float Yaw);
// Puts the Group there, unchecked. False if there is no map or no figure.
SKIRMISHSANDBOX_API bool SkirmishPlaceGroup(const USkirmishMatchComponent& Match, int32 Side, int32 Group, const FVector2D& Anchor, float Yaw);
