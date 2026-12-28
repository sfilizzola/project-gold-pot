#include "Player/SkirmishMenu.h"
#include "Player/SkirmishController.h"
#include "Match/SkirmishGameMode.h"
#include "Map/GeneratedMap.h"
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishMenuWidgets.h"
#include "UI/SandboxSetupWidget.h"
#include "Blueprint/UserWidget.h"

// The rest of ASkirmishController: the steps before a match.

void ASkirmishController::LeaveMatch()
{
    CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    ForgetCursor();
    Match->SetOutcome(ESkirmishOutcome::Ongoing);
    EndSandboxTest();
    if (ASkirmishGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASkirmishGameMode>() : nullptr)
    {
        Mode->ClearCharacters();
        Mode->EnsureBackdrop();
        Mode->FocusBuilderCamera(this);
    }
    Squad.Reset();
    Commands->SetCharacters({});
    EnemyCommands->SetCharacters({});
    bWheel = false;
    bOrdering = false;
    bSelecting = false;
    bHasPreview = false;
    bMatchMenu = false;
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    SpawnCommander = INDEX_NONE;
    LastTap = INDEX_NONE;
    CommandMask = 0;
    bRecentering = false;
    ResetViewMode();
    UnPossess();
    // The engine counts these calls; screens follow one another, so start from none.
    ResetIgnoreLookInput();
    SetIgnoreLookInput(true);
    bShowMouseCursor = true;
}

void ASkirmishController::ShowScreen()
{
    if (MenuScreen)
    {
        MenuScreen->RemoveFromParent();
        MenuScreen = nullptr;
    }
    const TCHAR* Asset = CurrentStep == ESkirmishStep::MainMenu ? TEXT("WBP_MainMenu")
        : CurrentStep == ESkirmishStep::NewGame ? TEXT("WBP_NewGame")
        : CurrentStep == ESkirmishStep::Builder ? TEXT("WBP_Builder")
        : CurrentStep == ESkirmishStep::Arrange ? TEXT("WBP_Arrange")
        : CurrentStep == ESkirmishStep::Result ? TEXT("WBP_Result")
        : CurrentStep == ESkirmishStep::SandboxSetup ? TEXT("WBP_Sandbox")
        : bMatchMenu ? TEXT("WBP_MatchMenu") : nullptr;
    if (!Asset || !GetLocalPlayer()) { return; }
    UClass* Class = LoadClass<USkirmishScreenWidget>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (Class) { MenuScreen = CreateWidget<USkirmishScreenWidget>(this, Class); }
    if (!MenuScreen || !MenuScreen->IsComplete())
    {
        MenuScreen = nullptr;
        // Without its screen a menu step would leave the player with nothing to press.
        UE_LOG(LogTemp, Warning, TEXT("SANDBOX_MENU missing %s: run scripts/ue py scripts/create_hud_assets.py"), Asset);
        if (bMatchMenu) { CloseMatchMenu(); }
        // Arranging can still be done without its screen: Enter starts and Esc goes back.
        else if (CurrentStep != ESkirmishStep::Builder && CurrentStep != ESkirmishStep::Arrange) { EnterTeamBuilder(); }
        return;
    }
    if (USkirmishBuilderWidget* Builder = Cast<USkirmishBuilderWidget>(MenuScreen)) { Builder->SetController(this); }
    if (USkirmishNewGameWidget* NewGame = Cast<USkirmishNewGameWidget>(MenuScreen)) { NewGame->SetController(this); }
    if (USkirmishMatchMenuWidget* Menu = Cast<USkirmishMatchMenuWidget>(MenuScreen)) { Menu->SetController(this); }
    if (USkirmishResultWidget* Result = Cast<USkirmishResultWidget>(MenuScreen)) { Result->SetController(this); }
    if (USkirmishArrangeWidget* Arrange = Cast<USkirmishArrangeWidget>(MenuScreen)) { Arrange->SetController(this); }
    if (USandboxSetupWidget* Setup = Cast<USandboxSetupWidget>(MenuScreen)) { Setup->SetController(this); }
    MenuScreen->AddToViewport(10);
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MENU %s"), Asset);
}

