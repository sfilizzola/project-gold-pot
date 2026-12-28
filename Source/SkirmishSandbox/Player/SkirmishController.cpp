#include "Player/SkirmishController.h"
#include "Sandbox/SandboxPostsComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Sight/SkirmishSightComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Match/SkirmishFieldComponent.h"
#include "UI/SkirmishHUD.h"
#include "Army/ArmyRulesSettings.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"
#include "Math/RotationMatrix.h"
#include "Player/SkirmishCamera.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Widgets/SViewport.h"
#if PLATFORM_MAC
#include "Mac/MacApplication.h"
#endif

namespace { const TCHAR* const AlreadyCommander = TEXT("You already control the Commander"); }

ASkirmishController::ASkirmishController()
{
    Roster = CreateDefaultSubobject<USkirmishRosterComponent>(TEXT("Roster"));
    EnemyRoster = CreateDefaultSubobject<USkirmishRosterComponent>(TEXT("EnemyRoster"));
    Posts = CreateDefaultSubobject<USandboxPostsComponent>(TEXT("Posts"));
    Commands = CreateDefaultSubobject<UGroupCommandComponent>(TEXT("Commands"));
    EnemyCommands = CreateDefaultSubobject<UGroupCommandComponent>(TEXT("EnemyCommands"));
    Battle = CreateDefaultSubobject<USkirmishBattleComponent>(TEXT("Battle"));
    Sight = CreateDefaultSubobject<USkirmishSightComponent>(TEXT("Sight"));
    Match = CreateDefaultSubobject<USkirmishMatchComponent>(TEXT("Match"));
}

void ASkirmishController::PostInitializeComponents()
{
    Super::PostInitializeComponents();
    Commands->Setup(Roster);
    EnemyCommands->Setup(EnemyRoster);
    Posts->Setup(EnemyCommands);
    Match->Setup(Commands, EnemyCommands, Battle, Sight);
    Match->OnOver.AddUObject(this, &ASkirmishController::OnMatchOver);
    Match->OnTeamsSpawning.AddUObject(this, &ASkirmishController::EndSandboxTest);
    Match->OnSidesChanged.AddUObject(this, &ASkirmishController::TakeSides);
    Sight->OnNewEnemy.AddUObject(this, &ASkirmishController::NoteEnemySighted);
}

void ASkirmishController::BeginPlay()
{
    Super::BeginPlay();
#if PLATFORM_MAC
    // Crouch is held Ctrl, and Unreal takes Ctrl + left click on a Mac for a right click: an order instead of an attack.
    if (MacApplication) { MacApplication->SetIsRightClickEmulationEnabled(false); }
#endif
}

void ASkirmishController::EndPlay(const EEndPlayReason::Type Reason)
{
#if PLATFORM_MAC
    // The editor's own windows want it back after Play.
    if (MacApplication) { MacApplication->SetIsRightClickEmulationEnabled(true); }
#endif
    Super::EndPlay(Reason);
}

