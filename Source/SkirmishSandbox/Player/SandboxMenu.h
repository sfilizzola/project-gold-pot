#pragma once

#include "CoreMinimal.h"
#include "SandboxMenu.generated.h"

// Where the player is: the menus, the team builder before a match, the arranging of the Team, or
// the match itself.
enum class ESandboxStep : uint8 { MainMenu, NewGame, Builder, Arrange, Match, Result, SandboxSetup };

UENUM()
enum class ESandboxArmy : uint8 { Dwarves, OrcsAndGoblins, Elves };
