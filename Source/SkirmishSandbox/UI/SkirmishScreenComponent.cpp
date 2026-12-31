#include "UI/SkirmishScreenComponent.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishNetwork.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "UI/SandboxSetupWidget.h"
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishMatchScreens.h"
#include "UI/SkirmishMenuWidgets.h"
#include "UI/SkirmishNetMenuWidgets.h"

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
        : Flow.Step == ESkirmishStep::HostWait ? TEXT("WBP_HostWait")
        : Flow.Step == ESkirmishStep::Join ? TEXT("WBP_Join")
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
    if (USkirmishHostWaitWidget* Host = Cast<USkirmishHostWaitWidget>(MenuScreen)) { Host->SetController(&PC()); }
    if (USkirmishJoinWidget* Join = Cast<USkirmishJoinWidget>(MenuScreen)) { Join->SetController(&PC()); }
    if (USandboxSetupWidget* Setup = Cast<USandboxSetupWidget>(MenuScreen)) { Setup->SetController(&PC()); }
    MenuScreen->AddToViewport(10);
    if (Flow.Step == ESkirmishStep::MainMenu || Flow.Step == ESkirmishStep::HostWait || Flow.Step == ESkirmishStep::Join)
    {
        const FString Why = USkirmishFarewell::Take(*this);
        if (!Why.IsEmpty())
        {
            MenuScreen->Tell(Why);
            UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET told: %s"), *Why);
        }
    }
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_MENU %s"), Asset);
}

USkirmishPopupWidget* USkirmishScreenComponent::OpenOverlayPopup()
{
    CloseOverlayPopup();
    if (!PC().GetLocalPlayer()) { return nullptr; }
    USkirmishFlowComponent& Flow = *GetOwner()->FindComponentByClass<USkirmishFlowComponent>();
    if (Flow.IsPlaying() || (Flow.IsArranging() && !Flow.bMatchMenu)) { Flow.OpenMatchMenu(); }
    UClass* Class = LoadClass<USkirmishPopupWidget>(nullptr, TEXT("/Game/UI/WBP_MenuPopup.WBP_MenuPopup_C"), nullptr, LOAD_NoWarn | LOAD_Quiet);
    InvitePopup = Class ? CreateWidget<USkirmishPopupWidget>(&PC(), Class) : nullptr;
    if (!InvitePopup || !InvitePopup->IsComplete())
    {
        InvitePopup = nullptr;
        return nullptr;
    }
    InvitePopup->AddToViewport(20);
    return InvitePopup;
}

void USkirmishScreenComponent::CloseOverlayPopup()
{
    if (!InvitePopup) { return; }
    InvitePopup->RemoveFromParent();
    InvitePopup = nullptr;
}

void USkirmishScreenComponent::ShowInviteAsk()
{
    USkirmishPopupWidget* Popup = OpenOverlayPopup();
    if (!Popup) { return; }
    Popup->OnConfirm.BindWeakLambda(this, [this]()
    {
        CloseOverlayPopup();
        GetOwner()->FindComponentByClass<USkirmishFlowComponent>()->AnswerInvite(true);
    });
    Popup->OnClosed.BindWeakLambda(this, [this]()
    {
        CloseOverlayPopup();
        GetOwner()->FindComponentByClass<USkirmishFlowComponent>()->AnswerInvite(false);
    });
    Popup->Open(FText::FromString(TEXT("Join your friend?")), FText::FromString(TEXT("This match ends with no result.")),
        FText::FromString(TEXT("Cancel")), FText::FromString(TEXT("Join")));
}

void USkirmishScreenComponent::ShowInviteNote(const FString& Why)
{
    const USkirmishFlowComponent& Flow = *GetOwner()->FindComponentByClass<USkirmishFlowComponent>();
    if (MenuScreen && (Flow.Step == ESkirmishStep::MainMenu || Flow.Step == ESkirmishStep::HostWait || Flow.Step == ESkirmishStep::Join))
    {
        MenuScreen->Tell(Why);
        return;
    }
    USkirmishPopupWidget* Popup = OpenOverlayPopup();
    if (!Popup) { return; }
    Popup->OnClosed.BindUObject(this, &USkirmishScreenComponent::CloseOverlayPopup);
    Popup->Open(FText::FromString(TEXT("Two-player match")), FText::FromString(Why), FText::FromString(TEXT("Back")), FText::GetEmpty());
}

void USkirmishScreenComponent::OpenMenuForShot(const FString& Name)
{
    USkirmishFlowComponent& Flow = *GetOwner()->FindComponentByClass<USkirmishFlowComponent>();
    USkirmishTeamBuilderComponent& Builder = *GetOwner()->FindComponentByClass<USkirmishTeamBuilderComponent>();
    USkirmishArrangeComponent& Arranger = *GetOwner()->FindComponentByClass<USkirmishArrangeComponent>();
    Flow.EnterMainMenu();
    if (Name == TEXT("NewGame")) { Flow.EnterNewGame(); }
    else if (Name == TEXT("Sandbox")) { GetOwner()->FindComponentByClass<USandboxTestComponent>()->EnterSandboxSetup(); }
    else if (Name == TEXT("HostWait")) { Flow.HostGame(); }   // loads the map open, and comes here again
    else if (Name == TEXT("Join")) { Flow.EnterJoin(); }
    else if (Name == TEXT("JoinLocal"))
    {
        // A host on this machine, if there is one.
        Flow.EnterJoin();
        Flow.JoinGame(TEXT("127.0.0.1"));
    }
    else if (Name == TEXT("Ended")) { USkirmishFarewell::Tell(*this, SkirmishLeftText(ESkirmishPhase::Fighting)); Flow.EnterMainMenu(); }
    else if (Name.StartsWith(TEXT("Versus")))
    {
        // As the host of a two-player match, with the guest's part played here.
        USkirmishVersusComponent& Versus = *USkirmishVersusComponent::Find(GetWorld());
        USkirmishLinkComponent& Link = *GetOwner()->FindComponentByClass<USkirmishLinkComponent>();
        Versus.Join(0);
        Versus.Join(1);
        Link.Follow();
        Flow.ContinueToBuilder();
        for (const TCHAR* Unit : { TEXT("Guards"), TEXT("Warriors") }) { Builder.BuilderAdd(Unit); }
        Builder.BuilderStart();
        if (Name == TEXT("VersusBuilder")) { Flow.OnStepChanged.Broadcast(); return; }
        Versus.SubmitTeam(1, Builder.GetTeam().ToString());
        Link.Follow();
        Versus.Ready(1);
        if (Name != TEXT("VersusResult")) { return; }
        Versus.GiveUp(1);
        Link.Follow();
        Versus.VoteRematch(1, ESkirmishRematch::NewMap);
    }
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