void ASkirmishController::SetupInputComponent()
{
    Super::SetupInputComponent();
    InputComponent->BindAxis(TEXT("MoveForward"), this, &ASkirmishController::MoveForward);
    InputComponent->BindAxis(TEXT("MoveRight"), this, &ASkirmishController::MoveRight);
    InputComponent->BindAxis(TEXT("LookYaw"), this, &ASkirmishController::LookYaw);
    InputComponent->BindAxis(TEXT("LookPitch"), this, &ASkirmishController::LookPitch);
    InputComponent->BindAxis(TEXT("LookYawRate"), this, &ASkirmishController::LookYawRate);
    InputComponent->BindAxis(TEXT("LookPitchRate"), this, &ASkirmishController::LookPitchRate);
    InputComponent->BindAction(TEXT("SelectNext"), IE_Pressed, this, &ASkirmishController::SelectNext);
    InputComponent->BindAction(TEXT("SelectPrevious"), IE_Pressed, this, &ASkirmishController::SelectPrevious);
    InputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ASkirmishController::StartJump);
    InputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ASkirmishController::StopJump);
    InputComponent->BindAction(TEXT("Crouch"), IE_Pressed, this, &ASkirmishController::StartCrouch);
    InputComponent->BindAction(TEXT("Crouch"), IE_Released, this, &ASkirmishController::StopCrouch);
    InputComponent->BindAction(TEXT("ZoomIn"), IE_Pressed, this, &ASkirmishController::ZoomIn);
    InputComponent->BindAction(TEXT("ZoomOut"), IE_Pressed, this, &ASkirmishController::ZoomOut);
    InputComponent->BindAction(TEXT("Recenter"), IE_Pressed, this, &ASkirmishController::MiddlePressed);
    InputComponent->BindAction(TEXT("Recenter"), IE_Released, this, &ASkirmishController::MiddleReleased);
    InputComponent->BindAction(TEXT("TacticalView"), IE_Pressed, this, &ASkirmishController::TacticalKeyDown);
    InputComponent->BindAction(TEXT("TacticalView"), IE_Released, this, &ASkirmishController::TacticalKeyUp);
    // Keys rather than mapped actions: a number key means the same group with Shift held, which is read when it lands.
    const FKey Numbers[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven };
    for (int32 Number = 0; Number < UE_ARRAY_COUNT(Numbers); ++Number)
    {
        FInputKeyBinding Binding(FInputChord(Numbers[Number]), IE_Pressed);
        Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ASkirmishController::NumberKey, Number);
        InputComponent->KeyBindings.Add(Binding);
    }
    InputComponent->BindKey(EKeys::Tab, IE_Pressed, this, &ASkirmishController::TakeCommander);
    // Team builder: click the buttons, or Enter starts the match and Backspace removes the last character.
    // In a match: Esc cancels, clears or opens the menu; the left button attacks, and selects in tactical view.
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, this, &ASkirmishController::SelectPressed);
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, this, &ASkirmishController::SelectReleased);
    // Placed orders: press, drag, release. The pad's trigger does the same from HandleGamepadKey.
    const TPair<FKey, EOrderVerb> Placed[] = { { EKeys::RightMouseButton, EOrderVerb::Smart }, { EKeys::E, EOrderVerb::AttackMove },
        { EKeys::C, EOrderVerb::Defend }, { EKeys::V, EOrderVerb::Scout },
        { EKeys::Gamepad_FaceButton_Left, EOrderVerb::Smart }, { EKeys::Gamepad_DPad_Up, EOrderVerb::AttackMove } };
    for (const TPair<FKey, EOrderVerb>& Order : Placed)
    {
        FInputKeyBinding Press(FInputChord(Order.Key), IE_Pressed);
        Press.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ASkirmishController::PressOrder, Order.Key, Order.Value);
        InputComponent->KeyBindings.Add(Press);
        FInputKeyBinding Release(FInputChord(Order.Key), IE_Released);
        Release.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ASkirmishController::ReleaseOrder, Order.Key);
        InputComponent->KeyBindings.Add(Release);
    }
    InputComponent->BindKey(EKeys::X, IE_Pressed, this, &ASkirmishController::StopSelected);
    InputComponent->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, this, &ASkirmishController::StopSelected);
    InputComponent->BindKey(EKeys::F, IE_Pressed, this, &ASkirmishController::FollowCommander);
    InputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, this, &ASkirmishController::FollowCommander);
    InputComponent->BindKey(EKeys::H, IE_Pressed, this, &ASkirmishController::ToggleHoldFire);
    InputComponent->BindKey(EKeys::G, IE_Pressed, this, &ASkirmishController::ToggleShowHidden);
    InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASkirmishController::CancelPressed);
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASkirmishController::BuilderStartPressed);
    InputComponent->BindKey(EKeys::R, IE_Pressed, this, &ASkirmishController::RestartSandboxTest);
    InputComponent->BindKey(EKeys::BackSpace, IE_Pressed, this, &ASkirmishController::BuilderRemoveLast);
    // Gamepad Menu (Start): starts the match from the builder, opens the menu in a match. One handler, so a single press never does both.
    InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &ASkirmishController::GamepadMenuPressed);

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

