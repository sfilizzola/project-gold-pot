#include "Match/SkirmishMatchComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Sight/SkirmishSightComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

USkirmishMatchComponent* USkirmishMatchComponent::Find(const UWorld* World)
{
    const AGameStateBase* State = World ? World->GetGameState() : nullptr;
    return State ? State->FindComponentByClass<USkirmishMatchComponent>() : nullptr;
}

void USkirmishMatchComponent::Setup(UGroupCommandComponent* Player, UGroupCommandComponent* Enemy, USkirmishBattleComponent* InBattle, USkirmishSightComponent* InSight)
{
    Commands = Player;
    EnemyCommands = Enemy;
    Battle = InBattle;
    Sight = InSight;
    Battle->OnStruck.AddUObject(this, &USkirmishMatchComponent::OnStruck);
    Sight->OnSpotted.AddWeakLambda(this, [this](int32 Side, int32 Group, const FVector& At)
    {
        (Side == 0 ? Commands : EnemyCommands)->NoteSpotted(Group, At);
    });
}

void USkirmishMatchComponent::SetSides()
{
    Battle->SetSides(Commands->GetRoster(), EnemyCommands->GetRoster());
    Sight->SetSides(Commands->GetRoster(), EnemyCommands->GetRoster());
    OnSidesSet.Broadcast();
}

void USkirmishMatchComponent::SetEnemySquad(const TArray<ASkirmishCharacter*>& InSquad)
{
    // The stand-in enemy stands its ground: nobody follows anybody.
    EnemyCommands->SetCharacters(InSquad, false);
    SetSides();
}

void USkirmishMatchComponent::Field(const TArray<ASkirmishCharacter*>& Squad, const TArray<ASkirmishCharacter*>& Enemy, const FArmyTeam* Team)
{
    SetEnemySquad(Enemy);
    OnSidesChanged.Broadcast(Squad, Team);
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
    if (Commands->GetRoster()->GetGroupCount() == 0 || EnemyCommands->GetRoster()->GetGroupCount() == 0) { return; }
    const auto Left = [](const UGroupCommandComponent& Side)
    {
        int32 Count = 0;
        for (int32 Group = 0; Group < Side.GetRoster()->GetGroupCount(); ++Group) { Count += Side.GetRoster()->GetAnchor(Group) ? 1 : 0; }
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
        if (const ASkirmishCharacter* From = Sides[Strike.Side]->GetRoster()->GetAnchor(Strike.Group))
        {
            Sides[1 - Strike.Side]->NoteSpotted(Strike.TargetGroup, From->GetActorLocation());
        }
    }
}
