#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishTestWorld.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Map/MapShapes.h"
#include "Map/MapGenSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Movement/SkirmishFormation.h"
#include "Sandbox/TestCourse.h"
#include "Map/SkirmishArena.h"
#include "Characters/SkirmishProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"


#include "TestSupport/MapTestHelpers.h"

MAP_PLAY_TEST(FMapGroundTest, "Map.GroundMatchesPlan")
bool FMapGroundTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = SpawnBareMap(Skirmish);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }
    // Built over an earlier map, so stale or borrowed collision would show.
    Map->Generate(6);
    Map->Generate(5);
    const FMapPlan& Plan = Map->GetPlan();
    TestEqual(TEXT("plan seed"), Plan.Seed, 5);
    TestTrue(TEXT("Find returns the map"), AGeneratedMap::Find(Skirmish.World) == Map);

    FRandomStream Stream(1);
    int32 Checked = 0;
    for (int32 Try = 0; Try < 2000 && Checked < 50; ++Try)
    {
        const float X = Stream.FRandRange(-9900.f, 9900.f);
        const float Y = Stream.FRandRange(-9900.f, 9900.f);
        const FVector2D P(X, Y);
        if (NearBlocker(Plan, P, 100.0)) { continue; }
        ++Checked;
        FHitResult Hit;
        const bool bHit = Skirmish.World->LineTraceSingleByChannel(Hit, FVector(X, Y, 5000), FVector(X, Y, -1000), ECC_Visibility);
        TestTrue(FString::Printf(TEXT("ground at %.0f %.0f: hit %d at %.1f, plan %.1f"), X, Y, bHit, Hit.ImpactPoint.Z, Plan.HeightAt(P)),
            bHit && FMath::Abs(Hit.ImpactPoint.Z - Plan.HeightAt(P)) <= 5.f);
        TestEqual(TEXT("ground point height"), static_cast<float>(Map->GroundPoint(P).Z), Plan.HeightAt(P));
    }
    TestEqual(TEXT("points checked"), Checked, 50);

    // The edge walls stop units but not sight.
    FHitResult Hit;
    const FVector Inside(9900, 0, 1500), Outside(10300, 0, 1500);
    TestTrue(TEXT("edge wall blocks a unit"), Skirmish.World->SweepSingleByChannel(Hit, Inside, Outside, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 96.f)));
    TestFalse(TEXT("edge wall does not block sight"), Skirmish.World->LineTraceSingleByChannel(Hit, Inside, Outside, ECC_Visibility));
    return true;
}

// Every drawn section of the colours that have a surface uses its MI_Map_ instance, tinted with the palette colour.
MAP_PLAY_TEST(FMapSurfaceMaterialsTest, "Map.SurfaceMaterials")
bool FMapSurfaceMaterialsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = SpawnBareMap(Skirmish);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }
    const TPair<EMapColour, const TCHAR*> Surfaces[] = { { EMapColour::Meadow, TEXT("Meadow") }, { EMapColour::DryGrass, TEXT("DryGrass") },
        { EMapColour::Dirt, TEXT("Dirt") }, { EMapColour::Needles, TEXT("Needles") }, { EMapColour::Tips, TEXT("Tips") },
        { EMapColour::Timber, TEXT("Timber") }, { EMapColour::Stone, TEXT("Stone") }, { EMapColour::Shadow, TEXT("Shadow") },
        { EMapColour::Pool, TEXT("Pool") } };
    for (const int32 Seed : { 5, 6 })
    {
        Map->Generate(Seed);
        int32 Checked = 0;
        for (const TCHAR* Name : { TEXT("Ground"), TEXT("Water"), TEXT("Solid"), TEXT("Trees"), TEXT("Decor") })
        {
            UProceduralMeshComponent* Mesh = Named<UProceduralMeshComponent>(Map, Name);
            if (!TestNotNull(Name, Mesh)) { return false; }
            for (const TPair<EMapColour, const TCHAR*>& Surface : Surfaces)
            {
                const int32 Section = static_cast<int32>(Surface.Key);
                const FProcMeshSection* Data = Mesh->GetProcMeshSection(Section);
                if (!Data || Data->ProcVertexBuffer.Num() == 0) { continue; }
                ++Checked;
                const FString What = FString::Printf(TEXT("seed %d %s %s"), Seed, Name, Surface.Value);
                const UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Section));
                if (!TestNotNull(*What, Material) || !Material->Parent) { return false; }
                FLinearColor Colour;
                // The ground is one section that blends the three ground colours.
                if (FCString::Strcmp(Name, TEXT("Ground")) == 0)
                {
                    TestEqual(*(What + TEXT(" parent")), Material->Parent->GetName(), FString(TEXT("MI_Map_Ground")));
                    for (const TPair<const TCHAR*, EMapColour>& Ground : { TPair<const TCHAR*, EMapColour>(TEXT("MeadowColor"), EMapColour::Meadow),
                        TPair<const TCHAR*, EMapColour>(TEXT("DryColor"), EMapColour::DryGrass), TPair<const TCHAR*, EMapColour>(TEXT("DirtColor"), EMapColour::Dirt) })
                    {
                        TestTrue(*(What + Ground.Key), Material->GetVectorParameterValue(FName(Ground.Key), Colour)
                            && Colour.Equals(FLinearColor(MapColourValue(Ground.Value)), 0.001f));
                    }
                    continue;
                }
                TestEqual(*(What + TEXT(" parent")), Material->Parent->GetName(), FString::Printf(TEXT("MI_Map_%s"), Surface.Value));
                TestTrue(*(What + TEXT(" has Color")), Material->GetVectorParameterValue(FName(TEXT("Color")), Colour));
                TestTrue(*(What + TEXT(" palette colour")), Colour.Equals(FLinearColor(MapColourValue(Surface.Key)), 0.001f));
            }
        }
        TestTrue(TEXT("sections checked"), Checked >= 8);
    }
    return true;
}

