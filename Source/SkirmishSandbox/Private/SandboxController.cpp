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
#include "SandboxCamera.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Widgets/SViewport.h"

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
    InputComponent->BindAction(TEXT("ZoomIn"), IE_Pressed, this, &ASandboxController::ZoomIn);
    InputComponent->BindAction(TEXT("ZoomOut"), IE_Pressed, this, &ASandboxController::ZoomOut);
    InputComponent->BindAction(TEXT("Recenter"), IE_Pressed, this, &ASandboxController::MiddlePressed);
    InputComponent->BindAction(TEXT("Recenter"), IE_Released, this, &ASandboxController::MiddleReleased);
    InputComponent->BindAction(TEXT("TacticalView"), IE_Pressed, this, &ASandboxController::TacticalPressed);
    InputComponent->BindAction(TEXT("TacticalView"), IE_Released, this, &ASandboxController::TacticalReleased);
    // Tab is bound here rather than mapped, so that Shift + Tab makes exactly one switch, backwards.
    InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ASandboxController::TabPressed);

    // Keys 5-9 select (or, with Shift, toggle) slots 5-9. Keys 1-4 come from the Select1-4 actions above.
    InputComponent->BindKey(EKeys::Five, IE_Pressed, this, &ASandboxController::SelectFifth);
    InputComponent->BindKey(EKeys::Six, IE_Pressed, this, &ASandboxController::SelectSixth);
    InputComponent->BindKey(EKeys::Seven, IE_Pressed, this, &ASandboxController::SelectSeventh);
    InputComponent->BindKey(EKeys::Eight, IE_Pressed, this, &ASandboxController::SelectEighth);
    InputComponent->BindKey(EKeys::Nine, IE_Pressed, this, &ASandboxController::SelectNinth);
    // Team builder: click the buttons, or Enter starts the match and Backspace removes the last character.
    // B returns to the builder from a match.
    // In a match: R all other groups, Esc cancel, right click order; the left button selects in tactical view.
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ASandboxController::SelectPressed);
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ASandboxController::SelectReleased);
    InputComponent->BindKey(EKeys::RightMouseButton, IE_Pressed, this, &ASandboxController::ContextPressed);
    InputComponent->BindKey(EKeys::RightMouseButton, IE_Released, this, &ASandboxController::ContextReleased);
    InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ASandboxController::SelectAllForCommand);
    InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASandboxController::CancelPressed);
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
    // Where a button went down or up: by the time the binding runs, the cursor may have moved on.
    if (Params.Key == EKeys::LeftMouseButton) { GetMousePosition(Params.Event == IE_Released ? LeftReleasedAt.X : LeftPressedAt.X, Params.Event == IE_Released ? LeftReleasedAt.Y : LeftPressedAt.Y); }
    if (Params.Key == EKeys::RightMouseButton && Params.Event == IE_Pressed) { GetMousePosition(RightPressedAt.X, RightPressedAt.Y); }
    // Read by the viewport right after this call, when it captures the mouse for the press.
    if (bTactical && Params.Key.IsMouseButton() && Params.Event == IE_Pressed)
    {
        const ULocalPlayer* Local = GetLocalPlayer();
        if (Local && Local->ViewportClient) { Local->ViewportClient->SetHideCursorDuringCapture(Params.Key == EKeys::MiddleMouseButton); }
    }
    NoteInput(Params.Key, Params.Event, Params.AmountDepressed);
    if (Params.Key.IsGamepadKey() && (Params.Event == IE_Pressed || Params.Event == IE_Released)
        && HandleGamepadKey(Params.Key, Params.Event == IE_Pressed)) { return true; }
    return Super::InputKey(Params);
}

