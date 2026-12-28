#pragma once

#include "CoreMinimal.h"
#include "Characters/SandboxDummy.h"
#include "SandboxArmyBodies.generated.h"

// The defaults of the body a squad takes the field with: its Army's model for the role, else the placeholder.
const ASandboxDummy* SandboxBodyFor(ESandboxArmy Army, EArmyRole Role);

UCLASS()
class SKIRMISHSANDBOX_API ASandboxDwarfCommander : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxDwarfCommander();
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxDwarfWarrior : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxDwarfWarrior();
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxBerserker : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxBerserker();
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxBoarRider : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxBoarRider();
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxWorgCommander : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxWorgCommander();
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxBattleOrc : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxBattleOrc();
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxGoblinSpearman : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxGoblinSpearman();
};

UCLASS()
class SKIRMISHSANDBOX_API ASandboxTroll : public ASandboxDummy
{
    GENERATED_BODY()

public:
    ASandboxTroll();
};
