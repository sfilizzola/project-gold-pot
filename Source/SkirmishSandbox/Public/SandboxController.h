#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "SandboxDummy.h"
#include "SkirmishTeam.h"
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
    // The command group is the set of dummies that stance orders reach. Shift + 1-9 toggles a slot. It starts as everyone.
    bool IsInCommandGroup(int32 Slot) const { return Slot >= 0 && Slot < 32 && (CommandMask & (1u << Slot)) != 0; }
    void ToggleCommandGroup(int32 Slot);
    // Sends the command group (minus the controlled dummy) to a point, spread in a small ring so they do not stack.
    // Returns how many dummies got the order.
    int32 OrderMoveTo(const FVector& Goal);
    // Traces from the camera through the crosshair to the floor and orders a move there. False if the aim hits no floor.
    bool OrderMoveToAim();
    // Team builder: before a match the player picks a team within the points budget, then starts the match.
    // The squad is empty and nobody is possessed while the builder is open.
    bool IsInTeamBuilder() const { return bInBuilder; }
    const FSkirmishTeam& GetTeam() const { return Team; }
    void SetTeam(const FSkirmishTeam& InTeam) { Team = InTeam; }
    void EnterTeamBuilder();
    bool BuilderAdd(ESkirmishSelectionType Type);
    bool BuilderRemove(ESkirmishSelectionType Type);
    // Starts the match with the current team. False if the builder is closed or the team is empty or invalid.
    bool BuilderStart();
    // Back from a match to the builder (keeps the team so it can be edited). Does nothing in the builder.
    void ReturnToTeamBuilder();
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
    uint32 CommandMask = ~0u;
    FSkirmishTeam Team;
    bool bInBuilder = false;
    void BuilderClick();
    void BuilderStartPressed() { BuilderStart(); }
    void BuilderRemoveLast();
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
    void SelectFifth();
    void SelectSixth();
    void SelectSeventh();
    void SelectEighth();
    void SelectNinth();
};
