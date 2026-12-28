#include "Movement/SkirmishFormation.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "Movement/SkirmishMoveComponent.h"

namespace
{
    constexpr double LeaderRoomCm = 100.0;
    constexpr double FollowGapCm = 100.0;
    constexpr double ColumnRoomCm = 90.0;

    // The ground a group covers in its anchor's frame.
    FBox2D Footprint(const FFormationGroup& Group)
    {
        const FBox2D Points(SkirmishFormationOffsets(Group.Members.Num(), SkirmishSpacingCm * Group.BodyScale));
        const ACharacter* Anchor = CastChecked<ACharacter>(Group.Members[0]->GetOwner());
        return Points.ExpandBy(Anchor->GetCapsuleComponent()->GetScaledCapsuleRadius());
    }
}

TArray<FVector2D> SkirmishFormationOffsets(int32 MemberCount, float Spacing)
{
    TArray<FVector2D> Offsets;
    if (MemberCount <= 0) { return Offsets; }
    Offsets.Add(FVector2D::ZeroVector);   // the anchor
    if (MemberCount == 3)
    {
        Offsets.Add(FVector2D(-Spacing, -0.6f * Spacing));
        Offsets.Add(FVector2D(-Spacing, 0.6f * Spacing));
        return Offsets;
    }
    // Rows of Columns members, anchor at the front left; 4 gives the 2 x 2 square.
    const int32 Columns = FMath::Max(1, FMath::CeilToInt(FMath::Sqrt(static_cast<float>(MemberCount))));
    for (int32 Index = 1; Index < MemberCount; ++Index)
    {
        Offsets.Add(FVector2D(-(Index / Columns) * Spacing, (Index % Columns) * Spacing));
    }
    return Offsets;
}

void SkirmishLayFormations(TConstArrayView<FFormationGroup> Groups)
{
    // How far back the groups placed so far reach, left and right of each leader.
    TMap<int32, TStaticArray<double, 2>> Rears;
    for (int32 Group = 0; Group < Groups.Num(); ++Group)
    {
        const TArray<USkirmishMoveComponent*>& Members = Groups[Group].Members;
        if (Members.Num() == 0) { continue; }
        USkirmishMoveComponent* Anchor = Members[0];
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Groups[Group].BodyScale);
        // One pace for the whole group: whoever is slowest right now, ground included, sets it.
        float Slowest = TNumericLimits<float>::Max();
        for (int32 i = 0; i < Members.Num(); ++i) { Slowest = FMath::Min(Slowest, Groups[Group].Speeds[i] * Members[i]->GetTerrainFactor()); }
        for (USkirmishMoveComponent* Member : Members) { Member->SetGroupSpeedCap(Slowest); }
        for (int32 i = 1; i < Members.Num(); ++i) { Members[i]->SetFollowTarget(Anchor, Offsets[i]); }

        const int32 Leader = Groups[Group].Leader;
        if (!Groups.IsValidIndex(Leader) || Groups[Leader].Members.Num() == 0)
        {
            Anchor->SetFollowTarget(nullptr);
            continue;
        }
        // Following groups line up behind the leader in two columns. A group's place among all the others picks its
        // column, so it stays on its side whoever joins or leaves; in the column each keeps clear of those before it.
        const int32 Side = (Group < Leader ? Group : Group - 1) % 2;
        TStaticArray<double, 2>* Rear = Rears.Find(Leader);
        if (!Rear)
        {
            const double Behind = Footprint(Groups[Leader]).Min.X - LeaderRoomCm;
            Rear = &Rears.Add(Leader);
            (*Rear)[0] = (*Rear)[1] = Behind;
        }
        const FBox2D Ground = Footprint(Groups[Group]);
        Anchor->SetFollowTarget(Groups[Leader].Members[0], FVector2D((*Rear)[Side] - Ground.Max.X, Side == 0 ? -ColumnRoomCm - Ground.Max.Y : ColumnRoomCm - Ground.Min.Y));
        (*Rear)[Side] -= Ground.GetSize().X + FollowGapCm;
    }
}
