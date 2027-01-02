#pragma once

#include "CoreMinimal.h"
#include "Characters/SkirmishCharacter.h"
#include "SkirmishArmyBodies.generated.h"

// The defaults of the body a squad takes the field with: its Army's model for the role, else the placeholder.
const ASkirmishCharacter* SkirmishBodyFor(ESkirmishArmy Army, EArmyRole Role);

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishDwarfCommander : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishDwarfCommander();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishDwarfWarrior : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishDwarfWarrior();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishGateWarden : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishGateWarden();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishBerserker : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishBerserker();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishBoarRider : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishBoarRider();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishForgeGolem : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishForgeGolem();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishWorgCommander : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishWorgCommander();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishBattleOrc : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishBattleOrc();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishTuskwallOrc : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishTuskwallOrc();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishGoblinSpearman : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishGoblinSpearman();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishGoblinWolfRider : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishGoblinWolfRider();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishTroll : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishTroll();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishWoodlandSwordsman : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishWoodlandSwordsman();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishElfRanger : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishElfRanger();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishHighArcher : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishHighArcher();
};

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishEnt : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishEnt();
};

// No Undead Army yet, so SkirmishBodyFor has no role that fields it.
UCLASS()
class SKIRMISHSANDBOX_API ASkirmishSkeletonArcher : public ASkirmishCharacter
{
    GENERATED_BODY()

public:
    ASkirmishSkeletonArcher();
};
