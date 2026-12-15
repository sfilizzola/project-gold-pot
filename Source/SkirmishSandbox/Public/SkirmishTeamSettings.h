#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "SkirmishRules.h"
#include "SkirmishTeamSettings.generated.h"

// Project-wide team rules, editable in Unreal Editor under Edit > Project Settings > Game > Skirmish Team Rules.
// Changes are saved as text to Config/DefaultGame.ini. Runtime code reads them through GetRules().
UCLASS(Config = Game, DefaultConfig, BlueprintType, meta = (DisplayName = "Skirmish Team Rules"))
class SKIRMISHSANDBOX_API USkirmishTeamSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    USkirmishTeamSettings();

    UPROPERTY(EditAnywhere, Config, Category = "Rules")
    FSkirmishRules Rules;

    static const FSkirmishRules& GetRules();

#if WITH_EDITOR
    // Logs a warning for each invalid value so a bad edit is noticed straight away.
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
