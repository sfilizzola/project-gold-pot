#include "SandboxController.h"
#include "SandboxDummy.h"
#include "GeneratedMap.h"
#include "MapPath.h"
#include "SandboxGameMode.h"
#include "SandboxHUD.h"
#include "SkirmishTeamSettings.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Math/RotationMatrix.h"
#include "SkirmishFormation.h"

void ASandboxController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAxis(TEXT("MoveForward"), this, &ASandboxController::MoveForward);
    InputComponent->BindAxis(TEXT("MoveRight"), this, &ASandboxController::MoveRight);
    InputComponent->BindAxis(TEXT("LookYaw"), this, &ASandboxController::LookYaw);
    InputComponent->BindAxis(TEXT("LookPitch"), this, &ASandboxController::LookPitch);
    InputComponent->BindAxis(TEXT("LookYawRate"), this, &ASandboxController::LookYawRate);
    InputComponent->BindAxis(TEXT("LookPitchRate"), this, &ASandboxController::LookPitchRate);
    InputComponent->BindAction(TEXT("Select1"), IE_Pressed, this, &ASandboxController::SelectFirst);
    InputComponent->BindAction(TEXT("Select2"), IE_Pressed, this, &ASandboxController::SelectSecond);
    InputComponent->BindAction(TEXT("Select3"), IE_Pressed, this, &ASandboxController::SelectThird);
    InputComponent->BindAction(TEXT("Select4"), IE_Pressed, this, &ASandboxController::SelectFourth);
    InputComponent->BindAction(TEXT("SelectNext"), IE_Pressed, this, &ASandboxController::SelectNext);
    InputComponent->BindAction(TEXT("SelectPrevious"), IE_Pressed, this, &ASandboxController::SelectPrevious);
    InputComponent->BindAction(TEXT("StanceIdle"), IE_Pressed, this, &ASandboxController::SetStanceIdle);
    InputComponent->BindAction(TEXT("StanceDefend"), IE_Pressed, this, &ASandboxController::SetStanceDefend);
    InputComponent->BindAction(TEXT("StanceAttack"), IE_Pressed, this, &ASandboxController::SetStanceAttack);
    InputComponent->BindAction(TEXT("MoveOrder"), IE_Pressed, this, &ASandboxController::MoveOrderPressed);
    InputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ASandboxController::StartJump);
    InputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ASandboxController::StopJump);
    InputComponent->BindAction(TEXT("Crouch"), IE_Pressed, this, &ASandboxController::StartCrouch);
    InputComponent->BindAction(TEXT("Crouch"), IE_Released, this, &ASandboxController::StopCrouch);
    InputComponent->BindAction(TEXT("ToggleFollow"), IE_Pressed, this, &ASandboxController::ToggleFollow);

    // Keys 5-9 select (or, with Shift, toggle) slots 5-9. Keys 1-4 come from the Select1-4 actions above.
    InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ASandboxController::SelectFifth);
    InputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ASandboxController::SelectSixth);
    InputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &ASandboxController::SelectSeventh);
    InputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &ASandboxController::SelectEighth);
    InputComponent->BindKey(EKeys::Nine, IE_Pressed, this, &ASandboxController::SelectNinth);
    // Team builder: click the buttons, or Enter starts the match and Backspace removes the last character.
    // B returns to the builder from a match.
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ASandboxController::BuilderClick);
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASandboxController::BuilderStartPressed);
    InputComponent->BindKey(EKeys::BackSpace, IE_Pressed, this, &ASandboxController::BuilderRemoveLast);
    InputComponent->BindKey(EKeys::B, IE_Pressed, this, &ASandboxController::ReturnToTeamBuilder);
    // Gamepad Menu (Start): starts the match from the builder, returns to the builder from a match. One handler, so a single press never does both.
    InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &ASandboxController::GamepadMenuPressed);

    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxLogInput")) && PlayerInput)
    {
        for (const TCHAR* Name : { TEXT("SelectNext"), TEXT("SelectPrevious"), TEXT("Jump") })
        {
            FString Keys;
            for (const FInputActionKeyMapping& M : PlayerInput->GetKeysForAction(Name)) { Keys += M.Key.ToString() + TEXT(" "); }
            UE_LOG(LogTemp, Display, TEXT("SANDBOX_INPUT action %s keys: %s"), Name, *Keys);
        }
        for (const TCHAR* Name : { TEXT("MoveForward"), TEXT("MoveRight"), TEXT("LookYawRate"), TEXT("LookPitchRate") })
        {
            FString Keys;
            for (const FInputAxisKeyMapping& M : PlayerInput->AxisMappings) { if (M.AxisName == Name) { Keys += M.Key.ToString() + TEXT(" "); } }
            UE_LOG(LogTemp, Display, TEXT("SANDBOX_INPUT axis %s keys: %s"), Name, *Keys);
        }
    }
}

