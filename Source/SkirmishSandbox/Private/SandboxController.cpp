#include "SandboxController.h"
#include "SandboxDummy.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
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
    InputComponent->BindAction(TEXT("StanceIdle"), IE_Pressed, this, &ASandboxController::SetStanceIdle);
    InputComponent->BindAction(TEXT("StanceDefend"), IE_Pressed, this, &ASandboxController::SetStanceDefend);
    InputComponent->BindAction(TEXT("StanceAttack"), IE_Pressed, this, &ASandboxController::SetStanceAttack);
    InputComponent->BindAction(TEXT("MoveOrder"), IE_Pressed, this, &ASandboxController::MoveOrderPressed);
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
    RefreshPostures();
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
void ASandboxController::SelectFirst() { NumberKey(0); }
void ASandboxController::SelectSecond() { NumberKey(1); }
void ASandboxController::SelectThird() { NumberKey(2); }
void ASandboxController::SelectFourth() { NumberKey(3); }

// Plain number keys switch dummies. With Shift held they edit the command group instead.
void ASandboxController::NumberKey(int32 Slot)
{
    if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) { ToggleCommandGroup(Slot); }
    else { SelectSlot(Slot); }
}

void ASandboxController::ToggleCommandGroup(int32 Slot)
{
    if (Slot >= 0 && Slot < 4) { CommandMask ^= (1 << Slot); }
}
void ASandboxController::SelectNext() { if (Squad.Num() > 0) { SelectSlot((ActiveSlot + 1) % Squad.Num()); } }

void ASandboxController::SetStance(EDummyStance NewStance)
{
    for (ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy) && Dummy != GetPawn() && IsInCommandGroup(Dummy->GetSlot()))
        {
            Dummy->ClearMoveOrder();   // a new stance order cancels any walk in progress
            Dummy->SetStance(NewStance);
        }
    }
    UpdateFollow();
}

bool ASandboxController::IsFollowing() const
{
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy) && Dummy != GetPawn() && Dummy->GetStance() == EDummyStance::Follow) { return true; }
    }
    return false;
}

void ASandboxController::ToggleFollow()
{
    bool bAllFollow = true;
    bool bAny = false;
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (!IsValid(Dummy) || Dummy == GetPawn() || !IsInCommandGroup(Dummy->GetSlot())) { continue; }
        bAny = true;
        bAllFollow &= Dummy->GetStance() == EDummyStance::Follow;
    }
    SetStance(bAny && bAllFollow ? EDummyStance::Idle : EDummyStance::Follow);
}

// The active dummy leads. Dummies with the Follow stance hold formation spots behind it.
void ASandboxController::UpdateFollow()
{
    static const FVector2D Spots[] = { FVector2D(-180, -130), FVector2D(-180, 130), FVector2D(-360, 0) };
    ASandboxDummy* Leader = Squad.IsValidIndex(ActiveSlot) ? Squad[ActiveSlot].Get() : nullptr;
    int32 Rank = 0;
    for (ASandboxDummy* Dummy : Squad)
    {
        if (!IsValid(Dummy)) { continue; }
        if (Leader && Dummy != Leader && Dummy->GetStance() == EDummyStance::Follow)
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

void ASandboxController::RefreshPostures()
{
    for (ASandboxDummy* Dummy : Squad)
    {
        if (!IsValid(Dummy)) { continue; }
        if (Dummy == GetPawn()) { Dummy->UnCrouch(); }   // the player starts standing; Ctrl crouches again
        else { Dummy->RefreshPosture(); }
    }
}

void ASandboxController::StartJump() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->Jump(); } }
void ASandboxController::StopJump() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->StopJumping(); } }
void ASandboxController::StartCrouch() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->Crouch(); } }
void ASandboxController::StopCrouch() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->UnCrouch(); } }

int32 ASandboxController::OrderMoveTo(const FVector& Goal)
{
    TArray<ASandboxDummy*> Targets;
    for (ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy) && Dummy != GetPawn() && IsInCommandGroup(Dummy->GetSlot())) { Targets.Add(Dummy); }
    }
    // One dummy goes to the point itself; more spread evenly on a 120 cm ring around it.
    for (int32 Index = 0; Index < Targets.Num(); ++Index)
    {
        FVector Spot = Goal;
        if (Targets.Num() > 1)
        {
            const float Angle = 2.f * PI * Index / Targets.Num();
            Spot += FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * 120.f;
        }
        Targets[Index]->SetMoveOrder(Spot);
    }
    return Targets.Num();
}

bool ASandboxController::OrderMoveToAim()
{
    FVector Eye;
    FRotator Look;
    GetPlayerViewPoint(Eye, Look);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SandboxMoveOrder), false);
    for (const ASandboxDummy* Dummy : Squad) { Params.AddIgnoredActor(Dummy); }
    FHitResult Hit;
    if (!GetWorld() || !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Look.Vector() * 50000.f, ECC_Visibility, Params)) { return false; }
    if (Hit.ImpactNormal.Z < 0.7f) { return false; }   // walls and ceilings are not valid destinations
    return OrderMoveTo(Hit.ImpactPoint) > 0;
}

void ASandboxController::MoveOrderPressed() { OrderMoveToAim(); }
