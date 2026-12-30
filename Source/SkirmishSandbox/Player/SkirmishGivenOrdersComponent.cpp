#include "Player/SkirmishGivenOrdersComponent.h"
#include "Engine/World.h"

void USkirmishGivenOrdersComponent::Went(int32 Group, EGroupOrder Kind, const FVector2D& Goal, const FVector& Flag)
{
    FRecord& Record = Records.FindOrAdd(Group);
    Record.At = GetWorld()->GetTimeSeconds();
    if (Kind != EGroupOrder::Scout) { Record.Spots.Reset(); }
    if (Record.Spots.Num() == 2) { Record.Spots.Pop(); }
    Record.Spots.Insert(FSpot{Goal, Flag}, 0);
}

void USkirmishGivenOrdersComponent::Aimed(int32 Group)
{
    FRecord& Record = Records.FindOrAdd(Group);
    Record.Spots.Reset();
    Record.At = GetWorld()->GetTimeSeconds();
}

void USkirmishGivenOrdersComponent::Left(int32 Group) { Records.Remove(Group); }
void USkirmishGivenOrdersComponent::Reset() { Records.Reset(); }

void USkirmishGivenOrdersComponent::Replay()
{
    for (auto& Pair : Records) { Pair.Value.At = GetWorld()->GetTimeSeconds(); }
}

TOptional<float> USkirmishGivenOrdersComponent::LineAge(int32 Group) const
{
    if (const FRecord* Record = Records.Find(Group)) { return float(GetWorld()->GetTimeSeconds() - Record->At); }
    return {};
}

TOptional<FVector> USkirmishGivenOrdersComponent::FlagFor(int32 Group, const FGroupOrder& Order, const FVector& AnchorAt, bool bMoving) const
{
    const FRecord* Record = Records.Find(Group);
    if (!Record) { return {}; }
    switch (Order.Kind)
    {
    case EGroupOrder::Defend:
    case EGroupOrder::Attack:
    case EGroupOrder::Move:
    case EGroupOrder::AttackMove:
    case EGroupOrder::Scout: break;
    default: return {};
    }
    const FSpot* Best = nullptr;
    double Distance = AtSpotCm;
    for (const FSpot& Spot : Record->Spots)
    {
        const double D = FVector2D::Distance(Spot.Goal, FVector2D(Order.Goal));
        if (D <= Distance && (!Best || D < Distance)) { Distance = D; Best = &Spot; }
    }
    if (Best && (bMoving || FVector2D::Distance(FVector2D(AnchorAt), Best->Goal) > AtSpotCm)) { return Best->Flag; }
    return {};
}