bool ASandboxController::InputKey(const FInputKeyEventArgs& Params)
{
    static const bool bLogInput = FParse::Param(FCommandLine::Get(), TEXT("SandboxLogInput"));
    if (bLogInput && Params.Key.IsGamepadKey())
    {
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_INPUT key %s event %d amount %.2f"), *Params.Key.ToString(), static_cast<int32>(Params.Event), Params.AmountDepressed);
    }
    return Super::InputKey(Params);
}

void ASandboxController::SetSquad(const TArray<ASandboxDummy*>& InSquad)
{
    Squad.Reset();
    GroupIds.Reset();
    for (ASandboxDummy* Dummy : InSquad)
    {
        Squad.Add(Dummy);
        if (IsValid(Dummy)) { GroupIds.AddUnique(Dummy->GetGroupId()); }
    }
    GroupMaxHitPoints.Init(0, GroupIds.Num());
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy)) { GroupMaxHitPoints[GroupIndexOf(Dummy)] += Dummy->GetStats().HitPoints; }
    }
    SelectSlot(0);
}

int32 ASandboxController::GroupIndexOf(const ASandboxDummy* Dummy) const
{
    return IsValid(Dummy) ? GroupIds.Find(Dummy->GetGroupId()) : INDEX_NONE;
}

int32 ASandboxController::GetActiveGroup() const
{
    return Squad.IsValidIndex(ActiveSlot) ? GroupIndexOf(Squad[ActiveSlot]) : INDEX_NONE;
}

bool ASandboxController::IsInActiveGroup(const ASandboxDummy* Dummy) const
{
    const int32 Active = GetActiveGroup();
    return Active != INDEX_NONE && GroupIndexOf(Dummy) == Active;
}

TArray<ASandboxDummy*> ASandboxController::GetGroupMembers(int32 Group) const
{
    TArray<ASandboxDummy*> Members;
    if (!GroupIds.IsValidIndex(Group)) { return Members; }
    for (ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy) && Dummy->GetGroupId() == GroupIds[Group]) { Members.Add(Dummy); }
    }
    return Members;
}

ASandboxDummy* ASandboxController::GetGroupAnchor(int32 Group) const
{
    const TArray<ASandboxDummy*> Members = GetGroupMembers(Group);
    return Members.Num() > 0 ? Members[0] : nullptr;
}

void ASandboxController::SelectSlot(int32 Slot)
{
    if (Squad.IsValidIndex(Slot)) { SelectGroup(GroupIndexOf(Squad[Slot])); }
}

void ASandboxController::SelectGroup(int32 Group)
{
    CommandMask = 0;   // choosing who you control starts a fresh command selection
    ASandboxDummy* Anchor = GetGroupAnchor(Group);
    const int32 Slot = Anchor ? Squad.Find(Anchor) : INDEX_NONE;
    if (Slot == INDEX_NONE || Slot == ActiveSlot) { return; }
    PossessSlot(Slot);
}

