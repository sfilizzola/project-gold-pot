#include "Game/SkirmishController.h"
#include "Player/SkirmishGivenOrdersComponent.h"
#include "Game/SkirmishGameState.h"
#include "Sandbox/SandboxTestComponent.h"
#include "UI/SkirmishScreenComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishNetwork.h"
#include "Game/SkirmishLaunchOptions.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishAlertComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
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

ASkirmishController::ASkirmishController()
{
    bShouldPerformFullTickWhenPaused = true;
    Posts = CreateDefaultSubobject<USandboxPostsComponent>(TEXT("Posts"));
    Flow = CreateDefaultSubobject<USkirmishFlowComponent>(TEXT("Flow"));
    View = CreateDefaultSubobject<USkirmishViewComponent>(TEXT("View"));
    Gamepad = CreateDefaultSubobject<USkirmishGamepadComponent>(TEXT("Gamepad"));
    Selection = CreateDefaultSubobject<USkirmishSelectionComponent>(TEXT("Selection"));
    Notices = CreateDefaultSubobject<USkirmishNoticeComponent>(TEXT("Notices"));
    CreateDefaultSubobject<USkirmishGivenOrdersComponent>(TEXT("GivenOrders"));
    OrderInput = CreateDefaultSubobject<USkirmishOrderInputComponent>(TEXT("OrderInput"));
    Alerts = CreateDefaultSubobject<USkirmishAlertComponent>(TEXT("Alerts"));
    Arranger = CreateDefaultSubobject<USkirmishArrangeComponent>(TEXT("Arrange"));
    Builder = CreateDefaultSubobject<USkirmishTeamBuilderComponent>(TEXT("Builder"));
    Sandbox = CreateDefaultSubobject<USandboxTestComponent>(TEXT("Sandbox"));
    Screens = CreateDefaultSubobject<USkirmishScreenComponent>(TEXT("Screens"));
    Link = CreateDefaultSubobject<USkirmishLinkComponent>(TEXT("Link"));
}

void ASkirmishController::ReceivedPlayer()
{
    // Before the game mode's PostLogin, which puts the host's player into the game.
    BindMatch();
    Super::ReceivedPlayer();
}

bool ASkirmishController::BindMatch()
{
    // A guest that loses the connection outlives the match by some frames.
    if (Match) { return USkirmishMatchComponent::Find(GetWorld()) != nullptr; }
    const ASkirmishGameState* State = GetWorld()->GetGameState<ASkirmishGameState>();
    if (!State || !IsLocalController()) { return false; }
    Match = State->GetMatch();
    Link->Setup();
    Posts->Setup(Match->GetEnemyCommands());
    Match->OnOver.AddUObject(Sandbox.Get(), &USandboxTestComponent::OnMatchOver);
    Match->OnOver.AddUObject(Flow.Get(), &USkirmishFlowComponent::OnMatchOver);
    Match->OnTeamsSpawning.AddUObject(Sandbox.Get(), &USandboxTestComponent::EndSandboxTest);
    Match->OnSidesChanged.AddUObject(this, &ASkirmishController::TakeSides);
    Match->GetSight()->OnNewEnemy.AddWeakLambda(this, [this](int32 Viewer, int32 Spotter)
    {
        if (Viewer == Match->GetLocalSide()) { Notices->NoteEnemySighted(Spotter); }
    });
    Selection->OnOneUnitTab.BindUObject(Sandbox.Get(), &USandboxTestComponent::ToggleSandboxControl);
    View->OnTacticalChanged.AddUObject(OrderInput.Get(), &USkirmishOrderInputComponent::DropGestures);
    Gamepad->OnCancel.BindUObject(this, &ASkirmishController::CancelPressed);
    Gamepad->OnWheelOpened.AddUObject(OrderInput.Get(), &USkirmishOrderInputComponent::DropAll);
    View->OnOverviewZoom.AddUObject(Arranger.Get(), &USkirmishArrangeComponent::ZoomArrange);
    Flow->OnStepChanged.AddUObject(Screens.Get(), &USkirmishScreenComponent::ShowScreen);
    Flow->OnInviteAsks.AddUObject(Screens.Get(), &USkirmishScreenComponent::ShowInviteAsk);
    Flow->OnInviteNote.AddUObject(Screens.Get(), &USkirmishScreenComponent::ShowInviteNote);
    Flow->OnLeavingMatch.AddUObject(Sandbox.Get(), &USandboxTestComponent::EndSandboxTest);
    Match->GetBattle()->OnBlow.AddUObject(Alerts.Get(), &USkirmishAlertComponent::NoteBlow);
    Match->GetSideCommands(0)->GetRoster()->OnWiped.AddWeakLambda(this, [this](int32 Group) { Alerts->NoteWiped(0, Group); });
    Match->GetSideCommands(1)->GetRoster()->OnWiped.AddWeakLambda(this, [this](int32 Group) { Alerts->NoteWiped(1, Group); });
    Match->OnSidesSet.AddUObject(Alerts.Get(), &USkirmishAlertComponent::Reset);
    Flow->OnLeavingMatch.AddUObject(Alerts.Get(), &USkirmishAlertComponent::Reset);
    return true;
}

