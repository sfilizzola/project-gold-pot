#include "Movement/SkirmishPlacement.h"
#include "Map/MapPath.h"
#include "Map/MapPlan.h"
#include "Movement/SkirmishFormation.h"

namespace
{
    constexpr double AdjustStepCm = 50.0;
    constexpr int32 AdjustDirections = 16;
    constexpr double BodyRoomCm = 10.0;   // between bodies of different footprints
    constexpr double NoTravelCm = 100.0;  // nearer than this there is no direction of travel to face

    struct FShape
    {
        const FPlacementGroup* In;
        TArray<FVector2D> Offsets;   // from the anchor, facing +X
        FVector2D Centre;            // where the formation is now, roughly
        float Yaw = 0.f;
        FVector2D Slot = FVector2D::ZeroVector;
    };

    float YawOf(const FVector2D& Way, float Otherwise)
    {
        return Way.SizeSquared() < FMath::Square(NoTravelCm) ? Otherwise : FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X));
    }

    // The footprint's box in a frame of the line: X along Forward, Y along Right, around the anchor.
    FBox2D Extent(const FShape& Shape, float Yaw, const FVector2D& Forward, const FVector2D& Right)
    {
        FBox2D Box(ForceInit);
        for (const FVector2D& Offset : Shape.Offsets)
        {
            const FVector2D World = Offset.GetRotated(Yaw);
            const FVector2D Local(World | Forward, World | Right);
            Box += Local - FVector2D(Shape.In->RadiusCm);
            Box += Local + FVector2D(Shape.In->RadiusCm);
        }
        return Box;
    }

    bool CanStand(const FVector2D& P, float Radius, const FPlacementWorld& World, const TArray<FVector>& Taken)
    {
        const double Half = World.Plan ? 0.5 * World.Plan->SizeCm : World.ArenaHalfCm;
        if (FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) > Half - Radius) { return false; }
        for (const FVector& Other : Taken)
        {
            if (FVector2D::DistSquared(P, FVector2D(Other.X, Other.Y)) < FMath::Square(Radius + Other.Z + BodyRoomCm)) { return false; }
        }
        return !World.Paths || World.Paths->IsOpen(P, Radius + FMapPathfinder::MarginCm, nullptr, 0.1);
    }

    // Fills Group with the shape at Anchor, if every member can stand there and the anchor can get there.
    bool Fit(const FShape& Shape, const FVector2D& Anchor, const FPlacementWorld& World, const TArray<FVector>& Taken, FPlacedGroup& Group)
    {
        Group.Anchor = Anchor;
        Group.Members.Reset();
        bool bFits = true;
        for (const FVector2D& Offset : Shape.Offsets)
        {
            const FVector2D P = Anchor + Offset.GetRotated(Shape.Yaw);
            Group.Members.Add(P);
            bFits &= CanStand(P, Shape.In->RadiusCm, World, Taken);
        }
        Group.Route.Reset();
        if (!bFits) { return false; }
        if (!World.Paths)
        {
            Group.Route.Add(Anchor);
            return true;
        }
        const float Clearance = Shape.In->RadiusCm + FMapPathfinder::MarginCm;
        const FMapPathfinder& Paths = Shape.In->bIgnoresSlow && World.FreePaths ? *World.FreePaths : *World.Paths;
        return Paths.Find(Shape.In->Anchor, Anchor, Clearance, Group.Route) && Group.Route.Num() > 0 && Group.Route.Last().Equals(Anchor, 1.0);
    }
}

