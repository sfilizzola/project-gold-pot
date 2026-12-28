#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "SandboxTestWorld.h"
#include "SandboxOrderTestHelpers.h"
#include "GeneratedMap.h"
#include "MapPath.h"
#include "MapShapes.h"
#include "MapGenSettings.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SkirmishFormation.h"
#include "TestCourse.h"
#include "SandboxArena.h"
#include "SandboxProjectile.h"
#include "Components/BoxComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/CommandLine.h"
#include "ProceduralMeshComponent.h"

// The planned map built in a world: collision must agree with the plan.

#define MAP_PLAY_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    // The sandbox test world without its flat arena and actors, plus one empty generated map.
    AGeneratedMap* SpawnBareMap(FSandboxTestWorld& Sandbox)
    {
        if (!Sandbox.World) { return nullptr; }
        TArray<AActor*> Remove;
        for (TActorIterator<AActor> It(Sandbox.World); It; ++It)
        {
            if (It->IsA<ASandboxArena>() || It->IsA<ASandboxDummy>() || It->IsA<ASandboxDummy>()) { Remove.Add(*It); }
        }
        for (AActor* Actor : Remove) { Actor->Destroy(); }
        return Sandbox.World->SpawnActor<AGeneratedMap>();
    }

    template <class T>
    T* Named(const AActor* Actor, const TCHAR* Name)
    {
        TArray<T*> Components;
        Actor->GetComponents<T>(Components);
        for (T* Component : Components)
        {
            if (Component->GetName() == Name) { return Component; }
        }
        return nullptr;
    }

    // True if P lies on the footprint grown by Margin.
    bool OnFootprint(const FVector2D& P, const FMapFootprint& Print, double Margin)
    {
        const FVector2D Local = (P - Print.Centre).GetRotated(-Print.YawDegrees);
        return FMath::Abs(Local.X) <= Print.HalfExtent.X + Margin && FMath::Abs(Local.Y) <= Print.HalfExtent.Y + Margin;
    }

    bool NearBlocker(const FMapPlan& Plan, const FVector2D& P, double Margin, const FMapObject* Except = nullptr)
    {
        for (const FMapObject& Object : Plan.Objects)
        {
            if (&Object == Except || !IsBlockingKind(Object.Kind)) { continue; }
            for (const FMapFootprint& Print : MapFootprints(Object))
            {
                if (OnFootprint(P, Print, Margin)) { return true; }
            }
        }
        return false;
    }

    // The first object of a kind with no blocker close to it.
    const FMapObject* Lonely(const FMapPlan& Plan, EMapObjectKind Kind)
    {
        for (const FMapObject& Object : Plan.Objects)
        {
            const double Reach = 0.5 * FVector2D(Object.Size.X, Object.Size.Y).Size() + 200.0;
            if (Object.Kind == Kind && Plan.IsInside(Object.Position * 1.05) && !NearBlocker(Plan, Object.Position, Reach, &Object)) { return &Object; }
        }
        return nullptr;
    }

    // Sweeps a standing unit across the middle of the object, level, just clear of the highest ground on the way.
    bool SweepAcross(const AGeneratedMap* Map, const FMapObject& Object, FHitResult& Hit)
    {
        const FVector2D Half = FVector2D(0.5 * Object.Size.X + 60.0, 0).GetRotated(Object.YawDegrees);
        const FVector2D From = Object.Position - Half;
        const FVector2D To = Object.Position + Half;
        float Highest = -1.e6f;
        for (int32 i = 0; i <= 20; ++i) { Highest = FMath::Max(Highest, Map->GetPlan().HeightAt(FMath::Lerp(From, To, i / 20.0))); }
        const FCollisionShape Unit = FCollisionShape::MakeCapsule(42.f, 96.f);
        const double Z = Highest + 96.0 + 2.0;
        FCollisionQueryParams Params;
        Params.AddIgnoredComponent(Named<UProceduralMeshComponent>(Map, TEXT("Ground")));
        return Map->GetWorld()->SweepSingleByChannel(Hit, FVector(From.X, From.Y, Z), FVector(To.X, To.Y, Z), FQuat::Identity, ECC_Pawn, Unit, Params);
    }

    bool ClearOfOthers(const FMapPlan& Plan, const FVector2D& From, const FVector2D& To, const FMapObject& Object)
    {
        for (int32 i = 0; i <= 8; ++i)
        {
            if (NearBlocker(Plan, FMath::Lerp(From, To, i / 8.0), 50.0, &Object)) { return false; }
        }
        return true;
    }

    // What a unit (a sweep just clear of the ground) and sight (a line LowCm above it) meet going From To.
    struct FCrossing
    {
        const AGeneratedMap* Map;
        const UProceduralMeshComponent* Solid;

        FCollisionQueryParams IgnoreGround() const
        {
            FCollisionQueryParams Params;
            Params.AddIgnoredComponent(Named<UProceduralMeshComponent>(Map, TEXT("Ground")));
            // Crossings of the objects along the map edge start outside it.
            TArray<UBoxComponent*> EdgeWalls;
            Map->GetComponents<UBoxComponent>(EdgeWalls);
            for (UBoxComponent* Wall : EdgeWalls) { Params.AddIgnoredComponent(Wall); }
            return Params;
        }

        double Highest(const FVector2D& From, const FVector2D& To) const
        {
            float Ground = -1.e6f;
            for (int32 i = 0; i <= 20; ++i) { Ground = FMath::Max(Ground, Map->GetPlan().HeightAt(FMath::Lerp(From, To, i / 20.0))); }
            return Ground;
        }

        bool Unit(const FVector2D& From, const FVector2D& To) const
        {
            const double Z = Highest(From, To) + 98.0;
            FHitResult Hit;
            return Map->GetWorld()->SweepSingleByChannel(Hit, FVector(From.X, From.Y, Z), FVector(To.X, To.Y, Z), FQuat::Identity, ECC_Pawn,
                FCollisionShape::MakeCapsule(42.f, 96.f), IgnoreGround()) && Hit.GetComponent() == Solid;
        }

        bool Sight(const FVector2D& From, const FVector2D& To, double LowCm) const
        {
            const double Z = Highest(From, To) + LowCm;
            FHitResult Hit;
            return Map->GetWorld()->LineTraceSingleByChannel(Hit, FVector(From.X, From.Y, Z), FVector(To.X, To.Y, Z), ECC_Visibility,
                IgnoreGround()) && Hit.GetComponent() == Solid;
        }
    };

    int32 VertexCount(const UProceduralMeshComponent* Mesh)
    {
        int32 Count = 0;
        UProceduralMeshComponent* Mutable = const_cast<UProceduralMeshComponent*>(Mesh);
        for (int32 i = 0; i < Mutable->GetNumSections(); ++i) { Count += Mutable->GetProcMeshSection(i)->ProcVertexBuffer.Num(); }
        return Count;
    }

    template <class T>
    TArray<T*> All(UWorld* World)
    {
        TArray<T*> Found;
        for (TActorIterator<T> It(World); It; ++It) { Found.Add(*It); }
        return Found;
    }

    FArmyTeam TeamOf(const TCHAR* Text) { return TeamFrom(Text); }

    int32 FiguresOf(const FArmyTeam& Team)
    {
        int32 Sum = 0;
        for (const FArmyUnitType& Unit : Team.BuildGroups(UArmyRulesSettings::GetRules())) { Sum += ArmyFigures(Unit.Role); }
        return Sum;
    }

    int32 OverlappingPairs(const TArray<ASandboxDummy*>& Squad)
    {
        int32 Pairs = 0;
        for (int32 i = 0; i < Squad.Num(); ++i)
        {
            for (int32 j = i + 1; j < Squad.Num(); ++j)
            {
                const float Room = Squad[i]->GetCapsuleComponent()->GetScaledCapsuleRadius() + Squad[j]->GetCapsuleComponent()->GetScaledCapsuleRadius();
                Pairs += FVector::Dist2D(Squad[i]->GetActorLocation(), Squad[j]->GetActorLocation()) < Room ? 1 : 0;
            }
        }
        return Pairs;
    }

    FVector2D Flat(const FVector& V) { return FVector2D(V.X, V.Y); }

    // True if a body of this radius at P stands off every blocker and inside the map.
    bool StandsOpen(const FMapPlan& Plan, FVector2D P, double Radius)
    {
        return FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) <= 0.5 * Plan.SizeCm - Radius && !NearBlocker(Plan, P, Radius);
    }

    // The first ruin wall with room on both faces for a Large unit, out to Reach from its middle line.
    const FMapObject* OpenWall(const FMapPlan& Plan, double Reach)
    {
        for (const FMapObject& Object : Plan.Objects)
        {
            if (Object.Kind != EMapObjectKind::RuinWall) { continue; }
            const FVector2D Across = FVector2D(0, 1).GetRotated(Object.YawDegrees);
            bool bOpen = true;
            for (const double Side : { -1.0, 1.0 })
            {
                for (double Out = 0.5 * Object.Size.Y + 100.0; Out <= Reach; Out += 50.0) { bOpen &= StandsOpen(Plan, Object.Position + Across * (Side * Out), 100.0); }
            }
            if (bOpen) { return &Object; }
        }
        return nullptr;
    }

    // The first seed from 5 up whose map has such a wall (not every map has ruins).
    int32 SeedWithOpenWall(double Reach)
    {
        for (int32 Seed = 5; Seed < 60; ++Seed)
        {
            if (OpenWall(PlanMap(Seed, UMapGenSettings::GetRules()), Reach)) { return Seed; }
        }
        return 5;
    }

    // A commander the player controls and two groups to order about, on the map of Seed.
    TArray<ASandboxDummy*> StartTeam(FSandboxTestWorld& Sandbox, const TCHAR* Text, int32 Seed)
    {
        Sandbox.Controller->EnterTeamBuilder();
        Sandbox.GameMode->SetNextSeed(Seed);
        Sandbox.GameMode->SpawnTeams(Sandbox.Controller, TeamOf(Text), TeamOf(Text));
        Sandbox.Tick(30);
        TArray<ASandboxDummy*> Squad;
        for (ASandboxDummy* Dummy : Sandbox.Controller->GetSquad()) { Squad.Add(Dummy); }
        return Squad;
    }

    void Place(const AGeneratedMap* Map, ASandboxDummy* Dummy, FVector2D P)
    {
        Dummy->SetActorLocation(Map->GroundPoint(P) + FVector(0, 0, Dummy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
    }
}

MAP_PLAY_TEST(FMapGroundTest, "Map.GroundMatchesPlan")
bool FMapGroundTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    AGeneratedMap* Map = SpawnBareMap(Sandbox);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }
    // Built over an earlier map, so stale or borrowed collision would show.
    Map->Generate(6);
    Map->Generate(5);
    const FMapPlan& Plan = Map->GetPlan();
    TestEqual(TEXT("plan seed"), Plan.Seed, 5);
    TestTrue(TEXT("Find returns the map"), AGeneratedMap::Find(Sandbox.World) == Map);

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
        const bool bHit = Sandbox.World->LineTraceSingleByChannel(Hit, FVector(X, Y, 5000), FVector(X, Y, -1000), ECC_Visibility);
        TestTrue(FString::Printf(TEXT("ground at %.0f %.0f: hit %d at %.1f, plan %.1f"), X, Y, bHit, Hit.ImpactPoint.Z, Plan.HeightAt(P)),
            bHit && FMath::Abs(Hit.ImpactPoint.Z - Plan.HeightAt(P)) <= 5.f);
        TestEqual(TEXT("ground point height"), static_cast<float>(Map->GroundPoint(P).Z), Plan.HeightAt(P));
    }
    TestEqual(TEXT("points checked"), Checked, 50);

    // The edge walls stop units but not sight.
    FHitResult Hit;
    const FVector Inside(9900, 0, 1500), Outside(10300, 0, 1500);
    TestTrue(TEXT("edge wall blocks a unit"), Sandbox.World->SweepSingleByChannel(Hit, Inside, Outside, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(42.f, 96.f)));
    TestFalse(TEXT("edge wall does not block sight"), Sandbox.World->LineTraceSingleByChannel(Hit, Inside, Outside, ECC_Visibility));
    return true;
}

