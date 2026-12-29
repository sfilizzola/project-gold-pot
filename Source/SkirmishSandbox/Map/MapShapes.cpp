#include "Map/MapShapes.h"

// Shapes are seated on the sloped ground: bases reach below the lowest ground under them and tops rise from
// the highest, so nothing hangs in the air or disappears into a hill.
namespace
{
    constexpr double SinkCm = 30.0;
    constexpr double GroundSampleCm = 50.0;
    // Long objects follow the ground in pieces no longer than this.
    constexpr double SegmentCm = 100.0;

    using FRing = TArray<FVector, TInlineAllocator<8>>;

    FVector At(const FVector2D& P, double Z) { return FVector(P.X, P.Y, Z); }

    FVector2D ToWorld(const FMapFootprint& Print, double X, double Y) { return Print.Centre + FVector2D(X, Y).GetRotated(Print.YawDegrees); }

    FRing Rectangle(const FMapFootprint& Print, double Z)
    {
        const double X = Print.HalfExtent.X, Y = Print.HalfExtent.Y;
        return { At(ToWorld(Print, X, Y), Z), At(ToWorld(Print, -X, Y), Z), At(ToWorld(Print, -X, -Y), Z), At(ToWorld(Print, X, -Y), Z) };
    }

    // Evenly spaced points on a circle, the first at Yaw.
    FRing Circle(const FVector2D& Centre, double Radius, double Z, int32 Sides, double Yaw)
    {
        FRing Ring;
        for (int32 i = 0; i < Sides; ++i) { Ring.Add(At(Centre + FVector2D(Radius, 0).GetRotated(Yaw + 360.0 * i / Sides), Z)); }
        return Ring;
    }

    FVector Middle(const FRing& Ring)
    {
        FVector Sum = FVector::ZeroVector;
        for (const FVector& P : Ring) { Sum += P; }
        return Sum / Ring.Num();
    }

    // The sides between two rings of equal size, and usually the top face. The bottom is never seen.
    void Prism(FMapMesh& Mesh, EMapColour Sides, EMapColour Cap, const FRing& Bottom, const FRing& Top, bool bCapTop = true)
    {
        const FVector Axis = (Middle(Bottom) + Middle(Top)) * 0.5;
        const FVector TopMiddle = Middle(Top);
        for (int32 i = 0; i < Bottom.Num(); ++i)
        {
            const int32 j = (i + 1) % Bottom.Num();
            FVector Outward = (Bottom[i] + Bottom[j] + Top[i] + Top[j]) * 0.25 - Axis;
            Outward.Z = 0;
            Mesh.Triangle(Sides, Bottom[i], Bottom[j], Top[j], Outward);
            Mesh.Triangle(Sides, Bottom[i], Top[j], Top[i], Outward);
            if (bCapTop) { Mesh.Triangle(Cap, TopMiddle, Top[i], Top[j], FVector::UpVector); }
        }
    }

    void Cone(FMapMesh& Mesh, EMapColour Colour, const FRing& Base, const FVector& Apex, bool bCloseBase)
    {
        const FVector Inside = Middle(Base) * 0.75 + Apex * 0.25;
        for (int32 i = 0; i < Base.Num(); ++i)
        {
            const int32 j = (i + 1) % Base.Num();
            Mesh.Triangle(Colour, Base[i], Base[j], Apex, (Base[i] + Base[j] + Apex) / 3.0 - Inside);
            if (bCloseBase) { Mesh.Triangle(Colour, Middle(Base), Base[i], Base[j], -FVector::UpVector); }
        }
    }

    void AddBoulder(FMapMesh& Mesh, const FMapFootprint& Print, const FVector2D& Ground, double Height, FRandomStream& Look)
    {
        // A rectangle with its corners cut.
        const double X = Print.HalfExtent.X, Y = Print.HalfExtent.Y;
        const FVector2D Outline[] = { { X, .6 * Y }, { .6 * X, Y }, { -.6 * X, Y }, { -X, .6 * Y },
            { -X, -.6 * Y }, { -.6 * X, -Y }, { .6 * X, -Y }, { X, -.6 * Y } };
        // The sides stand upright well above the highest ground, so nothing walks up them.
        const double Shoulder = Ground.Y + 0.55 * Height;
        FRing Base, Waist, Crown;
        for (const FVector2D& P : Outline)
        {
            Base.Add(At(ToWorld(Print, P.X, P.Y), Ground.X - SinkCm));
            Waist.Add(At(ToWorld(Print, P.X, P.Y), Shoulder));
            Crown.Add(At(ToWorld(Print, 0.55 * P.X, 0.55 * P.Y), Ground.Y + Height * Look.FRandRange(0.85f, 1.f)));
        }
        Prism(Mesh, EMapColour::Shadow, EMapColour::Shadow, Base, Waist);
        Prism(Mesh, EMapColour::Stone, EMapColour::Stone, Waist, Crown);
    }