bool ASkirmishController::InputKey(const FInputKeyEventArgs& Params)
{
    static const bool bLogInput = FParse::Param(FCommandLine::Get(), TEXT("SandboxLogInput"));
    if (bLogInput && Params.Key.IsGamepadKey())
    {
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_INPUT key %s event %d amount %.2f"), *Params.Key.ToString(), static_cast<int32>(Params.Event), Params.AmountDepressed);
    }
    // Still down from the menu it closed: the engine would take the repeat for a press, and open the menu again (or crouch).
    if (Params.Event == IE_Repeat && !IsInputKeyDown(Params.Key)
        && (Params.Key == EKeys::Escape || Params.Key == EKeys::Gamepad_Special_Right || Params.Key == EKeys::Gamepad_FaceButton_Right)) { return true; }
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

void ASkirmishController::TakeSides(const TArray<ASkirmishCharacter*>& InSquad, const FArmyTeam* Picked)
{
    if (Picked) { SetTeam(*Picked); }
    SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    SetSquad(InSquad);
}

void ASkirmishController::SetSquad(const TArray<ASkirmishCharacter*>& InSquad)
{
    Squad.Reset();
    ActiveSlot = INDEX_NONE;   // a new squad is possessed afresh, whatever slot was controlled before
    for (ASkirmishCharacter* Who : InSquad) { Squad.Add(Who); }
    Commands->SetCharacters(InSquad);
    Match->SetSides();
    CommandMask = 0;
    bSelecting = false;
    bOrdering = false;
    bHasPreview = false;
    bWheel = false;
    SpawnCommander = GetCommanderGroup();
    bCommanderLost = false;
    Commands->OnSighting.RemoveAll(this);
    Commands->OnSighting.AddUObject(this, &ASkirmishController::OnScoutSighting);
    LastTap = INDEX_NONE;
    // Every match starts in a fresh action view.
    ActiveGroupNumber = INDEX_NONE;
    CameraZoom = 0.f;
    bHasCamera = false;
    bRecentering = false;
    bBlending = false;
    bSnapCamera = true;
    ResetViewMode();
    SettleMouse();
    // The player starts as the Commander. Only the test squad and a -SandboxTeam= without C have none.
    if (SpawnCommander != INDEX_NONE) { SelectGroup(SpawnCommander); }
    else { SelectSlot(0); }
    if (const ASkirmishCharacter* Anchor = Cast<ASkirmishCharacter>(GetPawn()))
    {
        const FSkirmishCameraFraming Framing = SkirmishCameraFraming(USkirmishCameraSettings::GetRules(),
            GetGroupMembers(GetActiveGroup()).Num(), Anchor->GetBodyScale(), CameraZoom);
        SetControlRotation(FRotator(-Framing.PitchDeg, GetControlRotation().Yaw, 0.f));
    }
}

int32 ASkirmishController::GetActiveGroup() const
{
    return Squad.IsValidIndex(ActiveSlot) ? GroupIndexOf(Squad[ActiveSlot]) : INDEX_NONE;
}

bool ASkirmishController::IsInActiveGroup(const ASkirmishCharacter* Who) const
{
    const int32 Active = GetActiveGroup();
    return Active != INDEX_NONE && GroupIndexOf(Who) == Active;
}

void ASkirmishController::SelectSlot(int32 Slot)
{
    if (Squad.IsValidIndex(Slot)) { SelectGroup(GroupIndexOf(Squad[Slot])); }
}

void ASkirmishController::SelectGroup(int32 Group)
{
    ASkirmishCharacter* Anchor = GetGroupAnchor(Group);
    const int32 Slot = Anchor ? Squad.Find(Anchor) : INDEX_NONE;
    if (Slot == INDEX_NONE || Slot == ActiveSlot) { return; }
    // A match starts with the Commander controlled.
    if (IsArranging() && ActiveSlot != INDEX_NONE) { return; }
    CommandMask = 0;   // only switching control starts a fresh selection
    bSelecting = false;
    bOrdering = false;
    if (Notice == AlreadyCommander) { NoticeUntil = 0.0; }   // no longer true
    PossessSlot(Slot);
}

void ASkirmishController::PossessSlot(int32 Slot)
{
    const FRotator ViewRotation = GetControlRotation();
    // Do not leave the previous character stuck crouching or jumping when the key is still down.
    StopCrouch();
    StopJump();
    Possess(Squad[Slot]);
    ActiveSlot = Slot;
    ActiveGroupNumber = GetActiveGroup();
    bRecentering = false;
    if (const ASkirmishCharacter* Anchor = Squad[Slot]) { StartSwitchCamera(*Anchor); }
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_SELECT now controlling slot %d (group %d)"), Slot, GetActiveGroup());
    SetControlRotation(ViewRotation);
    // A released unit that loses its front figure stays released, and keeps its order.
    if (IsControlReleased())
    {
        if (ASkirmishCharacter* Anchor = Squad[Slot]) { Anchor->SetReleased(true); }
        return;
    }
    const int32 Left = Commands->GetControlled();
    Commands->SetControlled(GetActiveGroup());
    // A group the player leaves carries on attacking the enemy it was set on.
    const int32 Pick = Battle->GetPick(Left);
    if (Left != GetActiveGroup() && Pick != INDEX_NONE)
    {
        FGroupOrder Order;
        Order.Kind = EGroupOrder::AttackTarget;
        Order.Target = EnemyCommands->GetRoster()->GetAnchor(Pick);
        // Not if it cannot be seen: that order would only walk the group off to where it was.
        // The pick is kept, to strike it when it is seen again.
        if (Order.Target.IsValid() && Order.Target->IsSeen())
        {
            Commands->Issue(Left, Order);
            Battle->Pick(Left, INDEX_NONE);
        }
    }
    if (Squad[Slot]) { Squad[Slot]->UnCrouch(); }   // the player starts standing; Ctrl crouches again
}

void ASkirmishController::PlayerTick(float DeltaTime)
{
    // Before input is processed: a capture this frame brings a jump of the cursor with it.
    const ULocalPlayer* Local = GetLocalPlayer();
    const FViewport* Viewport = Local && Local->ViewportClient ? Local->ViewportClient->Viewport : nullptr;
    // With a cursor every click captures and releases; only the capture that follows it brings a jump.
    TickMouseSettle(DeltaTime, !bTactical && (!Viewport || Viewport->HasMouseCapture()));
    Super::PlayerTick(DeltaTime);
    HandleLosses();
    if (CurrentStep == ESkirmishStep::Match)
    {
        Match->Advance(DeltaTime);
    }
    UpdateGroupCamera(DeltaTime);
    FVector Pointed;
    FVector2D Mouse;
    if (Gesture.IsSet() && GetMousePosition(Mouse.X, Mouse.Y) && ArrangePoint(Mouse, Pointed)) { ArrangeDrag(Pointed); }
    UpdateOrderPreview();
    CursorQuietSeconds = FMath::Max(0.f, CursorQuietSeconds - DeltaTime);
    FVector2D Cursor;
    if ((bTactical || !IsPlaying()) && CursorQuietSeconds <= 0.f && GetMousePosition(Cursor.X, Cursor.Y)) { NoteCursor(Cursor); }
    // No cursor during a drag, however the mouse came to be captured.
    // None for a controller either: it aims with the screen centre.
    if (IsOrdering()) { CurrentMouseCursor = bUsingGamepad || (bMiddleDown && bMiddleDragged) ? EMouseCursor::None : EMouseCursor::Default; }
}

void ASkirmishController::SettleMouse()
{
    MouseSettleSeconds = USkirmishCameraSettings::GetRules().MouseSettleSeconds;
    MouseSettleFrames = 2;   // a long first frame must not use up the whole wait
}

void ASkirmishController::TickMouseSettle(float DeltaTime, bool bCaptured)
{
    if (bCaptured && !bMouseCaptured) { SettleMouse(); }
    else
    {
        MouseSettleSeconds = FMath::Max(0.f, MouseSettleSeconds - DeltaTime);
        MouseSettleFrames = FMath::Max(0, MouseSettleFrames - 1);
    }
    bMouseCaptured = bCaptured;
}

void ASkirmishController::UpdateGroupCamera(float DeltaTime)
{
    if (CurrentStep != ESkirmishStep::Match) { return; }
    ASkirmishCharacter* Anchor = Cast<ASkirmishCharacter>(GetPawn());
    UWorld* World = GetWorld();
    if (!Anchor || !World) { return; }
    const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
    const TArray<ASkirmishCharacter*> Members = GetGroupMembers(GetActiveGroup());
    TArray<FVector> Locations;
    for (const ASkirmishCharacter* Member : Members) { Locations.Add(Member->GetActorLocation()); }
    const FSkirmishCameraFraming Framing = SkirmishCameraFraming(Rules, Members.Num(), Anchor->GetBodyScale(), CameraZoom);
    const FVector Focus = SkirmishCameraFocus(Rules, Locations, Anchor->GetBodyScale());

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
    const float TacticalTarget = SkirmishTacticalDistance(Rules, TacticalZoom);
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
    const FVector Pivot = Anchor->GetCameraRig()->GetCameraPivot();
    // Tactical view is centred and higher; the focus is the same in both.
    const float Distance = FMath::Lerp(FromDistance, FMath::Lerp(ShownDistance, ShownTactical, Raised), Blend);
    const FVector Socket = FMath::Lerp(FromSocket, FMath::Lerp(ShownSocket, FVector::ZeroVector, Raised), Blend);
    FVector Offset = FMath::Lerp(FromPivot - Pivot, ShownFocus, Blend);

    // Walls, trees and terrain come before the preferred framing. Characters do not block the camera channel.
    const FCollisionQueryParams Params(SCENE_QUERY_STAT(SkirmishCamera), false, Anchor);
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
    Anchor->GetCameraRig()->SetCameraFraming(Distance * ShownReach, Offset, Socket * ShownReach, !bSnap && !bBlending, Rules.FieldOfViewDeg);
    bHasCamera = true;
    LastPivot = Origin;
    LastDistance = Distance;
    LastSocket = Socket;
}

// Near and unobstructed, the camera travels to the new group; otherwise it cuts, so that no terrain flies past.
void ASkirmishController::StartSwitchCamera(const ASkirmishCharacter& Anchor)
{
    bSnapCamera = true;
    bBlending = false;
    if (!bHasCamera || !GetWorld()) { return; }
    const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
    const FVector To = Anchor.GetCameraRig()->GetCameraPivot();
    FHitResult Hit;
    const bool bNear = FVector::Dist(LastPivot, To) <= Rules.NearSwitchCm
        && !GetWorld()->LineTraceSingleByChannel(Hit, LastPivot, To, ECC_Camera, FCollisionQueryParams(SCENE_QUERY_STAT(SkirmishSwitch), false));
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

bool ASkirmishController::IsCameraBlending() const { return bBlending; }

void ASkirmishController::ZoomCamera(int32 Steps)
{
    float& Zoom = IsArranging() ? ArrangeZoom : bTactical ? TacticalZoom : CameraZoom;
    Zoom = FMath::Clamp(Zoom + Steps * USkirmishCameraSettings::GetRules().ZoomStep, -1.f, 1.f);
    if (IsArranging()) { PlaceArrangeCamera(); }
}

void ASkirmishController::TacticalKeyDown() { TacticalPressed(GetWorld()->GetTimeSeconds()); }
void ASkirmishController::TacticalKeyUp() { TacticalReleased(GetWorld()->GetTimeSeconds()); }

void ASkirmishController::TacticalPressed(double Now)
{
    if (bTactical) { ExitTacticalView(); }
    else
    {
        EnterTacticalView();
        if (bTactical) { TacticalPressedAt = Now; }
    }
}

void ASkirmishController::TacticalReleased(double Now)
{
    // Only the press that raised the view can turn out to be a peek.
    const bool bPeek = TacticalPressedAt.IsSet() && Now - TacticalPressedAt.GetValue() >= TacticalTapSeconds;
    TacticalPressedAt.Reset();
    if (bPeek) { ExitTacticalView(); }
}

void ASkirmishController::EnterTacticalView()
{
    if (bTactical || !IsPlaying() || !Cast<ASkirmishCharacter>(GetPawn())) { return; }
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

void ASkirmishController::ExitTacticalView()
{
    TacticalPressedAt.Reset();
    if (!bTactical) { return; }
    bTactical = false;
    bRecentering = false;
    bMiddleDown = false;   // a drag in progress is discarded
    bSelecting = false;
    bOrdering = false;
    SetCursorMode(false);
}

void ASkirmishController::ResetViewMode()
{
    ExitTacticalView();
    ViewBlend = 0.f;
    bViewOwnsPitch = false;
    bMiddleDown = false;
    TacticalZoom = 0.f;
    TacticalPitch = -USkirmishCameraSettings::GetRules().Tactical.PitchDeg;
}

void ASkirmishController::SetCursorMode(bool bCursor)
{
    if (bMatchMenu) { return; }   // the menu has the cursor and the input; closing it sets what the view needs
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
    // Unlike GameOnly this mode leaves the focus alone, which a menu just closed took with it.
    const ULocalPlayer* Local = GetLocalPlayer();
    if (Local && Local->ViewportClient) { Mode.SetWidgetToFocus(Local->ViewportClient->GetGameViewportWidget()); }
    SetInputMode(Mode);
    ForgetCursor();
    int32 Width = 0, Height = 0;
    GetViewportSize(Width, Height);
    if (Width > 0 && Height > 0 && !bUsingGamepad) { SetMouseLocation(Width / 2, Height / 2); }
}

void ASkirmishController::MiddlePressed()
{
    if (IsArranging()) { return; }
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

void ASkirmishController::MiddleReleased()
{
    if (!bMiddleDown) { return; }
    bMiddleDown = false;
    if (!bMiddleDragged) { RecenterCamera(); }
}

void ASkirmishController::FlushPressedKeys()
{
    bMiddleDown = false;   // before the simulated releases arrive
    bSelecting = false;
    bOrdering = false;
    Gesture.Reset();
    // The simulated releases do not reach the bindings of these.
    StopCrouch();
    StopJump();
    Super::FlushPressedKeys();
}

bool ASkirmishController::OrbitTravel(float Value)
{
    if (!bMiddleDown) { return false; }   // the mouse is moving the cursor
    MiddleTravel += FMath::Abs(Value);
    bMiddleDragged |= MiddleTravel > USkirmishCameraSettings::GetRules().OrbitDragThreshold;
    return bMiddleDragged;
}

void ASkirmishController::RecenterCamera()
{
    if (!IsPlaying() || !Cast<ASkirmishCharacter>(GetPawn())) { return; }
    bRecentering = true;
    RecenterElapsed = 0.f;
    RecenterFrom = GetControlRotation();
    RecenterFromTactical = TacticalPitch;
    RecenterFromAction = ActionPitch;
    RecenterYaw = GetPawn()->GetActorRotation().Yaw;   // once: moving turns the body with the view
}

void ASkirmishController::OnScoutSighting(int32 Group)
{
    Notify(*FString::Printf(TEXT("Group %s: enemy sighted"), *GroupLabel(Group)));
}

void ASkirmishController::NoteEnemySighted(int32 Spotter)
{
    // The Commander has no number to be called by.
    if (NumberForGroup(Spotter) > 0) { OnScoutSighting(Spotter); }
    else { Notify(TEXT("Enemy sighted")); }
}

void ASkirmishController::HandleLosses()
{
    if (CurrentStep != ESkirmishStep::Match || ActiveGroupNumber == INDEX_NONE) { return; }
    if (SpawnCommander != INDEX_NONE && !bCommanderLost && GetCommanderGroup() == INDEX_NONE)
    {
        bCommanderLost = true;
        Notify(TEXT("The Commander is lost"));
    }
    for (int32 Group = 0; Group < GetGroupCount() && Group < 32; ++Group)
    {
        if (!GetGroupAnchor(Group)) { CommandMask &= ~(1u << Group); }
    }
    if (Squad.IsValidIndex(ActiveSlot) && IsValid(Squad[ActiveSlot])) { return; }

    // The group itself if anyone is left in it, else the Commander, else the next living group.
    const int32 Commander = GetCommanderGroup();
    const int32 Next = GetGroupAnchor(ActiveGroupNumber) || Commander == INDEX_NONE ? FindLivingGroup(ActiveGroupNumber - 1, 1) : Commander;
    if (Next != INDEX_NONE)
    {
        if (Next != ActiveGroupNumber)   // control switched
        {
            CommandMask = 0;
        }
        PossessSlot(Squad.Find(GetGroupAnchor(Next)));
        return;
    }
    CommandMask = 0;
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    Commands->SetControlled(INDEX_NONE);
    ResetViewMode();
    UnPossess();
    HoldView();
}

void ASkirmishController::HoldView()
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

void ASkirmishController::MoveForward(float Value)
{
    if (IsArranging() && !bMatchMenu) { PanArrange(FVector2D(Value, 0.0)); }
    APawn* Pawn = bWheel || bMatchMenu || IsArranging() || IsControlReleased() ? nullptr : GetPawn();
    if (Pawn)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value);
    }
}

void ASkirmishController::MoveRight(float Value)
{
    if (IsArranging() && !bMatchMenu) { PanArrange(FVector2D(0.0, Value)); }
    APawn* Pawn = bWheel || bMatchMenu || IsArranging() || IsControlReleased() ? nullptr : GetPawn();
    if (Pawn)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value);
    }
}