// The ground is one mesh section whose corners carry how much meadow, dry grass and dirt they are.
MAP_PLAY_TEST(FMapGroundWeightsTest, "Map.GroundWeights")
bool FMapGroundWeightsTest::RunTest(const FString&)
{
    const FMapRules& Rules = UMapGenSettings::GetRules();
    int32 BadSums = 0, BadDirt = 0, DirtFaces = 0, Mixed = 0, Dry = 0;
    for (int32 Seed = 1; Seed <= 20; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        FMapMesh Mesh;
        MapShapes::AddGround(Plan, Rules.WaterSurfaceCm, Mesh, true);
        const FMapMesh::FSection& Ground = Mesh.Sections[static_cast<int32>(EMapColour::Meadow)];
        for (int32 i = 0; i < static_cast<int32>(EMapColour::Count); ++i)
        {
            if (i != static_cast<int32>(EMapColour::Meadow)) { TestEqual(TEXT("only one ground section"), Mesh.Sections[i].Vertices.Num(), 0); }
        }
        if (!TestEqual(TEXT("a colour for every vertex"), Ground.Colors.Num(), Ground.Vertices.Num())) { return false; }
        for (const FColor& C : Ground.Colors)
        {
            BadSums += int32(C.R) + C.G + C.B == 255 ? 0 : 1;
            Dry += C.G > 0;
        }
        for (int32 i = 0; i + 2 < Ground.Vertices.Num(); i += 3)
        {
            const FVector Centre = (Ground.Vertices[i] + Ground.Vertices[i + 1] + Ground.Vertices[i + 2]) / 3.0;
            const uint8 B0 = Ground.Colors[i].B, B1 = Ground.Colors[i + 1].B, B2 = Ground.Colors[i + 2].B;
            Mixed += B0 != B1 || B1 != B2;
            if (Centre.Z < Rules.WaterSurfaceCm || (Plan.FlagsAt(FVector2D(Centre.X, Centre.Y)) & Cell_Road))
            {
                ++DirtFaces;
                BadDirt += B0 == 255 && B1 == 255 && B2 == 255 ? 0 : 1;
            }
        }
    }
    TestEqual(TEXT("weights that do not add up to one"), BadSums, 0);
    TestTrue(TEXT("roads and beds were seen"), DirtFaces > 0);
    TestEqual(TEXT("road or bed faces not fully dirt"), BadDirt, 0);
    TestTrue(TEXT("dry grass appears"), Dry > 0);
    TestTrue(TEXT("some faces blend"), Mixed > 0);

    // Without the blending material the ground keeps one section a colour, so roads still show.
    FMapMesh Flat;
    MapShapes::AddGround(PlanMap(5, Rules), Rules.WaterSurfaceCm, Flat, false);
    TestTrue(TEXT("flat ground keeps its dirt section"), Flat.Sections[static_cast<int32>(EMapColour::Dirt)].Vertices.Num() > 0);
    return true;
}

// Water reaches past its cells into the bank, so the ground draws the shoreline, and every corner says how deep it is.
MAP_PLAY_TEST(FMapWaterShoreTest, "Map.WaterShore")
bool FMapWaterShoreTest::RunTest(const FString&)
{
    const FMapRules& Rules = UMapGenSettings::GetRules();
    int32 BadDepths = 0, Uncovered = 0, OnBank = 0, Deep = 0;
    for (int32 Seed = 1; Seed <= 20; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        FMapMesh Mesh;
        MapShapes::AddWater(Plan, Rules.WaterSurfaceCm, Mesh);
        const FMapMesh::FSection& Water = Mesh.Sections[static_cast<int32>(EMapColour::Pool)];
        TSet<FIntPoint> Drawn;
        for (int32 i = 0; i + 2 < Water.Vertices.Num(); i += 3)
        {
            const FVector Centre = (Water.Vertices[i] + Water.Vertices[i + 1] + Water.Vertices[i + 2]) / 3.0;
            Drawn.Add(FIntPoint(FMath::FloorToInt32((Centre.X + 0.5 * Plan.SizeCm) / Plan.FlagCellCm),
                FMath::FloorToInt32((Centre.Y + 0.5 * Plan.SizeCm) / Plan.FlagCellCm)));
        }
        for (int32 i = 0; i < Water.Vertices.Num(); ++i)
        {
            const FVector& At = Water.Vertices[i];
            const float Depth = Rules.WaterSurfaceCm - Plan.HeightAt(FVector2D(At.X, At.Y));
            BadDepths += Water.Colors[i].R == MapShapes::WaterDepthColour(Depth).R ? 0 : 1;
            OnBank += Depth < 0.f;
            Deep += Depth > 25.f;
        }
        const int32 Side = Plan.FlagSide();
        for (int32 X = 0; X < Side; ++X)
        {
            for (int32 Y = 0; Y < Side; ++Y)
            {
                if (!(Plan.Flags[X * Side + Y] & Cell_Water)) { continue; }
                for (int32 Dx = -1; Dx <= 1; ++Dx)
                {
                    for (int32 Dy = -1; Dy <= 1; ++Dy)
                    {
                        if (X + Dx < 0 || Y + Dy < 0 || X + Dx >= Side || Y + Dy >= Side) { continue; }
                        Uncovered += Drawn.Contains(FIntPoint(X + Dx, Y + Dy)) ? 0 : 1;
                    }
                }
            }
        }
    }
    TestEqual(TEXT("corners with the wrong depth"), BadDepths, 0);
    TestEqual(TEXT("water cells or their neighbours not drawn"), Uncovered, 0);
    TestTrue(TEXT("water reaches under the bank"), OnBank > 0);
    TestTrue(TEXT("some water is deep"), Deep > 0);
    return true;
}

// Objects differ a little in brightness, the same way every time the seed is built.
MAP_PLAY_TEST(FMapObjectTintTest, "Map.ObjectTint")
bool FMapObjectTintTest::RunTest(const FString&)
{
    const FMapPlan Plan = PlanMap(5, UMapGenSettings::GetRules());
    const auto Shades = [this, &Plan]()
    {
        TArray<uint8> Result;
        for (int32 Index = 0; Index < Plan.Objects.Num(); ++Index)
        {
            FMapMesh Solid, Decor;
            MapShapes::AddObject(Plan, Plan.Objects[Index], Index, Solid, Decor);
            for (const FMapMesh* Mesh : { &Solid, &Decor })
            {
                for (const FMapMesh::FSection& Section : Mesh->Sections)
                {
                    for (const FColor& C : Section.Colors) { Result.Add(C.R == C.G && C.G == C.B ? C.R : 0); }
                }
            }
        }
        return Result;
    };
    const TArray<uint8> First = Shades();
    TestTrue(TEXT("vertices were shaded"), First.Num() > 0);
    TestEqual(TEXT("shades outside grey 224 to 255"), First.FilterByPredicate([](uint8 V) { return V < 224; }).Num(), 0);
    TestTrue(TEXT("shades differ"), First.ContainsByPredicate([&First](uint8 V) { return V != First[0]; }));
    TestTrue(TEXT("same seed, same shades"), First == Shades());
    return true;
}