// Every drawn section of the colours that have a surface uses its MI_Map_ instance, tinted with the palette colour.
MAP_PLAY_TEST(FMapSurfaceMaterialsTest, "Map.SurfaceMaterials")
bool FMapSurfaceMaterialsTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    AGeneratedMap* Map = SpawnBareMap(Sandbox);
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
    FSandboxTestWorld Sandbox;
    AGeneratedMap* Map = SpawnBareMap(Sandbox);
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
    FSandboxTestWorld Sandbox;
    AGeneratedMap* Map = SpawnBareMap(Sandbox);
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
                TestTrue(TEXT("wall has no gap under it"), Sandbox.World->LineTraceSingleByChannel(Hit, FVector(From.X, From.Y, Ground + 5),
                    FVector(To.X, To.Y, Ground + 5), ECC_Visibility, Params));
                TestTrue(TEXT("wall is not buried"), Sandbox.World->LineTraceSingleByChannel(Hit, FVector(P.X, P.Y, 3000),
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
    FSandboxTestWorld Sandbox;
    AGeneratedMap* Map = SpawnBareMap(Sandbox);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }

    // A real model for boulders, so that replacing instanced components is covered too.
    UMapGenSettings* Settings = GetMutableDefault<UMapGenSettings>();
    const auto SavedOverrides = Settings->MeshOverrides;
    Settings->MeshOverrides.Reset();
    Settings->MeshOverrides.Add(EMapObjectKind::Boulder, TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube"))));

    AGeneratedMap* Once = Sandbox.World->SpawnActor<AGeneratedMap>();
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

MAP_PLAY_TEST(FMapTeamSpawnTest, "Match.Map.LargestTeamsSpawnInZone")
bool FMapTeamSpawnTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    TestEqual(TEXT("no flat arena"), All<ASandboxArena>(Sandbox.World).Num(), 0);
    int32 Seed = 11;
    // C1,M7 has the widest groups.
    for (const TCHAR* Text : { TEXT("C1,S7"), TEXT("C1,L7"), TEXT("C1,M7") })
    {
        const FArmyTeam Team = TeamOf(Text);
        Sandbox.Controller->EnterTeamBuilder();
        Sandbox.GameMode->SetNextSeed(++Seed);
        Sandbox.GameMode->SpawnTeams(Sandbox.Controller, Team, Team);
        AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
        if (!TestNotNull(TEXT("map"), Map)) { return false; }
        const FMapPlan& Plan = Map->GetPlan();
        TestEqual(TEXT("the next seed is used"), Plan.Seed, Seed);

        TArray<ASandboxDummy*> Squad;
        for (ASandboxDummy* Dummy : Sandbox.Controller->GetSquad()) { Squad.Add(Dummy); }
        TestEqual(FString::Printf(TEXT("%s: everyone spawned"), Text), Squad.Num(), FiguresOf(Team));
        TestEqual(FString::Printf(TEXT("%s: overlapping pairs at spawn"), Text), OverlappingPairs(Squad), 0);
        Sandbox.Tick(60);
        TestEqual(FString::Printf(TEXT("%s: overlapping pairs after settling"), Text), OverlappingPairs(Squad), 0);
        for (ASandboxDummy* Dummy : Squad)
        {
            const FVector At = Dummy->GetActorLocation();
            const float Radius = Dummy->GetCapsuleComponent()->GetScaledCapsuleRadius();
            TestTrue(FString::Printf(TEXT("%s: inside zone 0 (%.0f, %.0f)"), Text, At.X, At.Y),
                Plan.StartZones[0].ExpandBy(-Radius).IsInside(FVector2D(At.X, At.Y)));
            const float Gap = At.Z - Dummy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Plan.HeightAt(FVector2D(At.X, At.Y));
            TestTrue(FString::Printf(TEXT("%s: rests on the ground (gap %.1f cm)"), Text, Gap),
                // A capsule resting on a slope stands clear of the point under its middle.
                Gap >= 0.f && Gap <= 3.f + Radius * 0.16f && Dummy->GetCharacterMovement()->IsMovingOnGround());
        }
    }
    return true;
}

// The enemy Team matches ours and stands in the far start zone.
MAP_PLAY_TEST(FMapEnemySpawnTest, "Match.Map.EnemiesInFarZone")
bool FMapEnemySpawnTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    const FArmyTeam Team = TeamOf(TEXT("C1,S1,M1,L1"));
    Sandbox.GameMode->SpawnTeams(Sandbox.Controller, Team, Team);
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    int32 Ours = 0, Theirs = 0;
    for (const ASandboxDummy* Dummy : All<ASandboxDummy>(Sandbox.World))
    {
        const FVector2D At(Dummy->GetActorLocation());
        TestTrue(FString::Printf(TEXT("side %d inside its zone (%.0f, %.0f)"), Dummy->GetSide(), At.X, At.Y),
            Map->GetPlan().StartZones[Dummy->GetSide()].IsInside(At));
        ++(Dummy->GetSide() == 0 ? Ours : Theirs);
    }
    TestEqual(TEXT("the same number on each side"), Theirs, Ours);
    return true;
}

MAP_PLAY_TEST(FMapRestartTest, "Match.Map.RestartLeavesOneMap")
bool FMapRestartTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    // As in SandboxArena.umap: a placed arena must be gone once a match starts.
    Sandbox.World->SpawnActor<ASandboxArena>();
    for (int32 Round = 0; Round < 3; ++Round)
    {
        // Leftovers of the previous match: a damaged enemy and a shot in the air.
        const TArray<ASandboxDummy*> Old = All<ASandboxDummy>(Sandbox.World);
        if (Old.Num() > 0) { Old[0]->Fall(); }
        Sandbox.World->SpawnActor<ASandboxProjectile>(FVector(0, 0, 2000), FRotator::ZeroRotator);

        Controller->EnterTeamBuilder();
        while (Controller->GetTeam().Units.Num() > 0) { Controller->BuilderRemoveLast(); }
        TestTrue(TEXT("add"), Controller->BuilderAdd(TEXT("Berserkers")));
        Sandbox.GameMode->SetNextSeed(20 + Round);
        TestTrue(TEXT("start"), Controller->BuilderStart());
        Controller->BeginMatch();
        Sandbox.Tick(5);

        const TArray<AGeneratedMap*> Maps = All<AGeneratedMap>(Sandbox.World);
        if (!TestEqual(TEXT("one map"), Maps.Num(), 1)) { return false; }
        TestEqual(TEXT("this round's seed"), Maps[0]->GetPlan().Seed, 20 + Round);
        TestEqual(TEXT("no flat arena"), All<ASandboxArena>(Sandbox.World).Num(), 0);
        TestEqual(TEXT("no projectiles"), All<ASandboxProjectile>(Sandbox.World).Num(), 0);
        TestEqual(TEXT("commander and three berserkers, fresh"), Controller->GetSquad().Num(), 4);
        for (int32 Group = 0; Group < Controller->GetGroupCount(); ++Group)
        {
            TestEqual(TEXT("fresh"), Controller->GetCommands()->GetHealth(Group), Controller->GetCommands()->GetMaxHealth(Group));
        }
    }
    // Without a next seed the one used last is not kept.
    Controller->EnterTeamBuilder();
    Controller->BuilderStart();
    Controller->BeginMatch();
    TestNotEqual(TEXT("a new seed for a new match"), All<AGeneratedMap>(Sandbox.World)[0]->GetPlan().Seed, 22);
    return true;
}

