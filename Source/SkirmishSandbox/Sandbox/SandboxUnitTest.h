#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"

// The unit sandbox: one chosen unit against 1 to 3 enemy Groups. Plain data and pure functions.

enum class ESandboxChoice : uint8 { Random, Yes, No };
enum class ESandboxMove : uint8 { Random, No, Patrol, Advance };

// What the player picked. Whatever is left unpicked is rolled for each fight.
struct FSandboxTestSetup
{
    ESkirmishArmy Army = ESkirmishArmy::Dwarves;
    FName Unit = TEXT("Berserkers");      // or "Commander"
    TOptional<ESkirmishArmy> FoeArmy;      // unset: random
    FName FoeUnit;                        // NAME_None: any
    int32 Foes = 0;                       // 0: random
    ESandboxMove Moves = ESandboxMove::Random;
    ESandboxChoice Attacks = ESandboxChoice::Random;
    bool bReleased = false;               // starts with the unit on its own
};

struct FSandboxFoe
{
    FArmyUnitType Unit;
    ESandboxMove Move = ESandboxMove::No;   // never Random
    bool bAttacks = false;
};

struct FSandboxTestFight
{
    ESkirmishArmy Army = ESkirmishArmy::Dwarves;
    FArmyUnitType Unit;
    ESkirmishArmy FoeArmy = ESkirmishArmy::OrcsAndGoblins;
    TArray<FSandboxFoe> Foes;
    bool bReleased = false;
};

// The rows of the setup screen.
enum class ESandboxField : uint8 { Army, Unit, FoeArmy, FoeUnit, Foes, Moves, Attacks, Control };
// Steps one field to its next (+1) or previous (-1) value, wrapping.
SKIRMISHSANDBOX_API void CycleSandboxSetup(FSandboxTestSetup& Setup, ESandboxField Field, int32 Step, const FArmyRules& Rules);
// The Unit type or Commander that can be fielded in the sandbox, else nullptr.
SKIRMISHSANDBOX_API const FArmyUnitType* SandboxFindUnit(const FArmyRules& Rules, ESkirmishArmy Army, FName Id);
SKIRMISHSANDBOX_API FSandboxTestFight RollSandboxTest(const FSandboxTestSetup& Setup, const FArmyRules& Rules, FRandomStream& Stream);
// False without a usable -SandboxUnit=. A bad value adds a warning naming its flag and keeps what an absent flag gives.
SKIRMISHSANDBOX_API bool ParseSandboxTest(const TCHAR* CommandLine, const FArmyRules& Rules, FSandboxTestSetup& Out, TArray<FString>& OutWarnings);
