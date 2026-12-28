#include "Player/SandboxMenu.h"
#include "Player/SandboxController.h"
#include "Match/SandboxGameMode.h"
#include "Map/GeneratedMap.h"
#include "UI/SandboxBuilderWidget.h"
#include "UI/SandboxMenuWidgets.h"
#include "UI/SandboxSetupWidget.h"
#include "Blueprint/UserWidget.h"

// The rest of ASandboxController: the steps before a match.

void ASandboxController::LeaveMatch()
{
    CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    ForgetCursor();
    Outcome = EArmyOutcome::Ongoing;
    EndSandboxTest();
    if (ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr)
    {
        Mode->ClearDummies();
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

void ASandboxController::ShowScreen()
{
    if (MenuScreen)
    {
        MenuScreen->RemoveFromParent();
        MenuScreen = nullptr;
    }
    const TCHAR* Asset = CurrentStep == ESandboxStep::MainMenu ? TEXT("WBP_MainMenu")
        : CurrentStep == ESandboxStep::NewGame ? TEXT("WBP_NewGame")
        : CurrentStep == ESandboxStep::Builder ? TEXT("WBP_Builder")
        : CurrentStep == ESandboxStep::Arrange ? TEXT("WBP_Arrange")
        : CurrentStep == ESandboxStep::Result ? TEXT("WBP_Result")
        : CurrentStep == ESandboxStep::SandboxSetup ? TEXT("WBP_Sandbox")
        : bMatchMenu ? TEXT("WBP_MatchMenu") : nullptr;
    if (!Asset || !GetLocalPlayer()) { return; }
    UClass* Class = LoadClass<USandboxScreenWidget>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (Class) { MenuScreen = CreateWidget<USandboxScreenWidget>(this, Class); }
    if (!MenuScreen || !MenuScreen->IsComplete())
    {
        MenuScreen = nullptr;
        // Without its screen a menu step would leave the player with nothing to press.
        UE_LOG(LogTemp, Warning, TEXT("SANDBOX_MENU missing %s: run scripts/ue py scripts/create_hud_assets.py"), Asset);
        if (bMatchMenu) { CloseMatchMenu(); }
        // Arranging can still be done without its screen: Enter starts and Esc goes back.
        else if (CurrentStep != ESandboxStep::Builder && CurrentStep != ESandboxStep::Arrange) { EnterTeamBuilder(); }
        return;
    }
    if (USandboxBuilderWidget* Builder = Cast<USandboxBuilderWidget>(MenuScreen)) { Builder->SetController(this); }
    if (USandboxNewGameWidget* NewGame = Cast<USandboxNewGameWidget>(MenuScreen)) { NewGame->SetController(this); }
    if (USandboxMatchMenuWidget* Menu = Cast<USandboxMatchMenuWidget>(MenuScreen)) { Menu->SetController(this); }
    if (USandboxResultWidget* Result = Cast<USandboxResultWidget>(MenuScreen)) { Result->SetController(this); }
    if (USandboxArrangeWidget* Arrange = Cast<USandboxArrangeWidget>(MenuScreen)) { Arrange->SetController(this); }
    if (USandboxSetupWidget* Setup = Cast<USandboxSetupWidget>(MenuScreen)) { Setup->SetController(this); }
    MenuScreen->AddToViewport(10);
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MENU %s"), Asset);
}

void ASandboxController::EnterMainMenu()
{
    KeptEnemy.Reset();
    CurrentStep = ESandboxStep::MainMenu;
    LeaveMatch();
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (bCourseShown && Mode)
    {
        bCourseShown = false;
        Mode->NewPreviewMap();
    }
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASandboxController::OpenMenuForShot(const FString& Name)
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
    else if (USandboxMainMenuWidget* Main = Cast<USandboxMainMenuWidget>(MenuScreen))
    {
        if (Name == TEXT("Settings")) { Main->OpenSettings(); }
        else if (Name == TEXT("Quit")) { Main->AskToQuit(); }
    }
}

void ASandboxController::EnterNewGame()
{
    // From the main menu the map is new; coming back from the builder keeps the one shown.
    const bool bFresh = CurrentStep == ESandboxStep::MainMenu;
    CurrentStep = ESandboxStep::NewGame;
    LeaveMatch();
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (bFresh && Mode) { Mode->NewPreviewMap(); }
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASandboxController::ContinueToBuilder()
{
    if (CurrentStep != ESandboxStep::NewGame) { return; }
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (Mode && GetPreviewSeed() != 0) { Mode->SetNextSeed(GetPreviewSeed()); }
    EnterTeamBuilder();
}

void ASandboxController::RegenerateMap()
{
    if (CurrentStep != ESandboxStep::NewGame || !CanRegenerate()) { return; }
    GetWorld()->GetAuthGameMode<ASandboxGameMode>()->NewPreviewMap();
}

bool ASandboxController::CanRegenerate() const
{
    const ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    return Mode && !Mode->HasFixedSeed() && GetPreviewSeed() != 0;
}

int32 ASandboxController::GetPreviewSeed() const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    return Map && Map->GetPlan().SizeCm > 0.f ? Map->GetPlan().Seed : 0;
}

void ASandboxController::MenuBack()
{
    if (CurrentStep == ESandboxStep::NewGame) { EnterMainMenu(); }
    else if (CurrentStep == ESandboxStep::Builder) { EnterNewGame(); }
    else if (CurrentStep == ESandboxStep::SandboxSetup) { EnterMainMenu(); }
}

void ASandboxController::OpenMatchMenu()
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

void ASandboxController::CloseMatchMenu()
{
    if (!bMatchMenu) { return; }
    bMatchMenu = false;
    ShowScreen();
    SetCursorMode(bTactical);
}
