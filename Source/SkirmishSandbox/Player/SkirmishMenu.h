#pragma once

#include "CoreMinimal.h"
#include "SkirmishMenu.generated.h"

// Where the player is: the menus, the team builder before a match, the arranging of the Team, or
// the match itself.
enum class ESkirmishStep : uint8 { MainMenu, NewGame, Builder, Arrange, Match, Result, SandboxSetup };

UENUM()
enum class ESkirmishArmy : uint8 { Dwarves, OrcsAndGoblins, Elves };