FPlacement PlanPlacement(TConstArrayView<FPlacementGroup> Groups, const FVector2D& Destination, TOptional<float> Yaw, const FPlacementWorld& World)
{
    FPlacement Out;
    if (Groups.Num() == 0) { return Out; }

    TArray<FShape> Shapes;
    FVector2D From = FVector2D::ZeroVector;
    for (const FPlacementGroup& Group : Groups)
    {
        FShape& Shape = Shapes.AddDefaulted_GetRef();
        Shape.In = &Group;
        Shape.Offsets = SkirmishFormationOffsets(Group.Members, SkirmishSpacingCm * Group.BodyScale);
        Shape.Centre = Group.Centre.Get(Group.Anchor);
        From += Shape.Centre / Groups.Num();
    }
    const float LineYaw = Yaw.IsSet() ? Yaw.GetValue() : YawOf(Destination - From, Groups[0].Yaw);
    const FVector2D Forward = FVector2D(1, 0).GetRotated(LineYaw), Right = FVector2D(0, 1).GetRotated(LineYaw);
    // Keeping the current order from left to right stops paths crossing.
    Shapes.StableSort([&Right](const FShape& A, const FShape& B) { return (A.Centre | Right) < (B.Centre | Right); });

    // Rows no wider than the line, the first centred on the destination and the rest behind it.
    const auto LayOut = [&]()
    {
        TArray<FBox2D> Boxes;
        for (const FShape& Shape : Shapes) { Boxes.Add(Extent(Shape, Shape.Yaw, Forward, Right)); }
        double RowAt = 0.0, PreviousDepth = 0.0;
        for (int32 First = 0; First < Shapes.Num();)
        {
            double Width = Boxes[First].GetSize().Y, Depth = Boxes[First].GetSize().X;
            int32 End = First + 1;
            while (End < Shapes.Num() && Width + PlacementGapCm + Boxes[End].GetSize().Y <= PlacementLineCm)
            {
                Width += PlacementGapCm + Boxes[End].GetSize().Y;
                Depth = FMath::Max(Depth, Boxes[End].GetSize().X);
                ++End;
            }
            if (First > 0) { RowAt -= 0.5 * (PreviousDepth + Depth) + PlacementGapCm; }
            PreviousDepth = Depth;
            double Across = -0.5 * Width;
            for (int32 i = First; i < End; ++i)
            {
                Shapes[i].Slot = Destination + Forward * RowAt + Right * (Across + 0.5 * Boxes[i].GetSize().Y);
                Across += Boxes[i].GetSize().Y + PlacementGapCm;
            }
            First = End;
        }
    };
    for (FShape& Shape : Shapes)
    {
        Shape.Yaw = Yaw.IsSet() ? Yaw.GetValue() : YawOf(Destination - Shape.Centre, Shape.In->Yaw);
    }
    LayOut();
    if (!Yaw.IsSet())
    {
        // The facing follows each group's own spot; lay out again so that the room is reserved for that facing.
        for (FShape& Shape : Shapes) { Shape.Yaw = YawOf(Shape.Slot - Shape.Centre, Shape.In->Yaw); }
        LayOut();
    }

    TArray<FVector> Taken = World.Occupied;
    Out.bValid = true;
    for (FShape& Shape : Shapes)
    {
        const FVector2D Middle = Extent(Shape, Shape.Yaw, Forward, Right).GetCenter();
        const FVector2D Wanted = Shape.Slot - Forward * Middle.X - Right * Middle.Y;

        FPlacedGroup& Group = Out.Groups.AddDefaulted_GetRef();
        Group.Group = Shape.In->Group;
        Group.RadiusCm = Shape.In->RadiusCm;
        Group.Yaw = Shape.Yaw;

        bool bFits = Fit(Shape, Wanted, World, Taken, Group);
        for (double Step = AdjustStepCm; !bFits && Step <= PlacementAdjustCm; Step += AdjustStepCm)
        {
            for (int32 Turn = 0; !bFits && Turn < AdjustDirections; ++Turn)
            {
                bFits = Fit(Shape, Wanted + FVector2D(Step, 0).GetRotated(360.0 * Turn / AdjustDirections), World, Taken, Group);
                if (bFits) { Group.State = EPlacementState::Adjusted; }
            }
        }
        if (!bFits)
        {
            // Drawn where it was asked for, so that the trouble shows.
            Fit(Shape, Wanted, World, Taken, Group);
            Group.State = EPlacementState::Blocked;
            Out.bValid = false;
            Out.Reason = FString::Printf(TEXT("No room for group %d"), Shape.In->Number > 0 ? Shape.In->Number : Shape.In->Group + 1);
            continue;
        }
        for (const FVector2D& P : Group.Members)
        {
            Taken.Emplace(P.X, P.Y, Shape.In->RadiusCm);
            if (Group.State == EPlacementState::Valid && World.Plan && (World.Plan->FlagsAt(P) & MapSlowFlags(Shape.In->bIgnoresSlow))) { Group.State = EPlacementState::Penalty; }
        }
    }
    return Out;
}