    void AddPine(const FMapPlan& Plan, FMapMesh& Mesh, const FMapFootprint& Print, const FVector2D& Ground, double Height, bool bWalkUnder = false)
    {
        const double Radius = FMath::Min(Print.HalfExtent.X, Print.HalfExtent.Y);
        const double Centre = Plan.HeightAt(Print.Centre);
        const double TrunkBase = bWalkUnder ? 0.14 * Radius : 0.22 * Radius;
        const double TrunkTop = bWalkUnder ? 0.10 * Radius : 0.16 * Radius;
        Prism(Mesh, EMapColour::Timber, EMapColour::Timber, Circle(Print.Centre, TrunkBase, Ground.X - SinkCm, 6, Print.YawDegrees),
            Circle(Print.Centre, TrunkTop, Ground.Y + 0.42 * Height, 6, Print.YawDegrees));
        // Three overlapping cones; forest pines start higher so trunks and units read beneath the canopy.
        const double Base[] = { Centre + (bWalkUnder ? 120.0 : 50.0), Ground.Y + 0.38 * Height, Ground.Y + 0.6 * Height };
        const double Apex[] = { Ground.Y + 0.62 * Height, Ground.Y + 0.82 * Height, Ground.Y + Height };
        const double Width[] = { 1.0, 0.82, 0.58 };
        for (int32 i = 0; i < 3; ++i)
        {
            Cone(Mesh, i < 2 ? EMapColour::Needles : EMapColour::Tips,
                Circle(Print.Centre, Width[i] * Radius, Base[i], 8, Print.YawDegrees + 20.0 * i), At(Print.Centre, Apex[i]), true);
        }
    }

