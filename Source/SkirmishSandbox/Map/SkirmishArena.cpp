#include "Map/SkirmishArena.h"
#include "Map/SkirmishSky.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ASkirmishArena::ASkirmishArena()
{
    PrimaryActorTick.bCanEverTick = false;
    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
    SetRootComponent(Root);

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

    // The engine cube is 100 cm wide. The top of the floor is at Z = 0 relative to the actor.
    UStaticMesh* CubeMesh = Cube.Object;
    auto AddBlock = [this, Root, CubeMesh](const TCHAR* Name, const FVector& Location, const FVector& Scale)
    {
        UStaticMeshComponent* Block = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        Block->SetupAttachment(Root);
        Block->SetStaticMesh(CubeMesh);
        Block->SetRelativeLocation(Location);
        Block->SetRelativeScale3D(Scale);
        Block->SetMobility(EComponentMobility::Movable);
        Block->bCastDynamicShadow = false;
    };
    AddBlock(TEXT("Floor"), FVector(0, 0, -50), FVector(40, 40, 1));
    AddBlock(TEXT("WallNorth"), FVector(0, 2000, 75), FVector(40, 0.5, 1.5));
    AddBlock(TEXT("WallSouth"), FVector(0, -2000, 75), FVector(40, 0.5, 1.5));
    AddBlock(TEXT("WallEast"), FVector(2000, 0, 75), FVector(0.5, 40, 1.5));
    AddBlock(TEXT("WallWest"), FVector(-2000, 0, 75), FVector(0.5, 40, 1.5));

    CreateSkirmishSky(this, Root);
}
