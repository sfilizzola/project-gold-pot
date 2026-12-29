#include "Map/GeneratedMap.h"
#include "Map/MapMeshComponent.h"
#include "Map/MapPath.h"
#include "Map/MapShapes.h"
#include "Map/MapBlocker.h"
#include "GameFramework/Character.h"
#include "Map/SkirmishSky.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // How far the mist hangs above the water.
    constexpr float MistLiftCm = 40.f;

    // The surface instance made for a palette colour by scripts/create_map_materials.py, or null.
    UMaterialInterface* LoadSurface(EMapColour Colour, const TCHAR* Prefix = TEXT("MI_Map_"))
    {
        // In EMapColour order. Unseen is never drawn.
        static const TCHAR* Names[] = { TEXT("Meadow"), TEXT("DryGrass"), TEXT("Dirt"), TEXT("Needles"), TEXT("Tips"),
            TEXT("Timber"), TEXT("Stone"), TEXT("Shadow"), TEXT("Pool") };
        const int32 Index = static_cast<int32>(Colour);
        if (Index >= UE_ARRAY_COUNT(Names)) { return nullptr; }
        const FString Path = FString::Printf(TEXT("/Game/MapSurfaces/%s%s.%s%s"), Prefix, Names[Index], Prefix, Names[Index]);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    constexpr float ForestRevealRadiusCm = 300.f;
}

AGeneratedMap::AGeneratedMap(FVTableHelper& Helper) : Super(Helper) {}
AGeneratedMap::~AGeneratedMap() = default;

const FMapPathfinder& AGeneratedMap::GetPathfinder(int32 Side, bool bIgnoresSlow) const
{
    // Before the first Generate the plan is empty and everywhere is open.
    static const FMapPathfinder Empty{ FMapPlan(), 1.f };
    const TUniquePtr<FMapPathfinder>& Paths = Pathfinders[Side == 1][bIgnoresSlow];
    return Paths ? *Paths : Empty;
}

AGeneratedMap::AGeneratedMap()
{
    PrimaryActorTick.bCanEverTick = false;
    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);
    // What figures stand on is not a moving base: a guest could not find it by name, and would drop the host's corrections.
    Root->SetMobility(EComponentMobility::Static);

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    BaseMaterial = Material.Object;

    const auto AddMesh = [this, Root](const TCHAR* Name, bool bCollide)
    {
        UProceduralMeshComponent* Mesh = CreateDefaultSubobject<UMapMeshComponent>(Name);
        Mesh->SetMobility(EComponentMobility::Static);
        Mesh->SetupAttachment(Root);
        // Collision must be there as soon as Generate returns: units are spawned on it at once.
        Mesh->bUseAsyncCooking = false;
        Mesh->SetCollisionProfileName(bCollide ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
        return Mesh;
    };
    Ground = AddMesh(TEXT("Ground"), true);
    Water = AddMesh(TEXT("Water"), false);
    Mist = AddMesh(TEXT("Mist"), false);
    Mist->SetCastShadow(false);
    Solid = AddMesh(TEXT("Solid"), true);
    Decor = AddMesh(TEXT("Decor"), false);
    Trees = AddMesh(TEXT("Trees"), true);
    Trees->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    Forest = AddMesh(TEXT("Forest"), false);

    // Invisible walls along the map edge: they stop units, not sight or aim.
    for (int32 i = 0; i < 4; ++i)
    {
        UBoxComponent* Wall = CreateDefaultSubobject<UBoxComponent>(*FString::Printf(TEXT("EdgeWall%d"), i));
        Wall->SetupAttachment(Root);
        Wall->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Wall->SetCollisionObjectType(ECC_WorldStatic);
        Wall->SetCollisionResponseToAllChannels(ECR_Ignore);
        Wall->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
        EdgeWalls.Add(Wall);
    }

    // The same light as ASkirmishArena.
    CreateSkirmishSky(this, Root);
}

void AGeneratedMap::Generate(int32 Seed)
{
    const double Start = FPlatformTime::Seconds();
    const FMapRules& Rules = UMapGenSettings::GetRules();
    FMapPlan Planned = PlanMap(Seed, Rules);
    PlanMs = static_cast<float>((FPlatformTime::Seconds() - Start) * 1000.0);
    Build(MoveTemp(Planned), Rules);
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MAP seed=%d planMs=%.1f buildMs=%.1f objects=%d attempt=%d"), Seed, PlanMs, BuildMs, Plan.Objects.Num(), Plan.Attempt);
}