// Pine spots grow a pine or a broadleaf, in patches. A broadleaf stays inside the spot and blocks only with a hidden
// volume round its crown.
MAP_PLAY_TEST(FMapFractalTreesTest, "Map.FractalTrees")
bool FMapFractalTreesTest::RunTest(const FString&)
{
    const FMapRules& Rules = UMapGenSettings::GetRules();
    constexpr int32 Unseen = static_cast<int32>(EMapColour::Unseen);
    int32 Spots = 0, Broad = 0, Pairs = 0, Alike = 0;
    int32 Visible = 0, NoVolume = 0, VolumeOut = 0, VolumeShort = 0, Out = 0, Tall = 0, HighCrown = 0, Changed = 0;

    // Builds one broadleaf spot and counts what it gets wrong.
    const auto Check = [&](const FMapPlan& Plan, const FMapObject& Object, int32 Index)
    {
        FMapMesh Solid, Decor, Again, DecorAgain;
        MapShapes::AddObject(Plan, Object, Index, Solid, Decor);
        MapShapes::AddObject(Plan, Object, Index, Again, DecorAgain);
        const double Radius = 0.5 * FMath::Min(Object.Size.X, Object.Size.Y);
        const FVector2D Range = MapShapes::GroundRange(Plan, MapFootprints(Object)[0]);
        double VolumeLow = TNumericLimits<double>::Max(), VolumeHigh = TNumericLimits<double>::Lowest();
        double LeafLow = TNumericLimits<double>::Max(), LeafHigh = TNumericLimits<double>::Lowest();
        for (int32 i = 0; i < static_cast<int32>(EMapColour::Count); ++i)
        {
            Visible += i != Unseen && Solid.Sections[i].Vertices.Num() > 0;
            Changed += !(Decor.Sections[i].Vertices == DecorAgain.Sections[i].Vertices)
                || !(Solid.Sections[i].Vertices == Again.Sections[i].Vertices);
            const bool bLeaf = i == static_cast<int32>(EMapColour::Needles) || i == static_cast<int32>(EMapColour::Tips);
            for (const FVector& V : Decor.Sections[i].Vertices)
            {
                Out += FVector2D::Distance(FVector2D(V), Object.Position) > Radius + 1.0;
                Tall += V.Z > Range.Y + Object.Size.Z + 1.0;
                if (bLeaf) { LeafLow = FMath::Min(LeafLow, V.Z); LeafHigh = FMath::Max(LeafHigh, V.Z); }
            }
        }
        for (const FVector& V : Solid.Sections[Unseen].Vertices)
        {
            VolumeOut += FVector2D::Distance(FVector2D(V), Object.Position) > Radius + 1.0;
            VolumeLow = FMath::Min(VolumeLow, V.Z);
            VolumeHigh = FMath::Max(VolumeHigh, V.Z);
        }
        NoVolume += Solid.Sections[Unseen].Vertices.Num() == 0;
        VolumeShort += !(VolumeLow <= Range.X && FMath::Abs(VolumeHigh - LeafHigh) <= 1.0);
        HighCrown += !(LeafLow <= Plan.HeightAt(Object.Position) + 160.0);
    };

    for (int32 Seed = 1; Seed <= 20; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, Rules);
        TArray<int32> Pines;
        for (int32 Index = 0; Index < Plan.Objects.Num(); ++Index)
        {
            const FMapObject& Object = Plan.Objects[Index];
            if (Object.Kind != EMapObjectKind::Pine) { continue; }
            const bool bBroad = MapShapes::IsBroadleaf(Seed, Object.Position);
            ++Spots;
            for (const int32 Other : Pines)
            {
                if (FVector2D::Distance(Object.Position, Plan.Objects[Other].Position) < 1200.0)
                {
                    ++Pairs;
                    Alike += bBroad == MapShapes::IsBroadleaf(Seed, Plan.Objects[Other].Position);
                }
            }
            Pines.Add(Index);
            if (bBroad) { ++Broad; Check(Plan, Object, Index); }
        }
    }
    const double Share = Spots ? double(Broad) / Spots : 0.0;
    TestTrue(FString::Printf(TEXT("broadleaf share %.2f is about half"), Share), Share >= 0.35 && Share <= 0.65);
    TestTrue(FString::Printf(TEXT("%d of %d near pairs are one kind"), Alike, Pairs), Pairs > 0 && Alike >= 0.8 * Pairs);

    // The smallest spot a tree could get.
    const FMapPlan Plan = PlanMap(5, Rules);
    FMapObject Small{ EMapObjectKind::Pine, FVector2D::ZeroVector, 0.f, FVector(80, 80, 250) };
    for (int32 Step = 0; Step < 200 && !MapShapes::IsBroadleaf(5, Small.Position); ++Step) { Small.Position.X += 500.0; }
    if (!TestTrue(TEXT("found a broadleaf spot"), MapShapes::IsBroadleaf(5, Small.Position))) { return false; }
    Check(Plan, Small, 0);

    TestEqual(TEXT("broadleaf collision that is drawn"), Visible, 0);
    TestEqual(TEXT("broadleafs without a blocker"), NoVolume, 0);
    TestEqual(TEXT("blocker corners outside the spot"), VolumeOut, 0);
    TestEqual(TEXT("blockers not reaching from the ground to the crown top"), VolumeShort, 0);
    TestEqual(TEXT("corners outside the spot"), Out, 0);
    TestEqual(TEXT("corners above the tree height"), Tall, 0);
    TestEqual(TEXT("crowns that start too high"), HighCrown, 0);
    TestEqual(TEXT("trees that differ on a second build"), Changed, 0);

    // Building another map and coming back leaves nothing over.
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = SpawnBareMap(Skirmish);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }
    const auto Counts = [Map]()
    {
        return TPair<int32, int32>(VertexCount(Named<UProceduralMeshComponent>(Map, TEXT("Trees"))),
            VertexCount(Named<UProceduralMeshComponent>(Map, TEXT("Decor"))));
    };
    Map->Generate(5);
    const TPair<int32, int32> First = Counts();
    Map->Generate(6);
    Map->Generate(5);
    TestTrue(TEXT("same trees after a rematch"), First == Counts());
    return true;
}