void ASandboxController::PossessSlot(int32 Slot)
{
    const FRotator ViewRotation = GetControlRotation();
    // Do not leave the previous dummy stuck crouching or jumping when the key is still down.
    StopCrouch();
    StopJump();
    Possess(Squad[Slot]);
    ActiveSlot = Slot;
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_SELECT now controlling slot %d (group %d)"), Slot, GetActiveGroup());
    SetControlRotation(ViewRotation);
    // The group the player takes over stops walking to a move order: it moves with the player now. Its stance is kept.
    for (ASandboxDummy* Member : GetGroupMembers(GetActiveGroup())) { Member->ClearMoveOrder(); }
    UpdateFollow();
    RefreshPostures();
}

void ASandboxController::PlayerTick(float DeltaTime)
{
    Super::PlayerTick(DeltaTime);
    // Keep formations and group speed caps current (members can be lost at any time).
    if (!bInBuilder && Squad.Num() > 0) { UpdateFollow(); }
    UpdateGroupCamera(DeltaTime);
}

void ASandboxController::UpdateGroupCamera(float DeltaTime)
{
    if (bInBuilder) { return; }
    ASandboxDummy* Anchor = Cast<ASandboxDummy>(GetPawn());
    if (!Anchor) { return; }
    const TArray<ASandboxDummy*> Members = GetGroupMembers(GetActiveGroup());
    FVector Centre = FVector::ZeroVector;
    for (const ASandboxDummy* Member : Members) { Centre += Member->GetActorLocation(); }
    Centre = Members.Num() > 0 ? Centre / Members.Num() : Anchor->GetActorLocation();
    float Radius = 0.f;
    for (const ASandboxDummy* Member : Members)
    {
        Radius = FMath::Max(Radius, FVector::Dist2D(Member->GetActorLocation(), Centre));
    }

    const float Scale = Anchor->GetBodyScale();
    // Single characters: close over-the-shoulder. Groups: further back, widening with the formation.
    const float Target = Members.Num() <= 1 ? 300.f * Scale : 440.f * Scale + Radius * 1.6f;
    CameraArm = CameraArm <= 0.f ? Target : FMath::FInterpTo(CameraArm, Target, DeltaTime, 3.f);
    FVector Focus = Members.Num() <= 1 ? FVector::ZeroVector : Centre - Anchor->GetActorLocation();
    Focus.Z = 0.f;
    Anchor->SetCameraFraming(CameraArm, Focus);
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

// AddYawInput/AddPitchInput multiply by the legacy input scale (2.5), so divide it out to get a clean degrees-per-second rate.
void ASandboxController::LookYawRate(float Value)
{
    constexpr float DegreesPerSecond = 140.f, LegacyInputScale = 2.5f;
    if (Value != 0.f && GetWorld()) { AddYawInput(Value * DegreesPerSecond * GetWorld()->GetDeltaSeconds() / LegacyInputScale); }
}
void ASandboxController::LookPitchRate(float Value)
{
    constexpr float DegreesPerSecond = 100.f, LegacyInputScale = 2.5f;
    if (Value != 0.f && GetWorld()) { AddPitchInput(Value * DegreesPerSecond * GetWorld()->GetDeltaSeconds() / LegacyInputScale); }
}
void ASandboxController::SelectFirst() { NumberKey(0); }
void ASandboxController::SelectSecond() { NumberKey(1); }
void ASandboxController::SelectThird() { NumberKey(2); }
void ASandboxController::SelectFourth() { NumberKey(3); }
void ASandboxController::SelectFifth() { NumberKey(4); }
void ASandboxController::SelectSixth() { NumberKey(5); }
void ASandboxController::SelectSeventh() { NumberKey(6); }
void ASandboxController::SelectEighth() { NumberKey(7); }
void ASandboxController::SelectNinth() { NumberKey(8); }

// Plain number keys switch groups. With Shift held they edit the command group instead.
// In the team builder keys 1-4 add a Small Group, Medium Group, Large Unit, Commander (Shift removes one).
void ASandboxController::NumberKey(int32 Slot)
{
    if (bInBuilder)
    {
        if (Slot < SkirmishSelectionTypeCount)
        {
            const ESkirmishSelectionType Type = static_cast<ESkirmishSelectionType>(Slot);
            if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) { BuilderRemove(Type); }
            else { BuilderAdd(Type); }
        }
        return;
    }
    if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) { ToggleCommandGroup(Slot); }
    else { SelectGroup(Slot); }
}