    // A broadleaf grown by splitting a trunk into three branches Depth times over, with faceted leaf clumps.
    // Solid edge broadleaves use Depth = 3 and a hidden blocker; walkable forest broadleaves use Depth = 2 and none.
    void AddBroadleaf(const FMapPlan& Plan, FMapMesh& Solid, FMapMesh& Decor, const FMapFootprint& Print, const FVector2D& Ground,
        double Height, FRandomStream& Look, int32 Depth = 3, bool bAddBlocker = true)
    {
        const double Radius = FMath::Min(Print.HalfExtent.X, Print.HalfExtent.Y);
        const double Top = Ground.Y + FMath::Min(bAddBlocker ? 0.6 * Height : 0.8 * Height, (bAddBlocker ? 150.0 : 260.0) + 2.0 * Radius);
        const FVector2D Axis = Print.Centre;
        double LeafTop = Ground.Y;

        // P pulled towards the trunk until it is at most Limit from it, and no higher than Ceiling.
        const auto Keep = [Axis](const FVector& P, double Limit, double Ceiling)
        {
            const FVector2D Out = (FVector2D(P) - Axis).GetClampedToMaxSize(FMath::Max(Limit, 0.0));
            return At(Axis + Out, FMath::Min(P.Z, Ceiling));
        };
        const auto Clump = [&](const FVector& Where, double Size)
        {
            const double Half = 0.8 * Size;
            const FVector Centre = Keep(Where, Radius - Size, Top - Half);
            const EMapColour Colour = Look.FRand() < 0.5f ? EMapColour::Needles : EMapColour::Tips;
            const FRing Ring = Circle(FVector2D(Centre), Size, Centre.Z, 6, Look.FRandRange(0.f, 60.f));
            Cone(Decor, Colour, Ring, Centre + FVector(0, 0, Half), false);
            Cone(Decor, Colour, Ring, Centre - FVector(0, 0, Half), false);
            LeafTop = FMath::Max(LeafTop, Centre.Z + Half);
        };

        const FVector Fork = At(Axis, Ground.Y + 0.2 * Height);
        const double TrunkScale = bAddBlocker ? 1.0 : 0.65;
        Prism(Decor, EMapColour::Timber, EMapColour::Timber, Circle(Axis, 0.22 * TrunkScale * Radius, Ground.X - SinkCm, 6, Print.YawDegrees),
            Circle(Axis, 0.16 * TrunkScale * Radius, Fork.Z, 6, Print.YawDegrees), false);

        const TFunction<void(const FVector&, const FVector&, double, double, int32)> Grow =
            [&](const FVector& From, const FVector& Along, double Length, double Thick, int32 Level)
        {
            const double Turn = Look.FRandRange(0.f, 360.f);
            for (int32 i = 0; i < 3; ++i)
            {
                // 30 to 50 degrees away from the parent, the three spread round it, never drooping far.
                const FVector2D Side = FVector2D(1, 0).GetRotated(Turn + 120.0 * i + Look.FRandRange(-25.f, 25.f));
                FVector Way = Along + FVector(Side.X, Side.Y, 0) * FMath::Tan(FMath::DegreesToRadians(Look.FRandRange(30.f, 50.f)));
                Way = Way.GetSafeNormal();
                Way.Z = FMath::Max(Way.Z, 0.35);
                Way = Way.GetSafeNormal();
                const FVector End = Keep(From + Way * Length, Radius - Thick, Top - 0.2 * Radius);
                Prism(Decor, EMapColour::Timber, EMapColour::Timber, Circle(FVector2D(From), Thick, From.Z, 4, Turn),
                    Circle(FVector2D(End), 0.65 * Thick, End.Z, 4, Turn), false);
                if (Level < Depth) { Grow(End, Way, 0.75 * Length, 0.65 * Thick, Level + 1); }
                else { Clump(End, Radius * Look.FRandRange(Depth < 3 ? 0.42f : 0.3f, Depth < 3 ? 0.54f : 0.42f)); }
            }
        };
        Grow(Fork, FVector::UpVector, (Depth < 3 ? 0.42 : 0.32) * (Top - Fork.Z), 0.14 * TrunkScale * Radius, 1);

        // Tiers of clumps fill the crown, wider and higher for walkable forest trees.
        const double Bottom = Plan.HeightAt(Axis) + (bAddBlocker ? 80.0 : 140.0);
        const int32 Tiers = Depth < 3 ? 2 : FMath::Max(2, FMath::CeilToInt32((Top - Bottom) / (0.7 * Radius)));
        const int32 PerTier = Depth < 3 ? 4 : 5;
        for (int32 Tier = 0; Tier < Tiers; ++Tier)
        {
            const double Up = (Tier + 0.5) / Tiers;
            const double Swell = FMath::Sin(UE_DOUBLE_PI * Up);
            for (int32 i = 0; i < PerTier; ++i)
            {
                const double Size = Radius * ((Depth < 3 ? 0.42 : 0.36) + 0.18 * Swell) * Look.FRandRange(0.8f, 1.2f);
                const double Turn = Print.YawDegrees + (360.0 / PerTier) * i + (180.0 / PerTier) * Tier + Look.FRandRange(-24.f, 24.f);
                const FVector2D Out = Axis + FVector2D((0.3 + 0.3 * Swell) * Radius * Look.FRandRange(0.8f, 1.2f), 0).GetRotated(Turn);
                Clump(At(Out, FMath::Lerp(Bottom, Top, Up) + Look.FRandRange(-0.35f, 0.35f) * Radius), Size);
            }
        }
        Clump(At(Axis, Top), 0.45 * Radius);

        if (!bAddBlocker) { return; }
        // Full width up to most of the crown, then drawn in to its top.
        const double Low = Ground.X - SinkCm;
        const double Shoulder = LeafTop - 0.35 * (LeafTop - Ground.Y);
        const FRing Base = Circle(Axis, Radius, Low, 8, Print.YawDegrees);
        const FRing Waist = Circle(Axis, Radius, Shoulder, 8, Print.YawDegrees);
        Prism(Solid, EMapColour::Unseen, EMapColour::Unseen, Base, Waist, false);
        Prism(Solid, EMapColour::Unseen, EMapColour::Unseen, Waist, Circle(Axis, 0.45 * Radius, LeafTop, 8, Print.YawDegrees));
    }