void ASkirmishController::AutoManageActiveCameraTarget(AActor* SuggestedTarget)
{
    if (HasAuthority() && IsLocalController()) { Super::AutoManageActiveCameraTarget(SuggestedTarget); }
}

void ASkirmishController::ClientWasKicked_Implementation(const FText& KickReason)
{
    SkirmishForgetRejoin();
    USkirmishFarewell::Tell(*this, KickReason.ToString());
}

void ASkirmishController::BeginPlay()
{
    Super::BeginPlay();
#if PLATFORM_MAC
    // Crouch is held Ctrl, and Unreal takes Ctrl + left click on a Mac for a right click: the quick order instead of what a left click does.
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
    InputComponent->BindAxis(TEXT("LookYaw"), View.Get(), &USkirmishViewComponent::LookYaw);
    InputComponent->BindAxis(TEXT("LookPitch"), View.Get(), &USkirmishViewComponent::LookPitch);
    InputComponent->BindAxis(TEXT("LookYawRate"), View.Get(), &USkirmishViewComponent::LookYawRate);
    InputComponent->BindAxis(TEXT("LookPitchRate"), View.Get(), &USkirmishViewComponent::LookPitchRate);
    InputComponent->BindAction(TEXT("SelectNext"), IE_Pressed, Selection.Get(), &USkirmishSelectionComponent::SelectNext);
    InputComponent->BindAction(TEXT("SelectPrevious"), IE_Pressed, Selection.Get(), &USkirmishSelectionComponent::SelectPrevious);
    InputComponent->BindAction(TEXT("Jump"), IE_Pressed, this, &ASkirmishController::StartJump);
    InputComponent->BindAction(TEXT("Jump"), IE_Released, this, &ASkirmishController::StopJump);
    InputComponent->BindAction(TEXT("Crouch"), IE_Pressed, this, &ASkirmishController::StartCrouch);
    InputComponent->BindAction(TEXT("Crouch"), IE_Released, this, &ASkirmishController::StopCrouch);
    InputComponent->BindAction(TEXT("ZoomIn"), IE_Pressed, View.Get(), &USkirmishViewComponent::ZoomIn);
    InputComponent->BindAction(TEXT("ZoomOut"), IE_Pressed, View.Get(), &USkirmishViewComponent::ZoomOut);
    InputComponent->BindAction(TEXT("Recenter"), IE_Pressed, View.Get(), &USkirmishViewComponent::MiddlePressed);
    InputComponent->BindAction(TEXT("Recenter"), IE_Released, View.Get(), &USkirmishViewComponent::MiddleReleased);
    InputComponent->BindAction(TEXT("TacticalView"), IE_Pressed, View.Get(), &USkirmishViewComponent::TacticalKeyDown);
    InputComponent->BindAction(TEXT("TacticalView"), IE_Released, View.Get(), &USkirmishViewComponent::TacticalKeyUp);
    // Keys rather than mapped actions: a number key means the same group with Shift held, which is read when it lands.
    const FKey Numbers[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven };
    for (int32 Number = 0; Number < UE_ARRAY_COUNT(Numbers); ++Number)
    {
        FInputKeyBinding Binding(FInputChord(Numbers[Number]), IE_Pressed);
        Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(this, &ASkirmishController::NumberKey, Number);
        InputComponent->KeyBindings.Add(Binding);
    }
    InputComponent->BindKey(EKeys::Tab, IE_Pressed, Selection.Get(), &USkirmishSelectionComponent::TakeCommander);
    // Team builder: click the buttons, or Enter starts the match and Backspace removes the last character.
    // In a match: Esc cancels, clears or opens the menu; the left button places a waiting order, and selects in tactical view.
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::SelectPressed);
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, OrderInput.Get(), &USkirmishOrderInputComponent::SelectReleased);
    // T, E and V leave an order waiting, to be placed by the same key or the left button.
    const TPair<FKey, EOrderVerb> Armed[] = { { EKeys::T, EOrderVerb::Move }, { EKeys::E, EOrderVerb::AttackMove }, { EKeys::V, EOrderVerb::Scout } };
    for (const TPair<FKey, EOrderVerb>& Order : Armed)
    {
        FInputKeyBinding Press(FInputChord(Order.Key), IE_Pressed);
        Press.KeyDelegate.GetDelegateForManualSet().BindUObject(OrderInput.Get(), &USkirmishOrderInputComponent::ArmOrder, Order.Key, Order.Value);
        InputComponent->KeyBindings.Add(Press);
        FInputKeyBinding Release(FInputChord(Order.Key), IE_Released);
        Release.KeyDelegate.GetDelegateForManualSet().BindUObject(OrderInput.Get(), &USkirmishOrderInputComponent::ReleaseOrder, Order.Key);
        InputComponent->KeyBindings.Add(Release);
    }
    InputComponent->BindKey(EKeys::C, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::ChargeSelected);
    // Placed orders: press, drag, release. The pad's trigger does the same from HandleGamepadKey.
    const TPair<FKey, EOrderVerb> Placed[] = { { EKeys::RightMouseButton, EOrderVerb::Smart },
        { EKeys::Gamepad_FaceButton_Left, EOrderVerb::Smart }, { EKeys::Gamepad_DPad_Up, EOrderVerb::AttackMove } };
    for (const TPair<FKey, EOrderVerb>& Order : Placed)
    {
        FInputKeyBinding Press(FInputChord(Order.Key), IE_Pressed);
        Press.KeyDelegate.GetDelegateForManualSet().BindUObject(OrderInput.Get(), &USkirmishOrderInputComponent::PressOrder, Order.Key, Order.Value);
        InputComponent->KeyBindings.Add(Press);
        FInputKeyBinding Release(FInputChord(Order.Key), IE_Released);
        Release.KeyDelegate.GetDelegateForManualSet().BindUObject(OrderInput.Get(), &USkirmishOrderInputComponent::ReleaseOrder, Order.Key);
        InputComponent->KeyBindings.Add(Release);
    }
    InputComponent->BindKey(EKeys::X, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::StopSelected);
    InputComponent->BindKey(EKeys::Gamepad_DPad_Left, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::StopSelected);
    InputComponent->BindKey(EKeys::F, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::FollowCommander);
    InputComponent->BindKey(EKeys::Gamepad_FaceButton_Top, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::FollowCommander);
    InputComponent->BindKey(EKeys::H, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::ToggleHoldFire);
    InputComponent->BindKey(EKeys::G, IE_Pressed, Sandbox.Get(), &USandboxTestComponent::ToggleShowHidden);
    const TPair<FKey, ESandboxCircles> CircleKeys[] = { { EKeys::U, ESandboxCircles::Mine }, { EKeys::I, ESandboxCircles::Enemies },
        { EKeys::O, ESandboxCircles::All }, { EKeys::P, ESandboxCircles::None } };
    for (const TPair<FKey, ESandboxCircles>& Choice : CircleKeys)
    {
        FInputKeyBinding Binding(FInputChord(Choice.Key), IE_Pressed);
        Binding.KeyDelegate.GetDelegateForManualSet().BindUObject(Sandbox.Get(), &USandboxTestComponent::ShowCircles, Choice.Value);
        InputComponent->KeyBindings.Add(Binding);
    }
    InputComponent->BindKey(EKeys::Z, IE_Pressed, Alerts.Get(), &USkirmishAlertComponent::LookAtLatest);
    InputComponent->BindKey(EKeys::K, IE_Pressed, this, &ASkirmishController::KeysPressed);
    InputComponent->BindKey(EKeys::Escape, IE_Pressed, this, &ASkirmishController::CancelPressed).bExecuteWhenPaused = true;
    InputComponent->BindKey(EKeys::Enter, IE_Pressed, this, &ASkirmishController::BuilderStartPressed);
    InputComponent->BindKey(EKeys::R, IE_Pressed, Sandbox.Get(), &USandboxTestComponent::RestartSandboxTest);
    InputComponent->BindKey(EKeys::BackSpace, IE_Pressed, Builder.Get(), &USkirmishTeamBuilderComponent::BuilderRemoveLast);
    // Gamepad Menu (Start): starts the match from the builder, opens the menu in a match. One handler, so a single press never does both.
    InputComponent->BindKey(EKeys::Gamepad_Special_Right, IE_Pressed, this, &ASkirmishController::GamepadMenuPressed).bExecuteWhenPaused = true;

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
    if (!BindMatch()) { return true; }   // a guest that has not been sent the match yet, or lost it
    // While paused waiting for a dropped guest (or counting down), only the match menu keys act.
    if (GetWorld()->IsPaused() && !Flow->bMatchMenu
        && Params.Key != EKeys::Escape && Params.Key != EKeys::Gamepad_Special_Right) { return true; }
    static const bool bLogInput = FParse::Param(FCommandLine::Get(), TEXT("SandboxLogInput"));
    if (bLogInput && Params.Key.IsGamepadKey())
    {
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_INPUT key %s event %d amount %.2f"), *Params.Key.ToString(), static_cast<int32>(Params.Event), Params.AmountDepressed);
    }
    // Still down from the menu it closed: the engine would take the repeat for a press, and open the menu again (or crouch).
    if (Params.Event == IE_Repeat && !IsInputKeyDown(Params.Key)
        && (Params.Key == EKeys::Escape || Params.Key == EKeys::Gamepad_Special_Right || Params.Key == EKeys::Gamepad_FaceButton_Right)) { return true; }
    OrderInput->NoteButton(Params.Key, Params.Event);
    // Read by the viewport right after this call, when it captures the mouse for the press.
    if (View->IsTacticalView() && Params.Key.IsMouseButton() && Params.Event == IE_Pressed)
    {
        const ULocalPlayer* Local = GetLocalPlayer();
        if (Local && Local->ViewportClient) { Local->ViewportClient->SetHideCursorDuringCapture(Params.Key == EKeys::MiddleMouseButton); }
    }
    Gamepad->NoteInput(Params.Key, Params.Event, Params.AmountDepressed);
    if (Params.Key.IsGamepadKey() && (Params.Event == IE_Pressed || Params.Event == IE_Released)
        && Gamepad->HandleGamepadKey(Params.Key, Params.Event == IE_Pressed)) { return true; }
    return Super::InputKey(Params);
}