void ASkirmishController::EnterMainMenu()
{
    KeptEnemy.Reset();
    CurrentStep = ESkirmishStep::MainMenu;
    LeaveMatch();
    ASkirmishGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASkirmishGameMode>() : nullptr;
    if (bCourseShown && Mode)
    {
        bCourseShown = false;
        Mode->NewPreviewMap();
    }
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASkirmishController::OpenMenuForShot(const FString& Name)
{
    EnterMainMenu();
    if (Name == TEXT("NewGame")) { EnterNewGame(); }
    else if (Name == TEXT("Sandbox")) { EnterSandboxSetup(); }
    else if (Name == TEXT("Arrange"))
    {
        EnterNewGame();
        ContinueToBuilder();
        // A few Groups, so that there is something to arrange.
        for (const TCHAR* Unit : { TEXT("Guards"), TEXT("Warriors"), TEXT("Archers"), TEXT("Riders") }) { BuilderAdd(Unit); }
        BuilderStart();
    }
    else if (Name == TEXT("Builder")) { EnterNewGame(); ContinueToBuilder(); }
    else if (Name == TEXT("MatchMenu") || Name == TEXT("Result"))
    {
        EnterNewGame();
        ContinueToBuilder();
        BuilderStart();
        BeginMatch();
        if (Name == TEXT("Result")) { GiveUp(); }
        else { OpenMatchMenu(); }
    }
    else if (USkirmishMainMenuWidget* Main = Cast<USkirmishMainMenuWidget>(MenuScreen))
    {
        if (Name == TEXT("Settings")) { Main->OpenSettings(); }
        else if (Name == TEXT("Quit")) { Main->AskToQuit(); }
    }
}

void ASkirmishController::EnterNewGame()
{
    // From the main menu the map is new; coming back from the builder keeps the one shown.
    const bool bFresh = CurrentStep == ESkirmishStep::MainMenu;
    CurrentStep = ESkirmishStep::NewGame;
    LeaveMatch();
    ASkirmishGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASkirmishGameMode>() : nullptr;
    if (bFresh && Mode) { Mode->NewPreviewMap(); }
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASkirmishController::ContinueToBuilder()
{
    if (CurrentStep != ESkirmishStep::NewGame) { return; }
    ASkirmishGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASkirmishGameMode>() : nullptr;
    if (Mode && GetPreviewSeed() != 0) { Mode->SetNextSeed(GetPreviewSeed()); }
    EnterTeamBuilder();
}

void ASkirmishController::RegenerateMap()
{
    if (CurrentStep != ESkirmishStep::NewGame || !CanRegenerate()) { return; }
    GetWorld()->GetAuthGameMode<ASkirmishGameMode>()->NewPreviewMap();
}

bool ASkirmishController::CanRegenerate() const
{
    const ASkirmishGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASkirmishGameMode>() : nullptr;
    return Mode && !Mode->HasFixedSeed() && GetPreviewSeed() != 0;
}

int32 ASkirmishController::GetPreviewSeed() const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    return Map && Map->GetPlan().SizeCm > 0.f ? Map->GetPlan().Seed : 0;
}

void ASkirmishController::MenuBack()
{
    if (CurrentStep == ESkirmishStep::NewGame) { EnterMainMenu(); }
    else if (CurrentStep == ESkirmishStep::Builder) { EnterNewGame(); }
    else if (CurrentStep == ESkirmishStep::SandboxSetup) { EnterMainMenu(); }
}

void ASkirmishController::OpenMatchMenu()
{
    if (!IsPlaying()) { return; }
    // The releases of keys held now go to the menu, so nothing may wait for one.
    if (TacticalPressedAt.IsSet()) { ExitTacticalView(); }
    bSelecting = false;
    bOrdering = false;
    bMiddleDown = false;
    bWheel = false;
    LastTap = INDEX_NONE;
    bMatchMenu = true;
    CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    ForgetCursor();
    bShowMouseCursor = true;
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASkirmishController::CloseMatchMenu()
{
    if (!bMatchMenu) { return; }
    bMatchMenu = false;
    ShowScreen();
    SetCursorMode(bTactical);
}
