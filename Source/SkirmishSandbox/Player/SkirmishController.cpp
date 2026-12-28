#include "Player/SkirmishController.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishNoticeComponent.h"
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
    Roster = CreateDefaultSubobject<USkirmishRosterComponent>(TEXT("Roster"));
    EnemyRoster = CreateDefaultSubobject<USkirmishRosterComponent>(TEXT("EnemyRoster"));
    Posts = CreateDefaultSubobject<USandboxPostsComponent>(TEXT("Posts"));
    Commands = CreateDefaultSubobject<UGroupCommandComponent>(TEXT("Commands"));
    EnemyCommands = CreateDefaultSubobject<UGroupCommandComponent>(TEXT("EnemyCommands"));
    Battle = CreateDefaultSubobject<USkirmishBattleComponent>(TEXT("Battle"));
    Sight = CreateDefaultSubobject<USkirmishSightComponent>(TEXT("Sight"));
    Match = CreateDefaultSubobject<USkirmishMatchComponent>(TEXT("Match"));
    Flow = CreateDefaultSubobject<USkirmishFlowComponent>(TEXT("Flow"));
    View = CreateDefaultSubobject<USkirmishViewComponent>(TEXT("View"));
    Gamepad = CreateDefaultSubobject<USkirmishGamepadComponent>(TEXT("Gamepad"));
    Selection = CreateDefaultSubobject<USkirmishSelectionComponent>(TEXT("Selection"));
    Notices = CreateDefaultSubobject<USkirmishNoticeComponent>(TEXT("Notices"));
    OrderInput = CreateDefaultSubobject<USkirmishOrderInputComponent>(TEXT("OrderInput"));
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
    Sight->OnNewEnemy.AddUObject(Notices.Get(), &USkirmishNoticeComponent::NoteEnemySighted);
    Selection->OnOneUnitTab.BindUObject(this, &ASkirmishController::ToggleSandboxControl);
    View->OnTacticalChanged.AddUObject(OrderInput.Get(), &USkirmishOrderInputComponent::DropGestures);
    Gamepad->OnWheelOpened.AddUObject(OrderInput.Get(), &USkirmishOrderInputComponent::DropGestures);
    View->OnOverviewZoom.AddUObject(this, &ASkirmishController::ZoomArrange);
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
    // In a match: Esc cancels, clears or opens the menu; the left button attacks, and selects in tactical view.
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Pressed, OrderInput.Get(), &USkirmishOrderInputComponent::SelectPressed);
    InputComponent->BindKey(EKeys::LeftMouseButton, IE_Released, OrderInput.Get(), &USkirmishOrderInputComponent::SelectReleased);
    // Placed orders: press, drag, release. The pad's trigger does the same from HandleGamepadKey.
    const TPair<FKey, EOrderVerb> Placed[] = { { EKeys::RightMouseButton, EOrderVerb::Smart }, { EKeys::E, EOrderVerb::AttackMove },
        { EKeys::C, EOrderVerb::Defend }, { EKeys::V, EOrderVerb::Scout },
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
    if (Picked) { SetTeam(*Picked); }
    SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Selection->SetSquad(InSquad);
}

void ASkirmishController::PlayerTick(float DeltaTime)
{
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
    }
    View->UpdateGroupCamera(DeltaTime);
    FVector Pointed;
    FVector2D Mouse;
    if (Gesture.IsSet() && GetMousePosition(Mouse.X, Mouse.Y) && ArrangePoint(Mouse, Pointed)) { ArrangeDrag(Pointed); }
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
    Gesture.Reset();
    // The simulated releases do not reach the bindings of these.
    StopCrouch();
    StopJump();
    Super::FlushPressedKeys();
}

void ASkirmishController::MoveForward(float Value)
{
    if (Flow->IsArranging() && !Flow->bMatchMenu) { PanArrange(FVector2D(Value, 0.0)); }
    APawn* Pawn = Gamepad->IsWheelOpen() || Flow->bMatchMenu || Flow->IsArranging() || Selection->IsControlReleased() ? nullptr : GetPawn();
    if (Pawn)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::X), Value);
    }
}

void ASkirmishController::MoveRight(float Value)
{
    if (Flow->IsArranging() && !Flow->bMatchMenu) { PanArrange(FVector2D(0.0, Value)); }
    APawn* Pawn = Gamepad->IsWheelOpen() || Flow->bMatchMenu || Flow->IsArranging() || Selection->IsControlReleased() ? nullptr : GetPawn();
    if (Pawn)
    {
        const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
        Pawn->AddMovementInput(FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y), Value);
    }
}

// In a match the number keys select groups. In the team builder keys 1-9 buy from the Army's list (Shift removes).
void ASkirmishController::NumberKey(int32 Number)
{
    const bool bShift = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
    if (Flow->Step == ESkirmishStep::Builder)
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
    Selection->TapNumber(Number, bShift, GetWorld()->GetTimeSeconds());
}