    // A fallen trunk lying along its footprint's X axis in ground-following segments, slightly sunk into the soil.
    void AddFallenLog(const FMapPlan& Plan, FMapMesh& Mesh, const FMapFootprint& Print, double Height)
    {
        constexpr int32 Sides = 6;
        const int32 Segments = FMath::Max(2, FMath::CeilToInt32(2.0 * Print.HalfExtent.X / SegmentCm));
        const double Radius = 0.5 * FMath::Min(2.0 * Print.HalfExtent.Y, Height);
        const FVector2D Side2D = FVector2D(0, 1).GetRotated(Print.YawDegrees);
        const FVector Across(Side2D.X, Side2D.Y, 0.0);
        const FVector Along(FVector2D(1, 0).GetRotated(Print.YawDegrees), 0.0);

        const auto Station = [&](int32 s)
        {
            const double T = static_cast<double>(s) / Segments;
            const FVector2D P = ToWorld(Print, FMath::Lerp(-Print.HalfExtent.X, Print.HalfExtent.X, T), 0.0);
            const double R = Radius * FMath::Lerp(1.0, 0.82, T);
            const FVector Centre(P.X, P.Y, Plan.HeightAt(P) + 0.72 * R);
            FRing Ring;
            for (int32 i = 0; i < Sides; ++i)
            {
                const double Angle = 2.0 * UE_DOUBLE_PI * i / Sides;
                Ring.Add(Centre + Across * (R * FMath::Cos(Angle)) + FVector::UpVector * (R * FMath::Sin(Angle)));
            }
            return Ring;
        };

        FRing Prev = Station(0);
        const FVector StartMid = Middle(Prev);
        for (int32 i = 0; i < Sides; ++i) { Mesh.Triangle(EMapColour::Timber, StartMid, Prev[i], Prev[(i + 1) % Sides], -Along); }
        for (int32 s = 1; s <= Segments; ++s)
        {
            const FRing Next = Station(s);
            const FVector Axis = (Middle(Prev) + Middle(Next)) * 0.5;
            for (int32 i = 0; i < Sides; ++i)
            {
                const int32 j = (i + 1) % Sides;
                const FVector Outward = (Prev[i] + Prev[j] + Next[i] + Next[j]) * 0.25 - Axis;
                Mesh.Triangle(EMapColour::Timber, Prev[i], Prev[j], Next[j], Outward);
                Mesh.Triangle(EMapColour::Timber, Prev[i], Next[j], Next[i], Outward);
            }
            Prev = Next;
        }
        const FVector EndMid = Middle(Prev);
        for (int32 i = 0; i < Sides; ++i) { Mesh.Triangle(EMapColour::Timber, EndMid, Prev[i], Prev[(i + 1) % Sides], Along); }
    }

    void AddWall(const FMapPlan& Plan, FMapMesh& Mesh, const FMapFootprint& Print, double Height)
    {
        const int32 Segments = FMath::Max(1, FMath::CeilToInt32(2.0 * Print.HalfExtent.X / SegmentCm));
        const double Half = Print.HalfExtent.X / Segments;
        for (int32 i = 0; i < Segments; ++i)
        {
            const FMapFootprint Segment{ ToWorld(Print, -Print.HalfExtent.X + (2 * i + 1) * Half, 0), FVector2D(Half, Print.HalfExtent.Y), Print.YawDegrees };
            const FVector2D Ground = MapShapes::GroundRange(Plan, Segment);
            Prism(Mesh, i % 3 == 2 ? EMapColour::Shadow : EMapColour::Stone, EMapColour::Shadow,
                Rectangle(Segment, Ground.X - SinkCm), Rectangle(Segment, Ground.Y + Height));
        }
    }

    // Two pillars in Solid. The lintel is high above the opening and outside the footprints, so it has no collision.
    void AddArch(const FMapPlan& Plan, const FMapObject& Object, FMapMesh& Solid, FMapMesh& Decor)
    {
        const FMapFootprint Whole{ Object.Position, FVector2D(Object.Size.X, Object.Size.Y) * 0.5, Object.YawDegrees };
        const double Top = MapShapes::GroundRange(Plan, Whole).Y + Object.Size.Z;
        const double Under = Top - 100.0;
        for (const FMapFootprint& Pillar : MapFootprints(Object))
        {
            Prism(Solid, EMapColour::Stone, EMapColour::Stone,
                Rectangle(Pillar, MapShapes::GroundRange(Plan, Pillar).X - SinkCm), Rectangle(Pillar, Under));
        }
        Prism(Decor, EMapColour::Shadow, EMapColour::Shadow, Rectangle(Whole, Under), Rectangle(Whole, Top));
        // Seen from below when walking through.
        const FRing Ceiling = Rectangle(Whole, Under);
        Decor.Triangle(EMapColour::Shadow, Ceiling[0], Ceiling[1], Ceiling[2], -FVector::UpVector);
        Decor.Triangle(EMapColour::Shadow, Ceiling[0], Ceiling[2], Ceiling[3], -FVector::UpVector);
    }

