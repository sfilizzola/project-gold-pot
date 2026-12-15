#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SandboxController.generated.h"

class ASandboxDummy;

UCLASS()
class SKIRMISHSANDBOX_API ASandboxController : public APlayerController
{
    GENERATED_BODY()

public:
    void SetSquad(const TArray<ASandboxDummy*>& InSquad);
    int32 GetActiveSlot() const { return ActiveSlot; }
    const TArray<TObjectPtr<ASandboxDummy>>& GetSquad() const { return Squad; }

protected:
    virtual void SetupInputComponent() override;

private:
    UPROPERTY()
    TArray<TObjectPtr<ASandboxDummy>> Squad;
    int32 ActiveSlot = INDEX_NONE;

    void MoveForward(float Value);
    void MoveRight(float Value);
    void LookYaw(float Value);
    void LookPitch(float Value);
    void SelectFirst();
    void SelectSecond();
    void SelectThird();
    void SelectFourth();
    void SelectNext();
    void SelectSlot(int32 Slot);
};
