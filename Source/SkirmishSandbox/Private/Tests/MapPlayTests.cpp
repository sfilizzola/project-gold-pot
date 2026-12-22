#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "GeneratedMap.h"
#include "SandboxArena.h"
#include "SandboxEnemy.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "ProceduralMeshComponent.h"

// The planned map built in a world: collision must agree with the plan.

#define MAP_PLAY_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Map." Name, \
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
            if (It->IsA<ASandboxArena>() || It->IsA<ASandboxDummy>() || It->IsA<ASandboxEnemy>()) { Remove.Add(*It); }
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
}

MAP_PLAY_TEST(FMapGroundTest, "GroundMatchesPlan")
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

MAP_PLAY_TEST(FMapBlockersTest, "BlockersCollide")
bool FMapBlockersTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    AGeneratedMap* Map = SpawnBareMap(Sandbox);
    if (!TestNotNull(TEXT("map actor"), Map)) { return false; }
    Map->Generate(5);
    const FMapPlan& Plan = Map->GetPlan();
    UProceduralMeshComponent* Solid = Named<UProceduralMeshComponent>(Map, TEXT("Solid"));
    if (!TestNotNull(TEXT("solid component"), Solid)) { return false; }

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
    for (int32 Section = 0; Section < Solid->GetNumSections(); ++Section)
    {
        for (const FProcMeshVertex& Vertex : Solid->GetProcMeshSection(Section)->ProcVertexBuffer)
        {
            Outside += NearBlocker(Plan, FVector2D(Vertex.Position.X, Vertex.Position.Y), 0.5) ? 0 : 1;
        }
    }
    TestTrue(TEXT("solid has vertices"), VertexCount(Solid) > 0);
    TestEqual(TEXT("solid vertices outside every footprint"), Outside, 0);

    // Every kind of blocker stops a unit and sight, across each of its footprints; an arch leaves its opening free.
    const EMapObjectKind Kinds[] = { EMapObjectKind::Boulder, EMapObjectKind::Pine, EMapObjectKind::RuinWall,
        EMapObjectKind::RuinArch, EMapObjectKind::Fence };
    const TCHAR* KindNames[] = { TEXT("boulder"), TEXT("pine"), TEXT("ruin wall"), TEXT("arch pillar"), TEXT("fence") };
    int32 Tried[5] = {}, UnitMissed[5] = {}, SightMissed[5] = {};
    int32 Gaps = 0, UnderRails = 0, BetweenRails = 0, Openings = 0, Obstructed = 0;
    for (int32 Seed = 5; Seed < 25; ++Seed)
    {
        Map->Generate(Seed);
        const FCrossing Cross{ Map, Solid };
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
                UnitMissed[Kind] += Cross.Unit(From, To) ? 0 : 1;
                SightMissed[Kind] += Cross.Sight(From, To, 20.0) ? 0 : 1;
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
        TestEqual(FString::Printf(TEXT("%ss sight passes through, of %d"), KindNames[Kind], Tried[Kind]), SightMissed[Kind], 0);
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

MAP_PLAY_TEST(FMapRegenerateTest, "RegenerateReplaces")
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

#endif
