#include "SandboxController.h"
#include "SandboxDummy.h"
#include "Components/InputComponent.h"
#include "Math/RotationMatrix.h"

void ASandboxController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAxis(TEXT("MoveForward"), this, &ASandboxController::MoveForward);
    InputComponent->BindAxis(TEXT("MoveRight"), this, &ASandboxController::MoveRight);
    InputComponent->BindAxis(TEXT("LookYaw"), this, &ASandboxController::LookYaw);
    InputComponent->BindAxis(TEXT("LookPitch"), this, &ASandboxController::LookPitch);
    InputComponent->BindAction(TEXT("Select1"), IE_Pressed, this, &ASandboxController::SelectFirst);
    InputComponent->BindAction(TEXT("Select2"), IE_Pressed, this, &ASandboxController::SelectSecond);
    InputComponent->BindAction(TEXT("Select3"), IE_Pressed, this, &ASandboxController::SelectThird);
    InputComponent->BindAction(TEXT("Select4"), IE_Pressed, this, &ASandboxController::SelectFourth);
    InputComponent->BindAction(TEXT("SelectNext"), IE_Pressed, this, &ASandboxController::SelectNext);
}

void ASandboxController::SetSquad(const TArray<ASandboxDummy*>& InSquad)
{
    Squad.Reset();
    for (ASandboxDummy* Dummy : InSquad) { Squad.Add(Dummy); }
    SelectSlot(0);
}

void ASandboxController::SelectSlot(int32 Slot)
{
    if (!Squad.IsValidIndex(Slot) || !IsValid(Squad[Slot]) || Slot == ActiveSlot) { return; }
    const FRotator ViewRotation = GetControlRotation();
    Possess(Squad[Slot]);
    ActiveSlot = Slot;
    SetControlRotation(ViewRotation);
}

void ASandboxController::MoveForward(float Value)
{
    if (APawn* Pawn = GetPawn())
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value);
    }
}

void ASandboxController::MoveRight(float Value)
{
    if (APawn* Pawn = GetPawn())
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value);
    }
}

void ASandboxController::LookYaw(float Value) { AddYawInput(Value); }
void ASandboxController::LookPitch(float Value) { AddPitchInput(Value); }
void ASandboxController::SelectFirst() { SelectSlot(0); }
void ASandboxController::SelectSecond() { SelectSlot(1); }
void ASandboxController::SelectThird() { SelectSlot(2); }
void ASandboxController::SelectFourth() { SelectSlot(3); }
void ASandboxController::SelectNext() { if (Squad.Num() > 0) { SelectSlot((ActiveSlot + 1) % Squad.Num()); } }
