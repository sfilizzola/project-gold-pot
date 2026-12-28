#pragma once

class AActor;
class USceneComponent;

// The sandbox's sun, sky atmosphere and sky light, as default subobjects of Owner named Sun, Atmosphere and Sky.
// Call only from Owner's constructor.
void CreateSkirmishSky(AActor* Owner, USceneComponent* Root);
