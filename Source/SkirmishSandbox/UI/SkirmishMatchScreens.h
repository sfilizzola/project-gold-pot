#pragma once

#include "CoreMinimal.h"
#include "UI/SkirmishMenuWidgets.h"
#include "SkirmishMatchScreens.generated.h"

enum class ESkirmishRematch : uint8;

// Over the top-down view before a match: the enemy's Army, START and Back. It takes no focus, so the order keys
// reach the game.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishArrangeWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    virtual void HandleBack() override;
    // The controller it acts on; also names the enemy from it.
    void SetController(APlayerController* InController);

    // Between two players: the time left to arrange, and who is ready.
    void ShowNote();
    static FString NoteFor(float SecondsLeft, bool bMeReady, bool bOtherReady);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EnemyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> StartButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> BackButton;

protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;

private:
    TWeakObjectPtr<APlayerController> Controller;
};

// Over a finished match: who won, another go, or the main menu. Between two players another go is put to the vote.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishResultWidget : public USkirmishScreenWidget
{
    GENERATED_BODY()

public:
    virtual bool Initialize() override;
    virtual bool IsComplete() const override;
    // The controller it acts on; also names the result from it.
    void SetController(APlayerController* InController);
    // The line under the result.
    static FString VoteText(ESkirmishRematch Mine, ESkirmishRematch Theirs);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> HeadingText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NoteText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> RematchButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> NewMapButton;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishButtonWidget> MainMenuButton;

protected:
    virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
    virtual USkirmishButtonWidget* DefaultFocus() const override;

private:
    // What the two have voted for so far.
    void ShowVotes();
    TWeakObjectPtr<APlayerController> Controller;
};