MAP_PLAY_TEST(FMapParseSeedTest, "Match.Map.ParseSeed")
bool FMapParseSeedTest::RunTest(const FString&)
{
    int32 Seed = 123;
    TestTrue(TEXT("zero"), ASandboxGameMode::ParseSeed(TEXT("-game -SandboxSeed=0 -log"), Seed) && Seed == 0);
    TestTrue(TEXT("negative"), ASandboxGameMode::ParseSeed(TEXT("-SandboxSeed=-4"), Seed) && Seed == -4);
    TestTrue(TEXT("positive"), ASandboxGameMode::ParseSeed(TEXT("-SandboxSeed=17"), Seed) && Seed == 17);
    for (const TCHAR* Junk : { TEXT("-SandboxSeed=abc"), TEXT("-SandboxSeed=12abc"), TEXT("-SandboxSeed="), TEXT("-SandboxSeed=-"),
        TEXT("-SandboxSeed=99999999999"), TEXT("-game -log"), TEXT("") })
    {
        TestFalse(Junk, ASandboxGameMode::ParseSeed(Junk, Seed));
    }
    return true;
}

MAP_PLAY_TEST(FMapOrderCrossesTest, "Movement.Map.OrderCrossesMap")
bool FMapOrderCrossesTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    const TArray<ASandboxDummy*> Squad = StartTeam(Sandbox, TEXT("C1,M1"), 5);
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FVector2D From = Flat(Sandbox.Controller->GetGroupAnchor(1)->GetActorLocation());

    // How long one path across the whole map takes, first with the grid still to be built.
    const FMapPathfinder Fresh(Plan, 0.5f);
    TArray<FVector2D> Points;
    double Start = FPlatformTime::Seconds();
    Fresh.Find(From, Plan.StartZones[1].GetCenter(), 72.f, Points);
    const double Cold = (FPlatformTime::Seconds() - Start) * 1000.0;
    Start = FPlatformTime::Seconds();
    for (int32 i = 0; i < 20; ++i) { Fresh.Find(From, Plan.StartZones[1].GetCenter(), 72.f, Points); }
    const double Warm = (FPlatformTime::Seconds() - Start) * 1000.0 / 20.0;
    AddInfo(FString::Printf(TEXT("cross-map Find: %.2f ms cold, %.2f ms warm, %d waypoints"), Cold, Warm, Points.Num()));
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH cross-map Find coldMs=%.2f warmMs=%.2f waypoints=%d"), Cold, Warm, Points.Num());

    // And how long the steering of one unit takes in a frame, far goal out of sight.
    ASandboxDummy* Unit = Sandbox.Controller->GetGroupAnchor(1);
    const FVector Far = Map->GroundPoint(Plan.StartZones[1].GetCenter());
    Start = FPlatformTime::Seconds();
    for (int32 i = 0; i < 1000; ++i) { Unit->SteerPoint(Far, 0.f); }
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH steer microseconds=%.1f"), (FPlatformTime::Seconds() - Start) * 1000.0);

    Sandbox.Controller->ToggleCommandGroup(1);
    const FVector2D Goal = Map->GetPathfinder().NearestOpen(Plan.StartZones[1].GetCenter() + FVector2D(-600, 0), 72.f);
    TestEqual(TEXT("one group got the order"), Sandbox.Controller->OrderMoveTo(Map->GroundPoint(Goal)), 1);
    const ASandboxDummy* Anchor = Sandbox.Controller->GetGroupAnchor(1);
    int32 Frames = 0;
    for (; Frames < 90 * 60 && Anchor->HasMoveOrder(); Frames += 60) { Sandbox.Tick(60); }
    AddInfo(FString::Printf(TEXT("arrived after %d s"), Frames / 60));
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH crossing simulatedSeconds=%d"), Frames / 60);
    const double Left = FVector2D::Distance(Flat(Anchor->GetActorLocation()), Goal);
    TestTrue(FString::Printf(TEXT("anchor within 300 cm of the goal (%.0f)"), Left), Left <= 300.0);
    Sandbox.Tick(240);
    for (const ASandboxDummy* Member : Sandbox.Controller->GetGroupMembers(1))
    {
        const double Gap = FVector2D::Distance(Flat(Member->GetActorLocation()), Goal);
        TestTrue(FString::Printf(TEXT("members arrived too (%.0f)"), Gap), Gap <= 900.0);
    }
    return true;
}

MAP_PLAY_TEST(FMapOrderBlockedTest, "Movement.Map.OrderOntoBlockers")
bool FMapOrderBlockedTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    const TArray<ASandboxDummy*> Squad = StartTeam(Sandbox, TEXT("C1,M1,M1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FMapObject* Boulder = Lonely(Plan, EMapObjectKind::Boulder);
    const FMapObject* Wall = OpenWall(Plan, 600.0);
    if (!TestTrue(TEXT("the map has a lone boulder and an open wall"), Boulder && Wall)) { return false; }
    Sandbox.Controller->SelectAllForCommand();

    // Far off the map is beyond any adjustment.
    TestEqual(TEXT("an unreachable goal is refused"), Sandbox.Controller->OrderMoveTo(Map->GroundPoint(FVector2D(10800, Boulder->Position.Y))), 0);
    for (const ASandboxDummy* Dummy : Squad) { TestFalse(TEXT("and nobody moves"), Dummy->HasMoveOrder()); }

    const FVector2D Goals[] = { Boulder->Position, Wall->Position, FVector2D(10000, Boulder->Position.Y) };
    for (const FVector2D& Goal : Goals)
    {
        // Start both groups a short walk away, so each case takes seconds.
        const FVector2D Near = Map->GetPathfinder().NearestOpen(Goal * 0.9, 93.f);
        TArray<ASandboxDummy*> Anchors = { Sandbox.Controller->GetGroupAnchor(1), Sandbox.Controller->GetGroupAnchor(2) };
        for (int32 Group = 1; Group <= 2; ++Group)
        {
            int32 i = 0;
            for (ASandboxDummy* Member : Sandbox.Controller->GetGroupMembers(Group))
            {
                Place(Map, Member, Map->GetPathfinder().NearestOpen(Near + FVector2D(220.0 * (i % 3), 400.0 * Group + 220.0 * (i / 3)), 93.f));
                ++i;
            }
        }
        TestEqual(TEXT("two groups got the order"), Sandbox.Controller->OrderMoveTo(Map->GroundPoint(Goal)), 2);
        for (const ASandboxDummy* Anchor : Anchors)
        {
            TestTrue(TEXT("the goal is an open spot"), StandsOpen(Plan, Flat(Anchor->GetMoveGoal()), Anchor->GetCapsuleComponent()->GetScaledCapsuleRadius()));
            TestTrue(TEXT("near what was asked"), FVector2D::Distance(Flat(Anchor->GetMoveGoal()), Goal) <= 1400.0);
        }
        TestTrue(TEXT("the two goals are apart"), FVector::Dist2D(Anchors[0]->GetMoveGoal(), Anchors[1]->GetMoveGoal()) >= 100.0);
        for (int32 Second = 0; Second < 90 && (Anchors[0]->HasMoveOrder() || Anchors[1]->HasMoveOrder()); ++Second) { Sandbox.Tick(60); }
        for (const ASandboxDummy* Anchor : Anchors)
        {
            const double Left = FVector2D::Distance(Flat(Anchor->GetActorLocation()), Flat(Anchor->GetMoveGoal()));
            TestFalse(TEXT("the order ended"), Anchor->HasMoveOrder());
            TestTrue(FString::Printf(TEXT("at the goal (%.0f, %.0f): %.0f left"), Goal.X, Goal.Y, Left), Left <= 100.0);
        }
        // Both groups come to rest around their goals without two units wanting one spot.
        Sandbox.Tick(360);
        TArray<ASandboxDummy*> Both = Sandbox.Controller->GetGroupMembers(1);
        Both.Append(Sandbox.Controller->GetGroupMembers(2));
        TArray<FVector> Before;
        for (const ASandboxDummy* Member : Both) { Before.Add(Member->GetActorLocation()); }
        Sandbox.Tick(60);
        int32 Restless = 0;
        for (int32 i = 0; i < Both.Num(); ++i) { Restless += FVector::Dist2D(Before[i], Both[i]->GetActorLocation()) > 20.0 ? 1 : 0; }
        TestEqual(FString::Printf(TEXT("still pushing at (%.0f, %.0f)"), Goal.X, Goal.Y), Restless, 0);
        TestEqual(TEXT("nobody overlaps"), OverlappingPairs(Both), 0);
        int32 Pushing = 0;
        for (const ASandboxDummy* Member : Both) { Pushing += Member->GetCharacterMovement()->GetCurrentAcceleration().Size2D() > 1.0 ? 1 : 0; }
        TestEqual(FString::Printf(TEXT("units still walking into something at (%.0f, %.0f), of %d"), Goal.X, Goal.Y, Both.Num()), Pushing, 0);
    }
    return true;
}

MAP_PLAY_TEST(FMapPinnedUnitTest, "Movement.Map.PinnedUnitGetsOut")
bool FMapPinnedUnitTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,L1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FMapObject* Wall = OpenWall(Plan, 600.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    Sandbox.Controller->ToggleCommandGroup(1);
    ASandboxDummy* Unit = Sandbox.Controller->GetGroupAnchor(1);
    const double Radius = Unit->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    for (const double Side : { -1.0, 1.0 })
    {
        // Touching one face of the wall, ordered to the far side.
        Place(Map, Unit, Wall->Position + Across * (Side * (0.5 * Wall->Size.Y + Radius + 1.0)));
        Sandbox.Tick(10);
        const FVector2D Goal = Map->GetPathfinder().NearestOpen(Wall->Position - Across * (Side * 500.0), 93.f);
        Sandbox.Controller->OrderMoveTo(Map->GroundPoint(Goal));
        for (int32 Second = 0; Second < 30 && Unit->HasMoveOrder(); ++Second) { Sandbox.Tick(60); }
        const double Left = FVector2D::Distance(Flat(Unit->GetActorLocation()), Goal);
        TestTrue(FString::Printf(TEXT("got round the wall (%.0f left)"), Left), Left <= 100.0);
    }

    // Shut in by something the planner knows nothing of: the order is given up, not walked forever.
    const FVector Here = Unit->GetActorLocation();
    for (int32 i = 0; i < 4; ++i)
    {
        const FVector Out = FRotator(0, 90 * i, 0).RotateVector(FVector::XAxisVector);
        AActor* Cage = Sandbox.World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Cage);
        Cage->SetRootComponent(Box);
        Box->SetBoxExtent(FVector(20, 150, 300));
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Cage->SetActorLocationAndRotation(Here + Out * 110.0, FRotator(0, 90 * i, 0));
    }
    Sandbox.Controller->OrderMoveTo(Map->GroundPoint(Flat(Here) + FVector2D(1500, 0)));
    for (int32 Second = 0; Second < 15 && Unit->HasMoveOrder(); ++Second) { Sandbox.Tick(60); }
    TestFalse(TEXT("a hopeless order ends"), Unit->HasMoveOrder());
    return true;
}

