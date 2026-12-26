#pragma once

#include "CoreMinimal.h"
#include "SandboxMenu.generated.h"

// Where the player is: the menus, the team builder before a match, or the match itself.
enum class ESandboxStep : uint8 { MainMenu, NewGame, Builder, Match, Result };

UENUM()
enum class ESandboxArmy : uint8 { Dwarves, OrcsAndGoblins, Elves };
