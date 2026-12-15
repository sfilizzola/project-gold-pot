#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SandboxDummy.h"
#include "SandboxController.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API ASandboxController : public APlayerController
{
    GENERATED_BODY()

public:
    void SetSquad(const TArray<ASandboxDummy*>& InSquad);
    int32 GetActiveSlot() const { return ActiveSlot; }
    const TArray<TObjectPtr<ASandboxDummy>>& GetSquad() const { return Squad; }
    void SelectSlot(int32 Slot);
    void SelectNext();
    // F toggles Follow for the command group: all following becomes Idle, otherwise all become Follow.
    void ToggleFollow();
    bool IsFollowing() const;
    // Sets the stance of every dummy in the command group except the one the player controls.
    void SetStance(EDummyStance NewStance);
    void SetStanceIdle() { SetStance(EDummyStance::Idle); }
    void SetStanceDefend() { SetStance(EDummyStance::Defend); }
    void SetStanceAttack() { SetStance(EDummyStance::Attack); }
    // The command group is the set of dummies that stance orders reach. Shift + 1-4 toggles a slot. It starts as everyone.
    bool IsInCommandGroup(int32 Slot) const { return (CommandMask & (1 << Slot)) != 0; }
    void ToggleCommandGroup(int32 Slot);
    // Sends the command group (minus the controlled dummy) to a point, spread in a small ring so they do not stack.
    // Returns how many dummies got the order.
    int32 OrderMoveTo(const FVector& Goal);
    // Traces from the camera through the crosshair to the floor and orders a move there. False if the aim hits no floor.
    bool OrderMoveToAim();
    void StartJump();
    void StopJump();
    void StartCrouch();
    void StopCrouch();

protected:
    virtual void SetupInputComponent() override;

private:
    UPROPERTY()
    TArray<TObjectPtr<ASandboxDummy>> Squad;
    int32 ActiveSlot = INDEX_NONE;
    int32 CommandMask = 0xF;
    void UpdateFollow();
    void RefreshPostures();
    void NumberKey(int32 Slot);
    void MoveOrderPressed();

    void MoveForward(float Value);
    void MoveRight(float Value);
    void LookYaw(float Value);
    void LookPitch(float Value);
    void SelectFirst();
    void SelectSecond();
    void SelectThird();
    void SelectFourth();
};