MAP_PLAY_TEST(FMapFollowersInWallTest, "Movement.Map.FollowSpotsStayApart")
bool FMapFollowersInWallTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    const TArray<ASandboxDummy*> Squad = StartTeam(Sandbox, TEXT("C1,M1"), SeedWithOpenWall(1100.0));
    DefendAll(Sandbox.Controller);
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const FMapPlan& Plan = Map->GetPlan();
    const FMapObject* Wall = OpenWall(Plan, 1100.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(1);
    ASandboxDummy* Anchor = Members[0];

    // The anchor stands with its back to the wall, so the spots behind it are inside the wall.
    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    Place(Map, Anchor, Wall->Position + Across * (0.5 * Wall->Size.Y + 100.0));
    Anchor->SetActorRotation(FRotator(0, Wall->YawDegrees + 90.f, 0));
    for (int32 i = 1; i < Members.Num(); ++i) { Place(Map, Members[i], Map->GetPathfinder().NearestOpen(Wall->Position + Across * (700.0 + 150.0 * i), 72.f)); }
    Sandbox.Tick(600);
    TestEqual(TEXT("nobody overlaps"), OverlappingPairs(Members), 0);
    TArray<FVector> Before;
    for (const ASandboxDummy* Member : Members) { Before.Add(Member->GetActorLocation()); }
    Sandbox.Tick(60);
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        const double Moved = FVector::Dist2D(Before[i], Members[i]->GetActorLocation());
        const double Away = FVector::Dist2D(Anchor->GetActorLocation(), Members[i]->GetActorLocation());
        TestTrue(FString::Printf(TEXT("member %d has settled (moved %.0f cm in a second)"), i, Moved), Moved <= 20.0);
        TestTrue(FString::Printf(TEXT("member %d is with its group (%.0f cm)"), i, Away), Away <= 800.0);
    }
    return true;
}

// Another group's leader standing on a formation spot is no reason to move the spot: the ground there is open.
MAP_PLAY_TEST(FMapSpotKeptTest, "Movement.Map.FollowSpotKeptWhenStandable")
bool FMapSpotKeptTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    // Stickman squads, whose formation spacing is the 240 cm below.
    Sandbox.Controller->EnterTeamBuilder();
    Sandbox.GameMode->SetNextSeed(5);
    const FArmyTeam Elves = TeamFrom(TEXT("C1,M2"), ESandboxArmy::Elves);
    Sandbox.GameMode->SpawnTeams(Sandbox.Controller, Elves, Elves);
    Sandbox.Tick(30);
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const TArray<ASandboxDummy*> First = Sandbox.Controller->GetGroupMembers(1);
    const TArray<ASandboxDummy*> Second = Sandbox.Controller->GetGroupMembers(2);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(First.Num(), 240.f);
    const FVector2D At = Map->GetPlan().StartZones[1].GetCenter() + FVector2D(-300, 600);
    Place(Map, First[0], At);
    Place(Map, Second[0], At + Offsets[1]);
    First[0]->SetActorRotation(FRotator::ZeroRotator);
    for (int32 i = 1; i < First.Num(); ++i) { Place(Map, First[i], At + FVector2D(-900.0 - 200.0 * i, 0)); }
    for (int32 i = 1; i < Second.Num(); ++i) { Place(Map, Second[i], At + FVector2D(-900.0 - 200.0 * i, 900)); }
    // Next to the enemy line: nobody is to turn and shoot.
    for (ASandboxDummy* Dummy : Sandbox.Controller->GetSquad()) { Dummy->SetFireRule(EFireRule::None); }
    Sandbox.Tick(5);
    for (int32 i = 1; i < First.Num(); ++i)
    {
        const FVector2D Spot = Flat(First[0]->GetActorLocation()) + Offsets[i].GetRotated(First[0]->GetActorRotation().Yaw);
        const double Off = FVector2D::Distance(First[i]->GetFollowSpot(), Spot);
        TestTrue(FString::Printf(TEXT("member %d keeps its formation spot (%.0f cm off)"), i, Off), Off <= 1.0);
    }
    return true;
}

// The player walks a group straight over a slow patch: the others hold their spots and never turn back.
MAP_PLAY_TEST(FMapSlowFollowTest, "Movement.Map.FollowersKeepSpotsOnSlowGround")
bool FMapSlowFollowTest::RunTest(const FString&)
{
    // A slow patch with room to walk 9 m either side of it, on the first seed that has one.
    int32 Seed = 5;
    FVector2D Patch = FVector2D::ZeroVector;
    bool bFound = false;
    for (; Seed < 60 && !bFound; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, UMapGenSettings::GetRules());
        for (const FMapObject& Object : Plan.Objects)
        {
            if (!IsSlowingKind(Object.Kind) || FMath::Min(Object.Size.X, Object.Size.Y) < 500.0) { continue; }
            bool bOpen = true;
            for (double X = -1300.0; X <= 1100.0 && bOpen; X += 100.0)
            {
                for (double Y = -500.0; Y <= 500.0 && bOpen; Y += 100.0) { bOpen = StandsOpen(Plan, Object.Position + FVector2D(X, Y), 100.0); }
            }
            if (bOpen) { Patch = Object.Position; bFound = true; break; }
        }
        if (bFound) { break; }
    }
    if (!TestTrue(TEXT("some map has a slow patch in open ground"), bFound)) { return false; }

    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,M1"), Seed);
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    Sandbox.Controller->SelectGroup(1);
    const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f);
    const FVector2D Start = Patch - FVector2D(900, 0);
    for (int32 i = 0; i < Members.Num(); ++i)
    {
        Place(Map, Members[i], Start + Offsets[i]);
        Members[i]->SetActorRotation(FRotator::ZeroRotator);
    }

    int32 Reversing = 0;
    double Worst = 0.0;
    // Long enough to cross at the halved speed.
    for (int32 Frame = 0; Frame < 330; ++Frame)
    {
        Members[0]->AddMovementInput(FVector::XAxisVector, 1.f);
        Sandbox.Tick(1);
        if (Frame < 60) { continue; }   // time to get going
        for (int32 i = 1; i < Members.Num(); ++i)
        {
            const FVector2D Spot = Flat(Members[0]->GetActorLocation()) + Offsets[i].GetRotated(Members[0]->GetActorRotation().Yaw);
            Worst = FMath::Max(Worst, FVector2D::Distance(Flat(Members[i]->GetActorLocation()), Spot));
            Reversing += Members[i]->GetVelocity().X < -20.0 ? 1 : 0;
        }
    }
    TestTrue(TEXT("the leader crossed the patch"), Members[0]->GetActorLocation().X > Patch.X + 400.0);
    TestEqual(TEXT("frames a follower walked backwards"), Reversing, 0);
    TestTrue(FString::Printf(TEXT("followers stay at their spots (worst %.0f cm)"), Worst), Worst <= 100.0);
    return true;
}