void ASandboxController::SetSquad(const TArray<ASandboxDummy*>& InSquad)
{
    Squad.Reset();
    GroupIds.Reset();
    ActiveSlot = INDEX_NONE;   // a new squad is possessed afresh, whatever slot was controlled before
    for (ASandboxDummy* Dummy : InSquad)
    {
        Squad.Add(Dummy);
        if (IsValid(Dummy)) { GroupIds.AddUnique(Dummy->GetGroupId()); }
    }
    GroupMaxHitPoints.Init(0, GroupIds.Num());
    FollowLeaders.Init(INDEX_NONE, GroupIds.Num());
    CommandMask = 0;
    bSelecting = false;
    bOrdering = false;
    bHasPreview = false;
    bWheel = false;
    for (const ASandboxDummy* Dummy : Squad)
    {
        if (IsValid(Dummy)) { GroupMaxHitPoints[GroupIndexOf(Dummy)] += Dummy->GetStats().HitPoints; }
    }
    // Every match starts in a fresh action view.
    ActiveGroupNumber = INDEX_NONE;
    CameraZoom = 0.f;
    bHasCamera = false;
    bRecentering = false;
    bBlending = false;
    bSnapCamera = true;
    ResetViewMode();
    SettleMouse();
    SelectSlot(0);
    if (const ASandboxDummy* Anchor = Cast<ASandboxDummy>(GetPawn()))
    {
        const FSandboxCameraFraming Framing = SandboxCameraFraming(USandboxCameraSettings::GetRules(),
            GetGroupMembers(GetActiveGroup()).Num(), Anchor->GetBodyScale(), CameraZoom);
        SetControlRotation(FRotator(-Framing.PitchDeg, GetControlRotation().Yaw, 0.f));
    }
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
    ASandboxDummy* Anchor = GetGroupAnchor(Group);
    const int32 Slot = Anchor ? Squad.Find(Anchor) : INDEX_NONE;
    if (Slot == INDEX_NONE || Slot == ActiveSlot) { return; }
    CommandMask = 0;   // only switching control starts a fresh selection
    bSelecting = false;
    bOrdering = false;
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
    ActiveGroupNumber = GetActiveGroup();
    bRecentering = false;
    if (const ASandboxDummy* Anchor = Squad[Slot]) { StartSwitchCamera(*Anchor); }
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_SELECT now controlling slot %d (group %d)"), Slot, GetActiveGroup());
    SetControlRotation(ViewRotation);
    // The group the player takes over stops walking to a move order: it moves with the player now. Its stance is kept.
    for (ASandboxDummy* Member : GetGroupMembers(GetActiveGroup()))
    {
        Member->ClearMoveOrder();
        Member->SetPriorityTarget(nullptr);
        Member->ClearFacing();
    }
    UpdateFollow();
    RefreshPostures();
}

void ASandboxController::PlayerTick(float DeltaTime)
{
    // Before input is processed: a capture this frame brings a jump of the cursor with it.
    const ULocalPlayer* Local = GetLocalPlayer();
    const FViewport* Viewport = Local && Local->ViewportClient ? Local->ViewportClient->Viewport : nullptr;
    // With a cursor every click captures and releases; only the capture that follows it brings a jump.
    TickMouseSettle(DeltaTime, !bTactical && (!Viewport || Viewport->HasMouseCapture()));
    Super::PlayerTick(DeltaTime);
    HandleLosses();
    // Keep formations and group speed caps current (members can be lost at any time).
    if (!bInBuilder && Squad.Num() > 0) { UpdateFollow(); }
    UpdateGroupCamera(DeltaTime);
    UpdateOrderPreview();
    CursorQuietSeconds = FMath::Max(0.f, CursorQuietSeconds - DeltaTime);
    FVector2D Cursor;
    if ((bTactical || bInBuilder) && CursorQuietSeconds <= 0.f && GetMousePosition(Cursor.X, Cursor.Y)) { NoteCursor(Cursor); }
    // No cursor during a drag, however the mouse came to be captured.
    // None for a controller either: it aims with the screen centre.
    if (!bInBuilder) { CurrentMouseCursor = bUsingGamepad || (bMiddleDown && bMiddleDragged) ? EMouseCursor::None : EMouseCursor::Default; }
}

