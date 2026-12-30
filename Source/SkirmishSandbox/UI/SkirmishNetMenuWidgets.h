#pragma once

#include "CoreMinimal.h"
#include "UI/SkirmishMenuWidgets.h"
#include "SkirmishNetMenuWidgets.generated.h"

class UEditableTextBox;

// The host waits for another player: the addresses to give them, and Cancel.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishHostWaitWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    virtual void HandleBack() override;
    virtual void Tell(const FString& Why) override;
    void SetController(APlayerController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> MessageText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AddressLabel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AddressText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HelpText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> InviteButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> CancelButton;

protected:
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    void Invite();
    TWeakObjectPtr<APlayerController> Controller;
};

// The address of a host to join, and what came of it.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishJoinWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    virtual void HandleBack() override;
    virtual void Tell(const FString& Why) override;
    void SetController(APlayerController* InController);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> AddressLabel;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UEditableTextBox> AddressBox;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> BackButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> JoinButton;

protected:
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    void Join();
    UFUNCTION()
    void Typed(const FText& Text, ETextCommit::Type How);
    void Say(const FString& Text, bool bError);
    TWeakObjectPtr<APlayerController> Controller;
};