// Water and brush halve a unit's speed, and a group goes at its slowest member's pace only while someone is in them.
MAP_PLAY_TEST(FMapSlowGroundTest, "Movement.Map.SlowGroundHalvesSpeed")
bool FMapSlowGroundTest::RunTest(const FString&)
{
    // A spot with Flag under every cell within Reach of it, and room for a unit.
    const auto Deep = [](const FMapPlan& Plan, uint8 Flag, int32 Reach, FVector2D& Out)
    {
        for (int32 X = Reach; X < Plan.FlagSide() - Reach; ++X)
        {
            for (int32 Y = Reach; Y < Plan.FlagSide() - Reach; ++Y)
            {
                const FVector2D P = Plan.CellCentre(X, Y);
                bool bAll = StandsOpen(Plan, P, 150.0);
                for (int32 DX = -Reach; DX <= Reach && bAll; ++DX)
                {
                    for (int32 DY = -Reach; DY <= Reach && bAll; ++DY) { bAll = (Plan.FlagsAt(Plan.CellCentre(X + DX, Y + DY)) & Flag) != 0; }
                }
                if (bAll) { Out = P; return true; }
            }
        }
        return false;
    };
    int32 Seed = 1;
    FVector2D Wet = FVector2D::ZeroVector, Brush = FVector2D::ZeroVector;
    bool bFound = false;
    for (; Seed < 80; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, UMapGenSettings::GetRules());
        if (Deep(Plan, Cell_Water, 2, Wet) && Deep(Plan, Cell_Slow, 1, Brush)) { bFound = true; break; }
    }
    if (!TestTrue(TEXT("some map has open water and brush"), bFound)) { return false; }

    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,M1"), Seed);
    DefendAll(Sandbox.Controller);
    AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(1);
    if (!TestTrue(TEXT("a group of several"), Members.Num() > 2)) { return false; }
    const FVector2D Zone = Map->GetPlan().StartZones[0].GetCenter();
    const auto Dry = [&]()
    {
        for (int32 i = 0; i < Members.Num(); ++i) { Place(Map, Members[i], Zone + FVector2D(200.0 * (i % 3), 200.0 * (i / 3))); }
        Sandbox.Tick(3);
    };
    const auto Speed = [](const ASandboxDummy* Dummy) { return Dummy->GetCharacterMovement()->MaxWalkSpeed; };
    const auto All = [&](const TCHAR* What, float Expected)
    {
        for (int32 i = 0; i < Members.Num(); ++i)
        {
            // A follower out of place may add its catch-up boost.
            const bool bOk = FMath::IsNearlyEqual(Speed(Members[i]), Expected, 0.5f) || (i > 0 && FMath::IsNearlyEqual(Speed(Members[i]), Expected * 1.3f, 0.5f));
            TestTrue(FString::Printf(TEXT("%s: member %d at %.1f, expected %.1f"), What, i, Speed(Members[i]), Expected), bOk);
        }
    };

    TestEqual(TEXT("water factor"), Map->SpeedFactorAt(Map->GroundPoint(Wet)), 0.5f);
    TestEqual(TEXT("brush factor"), Map->SpeedFactorAt(Map->GroundPoint(Brush)), 0.5f);
    TestEqual(TEXT("dry factor"), Map->SpeedFactorAt(Map->GroundPoint(Zone)), 1.f);
    TestEqual(TEXT("off the map"), Map->SpeedFactorAt(FVector(30000, 0, 0)), 1.f);

    for (const bool bPossessed : { false, true })
    {
        Sandbox.Controller->SelectGroup(bPossessed ? 1 : 0);
        const TCHAR* Who = bPossessed ? TEXT("controlled") : TEXT("not controlled");
        Dry();
        All(*FString::Printf(TEXT("%s, dry"), Who), 450.f);
        Place(Map, Members[0], Wet);
        Sandbox.Tick(3);
        TestEqual(FString::Printf(TEXT("%s: anchor in water"), Who), Speed(Members[0]), 225.f, 0.5f);
        All(*FString::Printf(TEXT("%s, anchor in water"), Who), 225.f);
        Dry();
        All(*FString::Printf(TEXT("%s, out of the water"), Who), 450.f);
        Place(Map, Members.Last(), Brush);
        Sandbox.Tick(3);
        All(*FString::Printf(TEXT("%s, one member in brush"), Who), 225.f);
        Dry();
        All(*FString::Printf(TEXT("%s, out of the brush"), Who), 450.f);
    }

    // The body really goes slower, and so does a crouch.
    Place(Map, Members[0], Wet);
    Sandbox.Tick(3);
    for (int32 Frame = 0; Frame < 30; ++Frame)
    {
        Members[0]->AddMovementInput(FVector::XAxisVector, 1.f);
        Sandbox.Tick(1);
    }
    const double Walked = Members[0]->GetVelocity().Size2D();
    TestTrue(FString::Printf(TEXT("walks through water at %.0f cm/s"), Walked), Walked > 200.0 && Walked <= 226.0);
    TestEqual(TEXT("crouched in water"), Members[0]->GetCharacterMovement()->MaxWalkSpeedCrouched, 100.f, 0.5f);

    // A follower hurrying through water gets the usual boost on its slowed speed, no more.
    Dry();
    Place(Map, Members[1], Wet);
    Sandbox.Tick(3);
    TestEqual(TEXT("catch-up in water"), Speed(Members[1]), 225.f * 1.3f, 0.5f);

    // A move order on a group the player does not control, ordered to hold: the same rule.
    Dry();
    Sandbox.Controller->SelectGroup(0);
    Place(Map, Members[0], Wet);
    Members[0]->SetMoveOrder(Map->GroundPoint(Zone));
    Sandbox.Tick(3);
    TestEqual(TEXT("move order in water"), Speed(Members[0]), 225.f, 0.5f);
    Members[0]->ClearMoveOrder();
    Sandbox.Tick(3);
    TestEqual(TEXT("crouched after the order, in water"), Members[0]->GetCharacterMovement()->MaxWalkSpeedCrouched, 100.f, 0.5f);

    // A new map under the same units: nothing of the old ground is remembered.
    int32 Other = Seed + 1;
    while (PlanMap(Other, UMapGenSettings::GetRules()).FlagsAt(Wet) & (Cell_Water | Cell_Slow | Cell_Blocked)) { ++Other; }
    Map->Generate(Other);
    Place(Map, Members[0], Wet);
    for (int32 i = 1; i < Members.Num(); ++i) { Place(Map, Members[i], Map->GetPlan().StartZones[0].GetCenter() + FVector2D(200.0 * i, 0)); }
    Sandbox.Tick(3);
    All(TEXT("after a new map"), 450.f);

    // The flat arena has no ground to slow anyone.
    FSandboxTestWorld Flat2;
    if (!TestTrue(TEXT("flat world is ready"), Flat2.IsReady())) { return false; }
    Flat2.Tick(3);
    for (const ASandboxDummy* Dummy : Flat2.Controller->GetSquad())
    {
        TestEqual(TEXT("flat arena factor"), Dummy->GetTerrainFactor(), 1.f);
        TestEqual(TEXT("flat arena speed"), Speed(Dummy), Dummy->GetReach().SpeedCmPerSecond);
    }
    return true;
}

MAP_PLAY_TEST(FMapRepathRateTest, "Movement.Map.PathsSearchedTwiceASecondAtMost")
bool FMapRepathRateTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,L1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const FMapObject* Wall = OpenWall(Map->GetPlan(), 600.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    ASandboxDummy* Unit = Sandbox.Controller->GetGroupAnchor(1);
    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    const FVector Goal = Map->GroundPoint(Wall->Position + Across * 500.0);

    // The line flickers between clear and blocked.
    int32 Before = Unit->GetPathSearches();
    for (int32 Frame = 0; Frame < 60; ++Frame)
    {
        Place(Map, Unit, Wall->Position + Across * (Frame % 2 == 0 ? 300.0 : -400.0));
        Unit->SteerPoint(Goal, 1.f / 60.f);
    }
    TestTrue(FString::Printf(TEXT("flickering line: %d searches in a second"), Unit->GetPathSearches() - Before), Unit->GetPathSearches() - Before <= 3);

    // Off the map there is no way anywhere, so every search fails.
    Place(Map, Unit, FVector2D(10600, 0));
    Before = Unit->GetPathSearches();
    for (int32 Frame = 0; Frame < 60; ++Frame) { Unit->SteerPoint(Goal, 1.f / 60.f); }
    TestTrue(FString::Printf(TEXT("failing search: %d searches in a second"), Unit->GetPathSearches() - Before), Unit->GetPathSearches() - Before <= 3);
    return true;
}

// Line of sight: an Attack unit fires only at what its shot can reach.

#define SIGHT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Combat." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    // The flat arena with no enemies and the squad parked out of the way, at its standing height.
    TArray<ASandboxDummy*> ClearedArena(FSandboxTestWorld& Sandbox)
    {
        RemoveEnemies(Sandbox);   // before anyone takes a swing at them
        Sandbox.Tick(30);
        TArray<ASandboxDummy*> Squad;
        for (ASandboxDummy* Dummy : Sandbox.Controller->GetSquad())
        {
            Dummy->SetActorLocation(FVector(-1500.0, -600.0 + 300.0 * Squad.Num(), Dummy->GetActorLocation().Z));
            Squad.Add(Dummy);
        }
        return Squad;
    }

    void Put(ASandboxDummy* Dummy, double X, double Y)
    {
        Dummy->SetActorLocation(FVector(X, Y, Dummy->GetActorLocation().Z));
    }

    ASandboxDummy* EnemyAt(const FSandboxTestWorld& Sandbox, const FVector& Location)
    {
        // A figure of the other side, standing where a 84 cm block would stand if Location were its middle.
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ASandboxDummy* Enemy = Sandbox.World->SpawnActor<ASandboxDummy>(Location + FVector(0, 0, 46), FRotator(0, 180, 0), Params);
        static int32 NextGroup = 200;
        Enemy->SetSide(1);
        Enemy->SetGroupId(NextGroup++);
        Enlist(Sandbox);
        return Enemy;
    }

    // A blocking box, as the map's walls and fences are.
    AActor* Cover(const FSandboxTestWorld& Sandbox, const FVector& Centre, const FVector& Extent)
    {
        AActor* Actor = Sandbox.World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent);
        Box->SetCollisionProfileName(TEXT("BlockAll"));
        Box->RegisterComponent();
        Actor->SetActorLocation(Centre);
        return Actor;
    }

    int32 ShotCount(const FSandboxTestWorld& Sandbox)
    {
        int32 Count = 0;
        for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { ++Count; }
        return Count;
    }

}

