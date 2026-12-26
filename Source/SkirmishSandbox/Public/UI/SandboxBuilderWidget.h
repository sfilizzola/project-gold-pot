#pragma once

#include "CoreMinimal.h"
#include "SkirmishRules.h"
#include "UI/SandboxMenuWidgets.h"
#include "SandboxBuilderWidget.generated.h"

class ASandboxController;
class UImage;
class UProgressBar;
class UTextBlock;

// One selection type in the team builder: the army's portrait, its stats and how many the team has.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxBuilderRowWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    bool IsComplete() const;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Portrait;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
    // Why one more cannot be added.
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ReasonText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> DetailText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CountText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> RemoveButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> AddButton;

    FString ShownPortrait;
};

// The team builder: budget, one row per selection type, Back, the enemy picker and Start match.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxBuilderWidget : public USandboxScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    void SetController(ASandboxController* InController);
    void Refresh();
    // 1-4 add (with Shift remove), Backspace undoes, controller Menu starts. False for any other key.
    bool HandleKey(const FKey& Key, bool bShift);
    // Where focus goes from a button that has just been switched off.
    USandboxButtonWidget* FocusAfter(const USandboxButtonWidget* Lost) const;
    // Where a controller or the arrows go from a button, skipping switched-off ones. From itself when nowhere.
    USandboxButtonWidget* Neighbour(USandboxButtonWidget* From, EUINavigation Direction) const;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ArmyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PointsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> PointsBar;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SlotsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxBuilderRowWidget> SmallRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxBuilderRowWidget> MediumRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxBuilderRowWidget> LargeRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxBuilderRowWidget> CommanderRow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> StartButton;
    // The picked enemy state between its two arrows.
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EnemyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> PreviousEnemyButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> NextEnemyButton;

protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual USandboxButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<ASandboxController> Controller;
    // In the order of ESkirmishSelectionType.
    TArray<USandboxBuilderRowWidget*, TInlineAllocator<SkirmishSelectionTypeCount>> Rows() const;
    // Every button: - and + of each row, then Back, the enemy arrows and Start match.
    TArray<USandboxButtonWidget*, TInlineAllocator<12>> Grid() const;
    void StepEnemyMix(int32 Step);
    void LinkButtons();
};