void AGeneratedMap::Build(FMapPlan InPlan, const FMapRules& Rules)
{
    const double Start = FPlatformTime::Seconds();
    Plan = MoveTemp(InPlan);
    SlowFactor = Rules.SlowSpeedFactor;
    for (auto& Finders : Pathfinders)
    {
        for (int32 i = 0; i < 2; ++i) { Finders[i] = MakeUnique<FMapPathfinder>(Plan, Rules.SlowSpeedFactor, i == 1); }
    }
    UpdateBlocks(GetWorld());

    FMapMesh GroundMesh, WaterMesh;
    if (!GroundMaterial)
    {
        if (UMaterialInterface* Blend = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapSurfaces/MI_Map_Ground.MI_Map_Ground"),
            nullptr, LOAD_NoWarn | LOAD_Quiet))
        {
            GroundMaterial = UMaterialInstanceDynamic::Create(Blend, this);
            GroundMaterial->SetVectorParameterValue(TEXT("MeadowColor"), FLinearColor(MapColourValue(EMapColour::Meadow)));
            GroundMaterial->SetVectorParameterValue(TEXT("DryColor"), FLinearColor(MapColourValue(EMapColour::DryGrass)));
            GroundMaterial->SetVectorParameterValue(TEXT("DirtColor"), FLinearColor(MapColourValue(EMapColour::Dirt)));
        }
    }
    MapShapes::AddGround(Plan, Rules.WaterSurfaceCm, GroundMesh, GroundMaterial != nullptr);
    MapShapes::AddWater(Plan, Rules.WaterSurfaceCm, WaterMesh);
    ApplyMesh(Ground, GroundMesh, true);
    if (GroundMaterial) { Ground->SetMaterial(static_cast<int32>(EMapColour::Meadow), GroundMaterial); }
    ApplyMesh(Water, WaterMesh, false);
    if (!MistMaterial)
    {
        MistMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/MapSurfaces/M_MapMist.M_MapMist"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }
    FMapMesh MistMesh;
    if (MistMaterial) { MapShapes::AddWater(Plan, Rules.WaterSurfaceCm, MistMesh, MistLiftCm); }
    ApplyMesh(Mist, MistMesh, false);
    // ApplyMesh gave it the water's.
    if (Mist->GetNumSections() > 0) { Mist->SetMaterial(static_cast<int32>(EMapColour::Pool), MistMaterial); }
    BuildObjects();
    PlaceEdgeWalls();
    SetForestRevealSpots({});

    BuildMs = static_cast<float>((FPlatformTime::Seconds() - Start) * 1000.0);
}

FVector AGeneratedMap::GroundPoint(FVector2D P) const
{
    return FVector(P.X, P.Y, Plan.HeightAt(P));
}

float AGeneratedMap::SpeedFactorAt(const FVector& P, bool bIgnoresSlow) const
{
    return (Plan.FlagsAt(FVector2D(P.X, P.Y)) & MapSlowFlags(bIgnoresSlow)) ? SlowFactor : 1.f;
}

AGeneratedMap* AGeneratedMap::Find(const UWorld* World)
{
    if (!World) { return nullptr; }
    const TActorIterator<AGeneratedMap> It(World);
    return It ? *It : nullptr;
}

void AGeneratedMap::SetViewerSide(int32 Side)
{
    ViewerSide = Side;
    ResetBlocks();
}

void AGeneratedMap::SetTwoViewers(bool bBoth)
{
    bTwoViewers = bBoth;
    ResetBlocks();
}

void AGeneratedMap::ResetBlocks()
{
    for (const auto& Finders : Pathfinders)
    {
        for (const TUniquePtr<FMapPathfinder>& Paths : Finders)
        {
            if (Paths) { Paths->SetBlocks({}); }
        }
    }
    UpdateBlocks(GetWorld());
}

void AGeneratedMap::UpdateBlocks(const UWorld* World)
{
    const AGeneratedMap* Map = Find(World);
    if (!Map || !Map->Pathfinders[0][0]) { return; }
    for (int32 Side = 0; Side < 2; ++Side)
    {
        if (!Map->bTwoViewers && Side != Map->ViewerSide) { continue; }
        TArray<FMapFootprint> Blocks;
        for (TActorIterator<ACharacter> It(World); It; ++It)
        {
            const IMapBlocker* Body = Cast<IMapBlocker>(*It);
            if (const TOptional<FMapFootprint> Block = Body ? Body->MapBlock(Side) : TOptional<FMapFootprint>()) { Blocks.Add(Block.GetValue()); }
        }
        Map->Pathfinders[Side][0]->SetBlocks(Blocks);
        Map->Pathfinders[Side][1]->SetBlocks(MoveTemp(Blocks));
    }
}