void ASandboxController::SettleMouse()
{
    MouseSettleSeconds = USandboxCameraSettings::GetRules().MouseSettleSeconds;
    MouseSettleFrames = 2;   // a long first frame must not use up the whole wait
}

void ASandboxController::TickMouseSettle(float DeltaTime, bool bCaptured)
{
    if (bCaptured && !bMouseCaptured) { SettleMouse(); }
    else
    {
        MouseSettleSeconds = FMath::Max(0.f, MouseSettleSeconds - DeltaTime);
        MouseSettleFrames = FMath::Max(0, MouseSettleFrames - 1);
    }
    bMouseCaptured = bCaptured;
}

void ASandboxController::UpdateGroupCamera(float DeltaTime)
{
    if (bInBuilder) { return; }
    ASandboxDummy* Anchor = Cast<ASandboxDummy>(GetPawn());
    UWorld* World = GetWorld();
    if (!Anchor || !World) { return; }
    const FSandboxCameraRules& Rules = USandboxCameraSettings::GetRules();
    const TArray<ASandboxDummy*> Members = GetGroupMembers(GetActiveGroup());
    TArray<FVector> Locations;
    for (const ASandboxDummy* Member : Members) { Locations.Add(Member->GetActorLocation()); }
    const FSandboxCameraFraming Framing = SandboxCameraFraming(Rules, Members.Num(), Anchor->GetBodyScale(), CameraZoom);
    const FVector Focus = SandboxCameraFocus(Rules, Locations, Anchor->GetBodyScale());

    if (bRecentering)
    {
        RecenterElapsed += DeltaTime;
        const float Alpha = FMath::Clamp(RecenterElapsed / FMath::Max(Rules.RecenterSeconds, KINDA_SMALL_NUMBER), 0.f, 1.f);
        const float Eased = FMath::SmoothStep(0.f, 1.f, Alpha);
        const FRotator Behind(bTactical ? -Rules.Tactical.PitchDeg : -Framing.PitchDeg, RecenterYaw, 0.f);
        SetControlRotation(FMath::Lerp(RecenterFrom, Behind, Eased));
        // Its own value, not the camera's: half way up the camera is between the two views.
        if (bTactical) { TacticalPitch = FMath::Lerp(RecenterFromTactical, -Rules.Tactical.PitchDeg, Eased); }
        else if (bViewOwnsPitch) { ActionPitch = FMath::Lerp(RecenterFromAction, -Framing.PitchDeg, Eased); }
        bRecentering = Alpha < 1.f;
    }

    const float Step = DeltaTime / FMath::Max(Rules.TacticalSeconds, KINDA_SMALL_NUMBER);
    ViewBlend = FMath::Clamp(ViewBlend + (bTactical ? Step : -Step), 0.f, 1.f);
    const float Raised = FMath::SmoothStep(0.f, 1.f, ViewBlend);
    if (bViewOwnsPitch)
    {
        FRotator View = GetControlRotation();
        View.Pitch = FMath::Lerp(ActionPitch, TacticalPitch, Raised);
        SetControlRotation(View);
        bViewOwnsPitch = bTactical || ViewBlend > 0.f || bRecentering;   // handed back once down and still
    }
    const float TacticalTarget = SandboxTacticalDistance(Rules, TacticalZoom);
    ShownTactical = bSnapCamera ? TacticalTarget : FMath::FInterpTo(ShownTactical, TacticalTarget, DeltaTime, Rules.FramingSpeed);

    const bool bSnap = bSnapCamera;
    bSnapCamera = false;
    if (bSnap)
    {
        ShownDistance = Framing.Distance;
        ShownSocket = Framing.SocketOffset;
        ShownFocus = Focus;
        ShownReach = 1.f;
    }
    else
    {
        ShownDistance = FMath::FInterpTo(ShownDistance, Framing.Distance, DeltaTime, Rules.FramingSpeed);
        ShownSocket = FMath::VInterpTo(ShownSocket, Framing.SocketOffset, DeltaTime, Rules.FramingSpeed);
        ShownFocus = FMath::VInterpTo(ShownFocus, Focus, DeltaTime, Rules.FramingSpeed);
    }

    float Blend = 1.f;
    if (bBlending)
    {
        BlendElapsed += DeltaTime;
        const float Alpha = FMath::Clamp(BlendElapsed / FMath::Max(Rules.SwitchBlendSeconds, KINDA_SMALL_NUMBER), 0.f, 1.f);
        Blend = FMath::SmoothStep(0.f, 1.f, Alpha);
        bBlending = Alpha < 1.f;
    }
    const FVector Pivot = Anchor->GetCameraPivot();
    // Tactical view is centred and higher; the focus is the same in both.
    const float Distance = FMath::Lerp(FromDistance, FMath::Lerp(ShownDistance, ShownTactical, Raised), Blend);
    const FVector Socket = FMath::Lerp(FromSocket, FMath::Lerp(ShownSocket, FVector::ZeroVector, Raised), Blend);
    FVector Offset = FMath::Lerp(FromPivot - Pivot, ShownFocus, Blend);

    // Walls, trees and terrain come before the preferred framing. Characters do not block the camera channel.
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(SandboxCamera), false, Anchor);
    const FCollisionShape Probe = FCollisionShape::MakeSphere(12.f);
    FHitResult Hit;
    // The focus itself stays on this side of anything between it and the anchor.
    if (World->SweepSingleByChannel(Hit, Pivot, Pivot + Offset, FQuat::Identity, ECC_Camera, Probe, Params))
    {
        // Short of the contact: a camera sweep that starts touching would pull the camera all the way in.
        Offset = Offset.GetSafeNormal() * FMath::Max(0.f, Hit.Distance - 2.f);
    }
    const FRotator View = GetControlRotation();
    const FVector Origin = Pivot + Offset;
    const FVector Eye = Origin - View.Vector() * Distance + FRotationMatrix(View).TransformVector(Socket);
    const float Allowed = World->SweepSingleByChannel(Hit, Origin, Eye, FQuat::Identity, ECC_Camera, Probe, Params) ? Hit.Time : 1.f;
    // In at once, out smoothly.
    ShownReach = Allowed < ShownReach ? Allowed : FMath::FInterpTo(ShownReach, Allowed, DeltaTime, Rules.RestoreSpeed);

    // The arm's own lag would fight the switch transition, and would drag a cut across the map.
    Anchor->SetCameraFraming(Distance * ShownReach, Offset, Socket * ShownReach, !bSnap && !bBlending, Rules.FieldOfViewDeg);
    bHasCamera = true;
    LastPivot = Origin;
    LastDistance = Distance;
    LastSocket = Socket;
}