void ASkirmishController::TakeSides(const TArray<ASkirmishCharacter*>& InSquad, const FArmyTeam* Picked)
{
    if (Picked) { Builder->SetTeam(*Picked); }
    // Facing the other end; SetSquad sets the pitch.
    SetControlRotation(FRotator(0.f, Match->GetLocalSide() == 0 ? 0.f : 180.f, 0.f));
    Selection->SetSquad(InSquad);
}

void ASkirmishController::PlayerTick(float DeltaTime)
{
    if (!BindMatch()) { return; }
    Link->Follow();
    Flow->FollowInvite();
    FSkirmishLaunchOptions::TickNet(*this);
    if (GetWorld()->IsPaused())
    {
        Super::PlayerTick(DeltaTime);
        return;
    }
    // Before input is processed: a capture this frame brings a jump of the cursor with it.
    const ULocalPlayer* Local = GetLocalPlayer();
    const FViewport* Viewport = Local && Local->ViewportClient ? Local->ViewportClient->Viewport : nullptr;
    // With a cursor every click captures and releases; only the capture that follows it brings a jump.
    View->TickMouseSettle(DeltaTime, !View->IsTacticalView() && (!Viewport || Viewport->HasMouseCapture()));
    Super::PlayerTick(DeltaTime);
    Selection->HandleLosses();
    if (Flow->Step == ESkirmishStep::Match)
    {
        Match->Advance(DeltaTime);
        Alerts->Advance();
    }
    View->UpdateGroupCamera(DeltaTime);
    Arranger->Track();
    OrderInput->UpdateOrderPreview();
    Gamepad->TickCursorQuiet(DeltaTime);
    FVector2D Cursor;
    if ((View->IsTacticalView() || !Flow->IsPlaying()) && !Gamepad->IsCursorQuiet() && GetMousePosition(Cursor.X, Cursor.Y)) { Gamepad->NoteCursor(Cursor); }
    // No cursor during a drag, however the mouse came to be captured.
    // None for a controller either: it aims with the screen centre.
    if (Flow->IsOrdering()) { CurrentMouseCursor = Gamepad->IsUsingGamepad() || (View->IsOrbiting()) ? EMouseCursor::None : EMouseCursor::Default; }
}