void AGeneratedMap::ApplyMesh(UProceduralMeshComponent* Component, const FMapMesh& Mesh, bool bCollide)
{
    if (Materials.Num() == 0)
    {
        for (int32 i = 0; i < static_cast<int32>(EMapColour::Count); ++i)
        {
            const EMapColour Colour = static_cast<EMapColour>(i);
            // Flat colour where there is no surface, so a checkout without the assets still shows the map.
            UMaterialInterface* Surface = LoadSurface(Colour);
            UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Surface ? Surface : BaseMaterial.Get(), this);
            Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(MapColourValue(Colour)));
            Materials.Add(Material);
        }
    }

    Component->ClearAllMeshSections();
    for (int32 i = 0; i < Materials.Num(); ++i)
    {
        const FMapMesh::FSection& Section = Mesh.Sections[i];
        if (Section.Vertices.Num() == 0) { continue; }
        Component->CreateMeshSection(i, Section.Vertices, Section.Triangles, Section.Normals,
            TArray<FVector2D>(), Section.Colors, TArray<FProcMeshTangent>(), false);
        Component->SetMaterial(i, Materials[i]);
        Component->SetMeshSectionVisible(i, i != static_cast<int32>(EMapColour::Unseen));
    }

    // Collision is cooked once, with every section in, instead of once for each.
    if (bCollide)
    {
        for (int32 i = 0; i < Component->GetNumSections(); ++i)
        {
            FProcMeshSection* Section = Component->GetProcMeshSection(i);
            Section->bEnableCollision = Section->ProcVertexBuffer.Num() > 0;
        }
        // The public call that cooks without changing a section.
        Component->ClearCollisionConvexMeshes();
    }
}

void AGeneratedMap::BuildObjects()
{
    for (UInstancedStaticMeshComponent* Component : Overrides)
    {
        if (Component) { Component->DestroyComponent(); }
    }
    Overrides.Reset();

    TMap<EMapObjectKind, UStaticMesh*> Models;
    for (const TPair<EMapObjectKind, TSoftObjectPtr<UStaticMesh>>& Override : GetDefault<UMapGenSettings>()->MeshOverrides)
    {
        if (UStaticMesh* Model = Override.Value.LoadSynchronous()) { Models.Add(Override.Key, Model); }
    }

    FMapMesh SolidMesh, DecorMesh, TreeMesh, ForestMesh;
    TMap<EMapObjectKind, TArray<FTransform>> Instances;
    for (int32 Index = 0; Index < Plan.Objects.Num(); ++Index)
    {
        const FMapObject& Object = Plan.Objects[Index];
        UStaticMesh* const* Model = Models.Find(Object.Kind);
        if (!Model)
        {
            if (Object.Kind == EMapObjectKind::ForestTree)
            {
                MapShapes::AddObject(Plan, Object, Index, SolidMesh, ForestMesh);
                continue;
            }
            // A Tree weakens a shot and hides a little (the army rules); it stops neither shot nor sight.
            FMapMesh& Blocking = Object.Kind == EMapObjectKind::Pine ? TreeMesh : SolidMesh;
            MapShapes::AddObject(Plan, Object, Index, Blocking, DecorMesh);
            continue;
        }
        // Stretched over the planned size, standing on the lowest ground and reaching its height above the highest.
        const FBox Bounds = (*Model)->GetBoundingBox();
        const FVector2D Range = MapShapes::GroundRange(Plan, { Object.Position, FVector2D(Object.Size.X, Object.Size.Y) * 0.5, Object.YawDegrees });
        const FVector Wanted(Object.Size.X, Object.Size.Y, Range.Y + Object.Size.Z - Range.X);
        const FVector Has = Bounds.GetSize().ComponentMax(FVector(1.0));
        const FVector Scale(Wanted.X / Has.X, Wanted.Y / Has.Y, Wanted.Z / Has.Z);
        const FRotator Turn(0.f, Object.YawDegrees, 0.f);
        // The model's pivot may be anywhere; put the bottom middle of its bounds on the spot.
        const FVector Pivot = FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z) * Scale;
        const FVector Location = FVector(Object.Position.X, Object.Position.Y, Range.X) - Turn.RotateVector(Pivot);
        Instances.FindOrAdd(Object.Kind).Emplace(Turn, Location, Scale);
    }
    ApplyMesh(Solid, SolidMesh, true);
    ApplyMesh(Trees, TreeMesh, true);
    ApplyForestMesh(ForestMesh);
    ApplyMesh(Decor, DecorMesh, false);

    for (const TPair<EMapObjectKind, TArray<FTransform>>& Pair : Instances)
    {
        UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(this);
        Component->SetMobility(EComponentMobility::Static);
        Component->SetupAttachment(GetRootComponent());
        Component->SetStaticMesh(Models[Pair.Key]);
        Component->SetCollisionProfileName(IsBlockingKind(Pair.Key) ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
        // A Tree blocks the way, not sight.
        if (Pair.Key == EMapObjectKind::Pine) { Component->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore); }
        Component->RegisterComponent();
        Component->AddInstances(Pair.Value, false);
        Overrides.Add(Component);
    }
}