SIGHT_TEST(FSightCoverTest, "NoShotThroughCover")
bool FSightCoverTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Shooter = ClearedArena(Sandbox)[1];
    Shooter->SetOrderPosture(EGroupOrder::Move);   // on its feet: a crouched defender does not see over the fence
    Sandbox.Tick(10);
    Put(Shooter, 0, 0);
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    Shooter->SetFireRule(EFireRule::Seek);
    AActor* Wall = Cover(Sandbox, FVector(300, 0, 200), FVector(20, 150, 200));
    TestFalse(TEXT("hidden behind a wall"), Shooter->CanSee(Enemy));
    Shooter->TickAttack(0.1f, false);
    Shooter->TickAttack(0.1f, true);
    TestFalse(TEXT("no shot"), WasAttacked(Sandbox, Enemy));
    Wall->Destroy();
    TestTrue(TEXT("seen without the wall"), Shooter->CanSee(Enemy));

    // A fence blocks only up to its own height: a Medium shoots over it, a Small unit cannot.
    Cover(Sandbox, FVector(100, 0, 60), FVector(10, 150, 60));
    TestTrue(TEXT("a Medium sees over a fence"), Shooter->CanSee(Enemy));
    const double Floor = Shooter->GetActorLocation().Z - Shooter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    return true;
}

SIGHT_TEST(FSightLeaderTest, "LeaderMovesToSee")
bool FSightLeaderTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 0);
    ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    // Square on to the wall, so walking straight at the enemy gets nowhere.
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 150, 200));
    TestFalse(TEXT("starts without sight"), Leader->CanSee(Enemy));
    Leader->SetFireRule(EFireRule::Seek);
    int32 Frames = 0;
    for (; Frames < 15 * 60 && !WasAttacked(Sandbox, Enemy); ++Frames) { Sandbox.Tick(1); }
    if (!TestTrue(TEXT("moved until it could fire"), WasAttacked(Sandbox, Enemy))) { return false; }
    TestTrue(TEXT("sees the enemy"), Leader->CanSee(Enemy));
    // It stands where it saw: no sliding back and forth across the corner.
    const FVector At = Leader->GetActorLocation();
    int32 Lost = 0;
    for (int32 Frame = 0; Frame < 180; ++Frame) { Sandbox.Tick(1); Lost += Leader->CanSee(Enemy) ? 0 : 1; }
    TestEqual(TEXT("frames without sight afterwards"), Lost, 0);
    const double Moved = FVector::Dist2D(At, Leader->GetActorLocation());
    TestTrue(FString::Printf(TEXT("stays put (moved %.1f cm)"), Moved), Moved <= 5.0);
    return true;
}

SIGHT_TEST(FSightMemberTest, "BlockedMemberHoldsFire")
bool FSightMemberTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    const TArray<ASandboxDummy*> Squad = ClearedArena(Sandbox);
    ASandboxDummy* Leader = Squad[1];
    ASandboxDummy* Member = Squad[2];
    // One group of two: the controller keeps the member at its formation spot, which is put at the origin.
    const FVector2D Offset = SkirmishFormationOffsets(2, 240.f)[1];
    Member->SetGroupId(Leader->GetGroupId());
    Put(Leader, -Offset.X, -Offset.Y);
    Leader->SetActorRotation(FRotator::ZeroRotator);
    Leader->SetFireRule(EFireRule::None);
    Put(Member, 0, 0);
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 100, 200));
    TestFalse(TEXT("hidden from the member"), Member->CanSee(Enemy));
    Member->SetFireRule(EFireRule::Seek);
    Sandbox.Tick(180);
    TestTrue(TEXT("still following"), Member->IsFollowing());
    // The rest of its Group may shoot round the wall; this one does not throw through it.
    TestNull(TEXT("no shot"), Member->GetAttackedEnemy());
    const double Off = FVector::Dist2D(Member->GetActorLocation(), FVector::ZeroVector);
    TestTrue(FString::Printf(TEXT("keeps its formation spot (%.0f cm off)"), Off), Off <= 30.0);
    return true;
}

SIGHT_TEST(FSightPreferTest, "PrefersVisibleEnemy")
bool FSightPreferTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Shooter = ClearedArena(Sandbox)[1];
    Put(Shooter, 0, 0);
    const ASandboxDummy* Hidden = EnemyAt(Sandbox, FVector(500, 0, 60));
    const ASandboxDummy* Seen = EnemyAt(Sandbox, FVector(0, 800, 60));
    Cover(Sandbox, FVector(250, 0, 200), FVector(20, 150, 200));
    Shooter->SetFireRule(EFireRule::Seek);
    TestTrue(TEXT("the hidden one is nearer"), Shooter->FindClosestEnemy() == Hidden);
    Shooter->TickAttack(0.1f, true);
    Sandbox.Controller->GetBattle()->Resolve();
    TestTrue(TEXT("it shoots the one it sees"), Shooter->GetAttackedEnemy() == Seen);
    return true;
}

// The first spot that sees lies right at the edge of the cover: it must be walked all the way to, not given up short.
SIGHT_TEST(FSightCornerTest, "LeaderRoundsACorner")
bool FSightCornerTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 0);
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(600, 0, 60));
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 206, 200));
    Leader->SetFireRule(EFireRule::Seek);
    for (int32 Frame = 0; Frame < 15 * 60 && !WasAttacked(Sandbox, Enemy); ++Frame) { Sandbox.Tick(1); }
    if (!TestTrue(TEXT("moved until it could fire"), WasAttacked(Sandbox, Enemy))) { return false; }
    TestTrue(TEXT("sees the enemy"), Leader->CanSee(Enemy));
    TestEqual(TEXT("one search was enough"), Leader->GetVantageSearches(), 1);
    const FVector At = Leader->GetActorLocation();
    TestTrue(FString::Printf(TEXT("fires from just past the corner (%.0f, %.0f)"), At.X, At.Y), At.X < 300.0 && FMath::Abs(At.Y) < 450.0);
    return true;
}

// Two hidden enemies about as far off as each other: the leader settles on one.
SIGHT_TEST(FSightKeepTargetTest, "LeaderKeepsBlindTarget")
bool FSightKeepTargetTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 10);
    const ASandboxDummy* Upper = EnemyAt(Sandbox, FVector(600, 150, 60));
    const ASandboxDummy* Lower = EnemyAt(Sandbox, FVector(600, -150, 60));
    Cover(Sandbox, FVector(300, 0, 200), FVector(20, 500, 200));
    Leader->SetFireRule(EFireRule::Seek);
    Leader->TickAttack(0.1f, true);
    TestTrue(TEXT("first the closest"), Leader->GetAttackTarget() == Upper);
    Put(Leader, 0, -10);
    Leader->TickAttack(0.1f, true);
    TestTrue(TEXT("a little closer is no reason to switch"), Leader->GetAttackTarget() == Upper);
    Put(Leader, 0, -600);
    Leader->TickAttack(0.1f, true);
    TestTrue(TEXT("clearly closer is"), Leader->GetAttackTarget() == Lower);
    return true;
}

// An enemy walled in on all sides: the leader gives up, stands, and only now and then looks again.
SIGHT_TEST(FSightEnclosedTest, "LeaderRestsAtHiddenEnemy")
bool FSightEnclosedTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Leader = ClearedArena(Sandbox)[1];
    Put(Leader, 0, 0);
    EnemyAt(Sandbox, FVector(600, 0, 60));
    for (const double Side : { -1.0, 1.0 })
    {
        Cover(Sandbox, FVector(600 + 90 * Side, 0, 200), FVector(10, 100, 200));
        Cover(Sandbox, FVector(600, 90 * Side, 200), FVector(100, 10, 200));
    }
    Leader->SetFireRule(EFireRule::Seek);
    Sandbox.Tick(25 * 60);
    const FVector At = Leader->GetActorLocation();
    int32 Pushing = 0;
    for (int32 Frame = 0; Frame < 3 * 60; ++Frame)
    {
        Sandbox.Tick(1);
        Pushing += Leader->GetCharacterMovement()->GetCurrentAcceleration().Size2D() > 1.0 ? 1 : 0;
    }
    TestEqual(TEXT("frames still walking into something"), Pushing, 0);
    TestTrue(TEXT("at rest"), FVector::Dist2D(At, Leader->GetActorLocation()) <= 5.0);
    TestTrue(FString::Printf(TEXT("%d searches in 28 s"), Leader->GetVantageSearches()), Leader->GetVantageSearches() <= 4);
    TestEqual(TEXT("no projectile"), ShotCount(Sandbox), 0);
    return true;
}