// Near and unobstructed, the camera travels to the new group; otherwise it cuts, so that no terrain flies past.
void ASandboxController::StartSwitchCamera(const ASandboxDummy& Anchor)
{
    bSnapCamera = true;
    bBlending = false;
    if (!bHasCamera || !GetWorld()) { return; }
    const FSandboxCameraRules& Rules = USandboxCameraSettings::GetRules();
    const FVector To = Anchor.GetCameraPivot();
    FHitResult Hit;
    const bool bNear = FVector::Dist(LastPivot, To) <= Rules.NearSwitchCm
        && !GetWorld()->LineTraceSingleByChannel(Hit, LastPivot, To, ECC_Camera, FCollisionQueryParams(SCENE_QUERY_STAT(SandboxSwitch), false));
    if (bNear)
    {
        bBlending = true;
        BlendElapsed = 0.f;
        FromPivot = LastPivot;
        FromDistance = LastDistance;
        FromSocket = LastSocket;
        return;
    }
    ++CameraCuts;
    if (PlayerCameraManager) { PlayerCameraManager->StartCameraFade(0.7f, 0.f, Rules.CutFadeSeconds, FLinearColor::Black); }
}

bool ASandboxController::IsCameraBlending() const { return bBlending; }

void ASandboxController::ZoomCamera(int32 Steps)
{
    float& Zoom = bTactical ? TacticalZoom : CameraZoom;
    Zoom = FMath::Clamp(Zoom + Steps * USandboxCameraSettings::GetRules().ZoomStep, -1.f, 1.f);
}