    // Square posts with two rails that follow the ground between them. Sight and shots must not pass under or between
    // the rails, so an unseen panel fills the fence from the ground to its height.
    void AddFence(const FMapPlan& Plan, FMapMesh& Mesh, const FMapFootprint& Print, double Height)
    {
        const double PostX = 14.0, PostY = FMath::Min(Print.HalfExtent.Y, 16.0);
        const double Run = FMath::Max(Print.HalfExtent.X - PostX, 0.0);
        const int32 Spans = FMath::Max(1, FMath::CeilToInt32(2.0 * Run / (2.0 * SegmentCm)));
        for (int32 i = 0; i <= Spans; ++i)
        {
            const FMapFootprint Post{ ToWorld(Print, -Run + 2.0 * Run * i / Spans, 0), FVector2D(PostX, PostY), Print.YawDegrees };
            const FVector2D Ground = MapShapes::GroundRange(Plan, Post);
            Prism(Mesh, EMapColour::Timber, EMapColour::Timber, Rectangle(Post, Ground.X - SinkCm), Rectangle(Post, Ground.Y + Height));
        }
        const int32 Panels = FMath::Max(1, FMath::CeilToInt32(2.0 * Print.HalfExtent.X / SegmentCm));
        const double PanelHalf = Print.HalfExtent.X / Panels;
        for (int32 i = 0; i < Panels; ++i)
        {
            const FMapFootprint Panel{ ToWorld(Print, -Print.HalfExtent.X + (2 * i + 1) * PanelHalf, 0), FVector2D(PanelHalf, 4.0), Print.YawDegrees };
            const FVector2D Ground = MapShapes::GroundRange(Plan, Panel);
            Prism(Mesh, EMapColour::Unseen, EMapColour::Unseen, Rectangle(Panel, Ground.X - SinkCm), Rectangle(Panel, Ground.Y + Height));
        }
        const int32 Pieces = Spans * 2;
        const double Half = Run / Pieces;
        for (int32 i = 0; i < Pieces; ++i)
        {
            const FMapFootprint Piece{ ToWorld(Print, -Run + (2 * i + 1) * Half, 0), FVector2D(Half, 6.0), Print.YawDegrees };
            const double Start = Plan.HeightAt(ToWorld(Print, -Run + 2 * i * Half, 0));
            const double End = Plan.HeightAt(ToWorld(Print, -Run + 2 * (i + 1) * Half, 0));
            for (const double Level : { 0.4 * Height, 0.78 * Height })
            {
                FRing Bottom = Rectangle(Piece, Level), Top = Rectangle(Piece, Level + 16.0);
                // Corners 0 and 3 are at the far end of the piece.
                for (int32 Corner = 0; Corner < 4; ++Corner)
                {
                    const double Lift = (Corner == 0 || Corner == 3) ? End : Start;
                    Bottom[Corner].Z += Lift;
                    Top[Corner].Z += Lift;
                }
                Prism(Mesh, EMapColour::Timber, EMapColour::Timber, Bottom, Top);
            }
        }
    }

    // A patch filled with small clumps on a jittered grid: leafy cones for brush, tilted stones for rubble.
    void AddPatch(const FMapPlan& Plan, FMapMesh& Mesh, const FMapFootprint& Print, bool bBrush, double Height, FRandomStream& Look)
    {
        const double Spacing = bBrush ? 140.0 : 130.0;
        const int32 CountX = FMath::Max(1, FMath::RoundToInt32(2.0 * Print.HalfExtent.X / Spacing));
        const int32 CountY = FMath::Max(1, FMath::RoundToInt32(2.0 * Print.HalfExtent.Y / Spacing));
        for (int32 X = 0; X < CountX; ++X)
        {
            for (int32 Y = 0; Y < CountY; ++Y)
            {
                const double Radius = bBrush ? Look.FRandRange(50.f, 80.f) : Look.FRandRange(20.f, 45.f);
                const double LimitX = FMath::Max(Print.HalfExtent.X - Radius, 0.0);
                const double LimitY = FMath::Max(Print.HalfExtent.Y - Radius, 0.0);
                const double JitterX = Look.FRandRange(-35.f, 35.f);
                const double JitterY = Look.FRandRange(-35.f, 35.f);
                const FVector2D P = ToWorld(Print,
                    FMath::Clamp(-Print.HalfExtent.X + (X + 0.5) * 2.0 * Print.HalfExtent.X / CountX + JitterX, -LimitX, LimitX),
                    FMath::Clamp(-Print.HalfExtent.Y + (Y + 0.5) * 2.0 * Print.HalfExtent.Y / CountY + JitterY, -LimitY, LimitY));
                const FVector2D Ground = MapShapes::GroundRange(Plan, { P, FVector2D(Radius, Radius), 0.f });
                const double Yaw = Look.FRandRange(0.f, 360.f);
                const double Top = Ground.Y + Height * Look.FRandRange(0.6f, 1.f);
                if (bBrush)
                {
                    // Rounded bushes, widest half way up, so that they do not read as small pines.
                    const EMapColour Colour = (X + Y) % 3 == 0 ? EMapColour::Tips : EMapColour::Needles;
                    const FRing Waist = Circle(P, Radius, Ground.Y + 0.5 * (Top - Ground.Y), 6, Yaw);
                    Prism(Mesh, Colour, Colour, Circle(P, 0.6 * Radius, Ground.X - 10.0, 6, Yaw), Waist, false);
                    Cone(Mesh, Colour, Waist, At(P, Top), false);
                }
                else
                {
                    const EMapColour Colour = (X + Y) % 2 == 0 ? EMapColour::Shadow : EMapColour::Stone;
                    FRing Cap = Circle(P, 0.6 * Radius, Top, 5, Yaw + 20.0);
                    for (FVector& Corner : Cap) { Corner.Z -= Look.FRandRange(0.f, 12.f); }
                    Prism(Mesh, Colour, Colour, Circle(P, Radius, Ground.X - 8.0, 5, Yaw), Cap);
                }
            }
        }
    }
}