SIGHT_TEST(FSightMeleeTest, "NoMeleeThroughCover")
bool FSightMeleeTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxDummy* Brute = ClearedArena(Sandbox)[1];
    Become(Brute, TEXT("Brute"));
    // Within reach of the block, with a thin wall in the gap.
    Put(Brute, 452, 0);
    Brute->SetActorLocation(FVector(452, 0, Brute->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
    const ASandboxDummy* Enemy = EnemyAt(Sandbox, FVector(580, 0, 60));
    AActor* Wall = Cover(Sandbox, FVector(528, 0, 200), FVector(5, 150, 200));
    Brute->SetFireRule(EFireRule::Seek);
    Sandbox.Controller->GetBattle()->Resolve();
    TestFalse(TEXT("no swing through the wall"), WasAttacked(Sandbox, Enemy));
    Wall->Destroy();
    Sandbox.Controller->GetBattle()->Resolve();
    TestTrue(TEXT("swings without it"), WasAttacked(Sandbox, Enemy));
    return true;
}

// On a generated map: a group behind a ruin wall gets to where it sees the enemy and damages it.
MAP_PLAY_TEST(FMapSightAttackTest, "Combat.Map.AttackersFindSight")
bool FMapSightAttackTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,M1"), SeedWithOpenWall(600.0));
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    const FMapObject* Wall = OpenWall(Map->GetPlan(), 600.0);
    if (!TestNotNull(TEXT("the map has an open wall"), Wall)) { return false; }
    RemoveEnemies(Sandbox);

    const FVector2D Across = FVector2D(0, 1).GetRotated(Wall->YawDegrees);
    ASandboxDummy* Enemy = EnemyAt(Sandbox, Map->GroundPoint(Wall->Position + Across * 300.0) + FVector(0, 0, 60));
    const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f);
    const FVector2D Behind = Wall->Position - Across * 350.0;
    Members[0]->SetActorRotation(FRotator(0, Wall->YawDegrees + 90.f, 0));
    for (int32 i = 0; i < Members.Num(); ++i)
    {
        Place(Map, Members[i], Map->GetPathfinder().NearestOpen(Behind + Offsets[i].GetRotated(Wall->YawDegrees + 90.f), 93.f));
    }
    Sandbox.Tick(2);
    if (!TestFalse(TEXT("the leader starts without sight"), Members[0]->CanSee(Enemy))) { return false; }
    DefendAll(Sandbox.Controller);   // nobody is walking home, and only a Group that stands can strike
    for (ASandboxDummy* Member : Members) { Member->SetFireRule(EFireRule::Seek); }

    int32 Frames = 0;
    for (; Frames < 30 * 60 && !WasAttacked(Sandbox, Enemy); ++Frames) { Sandbox.Tick(1); }
    TestTrue(TEXT("the enemy is attacked"), WasAttacked(Sandbox, Enemy));
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_SIGHT attack after simulatedSeconds=%.1f"), Frames / 60.0);
    if (IsValid(Enemy))
    {
        TestTrue(TEXT("the leader sees it"), Members[0]->CanSee(Enemy));
        const double Start = FPlatformTime::Seconds();
        for (int32 i = 0; i < 1000; ++i) { Members[0]->CanSee(Enemy); }
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_SIGHT CanSee microseconds=%.1f"), (FPlatformTime::Seconds() - Start) * 1000.0);
    }
    return true;
}

// The first builder screen has a map behind it, and only the match takes the seed that was asked for.
MAP_PLAY_TEST(FMapBackdropTest, "Match.Map.BuilderHasBackdrop")
bool FMapBackdropTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* Controller = Sandbox.Controller;
    // As at launch: no map yet when the builder opens.
    const auto OpenAtLaunch = [&]()
    {
        for (AGeneratedMap* Map : All<AGeneratedMap>(Sandbox.World)) { Map->Destroy(); }
        RemoveEnemies(Sandbox);
        Controller->EnterTeamBuilder();
    };
    const auto TheMap = [&]() -> const AGeneratedMap*
    {
        const TArray<AGeneratedMap*> Maps = All<AGeneratedMap>(Sandbox.World);
        TestEqual(TEXT("one map"), Maps.Num(), 1);
        return Maps.Num() > 0 ? Maps[0] : nullptr;
    };

    Sandbox.GameMode->SetNextSeed(77);
    OpenAtLaunch();
    const AGeneratedMap* Map = TheMap();
    if (!TestNotNull(TEXT("backdrop"), Map)) { return false; }
    TestTrue(TEXT("the backdrop is a real map"), Map->GetPlan().Objects.Num() > 0);
    TestNotEqual(TEXT("the backdrop does not take the next seed"), Map->GetPlan().Seed, 77);
    TestTrue(TEXT("add"), Controller->BuilderAdd(TEXT("Berserkers")));
    TestTrue(TEXT("start"), Controller->BuilderStart());
    Controller->BeginMatch();
    Map = TheMap();
    if (!Map) { return false; }
    TestEqual(TEXT("the match gets the next seed"), Map->GetPlan().Seed, 77);

    // Back in the builder the last match's map stays.
    Controller->EnterTeamBuilder();
    Map = TheMap();
    TestTrue(TEXT("the last map stays behind the builder"), Map && Map->GetPlan().Seed == 77);

    // The launch flag decides the match, whatever the backdrop was.
    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=31")));
    OpenAtLaunch();
    Map = TheMap();
    TestTrue(TEXT("a backdrop with the flag"), Map && Map->GetPlan().Objects.Num() > 0);
    TestTrue(TEXT("start with the flag"), Controller->BuilderStart());
    Controller->BeginMatch();
    Map = TheMap();
    TestTrue(TEXT("the flag seeds the match"), Map && Map->GetPlan().Seed == 31);
    FCommandLine::Set(*Launch);
    return true;
}

// Enemy blocks are in the way of everyone who walks.

namespace
{
    ASandboxDummy* BlockAt(const FSandboxTestWorld& Sandbox, const AGeneratedMap* Map, FVector2D P)
    {
        return EnemyAt(Sandbox, Map->GroundPoint(P) + FVector(0, 0, 0.5 * EnemySizeCm));
    }

    // Puts a group in formation at P, facing Yaw.
    void PlaceGroup(const AGeneratedMap* Map, const TArray<ASandboxDummy*>& Members, FVector2D P, float Yaw)
    {
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f * Members[0]->GetBodyScale());
        for (int32 i = 0; i < Members.Num(); ++i)
        {
            Place(Map, Members[i], P + Offsets[i].GetRotated(Yaw));
            Members[i]->SetActorRotation(FRotator(0, Yaw, 0));
            Members[i]->GetCharacterMovement()->StopMovementImmediately();
        }
    }

    // Units still trying to walk although their group has long arrived.
    int32 StillPushing(const TArray<ASandboxDummy*>& Members)
    {
        int32 Pushing = 0;
        for (const ASandboxDummy* Member : Members) { Pushing += Member->GetCharacterMovement()->GetCurrentAcceleration().Size2D() > 1.0 ? 1 : 0; }
        return Pushing;
    }

    // How far the member farthest from its leader is.
    double Spread(const TArray<ASandboxDummy*>& Members)
    {
        double Worst = 0.0;
        for (const ASandboxDummy* Member : Members) { Worst = FMath::Max(Worst, FVector::Dist2D(Member->GetActorLocation(), Members[0]->GetActorLocation())); }
        return Worst;
    }
}

MAP_PLAY_TEST(FMapPastBlockTest, "Movement.Map.OrderPastEnemyBlock")
bool FMapPastBlockTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    for (const TCHAR* Text : { TEXT("C1,M1"), TEXT("C1,L1") })
    {
        StartTeam(Sandbox, Text, 5);
        const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
        RemoveEnemies(Sandbox);
        const FVector2D Block = Map->GetPlan().StartZones[1].GetCenter();
        BlockAt(Sandbox, Map, Block);
        // Arrived, it would go back for the enemy it sees.
        Sandbox.Controller->GetCommands()->SetHoldFire(1, true);
        Sandbox.Controller->ToggleCommandGroup(1);
        const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(1);
        for (const double Way : { 1.0, -1.0 })
        {
            for (const double Aside : { 0.0, 30.0, 60.0 })
            {
                PlaceGroup(Map, Members, Block + FVector2D(-500.0 * Way, Aside), Way > 0 ? 0.f : 180.f);
                Sandbox.Tick(5);
                const FVector2D Goal = Block + FVector2D(500.0 * Way, Aside);
                Sandbox.Controller->OrderMoveTo(Map->GroundPoint(Goal));
                for (int32 Second = 0; Second < 20 && Members[0]->HasMoveOrder(); ++Second) { Sandbox.Tick(60); }
                Sandbox.Tick(240);
                const FString Case = FString::Printf(TEXT("%s, way %.0f, %.0f aside"), Text, Way, Aside);
                const double Left = FVector2D::Distance(Flat(Members[0]->GetActorLocation()), Goal);
                TestTrue(FString::Printf(TEXT("%s: arrived (%.0f left)"), *Case, Left), Left <= 100.0);
                TestTrue(FString::Printf(TEXT("%s: the group is together (%.0f)"), *Case, Spread(Members)), Spread(Members) <= 400.0);
                TestEqual(FString::Printf(TEXT("%s: units still pushing"), *Case), StillPushing(Members), 0);
            }
        }
    }
    return true;
}

// Start areas are ordinary map, so a test that needs open ground takes a map that happens to have it.
static bool IsOpenBox(const FMapPlan& Plan, const FBox2D& Box)
{
    for (int32 X = 0; X < Plan.FlagSide(); ++X)
    {
        for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
        {
            const FVector2D P = Plan.CellCentre(X, Y);
            if (Box.IsInside(P) && (Plan.FlagsAt(P) & Cell_Blocked)) { return false; }
        }
    }
    return true;
}

static TArray<int32> SeedsWithOpen(TConstArrayView<FBox2D> Boxes, int32 Count)
{
    TArray<int32> Seeds;
    for (int32 Seed = 1; Seed < 2000 && Seeds.Num() < Count; ++Seed)
    {
        const FMapPlan Plan = PlanMap(Seed, GetDefault<UMapGenSettings>()->Rules);
        bool bOpen = true;
        for (const FBox2D& Box : Boxes) { bOpen &= IsOpenBox(Plan, Box); }
        if (bOpen) { Seeds.Add(Seed); }
    }
    return Seeds;
}

