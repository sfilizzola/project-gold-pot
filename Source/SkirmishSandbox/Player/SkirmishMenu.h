#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// Where the player is: the menus, the team builder before a match, the arranging of the Team, or
// the match itself. HostWait: open to another player. Join: asking for a host.
enum class ESkirmishStep : uint8 { MainMenu, HostWait, Join, NewGame, Builder, Arrange, Match, Result, SandboxSetup };