FColor MapColourValue(EMapColour Colour)
{
    switch (Colour)
    {
    case EMapColour::Meadow: return FColor(0x93, 0x97, 0x35);
    case EMapColour::DryGrass: return FColor(0xBD, 0xAD, 0x51);
    case EMapColour::Dirt: return FColor(0xCE, 0x96, 0x57);
    case EMapColour::Needles: return FColor(0x37, 0x4D, 0x28);
    case EMapColour::Tips: return FColor(0x66, 0x78, 0x39);
    case EMapColour::Timber: return FColor(0x86, 0x53, 0x2D);
    case EMapColour::Stone: return FColor(0x89, 0x77, 0x72);
    case EMapColour::Shadow: return FColor(0x55, 0x4F, 0x57);
    default: return FColor(0x28, 0x7D, 0x91);
    }
}

void FMapMesh::Triangle(EMapColour Colour, FVector A, FVector B, FVector C, const FVector& Outward)
{
    const FColor Corners[3] = { Tint, Tint, Tint };
    Triangle(Colour, A, B, C, Outward, Corners);
}

void FMapMesh::Triangle(EMapColour Colour, FVector A, FVector B, FVector C, const FVector& Outward, const FColor (&Corners)[3])
{
    FColor ColourA = Corners[0], ColourB = Corners[1], ColourC = Corners[2];
    // Unreal's front face is the side (C - A) x (B - A) points to.
    FVector Normal = FVector::CrossProduct(C - A, B - A);
    if (FVector::DotProduct(Normal, Outward) < 0)
    {
        Swap(B, C);
        Swap(ColourB, ColourC);
        Normal = -Normal;
    }
    Normal = Normal.GetSafeNormal();

    FSection& Section = Sections[static_cast<int32>(Colour)];
    for (const FVector& Vertex : { A, B, C })
    {
        Section.Triangles.Add(Section.Vertices.Add(Vertex));
        Section.Normals.Add(Normal);
    }
    Section.Colors.Append({ ColourA, ColourB, ColourC });
}

bool MapShapes::IsBroadleaf(int32 Seed, const FVector2D& Position)
{
    return FMath::PerlinNoise2D(Position / 5000.0 + FVector2D(Seed & 255, 17.5)) > 0.0;
}

FVector2D MapShapes::GroundRange(const FMapPlan& Plan, const FMapFootprint& Print)
{
    const int32 CountX = FMath::Max(1, FMath::CeilToInt32(2.0 * Print.HalfExtent.X / GroundSampleCm));
    const int32 CountY = FMath::Max(1, FMath::CeilToInt32(2.0 * Print.HalfExtent.Y / GroundSampleCm));
    FVector2D Range(TNumericLimits<float>::Max(), TNumericLimits<float>::Lowest());
    for (int32 X = 0; X <= CountX; ++X)
    {
        for (int32 Y = 0; Y <= CountY; ++Y)
        {
            const double Height = Plan.HeightAt(ToWorld(Print,
                Print.HalfExtent.X * (2.0 * X / CountX - 1.0), Print.HalfExtent.Y * (2.0 * Y / CountY - 1.0)));
            Range.X = FMath::Min(Range.X, Height);
            Range.Y = FMath::Max(Range.Y, Height);
        }
    }
    return Range;
}

