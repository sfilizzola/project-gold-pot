#include "SandboxSky.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "GameFramework/Actor.h"

void CreateSandboxSky(AActor* Owner, USceneComponent* Root)
{
    UDirectionalLightComponent* Sun = Owner->CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(Root);
    Sun->SetRelativeLocation(FVector(0, 0, 1200));
    Sun->SetRelativeRotation(FRotator(-55, -35, 0));
    Sun->SetMobility(EComponentMobility::Movable);
    Sun->SetIntensity(5.f);
    Sun->SetAtmosphereSunLight(true);

    // Sky source for the real-time-captured SkyLight below.
    USkyAtmosphereComponent* Atmosphere = Owner->CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("Atmosphere"));
    Atmosphere->SetupAttachment(Root);

    USkyLightComponent* Sky = Owner->CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
    Sky->SetupAttachment(Root);
    Sky->SetRelativeLocation(FVector(0, 0, 1300));
    Sky->SetMobility(EComponentMobility::Movable);
    Sky->SetRealTimeCapture(true);
    Sky->SetIntensity(1.f);
}