MAP_PLAY_TEST(FMapBlockersTest, "Map.BlockersCollide")
bool FMapBlockersTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = SpawnBareMap(Skirmish);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }
    Map->Generate(5);
    const FMapPlan& Plan = Map->GetPlan();
    UProceduralMeshComponent* Solid = Named<UProceduralMeshComponent>(Map, TEXT("Solid"));
    UProceduralMeshComponent* Trees = Named<UProceduralMeshComponent>(Map, TEXT("Trees"));
    if (!TestNotNull(TEXT("solid component"), Solid) || !TestNotNull(TEXT("trees component"), Trees)) { return false; }

    const FMapObject* Boulder = Lonely(Plan, EMapObjectKind::Boulder);
    const FMapObject* Brush = Lonely(Plan, EMapObjectKind::Brush);
    const FMapObject* Grass = Lonely(Plan, EMapObjectKind::GrassTuft);
    if (!TestTrue(TEXT("seed 5 has a lone boulder, brush patch and tuft"), Boulder && Brush && Grass)) { return false; }
    FHitResult Hit;
    TestTrue(TEXT("a unit hits the boulder"), SweepAcross(Map, *Boulder, Hit) && Hit.GetComponent() == Solid);
    TestFalse(TEXT("a unit walks through brush"), SweepAcross(Map, *Brush, Hit));
    TestFalse(TEXT("a unit walks through grass"), SweepAcross(Map, *Grass, Hit));

    // Nothing collidable sticks out of the footprints the planner kept its gaps against.
    int32 Outside = 0;
    for (UProceduralMeshComponent* Mesh : { Solid, Trees })
    {
        for (int32 Section = 0; Section < Mesh->GetNumSections(); ++Section)
        {
            for (const FProcMeshVertex& Vertex : Mesh->GetProcMeshSection(Section)->ProcVertexBuffer)
            {
                Outside += NearBlocker(Plan, FVector2D(Vertex.Position.X, Vertex.Position.Y), 0.5) ? 0 : 1;
            }
        }
    }
    TestTrue(TEXT("trees have vertices"), VertexCount(Trees) > 0);
    TestTrue(TEXT("solid has vertices"), VertexCount(Solid) > 0);
    TestEqual(TEXT("solid vertices outside every footprint"), Outside, 0);

    // Every kind of blocker stops a unit, and all but Trees stop sight, across each of its footprints; an arch leaves
    // its opening free.
    const EMapObjectKind Kinds[] = { EMapObjectKind::Boulder, EMapObjectKind::Pine, EMapObjectKind::RuinWall,
        EMapObjectKind::RuinArch, EMapObjectKind::Fence };
    const TCHAR* KindNames[] = { TEXT("boulder"), TEXT("pine"), TEXT("ruin wall"), TEXT("arch pillar"), TEXT("fence") };
    int32 Tried[5] = {}, UnitMissed[5] = {}, SightMissed[5] = {};
    int32 Gaps = 0, UnderRails = 0, BetweenRails = 0, Openings = 0, Obstructed = 0;
    for (int32 Seed = 5; Seed < 25; ++Seed)
    {
        Map->Generate(Seed);
        const FCrossing Cross{ Map, Solid };
        const FCrossing Wood{ Map, Trees };
        for (const FMapObject& Object : Map->GetPlan().Objects)
        {
            const int32 Kind = static_cast<int32>(MakeArrayView(Kinds).Find(Object.Kind));
            if (Kind == INDEX_NONE) { continue; }
            for (const FMapFootprint& Print : MapFootprints(Object))
            {
                const FVector2D Half = FVector2D(0, Print.HalfExtent.Y + 60.0).GetRotated(Print.YawDegrees);
                // Just off the middle, so the line does not run exactly along the seam between two wall pieces.
                const FVector2D Centre = Print.Centre + FVector2D(7.0, 0).GetRotated(Print.YawDegrees);
                const FVector2D From = Centre - Half, To = Centre + Half;
                if (!ClearOfOthers(Map->GetPlan(), From, To, Object)) { continue; }
                ++Tried[Kind];
                const bool bTree = Object.Kind == EMapObjectKind::Pine;
                UnitMissed[Kind] += (bTree ? Wood : Cross).Unit(From, To) ? 0 : 1;
                // For a Tree this counts the lines it stops; there should be none.
                SightMissed[Kind] += bTree ? (Wood.Sight(From, To, 20.0) ? 1 : 0) : (Cross.Sight(From, To, 20.0) ? 0 : 1);
            }
            if (Object.Kind == EMapObjectKind::Fence)
            {
                // Half way between each pair of posts, under the lower rail and between the two.
                const double Run = 0.5 * Object.Size.X - 14.0;
                const int32 Spans = FMath::Max(1, FMath::CeilToInt32(Run / 100.0));
                for (int32 Span = 0; Span < Spans; ++Span)
                {
                    const FVector2D Middle = Object.Position + FVector2D(-Run + (2 * Span + 1) * Run / Spans + 7.0, 0).GetRotated(Object.YawDegrees);
                    const FVector2D Half = FVector2D(0, 0.5 * Object.Size.Y + 60.0).GetRotated(Object.YawDegrees);
                    if (!ClearOfOthers(Map->GetPlan(), Middle - Half, Middle + Half, Object)) { continue; }
                    ++Gaps;
                    UnderRails += Cross.Sight(Middle - Half, Middle + Half, 20.0) ? 0 : 1;
                    BetweenRails += Cross.Sight(Middle - Half, Middle + Half, 0.65 * Object.Size.Z) ? 0 : 1;
                }
            }
            if (Object.Kind == EMapObjectKind::RuinArch)
            {
                const FVector2D Half = FVector2D(0, 0.5 * Object.Size.Y + 60.0).GetRotated(Object.YawDegrees);
                if (!ClearOfOthers(Map->GetPlan(), Object.Position - Half, Object.Position + Half, Object)) { continue; }
                ++Openings;
                Obstructed += Cross.Unit(Object.Position - Half, Object.Position + Half) ? 1 : 0;
            }
        }
    }
    for (int32 Kind = 0; Kind < 5; ++Kind)
    {
        TestTrue(FString::Printf(TEXT("%s was checked"), KindNames[Kind]), Tried[Kind] >= 5);
        TestEqual(FString::Printf(TEXT("%ss a unit walks through, of %d"), KindNames[Kind], Tried[Kind]), UnitMissed[Kind], 0);
        TestEqual(FString::Printf(TEXT("%ss with the wrong effect on sight, of %d"), KindNames[Kind], Tried[Kind]), SightMissed[Kind], 0);
    }
    TestTrue(TEXT("fence gaps and arch openings were checked"), Gaps >= 5 && Openings >= 5);
    TestEqual(FString::Printf(TEXT("sight under the lower rail, of %d gaps"), Gaps), UnderRails, 0);
    TestEqual(FString::Printf(TEXT("sight between the rails, of %d gaps"), Gaps), BetweenRails, 0);
    TestEqual(FString::Printf(TEXT("arch openings a unit cannot pass, of %d"), Openings), Obstructed, 0);

    // Walls on slopes neither hang in the air nor sink: every metre blocks just above the ground and stands full height.
    FCollisionQueryParams Params;
    Params.AddIgnoredComponent(Named<UProceduralMeshComponent>(Map, TEXT("Ground")));
    int32 Walls = 0;
    double Steepest = 0.0;
    for (int32 Seed = 5; Seed < 40 && (Walls < 20 || Steepest < 100.0); ++Seed)
    {
        Map->Generate(Seed);
        for (const FMapObject& Object : Map->GetPlan().Objects)
        {
            if (Object.Kind != EMapObjectKind::RuinWall) { continue; }
            ++Walls;
            const FVector2D Across = FVector2D(0, 0.5 * Object.Size.Y + 20.0).GetRotated(Object.YawDegrees);
            double Low = 1.e9, High = -1.e9;
            for (double Along = -0.5 * Object.Size.X + 10.0; Along <= 0.5 * Object.Size.X - 10.0; Along += 50.0)
            {
                const FVector2D P = Object.Position + FVector2D(Along, 0).GetRotated(Object.YawDegrees);
                const float Ground = Map->GetPlan().HeightAt(P);
                Low = FMath::Min<double>(Low, Ground);
                High = FMath::Max<double>(High, Ground);
                const FVector2D From = P - Across, To = P + Across;
                TestTrue(TEXT("wall has no gap under it"), Skirmish.World->LineTraceSingleByChannel(Hit, FVector(From.X, From.Y, Ground + 5),
                    FVector(To.X, To.Y, Ground + 5), ECC_Visibility, Params));
                TestTrue(TEXT("wall is not buried"), Skirmish.World->LineTraceSingleByChannel(Hit, FVector(P.X, P.Y, 3000),
                    FVector(P.X, P.Y, Ground), ECC_Visibility, Params) && Hit.ImpactPoint.Z >= Ground + Object.Size.Z - 1.0);
            }
            Steepest = FMath::Max(Steepest, High - Low);
        }
    }
    TestTrue(FString::Printf(TEXT("checked walls (%d), some on a slope (%.0f cm)"), Walls, Steepest), Walls >= 20 && Steepest >= 100.0);
    return true;
}