void MapShapes::AddGround(const FMapPlan& Plan, float WaterSurfaceCm, FMapMesh& Mesh, bool bBlend)
{
    const int32 Side = Plan.HeightSide();
    if (Side < 2 || Plan.Heights.Num() != Side * Side) { return; }
    const double Half = 0.5 * Plan.SizeCm;
    const auto Vertex = [&Plan, Side, Half](int32 X, int32 Y)
    {
        return FVector(-Half + X * Plan.HeightCellCm, -Half + Y * Plan.HeightCellCm, Plan.Heights[X * Side + Y]);
    };
    const auto Dry = [&Plan](const FVector& P)
    {
        return FMath::PerlinNoise2D(FVector2D(P.X, P.Y) / 1700.0 + FVector2D(Plan.Seed & 255, 0.5)) > 0.2;
    };
    // Banks and beds are bare earth, and so is the road.
    const auto Bare = [&Plan, WaterSurfaceCm](const FVector& Centre)
    {
        return Centre.Z < WaterSurfaceCm || (Plan.FlagsAt(FVector2D(Centre.X, Centre.Y)) & Cell_Road);
    };
    // The two faces of each grid square, on the same diagonal as FMapPlan::HeightAt.
    const auto ForEachFace = [Side](TFunctionRef<void(const FIntPoint (&)[3])> Visit)
    {
        for (int32 X = 0; X + 1 < Side; ++X)
        {
            for (int32 Y = 0; Y + 1 < Side; ++Y)
            {
                const FIntPoint Lower[3] = { { X, Y }, { X + 1, Y }, { X + 1, Y + 1 } };
                const FIntPoint Upper[3] = { { X, Y }, { X + 1, Y + 1 }, { X, Y + 1 } };
                Visit(Lower);
                Visit(Upper);
            }
        }
    };

    // Every corner of a bare face is dirt, and every corner of a forest face carries forest floor shading (alpha).
    TBitArray<> Dirty(false, Side * Side);
    TBitArray<> Forest(false, Side * Side);
    if (bBlend)
    {
        ForEachFace([&](const FIntPoint (&Grid)[3])
        {
            const FVector Centre = (Vertex(Grid[0].X, Grid[0].Y) + Vertex(Grid[1].X, Grid[1].Y) + Vertex(Grid[2].X, Grid[2].Y)) / 3.0;
            const bool bBare = Bare(Centre);
            const bool bForest = (Plan.FlagsAt(FVector2D(Centre.X, Centre.Y)) & Cell_Forest) != 0;
            if (bBare || bForest)
            {
                for (const FIntPoint& At : Grid)
                {
                    if (bBare) { Dirty[At.X * Side + At.Y] = true; }
                    if (bForest) { Forest[At.X * Side + At.Y] = true; }
                }
            }
        });
    }

    ForEachFace([&](const FIntPoint (&Grid)[3])
    {
        const FVector A = Vertex(Grid[0].X, Grid[0].Y), B = Vertex(Grid[1].X, Grid[1].Y), C = Vertex(Grid[2].X, Grid[2].Y);
        if (!bBlend)
        {
            const FVector Centre = (A + B + C) / 3.0;
            const bool bForest = (Plan.FlagsAt(FVector2D(Centre.X, Centre.Y)) & Cell_Forest) != 0;
            const EMapColour Colour = Bare(Centre) ? EMapColour::Dirt : bForest ? EMapColour::Needles : Dry(Centre) ? EMapColour::DryGrass : EMapColour::Meadow;
            Mesh.Triangle(Colour, A, B, C, FVector::UpVector);
            return;
        }
        FColor Corners[3];
        for (int32 i = 0; i < 3; ++i)
        {
            const int32 Idx = Grid[i].X * Side + Grid[i].Y;
            const bool bDirt = Dirty[Idx];
            const bool bDry = !bDirt && Dry(Vertex(Grid[i].X, Grid[i].Y));
            Corners[i] = FColor(bDirt || bDry ? 0 : 255, bDry ? 255 : 0, bDirt ? 255 : 0, Forest[Idx] ? 255 : 0);
        }
        Mesh.Triangle(EMapColour::Meadow, A, B, C, FVector::UpVector, Corners);
    });
}

FColor MapShapes::WaterDepthColour(float DepthCm)
{
    return FColor(static_cast<uint8>(FMath::RoundToInt32(255.f * FMath::Clamp(0.5f + DepthCm / 100.f, 0.f, 1.f))), 0, 0);
}

void MapShapes::AddWater(const FMapPlan& Plan, float WaterSurfaceCm, FMapMesh& Mesh, float LiftCm)
{
    const int32 Side = Plan.FlagSide();
    const double Half = 0.5 * Plan.SizeCm;
    const double Cell = Plan.FlagCellCm;
    const auto NearWater = [&Plan, Side](int32 X, int32 Y)
    {
        for (int32 I = FMath::Max(X - 1, 0); I <= FMath::Min(X + 1, Side - 1); ++I)
        {
            for (int32 J = FMath::Max(Y - 1, 0); J <= FMath::Min(Y + 1, Side - 1); ++J)
            {
                if (Plan.Flags[I * Side + J] & Cell_Water) { return true; }
            }
        }
        return false;
    };
    for (int32 X = 0; X < Side; ++X)
    {
        for (int32 Y = 0; Y < Side; ++Y)
        {
            if (!NearWater(X, Y)) { continue; }
            const FMapFootprint Print{ FVector2D(-Half + (X + 0.5) * Cell, -Half + (Y + 0.5) * Cell), FVector2D(0.5 * Cell), 0.f };
            const FRing Quad = Rectangle(Print, WaterSurfaceCm + LiftCm);
            FColor Depths[4];
            for (int32 i = 0; i < 4; ++i)
            {
                Depths[i] = WaterDepthColour(WaterSurfaceCm - Plan.HeightAt(FVector2D(Quad[i].X, Quad[i].Y)));
            }
            Mesh.Triangle(EMapColour::Pool, Quad[0], Quad[1], Quad[2], FVector::UpVector, { Depths[0], Depths[1], Depths[2] });
            Mesh.Triangle(EMapColour::Pool, Quad[0], Quad[2], Quad[3], FVector::UpVector, { Depths[0], Depths[2], Depths[3] });
        }
    }
}