void ASkirmishController::LookYaw(float Value)
{
    if (Value == 0.f || bMatchMenu || IsArranging() || IsMouseSettling() || (bTactical && !OrbitTravel(Value))) { return; }
    bRecentering = false;
    AddYawInput(Value);
}
void ASkirmishController::LookPitch(float Value)
{
    if (Value == 0.f || bMatchMenu || IsArranging() || IsMouseSettling() || (bTactical && !OrbitTravel(Value))) { return; }
    bRecentering = false;
    if (bTactical)
    {
        // The same degrees per mouse unit as looking, held between the tactical limits.
        const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
        TacticalPitch = FMath::Clamp(TacticalPitch - Value * 2.5f, -Rules.TacticalMaxPitchDeg, -Rules.TacticalMinPitchDeg);
        return;
    }
    AddPitchInput(Value);
}

// AddYawInput/AddPitchInput multiply by the legacy input scale (2.5), so divide it out to get a clean degrees-per-second rate.
namespace { constexpr float LegacyInputScale = 2.5f; }

void ASkirmishController::LookYawRate(float Value)
{
    // Under the wheel the right stick points at its entries.
    if (bWheel)
    {
        WheelStick.X = Value;   // aimed once the pitch axis, bound after this one, has its value too
        return;
    }
    if (Value == 0.f || bMatchMenu || IsArranging() || !GetWorld()) { return; }
    bRecentering = false;
    AddYawInput(Value * USkirmishCameraSettings::GetRules().GamepadYawDegreesPerSecond * GetWorld()->GetDeltaSeconds() / LegacyInputScale);
}