MAP_PLAY_TEST(FMapRegenerateTest, "Map.RegenerateReplaces")
bool FMapRegenerateTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = SpawnBareMap(Skirmish);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }

    // A real model for boulders, so that replacing instanced components is covered too.
    UMapGenSettings* Settings = GetMutableDefault<UMapGenSettings>();
    const auto SavedOverrides = Settings->MeshOverrides;
    Settings->MeshOverrides.Reset();
    Settings->MeshOverrides.Add(EMapObjectKind::Boulder, TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube"))));

    AGeneratedMap* Once = Skirmish.World->SpawnActor<AGeneratedMap>();
    Once->Generate(8);
    Map->Generate(7);
    Map->Generate(8);
    TestEqual(TEXT("component count"), Map->GetComponents().Num(), Once->GetComponents().Num());
    for (const TCHAR* Name : { TEXT("Ground"), TEXT("Water"), TEXT("Solid"), TEXT("Decor") })
    {
        const UProceduralMeshComponent* Mesh = Named<UProceduralMeshComponent>(Map, Name);
        const UProceduralMeshComponent* Fresh = Named<UProceduralMeshComponent>(Once, Name);
        if (!TestTrue(Name, Mesh && Fresh)) { continue; }
        TestEqual(FString::Printf(TEXT("%s vertices"), Name), VertexCount(Mesh), VertexCount(Fresh));
    }

    int32 Boulders = 0;
    for (const FMapObject& Object : Map->GetPlan().Objects) { Boulders += Object.Kind == EMapObjectKind::Boulder ? 1 : 0; }
    TArray<UInstancedStaticMeshComponent*> Instanced;
    Map->GetComponents<UInstancedStaticMeshComponent>(Instanced);
    TestEqual(TEXT("one instanced component for the override"), Instanced.Num(), 1);
    if (Instanced.Num() == 1)
    {
        TestEqual(TEXT("an instance for every boulder"), Instanced[0]->GetInstanceCount(), Boulders);
        TestTrue(TEXT("instanced blockers collide"), Instanced[0]->IsCollisionEnabled());
    }

    Settings->MeshOverrides = SavedOverrides;
    Map->Generate(8);
    Map->GetComponents<UInstancedStaticMeshComponent>(Instanced);
    TestEqual(TEXT("no instanced component without overrides"), Instanced.Num(), 0);
    return true;
}