void ASandboxController::TacticalPressed()
{
    if (bTactical && USandboxCameraSettings::GetRules().bTacticalViewToggle) { ExitTacticalView(); }
    else { EnterTacticalView(); }
}

void ASandboxController::TacticalReleased()
{
    if (!USandboxCameraSettings::GetRules().bTacticalViewToggle) { ExitTacticalView(); }
}

void ASandboxController::EnterTacticalView()
{
    if (bTactical || bInBuilder || !Cast<ASandboxDummy>(GetPawn())) { return; }
    // Turning back half way down keeps the pitch from before the first entry.
    if (!bViewOwnsPitch) { ActionPitch = FRotator::NormalizeAxis(GetControlRotation().Pitch); }
    bTactical = true;
    bViewOwnsPitch = true;
    bRecentering = false;
    bMiddleDown = false;
    bSelecting = false;
    bOrdering = false;
    PadAimHeight = PadAimStart;
    SetCursorMode(true);
}

void ASandboxController::ExitTacticalView()
{
    if (!bTactical) { return; }
    bTactical = false;
    bRecentering = false;
    bMiddleDown = false;   // a drag in progress is discarded
    bSelecting = false;
    bOrdering = false;
    SetCursorMode(false);
}

void ASandboxController::ResetViewMode()
{
    ExitTacticalView();
    ViewBlend = 0.f;
    bViewOwnsPitch = false;
    bMiddleDown = false;
    TacticalZoom = 0.f;
    TacticalPitch = -USandboxCameraSettings::GetRules().Tactical.PitchDeg;
}

void ASandboxController::SetCursorMode(bool bCursor)
{
    bShowMouseCursor = bCursor;
    if (!bCursor)
    {
        SetInputMode(FInputModeGameOnly());
        return;
    }
    // Game input stays live (WASD and the order keys); the cursor hides only while a button drags.
    // The cursor stays visible while the left button drags a box; InputKey hides it for a middle drag.
    FInputModeGameAndUI Mode;
    Mode.SetHideCursorDuringCapture(false);
    SetInputMode(Mode);
    ForgetCursor();
    int32 Width = 0, Height = 0;
    GetViewportSize(Width, Height);
    if (Width > 0 && Height > 0 && !bUsingGamepad) { SetMouseLocation(Width / 2, Height / 2); }
}

void ASandboxController::MiddlePressed()
{
    if (!bTactical)
    {
        RecenterCamera();
        return;
    }
    bMiddleDown = true;
    bMiddleDragged = false;
    MiddleTravel = 0.f;
    MouseSettleFrames = FMath::Max(MouseSettleFrames, 1);   // the capture's first delta is not a drag
    // A second press within the double-click time arrives without the viewport capturing, and uncaptured movement
    // gives no deltas. Only while the button is still down, or nothing would release the capture.
    ULocalPlayer* Local = GetLocalPlayer();
    const TSharedPtr<SViewport> Widget = Local && Local->ViewportClient ? Local->ViewportClient->GetGameViewportWidget() : nullptr;
    if (Widget && !Widget->HasMouseCapture() && IsInputKeyDown(EKeys::MiddleMouseButton))
    {
        Local->GetSlateOperations().CaptureMouse(Widget.ToSharedRef());
    }
}