void MapShapes::AddObject(const FMapPlan& Plan, const FMapObject& Object, int32 Index, FMapMesh& Solid, FMapMesh& Decor)
{
    const uint32 Hash = HashCombine(static_cast<uint32>(Plan.Seed), static_cast<uint32>(Index));
    FRandomStream Look(static_cast<int32>(Hash));
    // A slightly different brightness for each object. Not from Look, so the shapes stay as they were.
    const uint8 Shade = static_cast<uint8>(224 + HashCombine(Hash, 0x71e7u) % 32);
    Solid.Tint = Decor.Tint = FColor(Shade, Shade, Shade);
    if (Object.Kind == EMapObjectKind::RuinArch)
    {
        AddArch(Plan, Object, Solid, Decor);
        return;
    }
    const FMapFootprint Print = MapFootprints(Object)[0];
    const double Height = Object.Size.Z;
    switch (Object.Kind)
    {
    case EMapObjectKind::Boulder: AddBoulder(Solid, Print, GroundRange(Plan, Print), Height, Look); break;
    case EMapObjectKind::Pine:
        if (IsBroadleaf(Plan.Seed, Object.Position)) { AddBroadleaf(Plan, Solid, Decor, Print, GroundRange(Plan, Print), Height, Look); }
        else { AddPine(Plan, Solid, Print, GroundRange(Plan, Print), Height); }
        break;
    case EMapObjectKind::ForestTree:
        if (IsBroadleaf(Plan.Seed, Object.Position)) { AddBroadleaf(Plan, Solid, Decor, Print, GroundRange(Plan, Print), Height, Look, 2, false); }
        else { AddPine(Plan, Decor, Print, GroundRange(Plan, Print), Height, true); }
        break;
    case EMapObjectKind::FallenLog: AddFallenLog(Plan, Decor, Print, Height); break;
    case EMapObjectKind::RuinWall: AddWall(Plan, Solid, Print, Height); break;
    case EMapObjectKind::Fence: AddFence(Plan, Solid, Print, Height); break;
    case EMapObjectKind::Brush: AddPatch(Plan, Decor, Print, true, Height, Look); break;
    case EMapObjectKind::Rubble: AddPatch(Plan, Decor, Print, false, Height, Look); break;
    case EMapObjectKind::GrassTuft:
    {
        const FVector2D Ground = GroundRange(Plan, Print);
        const double Radius = Print.HalfExtent.X;
        const EMapColour Colour = Look.FRand() < 0.5f ? EMapColour::DryGrass : EMapColour::Tips;
        for (int32 Blade = 0; Blade < 3; ++Blade)
        {
            const double Yaw = Object.YawDegrees + 120.0 * Blade;
            const FVector2D Out = FVector2D(Radius, 0).GetRotated(Yaw);
            Cone(Decor, Colour, Circle(Print.Centre + Out * 0.4, 0.3 * Radius, Ground.X - 5.0, 3, Yaw),
                At(Print.Centre + Out, Ground.Y + Height * (Blade == 0 ? 1.0 : 0.75)), false);
        }
        break;
    }
    case EMapObjectKind::Pebble:
    {
        const FVector2D Ground = GroundRange(Plan, Print);
        Cone(Decor, Look.FRand() < 0.5f ? EMapColour::Shadow : EMapColour::Stone,
            Circle(Print.Centre, Print.HalfExtent.X, Ground.X - 5.0, 5, Object.YawDegrees), At(Print.Centre, Ground.Y + Height), false);
        break;
    }
    case EMapObjectKind::Torch:
    {
        const FVector2D Ground = GroundRange(Plan, Print);
        const FMapFootprint Post{ Print.Centre, Print.HalfExtent * 0.5, Print.YawDegrees };
        Prism(Decor, EMapColour::Timber, EMapColour::Timber, Rectangle(Post, Ground.X - 5.0), Rectangle(Post, Ground.Y + Height - 35.0));
        Cone(Decor, EMapColour::Dirt, Circle(Print.Centre, Print.HalfExtent.X, Ground.Y + Height - 35.0, 5, 0.0),
            At(Print.Centre, Ground.Y + Height), true);
        break;
    }
    default: break;
    }
}
