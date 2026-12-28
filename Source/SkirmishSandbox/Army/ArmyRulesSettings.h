#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Army/ArmyRules.h"
#include "ArmyRulesSettings.generated.h"

// The new army rules, editable under Edit > Project Settings > Game > Army Rules and saved to Config/DefaultGame.ini.
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Army Rules"))
class SKIRMISHSANDBOX_API UArmyRulesSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UArmyRulesSettings();

    UPROPERTY(EditAnywhere, Config, Category = "Rules")
    FArmyRules Rules;

    static const FArmyRules& GetRules();

#if WITH_EDITOR
    // Logs a warning for each invalid value so a bad edit is noticed straight away.
    virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