void ASkirmishController::StartJump() { if (ACharacter* Body = Flow->IsArranging() || Selection->IsControlReleased() ? nullptr : Cast<ACharacter>(GetPawn())) { Body->Jump(); } }
void ASkirmishController::StopJump() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->StopJumping(); } }
void ASkirmishController::StartCrouch() { if (ACharacter* Body = Flow->IsArranging() || Selection->IsControlReleased() ? nullptr : Cast<ACharacter>(GetPawn())) { Body->Crouch(); } }
void ASkirmishController::StopCrouch() { if (ACharacter* Body = Cast<ACharacter>(GetPawn())) { Body->UnCrouch(); } }

void ASkirmishController::EnterTeamBuilder()
{
    Flow->Step = ESkirmishStep::Builder;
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
    return Flow->Step == ESkirmishStep::Builder && Team.TryAdd(UArmyRulesSettings::GetRules(), Unit);
}

bool ASkirmishController::BuilderRemove(FName Unit)
{
    return Flow->Step == ESkirmishStep::Builder && Team.Remove(Unit);
}

void ASkirmishController::BuilderRemoveLast()
{
    if (Flow->Step == ESkirmishStep::Builder && Team.Units.Num() > 0) { Team.Units.Pop(); }
}

void ASkirmishController::SetTeam(const FArmyTeam& InTeam)
{
    Team = InTeam;
    CurrentArmy = InTeam.Army;
}

bool ASkirmishController::BuilderStart()
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    if (Flow->Step != ESkirmishStep::Builder || !Rules.Validate() || !Team.Validate(Rules)) { return false; }
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (!Field) { return false; }
    return StartMatch();
}

bool ASkirmishController::StartMatch()
{
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (!Field) { return false; }
    Flow->Step = ESkirmishStep::Arrange;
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
    View->SetCursorMode(true);
    return true;
}

void ASkirmishController::OnMatchOver(ESkirmishOutcome Result)
{
    if (Flow->Step != ESkirmishStep::Match) { return; }
    // A sandbox fight has no result screen: it says how to go again, once.
    if (IsSandboxTest())
    {
        if (!bSandboxOver)
        {
            bSandboxOver = true;
            if (FightStart.IsSet()) { FightEnd = GetWorld()->GetTimeSeconds(); }
            bool bLeft = false;
            for (int32 Group = 0; Group < Commands->GetRoster()->GetGroupCount(); ++Group) { bLeft |= Commands->GetRoster()->GetAnchor(Group) != nullptr; }
            Notices->Notify(bLeft ? TEXT("All enemies down \u2014 R to restart") : TEXT("Your unit is down \u2014 R to restart"));
        }
        return;
    }
    EndMatch(Result);
}

void ASkirmishController::GiveUp()
{
    if (Flow->Step == ESkirmishStep::Match) { EndMatch(ESkirmishOutcome::SecondWins); }
}

void ASkirmishController::Rematch()
{
    if (Flow->Step == ESkirmishStep::Result) { StartMatch(); }
}

void ASkirmishController::EndMatch(ESkirmishOutcome Result)
{
    Match->SetOutcome(Result);
    View->EndPeek();
    OrderInput->DropGestures();
    View->DropMiddle();
    Gamepad->CloseWheel();
    OrderInput->DropPreview();
    Flow->bMatchMenu = false;
    Selection->ClearRecipients();
    Flow->Step = ESkirmishStep::Result;
    CurrentMouseCursor = EMouseCursor::Default;
    Gamepad->ForgetCursor();
    bShowMouseCursor = true;
    SetIgnoreLookInput(true);
    SetInputMode(FInputModeUIOnly());
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MATCH over: %s"), Result == ESkirmishOutcome::FirstWins ? TEXT("victory")
        : Result == ESkirmishOutcome::SecondWins ? TEXT("defeat") : TEXT("draw"));
    ShowScreen();
}

void ASkirmishController::ReturnToTeamBuilder()
{
    if (Flow->Step == ESkirmishStep::Match) { EnterTeamBuilder(); }
}

void ASkirmishController::GamepadMenuPressed()
{
    if (Flow->Step == ESkirmishStep::Builder || Flow->IsArranging()) { BuilderStartPressed(); }
    else if (Flow->bMatchMenu) { CloseMatchMenu(); }
    else if (IsSandboxHeld()) { BeginSandboxFight(); }
    else { OpenMatchMenu(); }
}

void ASkirmishController::CancelPressed()
{
    if (Gesture.IsSet())
    {
        DropArrangeGesture(true);
        OrderInput->DropGestures();
        return;
    }
    if (Flow->Step != ESkirmishStep::Match && !Flow->IsArranging())
    {
        MenuBack();
        return;
    }
    if (OrderInput->IsGesturing() || View->IsMiddleDown())
    {
        OrderInput->DropGestures();
        View->DropMiddle();
        return;
    }
    if (Selection->HasSelection()) { Selection->ClearRecipients(); }
    else if (Flow->IsArranging()) { LeaveArranging(); }
    else { OpenMatchMenu(); }
}