void ASkirmishController::LookPitchRate(float Value)
{
    if (bWheel)
    {
        WheelStick.Y = Value;   // up is positive here: the viewport negates the right stick's Y, the mapping negates it back
        AimWheel(WheelStick.X, WheelStick.Y);
        return;
    }
    if (Value == 0.f || bMatchMenu || IsArranging() || !GetWorld()) { return; }
    bRecentering = false;
    const FSkirmishCameraRules& Rules = USkirmishCameraSettings::GetRules();
    const float Degrees = Value * Rules.GamepadPitchDegreesPerSecond * GetWorld()->GetDeltaSeconds();
    // In tactical view the stick moves the aim instead: the screen centre is always the own group.
    if (bTactical) { PadAimHeight = FMath::Clamp(PadAimHeight - Value * Rules.GamepadAimScreensPerSecond * GetWorld()->GetDeltaSeconds(), 0.1f, 0.9f); }
    else { AddPitchInput(Degrees / LegacyInputScale); }
}
// In a match the number keys select groups. In the team builder keys 1-9 buy from the Army's list (Shift removes).
void ASkirmishController::NumberKey(int32 Number)
{
    const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
    if (CurrentStep == ESkirmishStep::Builder)
    {
        const FArmyList* List = UArmyRulesSettings::GetRules().FindList(Team.Army);
        const TArray<const FArmyUnitType*> Offered = List ? List->Offered() : TArray<const FArmyUnitType*>();
        if (Offered.IsValidIndex(Number - 1))
        {
            if (bShift) { BuilderRemove(Offered[Number - 1]->Id); }
            else { BuilderAdd(Offered[Number - 1]->Id); }
        }
        return;
    }
    TapNumber(Number, bShift, GetWorld()->GetTimeSeconds());
}

