#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyRules.h"
#include "UI/SandboxMenuWidgets.h"
#include "SandboxBuilderWidget.generated.h"

class ASandboxController;
class UImage;
class UProgressBar;
class UScrollBox;
class UTextBlock;

// One Unit type in the team builder: the army's portrait, its stats and how many the team has.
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

// The team builder: points, the Commander that comes with the Army, a row per Unit type it can buy, Back and Start match.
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
    // 1-9 add (with Shift remove), Backspace undoes, controller Menu starts. False for any other key.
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
    // Comes with the Army, so it is stated and not bought.
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CommanderText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UScrollBox> UnitList;
    // One per Unit type of the Army, in the order of its list.
    UPROPERTY(Transient) TArray<TObjectPtr<USandboxBuilderRowWidget>> UnitRows;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HintText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> StartButton;
protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual FReply NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override;
    virtual USandboxButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<ASandboxController> Controller;
    UPROPERTY(Transient) TSubclassOf<USandboxBuilderRowWidget> RowClass;
    TOptional<ESandboxArmy> ListedArmy;
    void ListUnits(const FArmyList& List);
    // Every button: - and + of each row, then Back and Start match.
    TArray<USandboxButtonWidget*> Grid() const;
    void LinkButtons();
};