MAP_PLAY_TEST(FMapHazeTest, "Map.Haze")
bool FMapHazeTest::RunTest(const FString&)
{
    for (const UClass* Class : { AGeneratedMap::StaticClass(), ASkirmishArena::StaticClass() })
    {
        const UExponentialHeightFogComponent* Haze = Class->GetDefaultObject<AActor>()->FindComponentByClass<UExponentialHeightFogComponent>();
        if (!TestNotNull(*Class->GetName(), Haze)) { return false; }
        TestTrue(TEXT("fighting range is clear"), Haze->StartDistance >= 4000.f);
        TestTrue(TEXT("never solid"), Haze->FogMaxOpacity <= 0.35f);
        TestTrue(TEXT("there is some"), Haze->FogDensity > 0.f);
        TestFalse(TEXT("not volumetric"), Haze->bEnableVolumetricFog);
    }
    return true;
}

MAP_PLAY_TEST(FMapMistMeshTest, "Map.MistMesh")
bool FMapMistMeshTest::RunTest(const FString&)
{
    const FMapRules& Rules = UMapGenSettings::GetRules();
    const FMapPlan Plan = PlanTestCourse(Rules);   // has a pond
    FMapMesh Water, Mist;
    MapShapes::AddWater(Plan, Rules.WaterSurfaceCm, Water);
    MapShapes::AddWater(Plan, Rules.WaterSurfaceCm, Mist, 40.f);
    const FMapMesh::FSection& Low = Water.Sections[static_cast<int32>(EMapColour::Pool)];
    const FMapMesh::FSection& High = Mist.Sections[static_cast<int32>(EMapColour::Pool)];
    if (!TestTrue(TEXT("same shape"), Low.Vertices.Num() > 0 && Low.Vertices.Num() == High.Vertices.Num())) { return false; }
    int32 Wrong = 0;
    for (int32 i = 0; i < Low.Vertices.Num(); ++i)
    {
        Wrong += !High.Vertices[i].Equals(Low.Vertices[i] + FVector(0, 0, 40), 0.01) || High.Colors[i] != Low.Colors[i];
    }
    TestEqual(TEXT("lifted, same depths"), Wrong, 0);
    return true;
}

MAP_PLAY_TEST(FMapMistTest, "Map.Mist")
bool FMapMistTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    const FMapRules& Rules = UMapGenSettings::GetRules();
    Map->Build(PlanTestCourse(Rules), Rules);
    UProceduralMeshComponent* Mist = nullptr;
    for (UProceduralMeshComponent* Mesh : TInlineComponentArray<UProceduralMeshComponent*>(Map))
    {
        if (Mesh->GetFName() == TEXT("Mist")) { Mist = Mesh; }
    }
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_map_materials.py"), Mist)) { return false; }
    const int32 Pool = static_cast<int32>(EMapColour::Pool);
    TestTrue(TEXT("drawn over the pond"), Mist->GetProcMeshSection(Pool) && Mist->GetProcMeshSection(Pool)->ProcVertexBuffer.Num() > 0);
    TestTrue(TEXT("its own material"), Mist->GetMaterial(Pool) && Mist->GetMaterial(Pool)->GetName() == TEXT("M_MapMist"));
    TestTrue(TEXT("nothing touches it"), Mist->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    TestFalse(TEXT("no shadow"), Mist->CastShadow != 0);
    // A dry map keeps no mist from the last one.
    FMapPlan Dry = PlanTestCourse(Rules);
    for (uint8& Cell : Dry.Flags) { Cell &= ~Cell_Water; }
    Map->Build(MoveTemp(Dry), Rules);
    TestTrue(TEXT("none on a dry map"), !Mist->GetProcMeshSection(Pool) || Mist->GetProcMeshSection(Pool)->ProcVertexBuffer.Num() == 0);
    return true;
}

