#include "UI/SkirmishScreenComponent.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "UI/SandboxSetupWidget.h"
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishMatchScreens.h"
#include "UI/SkirmishMenuWidgets.h"

APlayerController& USkirmishScreenComponent::PC() const { return *CastChecked<APlayerController>(GetOwner()); }

void USkirmishScreenComponent::ShowScreen()
{
    USkirmishFlowComponent& Flow = *GetOwner()->FindComponentByClass<USkirmishFlowComponent>();
    USkirmishTeamBuilderComponent& Builder = *GetOwner()->FindComponentByClass<USkirmishTeamBuilderComponent>();
    if (MenuScreen)
    {
        MenuScreen->RemoveFromParent();
        MenuScreen = nullptr;
    }
    const TCHAR* Asset = Flow.Step == ESkirmishStep::MainMenu ? TEXT("WBP_MainMenu")
        : Flow.Step == ESkirmishStep::NewGame ? TEXT("WBP_NewGame")
        : Flow.Step == ESkirmishStep::Builder ? TEXT("WBP_Builder")
        : Flow.Step == ESkirmishStep::Arrange && !Flow.bMatchMenu ? TEXT("WBP_Arrange")
        : Flow.Step == ESkirmishStep::Result ? TEXT("WBP_Result")
        : Flow.Step == ESkirmishStep::SandboxSetup ? TEXT("WBP_Sandbox")
        : Flow.bMatchMenu ? TEXT("WBP_MatchMenu") : nullptr;
    // Without the builder's screen its keys still work through the game's own input.
    const auto KeysWithoutBuilder = [this, &Flow]
    {
        if (Flow.Step != ESkirmishStep::Builder || MenuScreen) { return; }
        FInputModeGameAndUI Mode;
        Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
        PC().SetInputMode(Mode);
    };
    if (!Asset || !PC().GetLocalPlayer()) { KeysWithoutBuilder(); return; }
    UClass* Class = LoadClass<USkirmishScreenWidget>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (Class) { MenuScreen = CreateWidget<USkirmishScreenWidget>(&PC(), Class); }
    if (!MenuScreen || !MenuScreen->IsComplete())
    {
        MenuScreen = nullptr;
        // Without its screen a menu step would leave the player with nothing to press.
        UE_LOG(LogTemp, Warning, TEXT("SANDBOX_MENU missing %s: run scripts/ue py scripts/create_hud_assets.py"), Asset);
        if (Flow.bMatchMenu) { Flow.CloseMatchMenu(); }
        // Arranging can still be done without its screen: Enter starts and Esc goes back.
        else if (Flow.Step != ESkirmishStep::Builder && Flow.Step != ESkirmishStep::Arrange) { Builder.EnterTeamBuilder(); }
        KeysWithoutBuilder();
        return;
    }
    if (USkirmishBuilderWidget* BuilderScreen = Cast<USkirmishBuilderWidget>(MenuScreen)) { BuilderScreen->SetController(&PC()); }
    if (USkirmishNewGameWidget* NewGame = Cast<USkirmishNewGameWidget>(MenuScreen)) { NewGame->SetController(&PC()); }
    if (USkirmishMatchMenuWidget* Menu = Cast<USkirmishMatchMenuWidget>(MenuScreen)) { Menu->SetController(&PC()); }
    if (USkirmishResultWidget* Result = Cast<USkirmishResultWidget>(MenuScreen)) { Result->SetController(&PC()); }
    if (USkirmishArrangeWidget* Arrange = Cast<USkirmishArrangeWidget>(MenuScreen)) { Arrange->SetController(&PC()); }
    if (USandboxSetupWidget* Setup = Cast<USandboxSetupWidget>(MenuScreen)) { Setup->SetController(&PC()); }
    MenuScreen->AddToViewport(10);
    if (USkirmishMainMenuWidget* Main = Cast<USkirmishMainMenuWidget>(MenuScreen))
    {
        const FString Why = USkirmishFarewell::Take(*this);
        if (!Why.IsEmpty())
        {
            Main->Tell(Why);
            UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET told: %s"), *Why);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MENU %s"), Asset);
}

void USkirmishScreenComponent::OpenMenuForShot(const FString& Name)
{
    USkirmishFlowComponent& Flow = *GetOwner()->FindComponentByClass<USkirmishFlowComponent>();
    USkirmishTeamBuilderComponent& Builder = *GetOwner()->FindComponentByClass<USkirmishTeamBuilderComponent>();
    USkirmishArrangeComponent& Arranger = *GetOwner()->FindComponentByClass<USkirmishArrangeComponent>();
    Flow.EnterMainMenu();
    if (Name == TEXT("NewGame")) { Flow.EnterNewGame(); }
    else if (Name == TEXT("Sandbox")) { GetOwner()->FindComponentByClass<USandboxTestComponent>()->EnterSandboxSetup(); }
    else if (Name == TEXT("Arrange"))
    {
        Flow.EnterNewGame();
        Flow.ContinueToBuilder();
        // A few Groups, so that there is something to arrange.
        for (const TCHAR* Unit : { TEXT("Guards"), TEXT("Warriors"), TEXT("Archers"), TEXT("Riders") }) { Builder.BuilderAdd(Unit); }
        Builder.BuilderStart();
    }
    else if (Name == TEXT("Builder")) { Flow.EnterNewGame(); Flow.ContinueToBuilder(); }
    else if (Name == TEXT("MatchMenu") || Name == TEXT("Result"))
    {
        Flow.EnterNewGame();
        Flow.ContinueToBuilder();
        Builder.BuilderStart();
        Arranger.BeginMatch();
        if (Name == TEXT("Result")) { Flow.GiveUp(); }
        else { Flow.OpenMatchMenu(); }
    }
    else if (USkirmishMainMenuWidget* Main = Cast<USkirmishMainMenuWidget>(MenuScreen))
    {
        if (Name == TEXT("Settings")) { Main->OpenSettings(); }
        else if (Name == TEXT("Quit")) { Main->AskToQuit(); }
    }
}
