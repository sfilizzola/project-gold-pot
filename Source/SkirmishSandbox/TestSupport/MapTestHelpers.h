#pragma once

#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Match/SkirmishFieldComponent.h"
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


// The planned map built in a world: collision must agree with the plan.

#define MAP_PLAY_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    // The sandbox test world without its flat arena and actors, plus one empty generated map.
    inline AGeneratedMap* SpawnBareMap(FSkirmishTestWorld& Skirmish)
    {
        if (!Skirmish.World) { return nullptr; }
        TArray<AActor*> Remove;
        for (TActorIterator<AActor> It(Skirmish.World); It; ++It)
        {
            if (It->IsA<ASkirmishArena>() || It->IsA<ASkirmishCharacter>() || It->IsA<ASkirmishCharacter>()) { Remove.Add(*It); }
        }
        for (AActor* Actor : Remove) { Actor->Destroy(); }
        return Skirmish.World->SpawnActor<AGeneratedMap>();
    }

    template <class T>
    inline T* Named(const AActor* Actor, const TCHAR* Name)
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
    inline bool OnFootprint(const FVector2D& P, const FMapFootprint& Print, double Margin)
    {
        const FVector2D Local = (P - Print.Centre).GetRotated(-Print.YawDegrees);
        return FMath::Abs(Local.X) <= Print.HalfExtent.X + Margin && FMath::Abs(Local.Y) <= Print.HalfExtent.Y + Margin;
    }

    inline bool NearBlocker(const FMapPlan& Plan, const FVector2D& P, double Margin, const FMapObject* Except = nullptr)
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
    inline const FMapObject* Lonely(const FMapPlan& Plan, EMapObjectKind Kind)
    {
        for (const FMapObject& Object : Plan.Objects)
        {
            const double Reach = 0.5 * FVector2D(Object.Size.X, Object.Size.Y).Size() + 200.0;
            if (Object.Kind == Kind && Plan.IsInside(Object.Position * 1.05) && !NearBlocker(Plan, Object.Position, Reach, &Object)) { return &Object; }
        }
        return nullptr;
    }

    // Sweeps a standing unit across the middle of the object, level, just clear of the highest ground on the way.
    inline bool SweepAcross(const AGeneratedMap* Map, const FMapObject& Object, FHitResult& Hit)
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

    inline bool ClearOfOthers(const FMapPlan& Plan, const FVector2D& From, const FVector2D& To, const FMapObject& Object)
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

    inline int32 VertexCount(const UProceduralMeshComponent* Mesh)
    {
        int32 Count = 0;
        UProceduralMeshComponent* Mutable = const_cast<UProceduralMeshComponent*>(Mesh);
        for (int32 i = 0; i < Mutable->GetNumSections(); ++i) { Count += Mutable->GetProcMeshSection(i)->ProcVertexBuffer.Num(); }
        return Count;
    }

    template <class T>
    inline TArray<T*> All(UWorld* World)
    {
        TArray<T*> Found;
        for (TActorIterator<T> It(World); It; ++It) { Found.Add(*It); }
        return Found;
    }

    inline FArmyTeam TeamOf(const TCHAR* Text) { return TeamFrom(Text); }

    inline int32 FiguresOf(const FArmyTeam& Team)
    {
        int32 Sum = 0;
        for (const FArmyUnitType& Unit : Team.BuildGroups(UArmyRulesSettings::GetRules())) { Sum += ArmyFigures(Unit.Role); }
        return Sum;
    }

    inline int32 OverlappingPairs(const TArray<ASkirmishCharacter*>& Squad)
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

    inline FVector2D Flat(const FVector& V) { return FVector2D(V.X, V.Y); }

    // True if a body of this radius at P stands off every blocker and inside the map.
    inline bool StandsOpen(const FMapPlan& Plan, FVector2D P, double Radius)
    {
        return FMath::Max(FMath::Abs(P.X), FMath::Abs(P.Y)) <= 0.5 * Plan.SizeCm - Radius && !NearBlocker(Plan, P, Radius);
    }

    // The first ruin wall with room on both faces for a Large unit, out to Reach from its middle line.
    inline const FMapObject* OpenWall(const FMapPlan& Plan, double Reach)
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
    inline int32 SeedWithOpenWall(double Reach)
    {
        for (int32 Seed = 5; Seed < 60; ++Seed)
        {
            if (OpenWall(PlanMap(Seed, UMapGenSettings::GetRules()), Reach)) { return Seed; }
        }
        return 5;
    }

    // A commander the player controls and two groups to order about, on the map of Seed.
    inline TArray<ASkirmishCharacter*> StartTeam(FSkirmishTestWorld& Skirmish, const TCHAR* Text, int32 Seed)
    {
        Skirmish.Controller->GetBuilder()->EnterTeamBuilder();
        USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(Seed);
        USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), TeamOf(Text), TeamOf(Text));
        Skirmish.Tick(30);
        TArray<ASkirmishCharacter*> Squad;
        for (ASkirmishCharacter* Character : Skirmish.Controller->GetSelection()->GetSquad()) { Squad.Add(Character); }
        return Squad;
    }

    inline void Place(const AGeneratedMap* Map, ASkirmishCharacter* Character, FVector2D P)
    {
        Character->SetActorLocation(Map->GroundPoint(P) + FVector(0, 0, Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.0));
    }
}
namespace
{
    inline ASkirmishCharacter* EnemyAt(const FSkirmishTestWorld& Skirmish, const FVector& Location)
    {
        // A figure of the other side, standing where a 84 cm block would stand if Location were its middle.
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ASkirmishCharacter* Enemy = Skirmish.World->SpawnActor<ASkirmishCharacter>(Location + FVector(0, 0, 46), FRotator(0, 180, 0), Params);
        static int32 NextGroup = 200;
        Enemy->SetSide(1);
        Enemy->SetGroupId(NextGroup++);
        Enlist(Skirmish);
        return Enemy;
    }
}

#endif
