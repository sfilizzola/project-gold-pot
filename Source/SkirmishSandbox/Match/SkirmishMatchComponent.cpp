#include "Match/SkirmishMatchComponent.h"
#include "Match/SkirmishOpponentComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Combat/SkirmishNearbyRulesComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Sight/SkirmishSightComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "GameFramework/GameStateBase.h"

USkirmishMatchComponent* USkirmishMatchComponent::Find(const UWorld* World)
{
    const AGameStateBase* State = World ? World->GetGameState() : nullptr;
    return State ? State->FindComponentByClass<USkirmishMatchComponent>() : nullptr;
}

void USkirmishMatchComponent::Setup(UGroupCommandComponent* First, UGroupCommandComponent* Second, USkirmishBattleComponent* InBattle, USkirmishSightComponent* InSight, USkirmishOpponentComponent* InBrain,
    USkirmishNearbyRulesComponent* InNearby)
{
    Brain = InBrain;
    SideCommands[0] = First;
    SideCommands[1] = Second;
    Battle = InBattle;
    Nearby = InNearby;
    Sight = InSight;
    // The enemy Group a side has picked is the one its Group engages first.
    for (int32 Side = 0; Side < 2; ++Side)
    {
        SideCommands[Side]->PreferredEnemy = [this, Side](int32 Group)
        {
            const int32 Pick = Battle->GetPick(Side, Group);
            const ASkirmishCharacter* Foe = SideCommands[1 - Side]->GetRoster()->GetAnchor(Pick);
            return Foe ? Foe->GetGroupId() : INDEX_NONE;
        };
    }
    Battle->OnStruck.AddUObject(this, &USkirmishMatchComponent::OnStruck);
    Sight->OnSpotted.AddWeakLambda(this, [this](int32 Side, int32 Group, const FVector& At)
    {
        SideCommands[Side]->NoteSpotted(Group, At);
    });
}

void USkirmishMatchComponent::SetOpponent(TOptional<int32> Side)
{
    Opponent = Side;
    Brain->Reset();
}

void USkirmishMatchComponent::SetSides()
{
    Battle->SetSides(SideCommands[0]->GetRoster(), SideCommands[1]->GetRoster());
    Nearby->SetSides(SideCommands[0]->GetRoster(), SideCommands[1]->GetRoster());
    ResetSight();
    OnSidesSet.Broadcast();
}

void USkirmishMatchComponent::ResetSight()
{
    // The Groups may have been arranged since, and what helps them can change how far they see.
    Nearby->Refresh();
    // What is drawn, walked round and scouted is all from the local side.
    Sight->ViewSide = LocalSide;
    if (AGeneratedMap* Map = AGeneratedMap::Find(GetWorld())) { Map->SetViewerSide(LocalSide); }
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It) { It->SetViewerSide(LocalSide); }
    Sight->SetSides(SideCommands[0]->GetRoster(), SideCommands[1]->GetRoster());
}

void USkirmishMatchComponent::SetEnemySquad(const TArray<ASkirmishCharacter*>& InSquad)
{
    // The stand-in enemy stands its ground: nobody follows anybody.
    SideCommands[1 - LocalSide]->SetCharacters(InSquad, false);
    SetSides();
}

void USkirmishMatchComponent::Field(const TArray<ASkirmishCharacter*>& First, const TArray<ASkirmishCharacter*>& Second,
    const FArmyTeam* FirstTeam, const FArmyTeam* SecondTeam)
{
    SetEnemySquad(LocalSide == 0 ? Second : First);
    OnSidesChanged.Broadcast(LocalSide == 0 ? First : Second, LocalSide == 0 ? FirstTeam : SecondTeam);
}

void USkirmishMatchComponent::MirrorFigures()
{
    TArray<ASkirmishCharacter*> Figures[2];
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It) { Figures[It->GetSide() == 1 ? 1 : 0].Add(*It); }
    for (int32 Side = 0; Side < 2; ++Side)
    {
        // The enemy's Groups are never counted for a guest, so it holds every slot there can be.
        SideCommands[Side]->GetRoster()->Mirror(Figures[Side], Side == LocalSide ? 0 : UArmyRulesSettings::GetRules().MaxGroups);
    }
}

void USkirmishMatchComponent::Advance(float DeltaSeconds, bool bFight)
{
    if (!GetOwner()->HasAuthority())
    {
        MirrorFigures();
        if (bFight)
        {
            Sight->bHoldScouting = bHeld;
            Sight->AdvanceScouting();
        }
        return;
    }
    if (Opponent && Outcome == ESkirmishOutcome::Ongoing && !bHeld && !SideCommands[*Opponent]->IsHeld()) { Brain->Think(*this, *Opponent, DeltaSeconds); }
    SideCommands[0]->TickOrders(DeltaSeconds);
    SideCommands[1]->TickOrders(DeltaSeconds);
    // Two players see and strike only while the fight is on, whatever the host's own screen shows.
    const USkirmishVersusComponent* Versus = GetOwner()->FindComponentByClass<USkirmishVersusComponent>();
    if (!bFight || (Versus && Versus->GetPhase() != ESkirmishPhase::Solo && Versus->GetPhase() != ESkirmishPhase::Fighting)) { return; }
    Sight->bHoldScouting = bHeld;
    Sight->Advance(DeltaSeconds);
    if (!bHeld)
    {
        Nearby->Advance(DeltaSeconds);
        Battle->Advance(DeltaSeconds);
    }
    UpdateOutcome();
}

void USkirmishMatchComponent::UpdateOutcome()
{
    // A side that never took the field has not lost.
    if (SideCommands[0]->GetRoster()->GetGroupCount() == 0 || SideCommands[1]->GetRoster()->GetGroupCount() == 0) { return; }
    const auto Left = [](const UGroupCommandComponent& Side)
    {
        int32 Count = 0;
        for (int32 Group = 0; Group < Side.GetRoster()->GetGroupCount(); ++Group) { Count += Side.GetRoster()->GetAnchor(Group) ? 1 : 0; }
        return Count;
    };
    const ESkirmishOutcome Result = SkirmishOutcomeOf(Left(*SideCommands[0]), Left(*SideCommands[1]));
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
        if (const ASkirmishCharacter* From = SideCommands[Strike.Side]->GetRoster()->GetAnchor(Strike.Group))
        {
            SideCommands[1 - Strike.Side]->NoteSpotted(Strike.TargetGroup, From->GetActorLocation());
        }
    }
}