MAP_PLAY_TEST(FMapBehindLineTest, "Movement.Map.OrdersBehindEnemyLine")
bool FMapBehindLineTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.bFight = false;
    const FBox2D Ground[] = { FBox2D(FVector2D(8900, -1200), FVector2D(9900, 1600)), FBox2D(FVector2D(-9300, -1200), FVector2D(-8300, 1600)) };
    const TArray<int32> Seeds = SeedsWithOpen(Ground, 5);
    TestEqual(TEXT("maps with open ground at both ends"), Seeds.Num(), 5);
    for (const int32 Seed : Seeds)
    {
        StartTeam(Sandbox, TEXT("C1,M1,M1,L1"), Seed);
        const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
        // This is about walking there: neither side turns on what it sees.
        for (UGroupCommandComponent* Commands : { Sandbox.Controller->GetCommands(), Sandbox.Controller->GetEnemyCommands() })
        {
            for (int32 Group = 0; Group < Commands->GetGroupCount(); ++Group) { Commands->SetHoldFire(Group, true); }
        }
        for (const bool bThere : { true, false })
        {
            // Each group its own spot; the Small Group's is the reviewer's (9400, 200).
            const FVector2D Goals[] = { FVector2D(9400, 200), FVector2D(9400, -700), FVector2D(9400, 1100) };
            TArray<FVector2D> Wanted;
            for (int32 Group = 1; Group <= 3; ++Group)
            {
                Wanted.Add(bThere ? Goals[Group - 1] : FVector2D(-Goals[Group - 1].X + 600.0, Goals[Group - 1].Y));
                Sandbox.Controller->ToggleCommandGroup(Group);
                Sandbox.Controller->OrderMoveTo(Map->GroundPoint(Wanted.Last()));
                Sandbox.Controller->ToggleCommandGroup(Group);
            }
            const auto Walking = [&]()
            {
                bool bAny = false;
                for (int32 Group = 1; Group <= 3; ++Group) { bAny |= Sandbox.Controller->GetGroupAnchor(Group)->HasMoveOrder(); }
                return bAny;
            };
            for (int32 Second = 0; Second < 180 && Walking(); ++Second) { Sandbox.Tick(60); }
            Sandbox.Tick(480);   // followers ease into their spots
            for (int32 Group = 1; Group <= 3; ++Group)
            {
                const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(Group);
                const FString Case = FString::Printf(TEXT("seed %d, group %d, %s"), Seed, Group, bThere ? TEXT("there") : TEXT("back"));
                const double Left = FVector2D::Distance(Flat(Members[0]->GetActorLocation()), Wanted[Group - 1]);
                TestTrue(FString::Printf(TEXT("%s: arrived (%.0f left)"), *Case, Left), Left <= 100.0);
                TestTrue(FString::Printf(TEXT("%s: the group is together (%.0f)"), *Case, Spread(Members)), Spread(Members) <= 500.0);
                TestEqual(FString::Printf(TEXT("%s: units still pushing"), *Case), StillPushing(Members), 0);
            }
        }
    }
    return true;
}

// The player walks a group past a block so that a member's straight way to its spot leads through it.
MAP_PLAY_TEST(FMapFollowPastBlockTest, "Movement.Map.FollowersRoundEnemyBlock")
bool FMapFollowPastBlockTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    for (const TCHAR* Text : { TEXT("C1,S1"), TEXT("C1,M1") })
    {
        const FBox2D Ground[] = { FBox2D(FVector2D(8100, -600), FVector2D(9900, 600)) };
        const TArray<int32> Seeds = SeedsWithOpen(Ground, 1);
        if (!TestEqual(TEXT("a map with open ground"), Seeds.Num(), 1)) { return false; }
        StartTeam(Sandbox, Text, Seeds[0]);
        const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
        RemoveEnemies(Sandbox);
        Sandbox.Controller->SelectGroup(1);
        const TArray<ASandboxDummy*> Members = Sandbox.Controller->GetGroupMembers(1);
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f * Members[0]->GetBodyScale());
        const FVector2D Start = Map->GetPlan().StartZones[1].GetCenter() - FVector2D(500, 0);
        for (int32 i = 1; i < Members.Num(); ++i)
        {
            RemoveEnemies(Sandbox);
            // Square in the way of member i, and clear of the leader's.
            const double Y = Offsets[i].Y + (FMath::Abs(Offsets[i].Y) < 1.0 ? 90.0 : 0.0);
            PlaceGroup(Map, Members, Start, 0.f);
            const ASandboxDummy* Block = BlockAt(Sandbox, Map, Start + FVector2D(400, Y));
            for (int32 Frame = 0; Frame < 10 * 60 && Members[0]->GetActorLocation().X < Start.X + 1000.0; ++Frame)
            {
                Members[0]->AddMovementInput(FVector::XAxisVector, 1.f);
                Sandbox.Tick(1);
            }
            const FString Case = FString::Printf(TEXT("%s, block before member %d"), Text, i);
            TestTrue(*(Case + TEXT(": the leader got past")), Members[0]->GetActorLocation().X >= Block->GetActorLocation().X + 300.0);
            Sandbox.Tick(5 * 60);
            for (int32 j = 1; j < Members.Num(); ++j)
            {
                const FVector2D Spot = Flat(Members[0]->GetActorLocation()) + Offsets[j].GetRotated(Members[0]->GetActorRotation().Yaw);
                const double Off = FVector2D::Distance(Flat(Members[j]->GetActorLocation()), Spot);
                TestTrue(FString::Printf(TEXT("%s: member %d is at its spot (%.0f cm off)"), *Case, j, Off), Off <= 60.0);
            }
            TestEqual(*(Case + TEXT(": units still pushing")), StillPushing(Members), 0);
        }
    }
    return true;
}

// A block counts from the moment it stands until it is destroyed, also on a new map.
MAP_PLAY_TEST(FMapDeadBlockTest, "Movement.Map.DeadBlockIsNoObstacle")
bool FMapDeadBlockTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,L1"), 5);
    AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    RemoveEnemies(Sandbox);
    const FVector2D At = Map->GetPlan().StartZones[1].GetCenter();
    const FVector2D From = At - FVector2D(500, 0), To = At + FVector2D(500, 0);
    TArray<FVector2D> Points;
    const auto Check = [&](const TCHAR* When, bool bBlocked)
    {
        const FMapPathfinder& Paths = Map->GetPathfinder();
        TestEqual(FString::Printf(TEXT("%s: line blocked"), When), !Paths.IsLineClear(From, To, 93.f), bBlocked);
        TestEqual(FString::Printf(TEXT("%s: spot moved"), When), !Paths.NearestOpen(At, 93.f).Equals(At, 1.0), bBlocked);
        TestTrue(FString::Printf(TEXT("%s: a way exists"), When), Paths.Find(From, To, 93.f, Points));
        TestEqual(FString::Printf(TEXT("%s: the way bends"), When), Points.Num() > 1, bBlocked);
    };
    Check(TEXT("before"), false);
    ASandboxDummy* Block = BlockAt(Sandbox, Map, At);
    Check(TEXT("standing"), true);
    Map->Generate(6);
    Check(TEXT("standing on a new map"), true);
    Block->Fall();
    Check(TEXT("dead"), false);

    // What the units pay for a block that dies: the next search of each size, all grids to be redone.
    StartTeam(Sandbox, TEXT("C1,S1"), 5);
    const FMapPathfinder& Paths = Map->GetPathfinder();
    const FVector2D Home = Map->GetPlan().StartZones[0].GetCenter(), Behind(9400, 200);
    for (const TCHAR* Round : { TEXT("first"), TEXT("after a death"), TEXT("unchanged") })
    {
        if (FCString::Strcmp(Round, TEXT("after a death")) == 0) { EnemiesIn(Sandbox)[0]->Destroy(); }
        double Ms[3];
        int32 i = 0;
        for (const float Clearance : { 51.f, 72.f, 93.f })
        {
            const double Start = FPlatformTime::Seconds();
            TestTrue(TEXT("a way behind the line"), Paths.Find(Home, Behind, Clearance, Points));
            Ms[i++] = (FPlatformTime::Seconds() - Start) * 1000.0;
        }
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_PATH behind the line, %s: S %.2f ms, M %.2f ms, L %.2f ms"), Round, Ms[0], Ms[1], Ms[2]);
    }
    return true;
}

MAP_PLAY_TEST(FMapNarrowLineTest, "Movement.Map.LargeGoesRoundNarrowLine")
bool FMapNarrowLineTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    StartTeam(Sandbox, TEXT("C1,L1"), 5);
    const AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
    RemoveEnemies(Sandbox);
    const FVector2D Centre = Map->GetPlan().StartZones[1].GetCenter();
    // Gaps of 100 cm: a Large unit is 126 cm wide.
    for (int32 i = 0; i < 9; ++i) { BlockAt(Sandbox, Map, Centre + FVector2D(0, 220.0 * (i - 4))); }
    Sandbox.Controller->ToggleCommandGroup(1);
    ASandboxDummy* Unit = Sandbox.Controller->GetGroupAnchor(1);
    for (const double Way : { 1.0, -1.0 })
    {
        Place(Map, Unit, Centre - FVector2D(500.0 * Way, 110));
        Sandbox.Tick(5);
        const FVector2D Goal = Centre + FVector2D(500.0 * Way, -110);
        Sandbox.Controller->OrderMoveTo(Map->GroundPoint(Goal));
        double Widest = 0.0;
        for (int32 Frame = 0; Frame < 40 * 60 && Unit->HasMoveOrder(); ++Frame)
        {
            Sandbox.Tick(1);
            Widest = FMath::Max(Widest, FMath::Abs(Unit->GetActorLocation().Y));
        }
        const double Left = FVector2D::Distance(Flat(Unit->GetActorLocation()), Goal);
        TestTrue(FString::Printf(TEXT("way %.0f: arrived (%.0f left)"), Way, Left), Left <= 100.0);
        TestTrue(FString::Printf(TEXT("way %.0f: round the end of the line (%.0f)"), Way, Widest), Widest > 940.0);
    }
    return true;
}

MAP_PLAY_TEST(FMapHazeTest, "Map.Haze")
bool FMapHazeTest::RunTest(const FString&)
{
    for (const UClass* Class : { AGeneratedMap::StaticClass(), ASandboxArena::StaticClass() })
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
    FSandboxTestWorld Sandbox(true);
    AGeneratedMap* Map = AGeneratedMap::Find(Sandbox.World);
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

#endif