void ASandboxController::MiddleReleased()
{
    if (!bMiddleDown) { return; }
    bMiddleDown = false;
    if (!bMiddleDragged) { RecenterCamera(); }
}

void ASandboxController::FlushPressedKeys()
{
    bMiddleDown = false;   // before the simulated releases arrive
    bSelecting = false;
    bOrdering = false;
    Super::FlushPressedKeys();
}

bool ASandboxController::OrbitTravel(float Value)
{
    if (!bMiddleDown) { return false; }   // the mouse is moving the cursor
    MiddleTravel += FMath::Abs(Value);
    bMiddleDragged |= MiddleTravel > USandboxCameraSettings::GetRules().OrbitDragThreshold;
    return bMiddleDragged;
}

void ASandboxController::RecenterCamera()
{
    if (bInBuilder || !Cast<ASandboxDummy>(GetPawn())) { return; }
    bRecentering = true;
    RecenterElapsed = 0.f;
    RecenterFrom = GetControlRotation();
    RecenterFromTactical = TacticalPitch;
    RecenterFromAction = ActionPitch;
    RecenterYaw = GetPawn()->GetActorRotation().Yaw;   // once: moving turns the body with the view
}

void ASandboxController::HandleLosses()
{
    if (bInBuilder || ActiveGroupNumber == INDEX_NONE) { return; }
    for (int32 Group = 0; Group < GroupIds.Num() && Group < 32; ++Group)
    {
        if (!GetGroupAnchor(Group)) { CommandMask &= ~(1u << Group); }
    }
    if (Squad.IsValidIndex(ActiveSlot) && IsValid(Squad[ActiveSlot])) { return; }

    // The group itself if anyone is left in it, else the next living slot.
    const int32 Next = FindLivingGroup(ActiveGroupNumber - 1, 1);
    if (Next != INDEX_NONE)
    {
        if (Next != ActiveGroupNumber) { CommandMask = 0; }   // control switched
        PossessSlot(Squad.Find(GetGroupAnchor(Next)));
        return;
    }
    CommandMask = 0;
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    ResetViewMode();
    UnPossess();
    HoldView();
}

void ASandboxController::HoldView()
{
    UWorld* World = GetWorld();
    if (!World || !PlayerCameraManager) { return; }
    if (!HoldCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        HoldCamera = World->SpawnActor<ACameraActor>(Params);
        if (HoldCamera) { HoldCamera->GetCameraComponent()->SetConstraintAspectRatio(false); }
    }
    if (!HoldCamera) { return; }
    HoldCamera->SetActorLocationAndRotation(PlayerCameraManager->GetCameraLocation(), PlayerCameraManager->GetCameraRotation());
    SetViewTarget(HoldCamera);
}

void ASandboxController::MoveForward(float Value)
{
    APawn* Pawn = bWheel ? nullptr : GetPawn();
    if (Pawn)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value);
    }
}

void ASandboxController::MoveRight(float Value)
{
    APawn* Pawn = bWheel ? nullptr : GetPawn();
    if (Pawn)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value);
    }
}

void ASandboxController::LookYaw(float Value)
{
    if (Value == 0.f || IsMouseSettling() || (bTactical && !OrbitTravel(Value))) { return; }
    bRecentering = false;
    AddYawInput(Value);
}
void ASandboxController::LookPitch(float Value)
{
    if (Value == 0.f || IsMouseSettling() || (bTactical && !OrbitTravel(Value))) { return; }
    bRecentering = false;
    if (bTactical)
    {
        // The same degrees per mouse unit as looking, held between the tactical limits.
        const FSandboxCameraRules& Rules = USandboxCameraSettings::GetRules();
        TacticalPitch = FMath::Clamp(TacticalPitch - Value * 2.5f, -Rules.TacticalMaxPitchDeg, -Rules.TacticalMinPitchDeg);
        return;
    }
    AddPitchInput(Value);
}

