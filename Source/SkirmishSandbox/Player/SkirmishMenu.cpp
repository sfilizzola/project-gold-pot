#include "Player/SkirmishMenu.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishController.h"
#include "Match/SkirmishFieldComponent.h"
#include "Map/GeneratedMap.h"
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishMenuWidgets.h"
#include "UI/SandboxSetupWidget.h"
#include "Blueprint/UserWidget.h"

// The rest of ASkirmishController: the steps before a match.

void ASkirmishController::LeaveMatch()
{
    CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    Gamepad->ForgetCursor();
    Match->SetOutcome(ESkirmishOutcome::Ongoing);
    EndSandboxTest();
    if (USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld()))
    {
        Field->ClearCharacters();
        Field->EnsureBackdrop();
        Field->FocusBuilderCamera(this);
    }
    Squad.Reset();
    Commands->SetCharacters({});
    EnemyCommands->SetCharacters({});
    Gamepad->CloseWheel();
    bOrdering = false;
    bSelecting = false;
    bHasPreview = false;
    Flow->bMatchMenu = false;
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    SpawnCommander = INDEX_NONE;
    LastTap = INDEX_NONE;
    CommandMask = 0;
    View->StopRecentering();
    View->ResetViewMode();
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
    const TCHAR* Asset = Flow->Step == ESkirmishStep::MainMenu ? TEXT("WBP_MainMenu")
        : Flow->Step == ESkirmishStep::NewGame ? TEXT("WBP_NewGame")
        : Flow->Step == ESkirmishStep::Builder ? TEXT("WBP_Builder")
        : Flow->Step == ESkirmishStep::Arrange ? TEXT("WBP_Arrange")
        : Flow->Step == ESkirmishStep::Result ? TEXT("WBP_Result")
        : Flow->Step == ESkirmishStep::SandboxSetup ? TEXT("WBP_Sandbox")
        : Flow->bMatchMenu ? TEXT("WBP_MatchMenu") : nullptr;
    if (!Asset || !GetLocalPlayer()) { return; }
    UClass* Class = LoadClass<USkirmishScreenWidget>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (Class) { MenuScreen = CreateWidget<USkirmishScreenWidget>(this, Class); }
    if (!MenuScreen || !MenuScreen->IsComplete())
    {
        MenuScreen = nullptr;
        // Without its screen a menu step would leave the player with nothing to press.
        UE_LOG(LogTemp, Warning, TEXT("SANDBOX_MENU missing %s: run scripts/ue py scripts/create_hud_assets.py"), Asset);
        if (Flow->bMatchMenu) { CloseMatchMenu(); }
        // Arranging can still be done without its screen: Enter starts and Esc goes back.
        else if (Flow->Step != ESkirmishStep::Builder && Flow->Step != ESkirmishStep::Arrange) { EnterTeamBuilder(); }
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
    Flow->Step = ESkirmishStep::MainMenu;
    LeaveMatch();
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (bCourseShown && Field)
    {
        bCourseShown = false;
        Field->NewPreviewMap();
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
    const bool bFresh = Flow->Step == ESkirmishStep::MainMenu;
    Flow->Step = ESkirmishStep::NewGame;
    LeaveMatch();
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (bFresh && Field) { Field->NewPreviewMap(); }
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASkirmishController::ContinueToBuilder()
{
    if (Flow->Step != ESkirmishStep::NewGame) { return; }
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (Field && GetPreviewSeed() != 0) { Field->SetNextSeed(GetPreviewSeed()); }
    EnterTeamBuilder();
}

void ASkirmishController::RegenerateMap()
{
    if (Flow->Step != ESkirmishStep::NewGame || !CanRegenerate()) { return; }
    USkirmishFieldComponent::Find(GetWorld())->NewPreviewMap();
}

bool ASkirmishController::CanRegenerate() const
{
    const USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    return Field && !Field->HasFixedSeed() && GetPreviewSeed() != 0;
}

int32 ASkirmishController::GetPreviewSeed() const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    return Map && Map->GetPlan().SizeCm > 0.f ? Map->GetPlan().Seed : 0;
}

void ASkirmishController::MenuBack()
{
    if (Flow->Step == ESkirmishStep::NewGame) { EnterMainMenu(); }
    else if (Flow->Step == ESkirmishStep::Builder) { EnterNewGame(); }
    else if (Flow->Step == ESkirmishStep::SandboxSetup) { EnterMainMenu(); }
}

void ASkirmishController::OpenMatchMenu()
{
    if (!Flow->IsPlaying()) { return; }
    // The releases of keys held now go to the menu, so nothing may wait for one.
    View->EndPeek();
    bSelecting = false;
    bOrdering = false;
    View->DropMiddle();
    Gamepad->CloseWheel();
    LastTap = INDEX_NONE;
    Flow->bMatchMenu = true;
    CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    Gamepad->ForgetCursor();
    bShowMouseCursor = true;
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASkirmishController::CloseMatchMenu()
{
    if (!Flow->bMatchMenu) { return; }
    Flow->bMatchMenu = false;
    ShowScreen();
    View->SetCursorMode(View->IsTacticalView());
}
