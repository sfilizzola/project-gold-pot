#include "Game/SkirmishGameState.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Match/SkirmishOpponentComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Sight/SkirmishSightComponent.h"

ASkirmishGameState::ASkirmishGameState()
{
    Roster = CreateDefaultSubobject<USkirmishRosterComponent>(TEXT("Roster"));
    EnemyRoster = CreateDefaultSubobject<USkirmishRosterComponent>(TEXT("EnemyRoster"));
    Commands = CreateDefaultSubobject<UGroupCommandComponent>(TEXT("Commands"));
    EnemyCommands = CreateDefaultSubobject<UGroupCommandComponent>(TEXT("EnemyCommands"));
    Battle = CreateDefaultSubobject<USkirmishBattleComponent>(TEXT("Battle"));
    Sight = CreateDefaultSubobject<USkirmishSightComponent>(TEXT("Sight"));
    Opponent = CreateDefaultSubobject<USkirmishOpponentComponent>(TEXT("Opponent"));
    Match = CreateDefaultSubobject<USkirmishMatchComponent>(TEXT("Match"));
    Versus = CreateDefaultSubobject<USkirmishVersusComponent>(TEXT("Versus"));
}

void ASkirmishGameState::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    Commands->Setup(Roster);
    EnemyCommands->Setup(EnemyRoster);
    Match->Setup(Commands, EnemyCommands, Battle, Sight, Opponent);
    Versus->Setup(Match);
}
