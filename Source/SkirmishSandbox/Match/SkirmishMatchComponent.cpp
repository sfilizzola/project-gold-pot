#include "Match/SkirmishMatchComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Sight/SkirmishSightComponent.h"

void USkirmishMatchComponent::Setup(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy, USkirmishBattleComponent* InBattle, USkirmishSightComponent* InSight)
{
    Commands = Player;
    EnemyCommands = Enemy;
    Battle = InBattle;
    Sight = InSight;
    Battle->OnStruck.AddUObject(this, &USkirmishMatchComponent::OnStruck);
}

void USkirmishMatchComponent::SetSides()
{
    Battle->SetSides(Commands, EnemyCommands);
    Sight->SetSides(Commands, EnemyCommands);
}

void USkirmishMatchComponent::SetEnemySquad(const TArray<ASkirmishCharacter*>& InSquad)
{
    // The stand-in enemy stands its ground: nobody follows anybody.
    EnemyCommands->SetCharacters(InSquad, false);
    SetSides();
}

void USkirmishMatchComponent::Advance(float DeltaSeconds, bool bFight)
{
    Commands->TickOrders(DeltaSeconds);
    EnemyCommands->TickOrders(DeltaSeconds);
    if (!bFight) { return; }
    Sight->bHoldScouting = bHeld;
    Sight->Advance(DeltaSeconds);
    if (!bHeld) { Battle->Advance(DeltaSeconds); }
    UpdateOutcome();
}

void USkirmishMatchComponent::UpdateOutcome()
{
    // A side that never took the field has not lost.
    if (Commands->GetGroupCount() == 0 || EnemyCommands->GetGroupCount() == 0) { return; }
    const auto Left = [](const UGroupCommandComponent& Side)
    {
        int32 Count = 0;
        for (int32 Group = 0; Group < Side.GetGroupCount(); ++Group) { Count += Side.GetAnchor(Group) ? 1 : 0; }
        return Count;
    };
    const ESkirmishOutcome Result = SkirmishOutcomeOf(Left(*Commands), Left(*EnemyCommands));
    if (Result != ESkirmishOutcome::Ongoing) { OnOver.Broadcast(Result); }
}

void USkirmishMatchComponent::OnStruck(TConstArrayView<FSkirmishStrike> Strikes)
{
    for (const FSkirmishStrike& Strike : Strikes) { Sight->NoteAttack(Strike.Side, Strike.Group); }
    // At once, so that whoever is hit can already see who did it.
    if (Strikes.Num() > 0)
    {
        Sight->NoteBlow();
        Sight->Refresh(0.f);
    }
    for (const FSkirmishStrike& Strike : Strikes)
    {
        UGroupCommandComponent* Sides[] = { Commands, EnemyCommands };
        if (const ASkirmishCharacter* From = Sides[Strike.Side]->GetAnchor(Strike.Group))
        {
            Sides[1 - Strike.Side]->NoteSpotted(Strike.TargetGroup, From->GetActorLocation());
        }
    }
}
