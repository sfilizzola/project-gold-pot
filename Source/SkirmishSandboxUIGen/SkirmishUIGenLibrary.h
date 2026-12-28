#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SkirmishUIGenLibrary.generated.h"

UCLASS()
class USkirmishUIGenLibrary : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()

public:
    // Creates the starting layout of each missing WBP_* in /Game/UI. An existing asset is never touched, so edits made
    // in the widget editor are safe; delete an asset to have it generated again. Returns what it did.
    UFUNCTION(BlueprintCallable, Category = "Skirmish|UI")
    static FString BuildHudWidgets();
};