int32 ASkirmishController::UnnumberedGroup() const
{
    const int32 Living = GetCommanderGroup();
    return Living != INDEX_NONE ? Living : SpawnCommander;
}

int32 ASkirmishController::GroupForNumber(int32 Number) const
{
    if (Number < 1 || Number > 7) { return INDEX_NONE; }
    // The sandbox has one unit, and 1 is its key even when it is a Commander.
    if (IsSandboxTest() && Number == 1 && GetGroupCount() > 0) { return 0; }
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        if (NumberForGroup(Group) == Number) { return Group; }
    }
    return INDEX_NONE;
}

int32 ASkirmishController::NumberForGroup(int32 Group) const
{
    if (Group < 0 || Group >= GetGroupCount()) { return INDEX_NONE; }
    const int32 Commander = UnnumberedGroup();
    if (Group == Commander) { return 0; }
    return Commander != INDEX_NONE && Commander < Group ? Group : Group + 1;
}

FString ASkirmishController::GroupLabel(int32 Group) const
{
    const int32 Number = NumberForGroup(Group);
    return Number == 0 ? FString(TEXT("C")) : FString::FromInt(Number);
}

void ASkirmishController::TapNumber(int32 Number, bool bShift, double Now)
{
    if (!IsOrdering()) { return; }
    const bool bTwice = !bShift && Number == LastTap && Now - LastTapAt <= DoubleTapSeconds;
    LastTap = bShift ? INDEX_NONE : Number;
    LastTapAt = Now;
    if (Number == 0)
    {
        SelectAllForCommand();
        return;
    }
    const int32 Group = GroupForNumber(Number);
    if (!GetGroupAnchor(Group) || Group == HandGroup()) { return; }
    if (bShift) { ToggleCommandGroup(Group); }
    else if (bTwice)
    {
        LastTap = INDEX_NONE;
        SelectGroup(Group);
    }
    else { SetSelection(1u << Group); }
}

