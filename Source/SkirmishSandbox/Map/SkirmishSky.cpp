#include "Map/SkirmishSky.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "GameFramework/Actor.h"

void CreateSkirmishSky(AActor* Owner, USceneComponent* Root)
{
    UDirectionalLightComponent* Sun = Owner->CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
    Sun->SetupAttachment(Root);
    Sun->SetRelativeLocation(FVector(0, 0, 1200));
    Sun->SetRelativeRotation(FRotator(-42, -35, 0));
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
    Sky->SetIntensity(0.8f);

    // Light haze that turns the far side of the map pale blue. None at fighting range, and never solid.
    UExponentialHeightFogComponent* Haze = Owner->CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Haze"));
    Haze->SetupAttachment(Root);
    Haze->SetFogDensity(0.04f);
    Haze->SetFogHeightFalloff(0.2f);
    Haze->SetStartDistance(4000.f);
    Haze->SetFogMaxOpacity(0.35f);
    Haze->SetFogInscatteringColor(FLinearColor(0.42f, 0.57f, 0.78f));
    // That colour alone sets the tint, not the sky's.
    Haze->SetSkyAtmosphereAmbientContributionColorScale(FLinearColor::Black);

    // Darker corners and creases, everywhere.
    UPostProcessComponent* Grade = Owner->CreateDefaultSubobject<UPostProcessComponent>(TEXT("Grade"));
    Grade->SetupAttachment(Root);
    Grade->bUnbound = true;
    Grade->Settings.bOverride_AmbientOcclusionIntensity = true;
    Grade->Settings.AmbientOcclusionIntensity = 0.6f;
    Grade->Settings.bOverride_AmbientOcclusionRadius = true;
    Grade->Settings.AmbientOcclusionRadius = 150.f;
}