void ASkirmishController::FlushPressedKeys()
{
    View->DropMiddle();   // before the simulated releases arrive
    OrderInput->DropGestures();
    Arranger->ForgetGesture();
    // The simulated releases do not reach the bindings of these.
    StopCrouch();
    StopJump();
    Super::FlushPressedKeys();
}

void ASkirmishController::MoveForward(float Value)
{
    if (Flow->IsArranging() && !Flow->bMatchMenu) { Arranger->PanArrange(FVector2D(Value, 0.0)); }
    Walk(EAxis::X, Value);
}

void ASkirmishController::MoveRight(float Value)
{
    if (Flow->IsArranging() && !Flow->bMatchMenu) { Arranger->PanArrange(FVector2D(0.0, Value)); }
    Walk(EAxis::Y, Value);
}

void ASkirmishController::Walk(EAxis::Type Axis, float Value)
{
    if (Gamepad->IsWheelOpen() || Flow->bMatchMenu || Flow->IsArranging() || Selection->IsControlReleased()) { return; }
    UGroupCommandComponent& Commands = *Match->GetSideCommands(Match->GetLocalSide());
    // A key is 1; this little is a stick at rest drifting, which takes nothing over. Before looking for the pawn: a
    // guest whose figure the host drives has none, and must still be able to take it back.
    if (FMath::Abs(Value) > 0.15f) { Commands.NotifyControlledMove(GetWorld()->GetTimeSeconds()); }
    if (APawn* Body = Commands.IsControlledInHand() ? GetPawn() : nullptr)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Body->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(Axis), Value);
    }
}