void ASkirmishController::TakeCommander()
{
    if (!IsPlaying()) { return; }
    LastTap = INDEX_NONE;
    // In the sandbox there is one unit: Tab lets it go and takes it back.
    if (IsSandboxTest())
    {
        ToggleSandboxControl();
        return;
    }
    const int32 Commander = GetCommanderGroup();
    if (Commander == INDEX_NONE)
    {
        Notify(TEXT("There is no Commander to return to"));
        return;
    }
    if (Commander == GetActiveGroup())
    {
        Notify(AlreadyCommander);
        return;
    }
    SelectGroup(Commander);
}

void ASkirmishController::ToggleCommandGroup(int32 Group)
{
    // Neither the group the player controls (it moves with the player) nor the Commander is ever selected.
    if (Group >= 0 && Group < 32 && Group < GetGroupCount() && Group != HandGroup() && Group != ShieldedGroup()) { SetSelection(CommandMask ^ (1u << Group)); }
}
void ASkirmishController::SelectAllForCommand()
{
    CommandMask = 0;
    for (int32 Group = 0; Group < GetGroupCount() && Group < 32; ++Group) { ToggleCommandGroup(Group); }
}
// The first group with anyone left, stepping from From (which is looked at last). INDEX_NONE if all are gone.
int32 ASkirmishController::FindLivingGroup(int32 From, int32 Step) const
{
    const int32 Count = GetGroupCount();
    for (int32 i = 1; i <= Count; ++i)
    {
        const int32 Group = ((From + Step * i) % Count + Count) % Count;
        if (GetGroupAnchor(Group)) { return Group; }
    }
    return INDEX_NONE;
}
void ASkirmishController::SelectNext() { SelectGroup(FindLivingGroup(GetActiveGroup(), 1)); }
void ASkirmishController::SelectPrevious() { SelectGroup(FindLivingGroup(GetActiveGroup(), -1)); }

// Whose order the HUD shows as current: the selected groups, or just the group you control when none are selected.
bool ASkirmishController::IsCommandTarget(int32 Group) const
{
    if (Group < 0) { return false; }
    return CommandMask == 0 ? Group == GetActiveGroup() : IsInCommandGroup(Group);
}

bool ASkirmishController::IsFollowing() const
{
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        if (GetGroupAnchor(Group) && Commands->GetOrder(Group).Kind == EGroupOrder::Follow) { return true; }
    }
    return false;
}

void ASkirmishController::StartJump() { if (ACharacter* Body = IsArranging() || IsControlReleased() ? nullptr : Cast<ACharacter>(GetPawn())) { Body->Jump(); } }
void ASkirmishController::StopJump() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->StopJumping(); } }
void ASkirmishController::StartCrouch() { if (ACharacter* Body = IsArranging() || IsControlReleased() ? nullptr : Cast<ACharacter>(GetPawn())) { Body->Crouch(); } }
void ASkirmishController::StopCrouch() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->UnCrouch(); } }