// AddYawInput/AddPitchInput multiply by the legacy input scale (2.5), so divide it out to get a clean degrees-per-second rate.
namespace { constexpr float LegacyInputScale = 2.5f; }

void ASandboxController::LookYawRate(float Value)
{
    // Under the wheel the right stick points at its entries.
    if (bWheel)
    {
        WheelStick.X = Value;   // aimed once the pitch axis, bound after this one, has its value too
        return;
    }
    if (Value == 0.f || !GetWorld()) { return; }
    bRecentering = false;
    AddYawInput(Value * USandboxCameraSettings::GetRules().GamepadYawDegreesPerSecond * GetWorld()->GetDeltaSeconds() / LegacyInputScale);
}

void ASandboxController::LookPitchRate(float Value)
{
    if (bWheel)
    {
        WheelStick.Y = Value;   // up is positive here: the viewport negates the right stick's Y, the mapping negates it back
        AimWheel(WheelStick.X, WheelStick.Y);
        return;
    }
    if (Value == 0.f || !GetWorld()) { return; }
    bRecentering = false;
    const FSandboxCameraRules& Rules = USandboxCameraSettings::GetRules();
    const float Degrees = Value * Rules.GamepadPitchDegreesPerSecond * GetWorld()->GetDeltaSeconds();
    // In tactical view the stick moves the aim instead: the screen centre is always the own group.
    if (bTactical) { PadAimHeight = FMath::Clamp(PadAimHeight - Value * Rules.GamepadAimScreensPerSecond * GetWorld()->GetDeltaSeconds(), 0.1f, 0.9f); }
    else { AddPitchInput(Degrees / LegacyInputScale); }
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
// The first group with anyone left, stepping from From (which is looked at last). INDEX_NONE if all are gone.
int32 ASandboxController::FindLivingGroup(int32 From, int32 Step) const
{
    const int32 Count = GroupIds.Num();
    for (int32 i = 1; i <= Count; ++i)
    {
        const int32 Group = ((From + Step * i) % Count + Count) % Count;
        if (GetGroupAnchor(Group)) { return Group; }
    }
    return INDEX_NONE;
}
void ASandboxController::SelectNext() { SelectGroup(FindLivingGroup(GetActiveGroup(), 1)); }
void ASandboxController::SelectPrevious() { SelectGroup(FindLivingGroup(GetActiveGroup(), -1)); }
void ASandboxController::TabPressed()
{
    if (IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift)) { SelectPrevious(); }
    else { SelectNext(); }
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
    for (int32 Group = 0; Group < FollowLeaders.Num(); ++Group)
    {
        if (IsCommandTarget(Group)) { FollowLeaders[Group] = INDEX_NONE; }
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
        // A group following a named one is not yet following whoever is controlled.
        bAllFollow &= Dummy->GetStance() == EDummyStance::Follow && GetFollowLeader(GroupIndexOf(Dummy)) == INDEX_NONE;
    }
    if (!bAny) { return; }   // following needs other groups selected: the group you control is the one they follow
    SetStance(bAny && bAllFollow ? EDummyStance::Idle : EDummyStance::Follow);
}