// In a match the number keys select groups. In the team builder keys 1-9 buy from the Army's list (Shift removes).
void ASkirmishController::NumberKey(int32 Number)
{
    const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
    if (Flow->Step == ESkirmishStep::Builder)
    {
        Builder->BuyByNumber(Number, bShift);
        return;
    }
    Selection->TapNumber(Number, bShift, GetWorld()->GetTimeSeconds());
}

ACharacter* ASkirmishController::BodyInHand() const
{
    return Flow->IsArranging() || Selection->IsControlReleased() || !Match->GetCommands()->IsControlledInHand() ? nullptr : Cast<ACharacter>(GetPawn());
}

void ASkirmishController::StartJump() { if (ACharacter* Body = BodyInHand()) { Body->Jump(); } }
void ASkirmishController::StopJump() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->StopJumping(); } }
void ASkirmishController::StartCrouch() { if (ACharacter* Body = BodyInHand()) { Body->Crouch(); } }
void ASkirmishController::StopCrouch() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->UnCrouch(); } }


void ASkirmishController::GamepadMenuPressed()
{
    if (Flow->Step == ESkirmishStep::Builder || Flow->IsArranging()) { BuilderStartPressed(); }
    else if (Flow->bMatchMenu) { Flow->CloseMatchMenu(); }
    else if (Sandbox->IsSandboxHeld()) { Sandbox->BeginSandboxFight(); }
    else { Flow->OpenMatchMenu(); }
}

void ASkirmishController::KeysPressed()
{
    if (ASkirmishHUD* Screen = GetHUD<ASkirmishHUD>()) { Screen->ToggleKeys(); }
}

void ASkirmishController::CancelPressed()
{
    if (Arranger->HasGesture())
    {
        Arranger->DropArrangeGesture(true);
        OrderInput->DropGestures();
        return;
    }
    if (Flow->Step != ESkirmishStep::Match && !Flow->IsArranging())
    {
        Flow->MenuBack();
        return;
    }
    if (OrderInput->IsGesturing() || OrderInput->IsArmed() || View->IsMiddleDown())
    {
        OrderInput->DropAll();
        View->DropMiddle();
        return;
    }
    if (Selection->HasSelection()) { Selection->ClearRecipients(); }
    else if (Flow->IsArranging()) { Arranger->LeaveArranging(); }
    else { Flow->OpenMatchMenu(); }
}

void ASkirmishController::BuilderStartPressed()
{
    if (Sandbox->IsSandboxHeld()) { Sandbox->BeginSandboxFight(); }
    else if (Flow->IsArranging()) { Arranger->BeginMatch(); }
    else { Builder->BuilderStart(); }
}