MAP_PLAY_TEST(FMapForestShapesTest, "Map.ForestShapes")
bool FMapForestShapesTest::RunTest(const FString&)
{
    FMapPlan Plan;
    Plan.Seed = 5;
    Plan.SizeCm = 2000.f;
    Plan.HeightCellCm = 200.f;
    Plan.FlagCellCm = 100.f;
    const int32 HSide = Plan.HeightSide();
    Plan.Heights.SetNumZeroed(HSide * HSide);
    for (int32 X = 0; X < HSide; ++X)
    {
        for (int32 Y = 0; Y < HSide; ++Y) { Plan.Heights[X * HSide + Y] = X * 15.f; }
    }
    const int32 FSide = Plan.FlagSide();
    Plan.Flags.SetNumZeroed(FSide * FSide);
    for (int32 X = 0; X < FSide; ++X)
    {
        for (int32 Y = 0; Y < FSide; ++Y)
        {
            const FVector2D At = Plan.CellCentre(X, Y);
            if (FMath::Abs(At.X) <= 300.0 && FMath::Abs(At.Y) <= 300.0) { Plan.Flags[X * FSide + Y] |= Cell_Forest | Cell_Slow; }
            else if (At.X >= 600.0 && At.X <= 800.0) { Plan.Flags[X * FSide + Y] |= Cell_Road; }
        }
    }

    FVector2D PinePos = FVector2D::ZeroVector, BroadPos = FVector2D::ZeroVector;
    for (int32 Step = 0; Step < 200 && MapShapes::IsBroadleaf(Plan.Seed, PinePos); ++Step) { PinePos.X += 500.0; }
    for (int32 Step = 0; Step < 200 && !MapShapes::IsBroadleaf(Plan.Seed, BroadPos); ++Step) { BroadPos.X += 500.0; }
    if (!TestTrue(TEXT("found pine and broadleaf positions"), !MapShapes::IsBroadleaf(Plan.Seed, PinePos) && MapShapes::IsBroadleaf(Plan.Seed, BroadPos))) { return false; }

    auto TotalVerts = [](const FMapMesh& Mesh)
    {
        int32 Count = 0;
        for (const FMapMesh::FSection& S : Mesh.Sections) { Count += S.Vertices.Num(); }
        return Count;
    };
    auto TotalTris = [](const FMapMesh& Mesh)
    {
        int32 Count = 0;
        for (const FMapMesh::FSection& S : Mesh.Sections) { Count += S.Triangles.Num() / 3; }
        return Count;
    };

    const FMapObject ForestPine{ EMapObjectKind::ForestTree, PinePos, 30.f, FVector(300, 300, 700) };
    const FMapObject ForestBroad{ EMapObjectKind::ForestTree, BroadPos, 45.f, FVector(300, 300, 700) };
    const FMapObject Log{ EMapObjectKind::FallenLog, FVector2D(0, 0), 20.f, FVector(380, 60, 60) };

    for (const TPair<const TCHAR*, FMapObject>& Pair : { TPair<const TCHAR*, FMapObject>(TEXT("forest pine"), ForestPine),
        TPair<const TCHAR*, FMapObject>(TEXT("forest broadleaf"), ForestBroad) })
    {
        FMapMesh Solid, Decor, SolidAgain, DecorAgain;
        MapShapes::AddObject(Plan, Pair.Value, 7, Solid, Decor);
        MapShapes::AddObject(Plan, Pair.Value, 7, SolidAgain, DecorAgain);
        TestEqual(*FString::Printf(TEXT("%s adds no solid vertices"), Pair.Key), TotalVerts(Solid), 0);
        TestTrue(*FString::Printf(TEXT("%s has bark"), Pair.Key), Decor.Sections[static_cast<int32>(EMapColour::Timber)].Vertices.Num() > 0);
        TestTrue(*FString::Printf(TEXT("%s has foliage"), Pair.Key),
            Decor.Sections[static_cast<int32>(EMapColour::Needles)].Vertices.Num() + Decor.Sections[static_cast<int32>(EMapColour::Tips)].Vertices.Num() > 0);

        const double Radius = 0.5 * FMath::Min(Pair.Value.Size.X, Pair.Value.Size.Y);
        const FVector2D Range = MapShapes::GroundRange(Plan, MapFootprints(Pair.Value)[0]);
        int32 Out = 0, Tall = 0, Diff = 0;
        for (int32 i = 0; i < static_cast<int32>(EMapColour::Count); ++i)
        {
            Diff += !(Decor.Sections[i].Vertices == DecorAgain.Sections[i].Vertices);
            for (const FVector& V : Decor.Sections[i].Vertices)
            {
                Out += FVector2D::Distance(FVector2D(V), Pair.Value.Position) > Radius + 1.0;
                Tall += V.Z > Range.Y + Pair.Value.Size.Z + 1.0;
            }
        }
        TestEqual(*FString::Printf(TEXT("%s outside radius"), Pair.Key), Out, 0);
        TestEqual(*FString::Printf(TEXT("%s above height"), Pair.Key), Tall, 0);
        TestEqual(*FString::Printf(TEXT("%s deterministic"), Pair.Key), Diff, 0);
        if (FCString::Strcmp(Pair.Key, TEXT("forest broadleaf")) == 0)
        {
            TestTrue(FString::Printf(TEXT("forest broadleaf tris %d < 450"), TotalTris(Decor)), TotalTris(Decor) < 450);
        }
    }

    {
        FMapMesh Solid, Decor, SolidAgain, DecorAgain;
        MapShapes::AddObject(Plan, Log, 11, Solid, Decor);
        MapShapes::AddObject(Plan, Log, 11, SolidAgain, DecorAgain);
        TestEqual(TEXT("log adds no solid vertices"), TotalVerts(Solid), 0);
        const FMapMesh::FSection& Bark = Decor.Sections[static_cast<int32>(EMapColour::Timber)];
        TestTrue(TEXT("log has bark vertices"), Bark.Vertices.Num() > 0);
        TestTrue(TEXT("log deterministic"), Bark.Vertices == DecorAgain.Sections[static_cast<int32>(EMapColour::Timber)].Vertices);
        double Low = TNumericLimits<double>::Max(), High = TNumericLimits<double>::Lowest();
        for (const FVector& V : Bark.Vertices) { Low = FMath::Min(Low, V.Z); High = FMath::Max(High, V.Z); }
        const FVector2D Range = MapShapes::GroundRange(Plan, MapFootprints(Log)[0]);
        TestTrue(TEXT("log seated on ground"), Low <= Range.X + 5.0 && High <= Range.Y + Log.Size.Z + 10.0);
    }

    FMapMesh Blended, Flat;
    MapShapes::AddGround(Plan, -15.f, Blended, true);
    MapShapes::AddGround(Plan, -15.f, Flat, false);
    const FMapMesh::FSection& Ground = Blended.Sections[static_cast<int32>(EMapColour::Meadow)];
    int32 BadSums = 0, ForestAlpha = 0, OpenAlpha = 0;
    for (int32 i = 0; i < Ground.Vertices.Num(); ++i)
    {
        const FColor& C = Ground.Colors[i];
        BadSums += int32(C.R) + C.G + C.B == 255 ? 0 : 1;
        const FVector& V = Ground.Vertices[i];
        if (FMath::Abs(V.X) <= 100.0 && FMath::Abs(V.Y) <= 100.0) { ForestAlpha += C.A == 255 ? 1 : 0; }
        if (V.X <= -700.0 && V.Y <= -700.0) { OpenAlpha += C.A == 0 ? 1 : 0; }
    }
    TestEqual(TEXT("blended ground RGB sums to 255"), BadSums, 0);
    TestTrue(TEXT("forest ground vertices have alpha 255"), ForestAlpha > 0);
    TestTrue(TEXT("open ground vertices have alpha 0"), OpenAlpha > 0);
    TestTrue(TEXT("flat fallback draws forest floor in Needles"), Flat.Sections[static_cast<int32>(EMapColour::Needles)].Vertices.Num() > 0);
    TestTrue(TEXT("flat fallback keeps dirt road"), Flat.Sections[static_cast<int32>(EMapColour::Dirt)].Vertices.Num() > 0);
    return true;
}