void AGeneratedMap::ApplyForestMesh(const FMapMesh& Mesh)
{
    if (ForestMaterials.Num() == 0)
    {
        for (int32 i = 0; i < static_cast<int32>(EMapColour::Count); ++i)
        {
            const EMapColour Colour = static_cast<EMapColour>(i);
            UMaterialInterface* Surface = LoadSurface(Colour, TEXT("MI_MapForest_"));
            UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Surface ? Surface : BaseMaterial.Get(), this);
            Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(MapColourValue(Colour)));
            ForestMaterials.Add(Material);
        }
    }

    Forest->ClearAllMeshSections();
    for (int32 i = 0; i < ForestMaterials.Num(); ++i)
    {
        const FMapMesh::FSection& Section = Mesh.Sections[i];
        if (Section.Vertices.Num() == 0) { continue; }
        Forest->CreateMeshSection(i, Section.Vertices, Section.Triangles, Section.Normals,
            TArray<FVector2D>(), Section.Colors, TArray<FProcMeshTangent>(), false);
        Forest->SetMaterial(i, ForestMaterials[i]);
        Forest->SetMeshSectionVisible(i, i != static_cast<int32>(EMapColour::Unseen));
    }
    PushForestRevealParams();
}

void AGeneratedMap::SetForestRevealSpots(TConstArrayView<FVector> Spots)
{
    const int32 Count = FMath::Min(Spots.Num(), MaxForestRevealSpots);
    ForestRevealSpots.SetNumUninitialized(Count);
    for (int32 i = 0; i < Count; ++i) { ForestRevealSpots[i] = Spots[i]; }
    PushForestRevealParams();
}

void AGeneratedMap::PushForestRevealParams()
{
    static const FName SpotNames[MaxForestRevealSpots] = {
        TEXT("RevealSpot0"), TEXT("RevealSpot1"), TEXT("RevealSpot2"), TEXT("RevealSpot3"),
        TEXT("RevealSpot4"), TEXT("RevealSpot5"), TEXT("RevealSpot6"), TEXT("RevealSpot7"),
        TEXT("RevealSpot8"), TEXT("RevealSpot9"), TEXT("RevealSpot10"), TEXT("RevealSpot11"),
        TEXT("RevealSpot12"), TEXT("RevealSpot13"), TEXT("RevealSpot14"), TEXT("RevealSpot15")
    };
    const int32 Count = ForestRevealSpots.Num();
    for (UMaterialInstanceDynamic* Material : ForestMaterials)
    {
        if (!Material) { continue; }
        Material->SetScalarParameterValue(TEXT("SpotCount"), static_cast<float>(Count));
        for (int32 i = 0; i < Count; ++i)
        {
            const FVector& P = ForestRevealSpots[i];
            Material->SetVectorParameterValue(SpotNames[i], FLinearColor(P.X, P.Y, P.Z, ForestRevealRadiusCm));
        }
    }
}

void AGeneratedMap::PlaceEdgeWalls()
{
    constexpr double Thick = 100.0;
    const double Half = 0.5 * Plan.SizeCm;
    // From below the water bed to well above the hills.
    const double Bottom = -500.0;
    const double Top = UMapGenSettings::GetRules().MaxHillCm + 2000.0;
    for (int32 i = 0; i < EdgeWalls.Num(); ++i)
    {
        const bool bAlongY = i < 2;
        const double Across = (i % 2 == 0 ? -1.0 : 1.0) * (Half + Thick);
        const double Length = Half + 2.0 * Thick;
        EdgeWalls[i]->SetRelativeLocation(FVector(bAlongY ? Across : 0.0, bAlongY ? 0.0 : Across, 0.5 * (Bottom + Top)));
        EdgeWalls[i]->SetBoxExtent(FVector(bAlongY ? Thick : Length, bAlongY ? Length : Thick, 0.5 * (Top - Bottom)));
    }
}
