#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/SkirmishHudState.h"
#include "Player/SkirmishAlertComponent.h"
#include "SkirmishIntelWidgets.generated.h"

class UBorder;
class UImage;
class UTextBlock;
class UVerticalBox;
class USkirmishBarsWidget;

// The parts of the match HUD that tell what is going on: alerts, the enemies in view and the fight forecast.

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishAlertLineWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // The newest says which key looks there.
    void Show(const FSkirmishAlertEntry& Alert, bool bLatest);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Frame;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LineText;
};

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishEnemyRowWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Show(const FSkirmishEnemyView& Enemy);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> RoleIcon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishBarsWidget> Bars;

private:
    FString ShownRole;
};

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishEnemyListWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // One row per enemy Group in view; collapsed without one, and in the sandbox.
    void Refresh(const FSkirmishHudState& State);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> Rows;
    UPROPERTY(EditAnywhere, Category = "HUD") TSubclassOf<USkirmishEnemyRowWidget> RowClass;

private:
    UPROPERTY(Transient) TArray<TObjectPtr<USkirmishEnemyRowWidget>> Pool;
};

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishForecastWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Show(const TOptional<FSkirmishForecastView>& Forecast);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> VerdictText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ReasonsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
};