void ASandboxController::ToggleCommandGroup(int32 Group)
{
    // The group the player controls is never in the selection: it moves with the player.
    if (Group >= 0 && Group < 32 && GroupIds.IsValidIndex(Group) && Group != GetActiveGroup()) { CommandMask ^= (1u << Group); }
}
void ASandboxController::SelectAllForCommand()
{
    CommandMask = 0;
    for (int32 Group = 0; Group < GroupIds.Num() && Group < 32; ++Group) { ToggleCommandGroup(Group); }
}
void ASandboxController::SelectNext() { if (GroupIds.Num() > 0) { SelectGroup((GetActiveGroup() + 1) % GroupIds.Num()); } }
void ASandboxController::SelectPrevious()
{
    const int32 Count = GroupIds.Num();
    if (Count > 0) { SelectGroup((GetActiveGroup() - 1 + Count) % Count); }
}

// Who an order reaches: the Shift-selected groups, or just the group you control when none are selected.
bool ASandboxController::IsCommandTarget(int32 Group) const
{
    if (Group < 0) { return false; }
    return CommandMask == 0 ? Group == GetActiveGroup() : IsInCommandGroup(Group);
}

void ASandboxController::SetStance(EDummyStance NewStance)
{
    for (ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy) && IsCommandTarget(GroupIndexOf(Dummy)))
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
        if (IsValid(Dummy) && !IsInActiveGroup(Dummy) && Dummy->GetStance() == EDummyStance::Follow) { return true; }
    }
    return false;
}

void ASandboxController::ToggleFollow()
{
    bool bAllFollow = true;
    bool bAny = false;
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (!IsValid(Dummy) || IsInActiveGroup(Dummy) || !IsInCommandGroup(GroupIndexOf(Dummy))) { continue; }
        bAny = true;
        bAllFollow &= Dummy->GetStance() == EDummyStance::Follow;
    }
    if (!bAny) { return; }   // following needs other groups selected: the group you control is the one they follow
    SetStance(bAny && bAllFollow ? EDummyStance::Idle : EDummyStance::Follow);
}