void ASkirmishController::EnterTeamBuilder()
{
    CurrentStep = ESkirmishStep::Builder;
    if (Team.Army != CurrentArmy) { Team.SetArmy(CurrentArmy); }
    LeaveMatch();
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
    if (!MenuScreen)
    {
        // Without the screen the builder's keys still work through the game's own input.
        FInputModeGameAndUI Mode;
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        SetInputMode(Mode);
    }
}

bool ASkirmishController::BuilderAdd(FName Unit)
{
    return CurrentStep == ESkirmishStep::Builder && Team.TryAdd(UArmyRulesSettings::GetRules(), Unit);
}

bool ASkirmishController::BuilderRemove(FName Unit)
{
    return CurrentStep == ESkirmishStep::Builder && Team.Remove(Unit);
}

void ASkirmishController::BuilderRemoveLast()
{
    if (CurrentStep == ESkirmishStep::Builder && Team.Units.Num() > 0) { Team.Units.Pop(); }
}

void ASkirmishController::SetTeam(const FArmyTeam& InTeam)
{
    Team = InTeam;
    CurrentArmy = InTeam.Army;
}

bool ASkirmishController::BuilderStart()
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    if (CurrentStep != ESkirmishStep::Builder || !Rules.Validate() || !Team.Validate(Rules)) { return false; }
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (!Field) { return false; }
    return StartMatch();
}

bool ASkirmishController::StartMatch()
{
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (!Field) { return false; }
    CurrentStep = ESkirmishStep::Arrange;
    Match->SetOutcome(ESkirmishOutcome::Ongoing);
    ShowScreen();
    ResetIgnoreLookInput();
    CurrentEnemy = KeptEnemy.IsSet() ? KeptEnemy.GetValue() : Field->MakeEnemyTeam();
    KeptEnemy.Reset();
    Field->SpawnTeams(*Match, Team, CurrentEnemy);
    Commands->Hold();
    EnemyCommands->Hold();
    // Nothing is seen until the match starts.
    for (int32 Group = 0; Group < EnemyCommands->GetRoster()->GetGroupCount(); ++Group)
    {
        for (ASkirmishCharacter* Member : EnemyCommands->GetRoster()->GetMembers(Group)) { Member->SetSeen(false); }
    }
    ApplyLayout();
    Gesture.Reset();
    ShowArrangeView();
    SetCursorMode(true);
    return true;
}

void ASkirmishController::OnMatchOver(ESkirmishOutcome Result)
{
    if (CurrentStep != ESkirmishStep::Match) { return; }
    // A sandbox fight has no result screen: it says how to go again, once.
    if (IsSandboxTest())
    {
        if (!bSandboxOver)
        {
            bSandboxOver = true;
            if (FightStart.IsSet()) { FightEnd = GetWorld()->GetTimeSeconds(); }
            bool bLeft = false;
            for (int32 Group = 0; Group < Commands->GetRoster()->GetGroupCount(); ++Group) { bLeft |= Commands->GetRoster()->GetAnchor(Group) != nullptr; }
            Notify(bLeft ? TEXT("All enemies down \u2014 R to restart") : TEXT("Your unit is down \u2014 R to restart"));
        }
        return;
    }
    EndMatch(Result);
}

void ASkirmishController::GiveUp()
{
    if (CurrentStep == ESkirmishStep::Match) { EndMatch(ESkirmishOutcome::SecondWins); }
}

void ASkirmishController::Rematch()
{
    if (CurrentStep == ESkirmishStep::Result) { StartMatch(); }
}

void ASkirmishController::EndMatch(ESkirmishOutcome Result)
{
    Match->SetOutcome(Result);
    if (TacticalPressedAt.IsSet()) { ExitTacticalView(); }
    bSelecting = false;
    bOrdering = false;
    bMiddleDown = false;
    bWheel = false;
    bHasPreview = false;
    bMatchMenu = false;
    CommandMask = 0;
    CurrentStep = ESkirmishStep::Result;
    CurrentMouseCursor = EMouseCursor::Default;
    ForgetCursor();
    bShowMouseCursor = true;
    SetIgnoreLookInput(true);
    SetInputMode(FInputModeUIOnly());
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MATCH over: %s"), Result == ESkirmishOutcome::FirstWins ? TEXT("victory")
        : Result == ESkirmishOutcome::SecondWins ? TEXT("defeat") : TEXT("draw"));
    ShowScreen();
}

void ASkirmishController::ReturnToTeamBuilder()
{
    if (CurrentStep == ESkirmishStep::Match) { EnterTeamBuilder(); }
}

void ASkirmishController::GamepadMenuPressed()
{
    if (CurrentStep == ESkirmishStep::Builder || IsArranging()) { BuilderStartPressed(); }
    else if (bMatchMenu) { CloseMatchMenu(); }
    else if (IsSandboxHeld()) { BeginSandboxFight(); }
    else { OpenMatchMenu(); }
}
