#pragma once

#include "CoreMinimal.h"
#include "UI/SandboxMenuWidgets.h"
#include "SandboxSetupWidget.generated.h"

enum class ESandboxField : uint8;

// The unit sandbox picks. Each row's button shows its value; pressing it moves to the next.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USandboxSetupWidget : public USandboxScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual void HandleBack() override;
    virtual bool IsComplete() const override;
    void SetController(ASandboxController* InController);
    void Refresh();

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ArmyButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> UnitButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> FoeArmyButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> FoeUnitButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> FoesButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> MovesButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> AttacksButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> ControlButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USandboxButtonWidget> StartButton;

protected:
    virtual USandboxButtonWidget* DefaultFocus() const override;

private:
    TWeakObjectPtr<ASandboxController> Controller;
    void Cycle(ESandboxField Field);
};
