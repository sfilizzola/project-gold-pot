#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "SandboxLogWidget.generated.h"

class UTextBlock;

// The sandbox combat log: the fight time over the last blows. WBP_CombatLog gives it its look.
UCLASS()
class SKIRMISHSANDBOX_API USandboxLogWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TimeText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LinesText;

    void Show(float FightSeconds, const TArray<FString>& Lines);
};