// Every group's members hold formation around their anchor (the player's for the active group). Groups with
// the Follow stance walk behind the active anchor; other groups stay where their orders leave them.
void ASandboxController::UpdateFollow()
{
    ASandboxDummy* Leader = Squad.IsValidIndex(ActiveSlot) ? Squad[ActiveSlot].Get() : nullptr;
    const int32 ActiveGroup = GetActiveGroup();
    int32 Rank = 0;
    for (int32 Group = 0; Group < GroupIds.Num(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        ASandboxDummy* Anchor = Members[0];
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), 240.f * Anchor->GetBodyScale());
        // One pace for the whole group: whoever is slowest right now, ground included, sets it.
        float Slowest = TNumericLimits<float>::Max();
        for (const ASandboxDummy* Member : Members) { Slowest = FMath::Min(Slowest, Member->GetStats().SpeedCmPerSecond * Member->GetTerrainFactor()); }
        for (ASandboxDummy* Member : Members) { Member->SetGroupSpeedCap(Slowest); }
        for (int32 i = 1; i < Members.Num(); ++i) { Members[i]->SetFollowTarget(Anchor, Offsets[i]); }

        if (Group != ActiveGroup && Leader && Anchor->GetStance() == EDummyStance::Follow)
        {
            // Following groups line up behind the leader, alternating left and right; bigger groups keep further back.
            const float Room = 1.f + 0.4f * (Members.Num() - 1);
            const float Back = (-180.f - 180.f * (Rank / 2)) * Room;
            Anchor->SetFollowTarget(Leader, FVector2D(Back, (Rank % 2 == 0 ? -130.f : 130.f) * Room));
            ++Rank;
        }
        else
        {
            Anchor->SetFollowTarget(nullptr);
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
    // Orders go to a group's anchor; its members follow it in formation.
    TArray<ASandboxDummy*> Targets;
    int32 Largest = 1;
    for (int32 Group = 0; Group < GroupIds.Num(); ++Group)
    {
        ASandboxDummy* Anchor = GetGroupAnchor(Group);
        if (!Anchor || Group == GetActiveGroup() || !IsInCommandGroup(Group)) { continue; }
        Targets.Add(Anchor);
        Largest = FMath::Max(Largest, GetGroupMembers(Group).Num());
    }
    // One group goes to the point itself; more spread evenly on a ring around it, wider for bigger groups.
    const float Radius = 120.f + 100.f * (Largest - 1);
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    TArray<FVector> Taken;   // X, Y and the radius standing there
    for (int32 Index = 0; Index < Targets.Num(); ++Index)
    {
        FVector Spot = Goal;
        if (Targets.Num() > 1)
        {
            const float Angle = 2.f * PI * Index / Targets.Num();
            Spot += FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius;
        }
        if (Map)
        {
            // Nobody is sent onto a blocker or off the map, and no two to the same place.
            const float Radius2D = Targets[Index]->GetCapsuleComponent()->GetScaledCapsuleRadius();
            TArray<FVector> Keep;
            for (const FVector& Other : Taken) { Keep.Emplace(Other.X, Other.Y, Other.Z + Radius2D + 20.f); }
            const FVector2D Open = Map->GetPathfinder().OpenSpot(FVector2D(Spot.X, Spot.Y), Targets[Index]->PathClearance(), Keep);
            Spot.X = Open.X;
            Spot.Y = Open.Y;
            Taken.Emplace(Open.X, Open.Y, Radius2D);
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
    // Walls and ceilings are not valid destinations, except on a generated map, where the order goes to the ground beside them.
    if (Hit.ImpactNormal.Z < 0.7f && !Cast<AGeneratedMap>(Hit.GetActor())) { return false; }
    return OrderMoveTo(Hit.ImpactPoint) > 0;
}

void ASandboxController::MoveOrderPressed() { OrderMoveToAim(); }

void ASandboxController::EnterTeamBuilder()
{
    bInBuilder = true;
    if (ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr)
    {
        Mode->ClearDummies();
        Mode->EnsureBackdrop();
        Mode->FocusBuilderCamera(this);
    }
    Squad.Reset();
    GroupIds.Reset();
    ActiveSlot = INDEX_NONE;
    CommandMask = 0;
    UnPossess();
    SetIgnoreLookInput(true);
    bShowMouseCursor = true;
    FInputModeGameAndUI Mode;
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    SetInputMode(Mode);
}

bool ASandboxController::BuilderAdd(ESkirmishSelectionType Type)
{
    return bInBuilder && Team.TryAdd(USkirmishTeamSettings::GetRules(), Type);
}

bool ASandboxController::BuilderRemove(ESkirmishSelectionType Type)
{
    return bInBuilder && Team.Remove(Type);
}

void ASandboxController::BuilderRemoveLast()
{
    if (bInBuilder && Team.Num() > 0) { Team.Remove(Team.Selections.Last()); }
}

bool ASandboxController::BuilderStart()
{
    if (!bInBuilder || Team.Num() == 0 || !Team.Validate(USkirmishTeamSettings::GetRules())) { return false; }
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (!Mode) { return false; }
    bInBuilder = false;
    SetIgnoreLookInput(false);
    bShowMouseCursor = false;
    SetInputMode(FInputModeGameOnly());
    Mode->SpawnTeam(this, Team);
    return true;
}

void ASandboxController::ReturnToTeamBuilder()
{
    if (!bInBuilder) { EnterTeamBuilder(); }
}

void ASandboxController::GamepadMenuPressed()
{
    if (bInBuilder) { BuilderStartPressed(); }
    else { EnterTeamBuilder(); }
}

void ASandboxController::BuilderClick()
{
    if (!bInBuilder) { return; }
    float X = 0.f, Y = 0.f;
    if (!GetMousePosition(X, Y)) { return; }
    if (ASandboxHUD* Hud = Cast<ASandboxHUD>(GetHUD())) { Hud->HandleBuilderClick(*this, FVector2D(X, Y)); }
}
