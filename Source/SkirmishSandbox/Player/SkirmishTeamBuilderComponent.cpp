#include "Player/SkirmishTeamBuilderComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "GameFramework/PlayerController.h"
#include "Match/SkirmishFieldComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishLinkComponent.h"

USkirmishFlowComponent& USkirmishTeamBuilderComponent::Flow() const { return *GetOwner()->FindComponentByClass<USkirmishFlowComponent>(); }

void USkirmishTeamBuilderComponent::EnterTeamBuilder()
{
    Flow().Step = ESkirmishStep::Builder;
    if (Team.Army != CurrentArmy) { Team.SetArmy(CurrentArmy); }
    Flow().LeaveMatch();
    CastChecked<APlayerController>(GetOwner())->SetInputMode(FInputModeUIOnly());
    Flow().OnStepChanged.Broadcast();
}

void USkirmishTeamBuilderComponent::ReturnToTeamBuilder()
{
    if (Flow().Step == ESkirmishStep::Match && !Flow().IsTwoPlayer()) { EnterTeamBuilder(); }
}

bool USkirmishTeamBuilderComponent::BuilderAdd(FName Unit)
{
    return Flow().Step == ESkirmishStep::Builder && Team.TryAdd(UArmyRulesSettings::GetRules(), Unit);
}

bool USkirmishTeamBuilderComponent::BuilderRemove(FName Unit)
{
    return Flow().Step == ESkirmishStep::Builder && Team.Remove(Unit);
}

void USkirmishTeamBuilderComponent::BuilderRemoveLast()
{
    if (Flow().Step == ESkirmishStep::Builder && Team.Units.Num() > 0) { Team.Units.Pop(); }
}

bool USkirmishTeamBuilderComponent::BuilderStart()
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    if (Flow().Step != ESkirmishStep::Builder || !Rules.Validate() || !Team.Validate(Rules)) { return false; }
    if (Flow().IsTwoPlayer())
    {
        // The match goes on once both Teams are in.
        GetOwner()->FindComponentByClass<USkirmishLinkComponent>()->SubmitTeam(Team.ToString());
        return true;
    }
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (!Field) { return false; }
    return Flow().StartMatch();
}

void USkirmishTeamBuilderComponent::SetTeam(const FArmyTeam& InTeam)
{
    Team = InTeam;
    CurrentArmy = InTeam.Army;
}

void USkirmishTeamBuilderComponent::BuyByNumber(int32 Number, bool bRemove)
{
    const FArmyList* List = UArmyRulesSettings::GetRules().FindList(Team.Army);
    const TArray<const FArmyUnitType*> Offered = List ? List->Offered() : TArray<const FArmyUnitType*>();
    if (!Offered.IsValidIndex(Number - 1)) { return; }
    if (bRemove) { BuilderRemove(Offered[Number - 1]->Id); }
    else { BuilderAdd(Offered[Number - 1]->Id); }
}
