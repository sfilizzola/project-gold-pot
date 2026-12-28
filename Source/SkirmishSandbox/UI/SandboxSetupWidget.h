#pragma once

#include "CoreMinimal.h"
#include "UI/SkirmishMenuWidgets.h"
#include "SandboxSetupWidget.generated.h"

enum class ESandboxField : uint8;

// The unit sandbox picks. Each row's button shows its value; pressing it moves to the next.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxSetupWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    void SetController(ASkirmishController* InController);
    void Refresh();

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ArmyButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> UnitButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> FoeArmyButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> FoeUnitButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> FoesButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> MovesButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> AttacksButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> ControlButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> StartButton;

protected:
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<ASkirmishController> Controller;
    void Cycle(ESandboxField Field);
};
