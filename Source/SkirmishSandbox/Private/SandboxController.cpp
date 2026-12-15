#include "SandboxController.h"
#include "SandboxDummy.h"
#include "Components/InputComponent.h"
#include "GameFramework/Character.h"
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
    InputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ASandboxController::StartJump);
    InputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ASandboxController::StopJump);
    InputComponent->BindAction(TEXT("Crouch"), IE_Pressed, this, &ASandboxController::StartCrouch);
    InputComponent->BindAction(TEXT("Crouch"), IE_Released, this, &ASandboxController::StopCrouch);
    InputComponent->BindAction(TEXT("ToggleFollow"), IE_Pressed, this, &ASandboxController::ToggleFollow);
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
    // Do not leave the previous dummy stuck crouching or jumping when the key is still down.
    StopCrouch();
    StopJump();
    Possess(Squad[Slot]);
    ActiveSlot = Slot;
    SetControlRotation(ViewRotation);
    UpdateFollow();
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

void ASandboxController::ToggleFollow()
{
    bFollowing = !bFollowing;
    UpdateFollow();
}

// The active dummy leads. While following, the others hold formation spots behind it.
void ASandboxController::UpdateFollow()
{
    static const FVector2D Spots[] = { FVector2D(-180, -130), FVector2D(-180, 130), FVector2D(-360, 0) };
    ASandboxDummy* Leader = Squad.IsValidIndex(ActiveSlot) ? Squad[ActiveSlot].Get() : nullptr;
    int32 Rank = 0;
    for (ASandboxDummy* Dummy : Squad)
    {
        if (!IsValid(Dummy)) { continue; }
        if (bFollowing && Leader && Dummy != Leader)
        {
            Dummy->SetFollowTarget(Leader, Spots[Rank % UE_ARRAY_COUNT(Spots)]);
            ++Rank;
        }
        else
        {
            Dummy->SetFollowTarget(nullptr);
        }
    }
}

void ASandboxController::StartJump() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->Jump(); } }
void ASandboxController::StopJump() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->StopJumping(); } }
void ASandboxController::StartCrouch() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->Crouch(); } }
void ASandboxController::StopCrouch() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->UnCrouch(); } }
