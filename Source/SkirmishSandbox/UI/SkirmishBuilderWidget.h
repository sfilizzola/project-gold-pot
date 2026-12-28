#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"
#include "UI/SkirmishMenuWidgets.h"
#include "SkirmishBuilderWidget.generated.h"

class ASkirmishController;
class UImage;
class UProgressBar;
class UScrollBox;
class UTextBlock;

// One Unit type in the team builder: the army's portrait, its stats and how many the team has.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishBuilderRowWidget : public UUserWidget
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
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> RemoveButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> AddButton;

    FString ShownPortrait;
};

// The team builder: points, the Commander that comes with the Army, a row per Unit type it can buy, Back and Start match.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishBuilderWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    void SetController(ASkirmishController* InController);
    void Refresh();
    // 1-9 add (with Shift remove), Backspace undoes, controller Menu starts. False for any other key.
    bool HandleKey(const FKey& Key, bool bShift);
    // Where focus goes from a button that has just been switched off.
    USkirmishButtonWidget* FocusAfter(const USkirmishButtonWidget* Lost) const;
    // Where a controller or the arrows go from a button, skipping switched-off ones. From itself when nowhere.
    USkirmishButtonWidget* Neighbour(USkirmishButtonWidget* From, EUINavigation Direction) const;

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ArmyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> PointsText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> PointsBar;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> SlotsText;
    // Comes with the Army, so it is stated and not bought.
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CommanderText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> UnitList;
    // One per Unit type of the Army, in the order of its list.
    UPROPERTY(Transient) TArray<TObjectPtr<USkirmishBuilderRowWidget>> UnitRows;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> StartButton;
protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<ASkirmishController> Controller;
    UPROPERTY(Transient) TSubclassOf<USkirmishBuilderRowWidget> RowClass;
    TOptional<ESkirmishArmy> ListedArmy;
    void ListUnits(const FArmyList& List);
    // Every button: - and + of each row, then Back and Start match.
    TArray<USkirmishButtonWidget*> Grid() const;
    void LinkButtons();
};