// Every group's members hold formation around their anchor (the player's for the active group). Groups with
// the Follow stance walk behind the active anchor; other groups stay where their orders leave them.
void ASandboxController::UpdateFollow()
{
    ASandboxDummy* Leader = Squad.IsValidIndex(ActiveSlot) && IsValid(Squad[ActiveSlot]) ? Squad[ActiveSlot].Get() : nullptr;
    const int32 ActiveGroup = GetActiveGroup();
    // A named leader that is wiped out leaves its followers standing where they are.
    for (int32 Group = 0; Group < FollowLeaders.Num(); ++Group)
    {
        if (FollowLeaders[Group] == INDEX_NONE || GetGroupAnchor(FollowLeaders[Group])) { continue; }
        FollowLeaders[Group] = INDEX_NONE;
        for (ASandboxDummy* Member : GetGroupMembers(Group))
        {
            if (Member->GetStance() != EDummyStance::Follow) { continue; }
            ASandboxEnemy* Target = Member->GetPriorityTarget();
            Member->SetStance(EDummyStance::Idle);
            Member->SetPriorityTarget(Target);   // an order outlasts the stance under it
        }
    }
    TMap<const ASandboxDummy*, int32> Ranks;   // followers placed behind each leader so far
    for (int32 Group = 0; Group < GroupIds.Num(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        ASandboxDummy* Anchor = Members[0];
        const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Anchor->GetBodyScale());
        // One pace for the whole group: whoever is slowest right now, ground included, sets it.
        float Slowest = TNumericLimits<float>::Max();
        for (const ASandboxDummy* Member : Members) { Slowest = FMath::Min(Slowest, Member->GetStats().SpeedCmPerSecond * Member->GetTerrainFactor()); }
        for (ASandboxDummy* Member : Members) { Member->SetGroupSpeedCap(Slowest); }
        for (int32 i = 1; i < Members.Num(); ++i) { Members[i]->SetFollowTarget(Anchor, Offsets[i]); }

        // The priority order ends for the whole group once its anchor has given it up.
        if (!Anchor->GetPriorityTarget())
        {
            for (ASandboxDummy* Member : Members) { Member->SetPriorityTarget(nullptr); }
        }

        const int32 Named = GetFollowLeader(Group);
        ASandboxDummy* Ahead = Named == INDEX_NONE ? Leader : GetGroupAnchor(Named);
        if (Group != ActiveGroup && Ahead && Anchor->GetStance() == EDummyStance::Follow)
        {
            int32& Rank = Ranks.FindOrAdd(Ahead);
            // Following groups line up behind the leader, alternating left and right; bigger groups keep further back.
            const float Room = 1.f + 0.4f * (Members.Num() - 1);
            const float Back = (-180.f - 180.f * (Rank / 2)) * Room;
            Anchor->SetFollowTarget(Ahead, FVector2D(Back, (Rank % 2 == 0 ? -130.f : 130.f) * Room));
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

bool ASandboxController::OrderMoveToAim()
{
    FVector Eye, Way;
    FRotator Look;
    GetPlayerViewPoint(Eye, Look);
    Way = Look.Vector();
    // On a controller in tactical view the order goes where the reticle is, like the trigger's.
    if (bTactical && bUsingGamepad) { GetAimRay(Eye, Way); }
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SandboxMoveOrder), false);
    for (const ASandboxDummy* Dummy : Squad) { Params.AddIgnoredActor(Dummy); }
    FHitResult Hit;
    if (!GetWorld() || !GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Way * 50000.f, ECC_Visibility, Params)) { return false; }
    // Walls and ceilings are not valid destinations, except on a generated map, where the order goes to the ground beside them.
    if (Hit.ImpactNormal.Z < 0.7f && !Cast<AGeneratedMap>(Hit.GetActor())) { return false; }
    return OrderMoveTo(Hit.ImpactPoint) > 0;
}

void ASandboxController::MoveOrderPressed() { OrderMoveToAim(); }

void ASandboxController::EnterTeamBuilder()
{
    bInBuilder = true;
    // A new army starts with its Commander already picked.
    if (Team.Num() == 0) { Team.TryAdd(USkirmishTeamSettings::GetRules(), ESkirmishSelectionType::Commander); }
    CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    ForgetCursor();
    if (ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr)
    {
        Mode->ClearDummies();
        Mode->EnsureBackdrop();
        Mode->FocusBuilderCamera(this);
    }
    Squad.Reset();
    GroupIds.Reset();
    FollowLeaders.Reset();
    bWheel = false;
    bOrdering = false;
    bHasPreview = false;
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    CommandMask = 0;
    bRecentering = false;
    ResetViewMode();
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