MAP_PLAY_TEST(FMapForestMeshTest, "Map.ForestMeshAndReveal")
bool FMapForestMeshTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    AGeneratedMap* Map = SpawnBareMap(Skirmish);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }

    FMapPlan Plan;
    Plan.Seed = 5;
    Plan.SizeCm = 2000.f;
    Plan.HeightCellCm = 200.f;
    Plan.FlagCellCm = 100.f;
    Plan.Heights.SetNumZeroed(Plan.HeightSide() * Plan.HeightSide());
    Plan.Flags.SetNumZeroed(Plan.FlagSide() * Plan.FlagSide());
    Plan.Objects.Add({ EMapObjectKind::ForestTree, FVector2D(-200, 0), 0.f, FVector(300, 300, 700) });
    Plan.Objects.Add({ EMapObjectKind::ForestTree, FVector2D(100, 150), 40.f, FVector(300, 300, 750) });
    Plan.Objects.Add({ EMapObjectKind::ForestTree, FVector2D(300, -100), 90.f, FVector(280, 280, 680) });
    Plan.Objects.Add({ EMapObjectKind::FallenLog, FVector2D(0, -250), 15.f, FVector(360, 60, 60) });
    Plan.Objects.Add({ EMapObjectKind::FallenLog, FVector2D(-300, 200), 70.f, FVector(320, 55, 55) });
    Map->Build(Plan, FMapRules());

    UProceduralMeshComponent* Forest = Named<UProceduralMeshComponent>(Map, TEXT("Forest"));
    if (!TestNotNull(TEXT("Forest component"), Forest)) { return false; }
    TestEqual(TEXT("Forest has no collision"), Forest->GetCollisionEnabled(), ECollisionEnabled::NoCollision);
    TestTrue(TEXT("Forest casts shadow"), Forest->CastShadow != 0);
    TestTrue(TEXT("Forest has vertices"), VertexCount(Forest) > 0);

    // Units, visibility and camera rays pass straight through ForestTree and FallenLog.
    FCollisionQueryParams Params;
    Params.AddIgnoredComponent(Named<UProceduralMeshComponent>(Map, TEXT("Ground")));
    FHitResult Hit;
    for (const FMapObject& Obj : { Plan.Objects[0], Plan.Objects[3] })
    {
        const FVector From(Obj.Position.X - 300.0, Obj.Position.Y, 120.0);
        const FVector To(Obj.Position.X + 300.0, Obj.Position.Y, 120.0);
        TestFalse(TEXT("unit passes through"), Skirmish.World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 96.f), Params));
        TestFalse(TEXT("sight passes through"), Skirmish.World->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params));
        TestFalse(TEXT("camera passes through"), Skirmish.World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_Camera, FCollisionShape::MakeSphere(12.f), Params));
    }

    const TPair<EMapColour, const TCHAR*> ForestColours[] = {
        { EMapColour::Needles, TEXT("Needles") }, { EMapColour::Tips, TEXT("Tips") }, { EMapColour::Timber, TEXT("Timber") }
    };
    int32 CheckedSections = 0;
    for (const TPair<EMapColour, const TCHAR*>& Entry : ForestColours)
    {
        const int32 Section = static_cast<int32>(Entry.Key);
        const FProcMeshSection* Data = Forest->GetProcMeshSection(Section);
        if (!Data || Data->ProcVertexBuffer.Num() == 0) { continue; }
        ++CheckedSections;
        const UMaterialInstanceDynamic* Mat = Cast<UMaterialInstanceDynamic>(Forest->GetMaterial(Section));
        if (!TestNotNull(Entry.Value, Mat) || !Mat->Parent) { return false; }
        TestEqual(TEXT("forest material parent"), Mat->Parent->GetName(), FString::Printf(TEXT("MI_MapForest_%s"), Entry.Value));
        FLinearColor Colour;
        TestTrue(TEXT("forest material tinted"), Mat->GetVectorParameterValue(FName(TEXT("Color")), Colour)
            && Colour.Equals(FLinearColor(MapColourValue(Entry.Key)), 0.001f));
    }
    TestTrue(TEXT("checked forest sections"), CheckedSections >= 2);

    Map->SetForestRevealSpots({ FVector(100, 200, 50), FVector(-300, 400, 50) });
    TestEqual(TEXT("two reveal spots stored"), Map->GetForestRevealSpots().Num(), 2);
    for (const TPair<EMapColour, const TCHAR*>& Entry : ForestColours)
    {
        const int32 Section = static_cast<int32>(Entry.Key);
        if (!Forest->GetProcMeshSection(Section) || Forest->GetProcMeshSection(Section)->ProcVertexBuffer.Num() == 0) { continue; }
        const UMaterialInstanceDynamic* Mat = Cast<UMaterialInstanceDynamic>(Forest->GetMaterial(Section));
        float Count = -1.f;
        FLinearColor S0, S1;
        TestTrue(TEXT("SpotCount == 2"), Mat->GetScalarParameterValue(FName(TEXT("SpotCount")), Count) && FMath::IsNearlyEqual(Count, 2.f));
        TestTrue(TEXT("RevealSpot0"), Mat->GetVectorParameterValue(FName(TEXT("RevealSpot0")), S0) && S0.Equals(FLinearColor(100, 200, 50, 300), 0.1f));
        TestTrue(TEXT("RevealSpot1"), Mat->GetVectorParameterValue(FName(TEXT("RevealSpot1")), S1) && S1.Equals(FLinearColor(-300, 400, 50, 300), 0.1f));
    }

    TArray<FVector> TooMany;
    for (int32 i = 0; i < 20; ++i) { TooMany.Add(FVector(i * 100.0, 0.0, 50.0)); }
    Map->SetForestRevealSpots(TooMany);
    TestEqual(TEXT("clamped to MaxForestRevealSpots"), Map->GetForestRevealSpots().Num(), AGeneratedMap::MaxForestRevealSpots);

    Map->SetForestRevealSpots({});
    TestEqual(TEXT("cleared reveal spots"), Map->GetForestRevealSpots().Num(), 0);
    if (const UMaterialInstanceDynamic* Mat = Cast<UMaterialInstanceDynamic>(Forest->GetMaterial(static_cast<int32>(EMapColour::Timber))))
    {
        float Count = -1.f;
        TestTrue(TEXT("SpotCount == 0"), Mat->GetScalarParameterValue(FName(TEXT("SpotCount")), Count) && FMath::IsNearlyEqual(Count, 0.f));
    }
    return true;
}

#endif
