#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Match/SkirmishVersusComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishNetwork.h"
#include "Player/SkirmishSteam.h"
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishMatchScreens.h"
#include "UI/SkirmishNetMenuWidgets.h"

namespace
{
    template <class T>
    T* NetScreen(UWorld* World, const TCHAR* Asset)
    {
        UClass* Class = LoadClass<T>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset), nullptr, LOAD_NoWarn | LOAD_Quiet);
        T* Widget = Class ? CreateWidget<T>(World, Class) : nullptr;
        return Widget && Widget->IsComplete() ? Widget : nullptr;
    }

    FString Said(const UTextBlock* Text) { return Text->GetText().ToString(); }

    // The game instance keeps why a game ended from one map to the next, and a test world does not start it by itself.
    struct FNetWorld : FSkirmishTestWorld
    {
        FString Kept = SkirmishLastAddress();
        TArray<FString> Travels;

        FNetWorld() : FSkirmishTestWorld(/*bGenerated=*/ true)
        {
            if (!IsReady()) { return; }
            GameInstance->Init();
            Controller->GetFlow()->Travel = [this](const FString& Url) { Travels.Add(Url); };
            Controller->GetFlow()->EnterMainMenu();
        }
        ~FNetWorld()
        {
            SkirmishKeepAddress(Kept);
            if (GameInstance) { GameInstance->Shutdown(); }
        }
        // What the engine says when a host does not let us in, and then the default map again.
        void Refuse(ENetworkFailure::Type Type, const TCHAR* Error)
        {
            GEngine->OnNetworkFailure().Broadcast(nullptr, nullptr, Type, Error);
            Controller->GetFlow()->EnterFirstMenu();
        }
    };
}

ORDER_TEST(FNetMenusTest, "UI.NetMenus")
bool FNetMenusTest::RunTest(const FString&)
{
    FNetWorld Net;
    if (!TestNotNull(TEXT("world"), Net.Controller)) { return false; }
    ASkirmishController* C = Net.Controller;
    USkirmishFlowComponent* Flow = C->GetFlow();
    USkirmishMainMenuWidget* Main = NetScreen<USkirmishMainMenuWidget>(Net.World, TEXT("WBP_MainMenu"));
    USkirmishHostWaitWidget* Host = NetScreen<USkirmishHostWaitWidget>(Net.World, TEXT("WBP_HostWait"));
    USkirmishJoinWidget* Join = NetScreen<USkirmishJoinWidget>(Net.World, TEXT("WBP_Join"));
    if (!TestTrue(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Main && Host && Join)) { return false; }
    TestEqual(TEXT("Host"), Said(Main->HostButton->Label), FString(TEXT("Host")));
    TestEqual(TEXT("Join"), Said(Main->JoinButton->Label), FString(TEXT("Join")));

    Flow->HostGame();
    TestTrue(TEXT("Host opens this map to a guest"), Net.Travels.Num() == 1 && Net.Travels[0].EndsWith(TEXT("?listen")));
    Flow->EnterHostWait();
    Host->SetController(C);
    TestTrue(TEXT("says it waits"), Said(Host->MessageText).Contains(TEXT("Waiting for another player")));
    TestFalse(TEXT("and where to find it"), Said(Host->AddressText).IsEmpty());
    for (const FString& Address : SkirmishLocalAddresses()) { TestTrue(TEXT("each address"), Said(Host->AddressText).Contains(Address) && !Address.StartsWith(TEXT("127."))); }
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(Net.World);
    Versus->Join(0);
    Host->CancelButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("Cancel: the main menu, open to nobody"), Flow->GetStep() == ESkirmishStep::MainMenu && Versus->GetPhase() == ESkirmishPhase::Solo);

    Flow->EnterJoin();
    Join->SetController(C);
    for (const TCHAR* Wrong : { TEXT(""), TEXT("  "), TEXT("my friend"), TEXT("SkirmishArena?listen"), TEXT("10.0.0.1/Map"), TEXT("localhost") })
    {
        Join->AddressBox->SetText(FText::FromString(Wrong));
        Join->JoinButton->Button->OnClicked.Broadcast();
        TestTrue(FString::Printf(TEXT("'%s' is no address"), Wrong), !Flow->IsConnecting() && Net.Travels.Num() == 1
            && Said(Join->NoteText) == TEXT("Type the host's address, such as 192.168.1.20."));
    }
    Join->AddressBox->SetText(FText::FromString(TEXT(" 10.1.2.3 ")));
    Join->JoinButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("goes there"), Flow->IsConnecting() && Net.Travels.Num() == 2 && Net.Travels[1] == TEXT("10.1.2.3"));
    TestEqual(TEXT("and says so"), Said(Join->NoteText), FString(TEXT("Connecting...")));
    TestFalse(TEXT("once"), Join->JoinButton->Button->GetIsEnabled());

    const auto Shown = [&]
    {
        USkirmishJoinWidget* Again = NetScreen<USkirmishJoinWidget>(Net.World, TEXT("WBP_Join"));
        Again->SetController(C);
        Again->Tell(USkirmishFarewell::Take(*C));
        TestEqual(TEXT("the last address is kept"), Again->AddressBox->GetText().ToString(), FString(TEXT("10.1.2.3")));
        return Said(Again->NoteText);
    };
    Net.Refuse(ENetworkFailure::PendingConnectionFailure, TEXT("Your connection to the host has been lost."));
    TestTrue(TEXT("back at the box"), Flow->GetStep() == ESkirmishStep::Join && !Flow->IsConnecting());
    TestEqual(TEXT("nobody there"), Shown(), FString(TEXT("Could not reach the host.")));
    Flow->JoinGame(TEXT("10.1.2.3"));
    Net.Refuse(ENetworkFailure::PendingConnectionFailure, *SkirmishTurnedAwayText());
    TestEqual(TEXT("busy"), Shown(), FString(TEXT("The host is already in a match.")));
    Flow->JoinGame(TEXT("10.1.2.3"));
    Net.Refuse(ENetworkFailure::OutdatedClient, TEXT("upgrade"));
    TestEqual(TEXT("another build"), Shown(), FString(TEXT("The host has another version of the game.")));
    Flow->JoinGame(TEXT("10.1.2.3"));
    Flow->StopConnecting();
    TestEqual(TEXT("no answer in time"), Shown(), FString(TEXT("Could not reach the host.")));

    Flow->JoinGame(TEXT("10.1.2.3"));
    Join->BackButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("Back: the main menu"), Flow->GetStep() == ESkirmishStep::MainMenu && !Flow->IsConnecting());
    Flow->EnterFirstMenu();
    TestTrue(TEXT("and it is not taken for a failure later"), Flow->GetStep() == ESkirmishStep::MainMenu && USkirmishFarewell::Take(*C).IsEmpty());
    return true;
}

ORDER_TEST(FNetNoticesTest, "UI.NetNotices")
bool FNetNoticesTest::RunTest(const FString&)
{
    FNetWorld Net;
    if (!TestNotNull(TEXT("world"), Net.Controller)) { return false; }
    ASkirmishController* C = Net.Controller;
    USkirmishFlowComponent* Flow = C->GetFlow();
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(Net.World);
    Versus->Join(0);
    Versus->Join(1);
    C->GetLink()->Follow();
    Flow->ContinueToBuilder();
    USkirmishBuilderWidget* Builder = NetScreen<USkirmishBuilderWidget>(Net.World, TEXT("WBP_Builder"));
    USkirmishArrangeWidget* Arrange = NetScreen<USkirmishArrangeWidget>(Net.World, TEXT("WBP_Arrange"));
    if (!TestTrue(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Builder && Arrange)) { return false; }
    FArmyTeam Team;
    FArmyTeam::Parse(TEXT("Elves:Guards"), UArmyRulesSettings::GetRules(), Team);
    C->GetBuilder()->SetTeam(Team);
    Builder->SetController(C);
    TestEqual(TEXT("Ready, not Start"), Said(Builder->StartButton->Label), FString(TEXT("Ready")));
    TestFalse(TEXT("nothing to wait for yet"), Said(Builder->HintText).Contains(TEXT("player")));
    Versus->SubmitTeam(1, TEXT("Dwarves:Guards"));
    Builder->ShowWaiting();
    TestEqual(TEXT("the other is ready"), Said(Builder->HintText), FString(TEXT("The other player is ready.")));
    Versus->Leave(1);
    Versus->Join(1);
    C->GetLink()->Follow();
    Flow->ContinueToBuilder();
    Builder->StartButton->Button->OnClicked.Broadcast();
    Builder->ShowWaiting();
    TestTrue(TEXT("waiting for the other"), Said(Builder->HintText).StartsWith(TEXT("Waiting for the other player.")));

    Versus->SubmitTeam(1, TEXT("Dwarves:Guards"));
    C->GetLink()->Follow();
    Arrange->SetController(C);
    TestEqual(TEXT("Ready here too"), Said(Arrange->StartButton->Label), FString(TEXT("Ready")));
    TestEqual(TEXT("the limit"), Said(Arrange->NoteText), FString(TEXT("Starts in 1:30.")));
    TestEqual(TEXT("counted down"), USkirmishArrangeWidget::NoteFor(8.2f, false, false), FString(TEXT("Starts in 0:09.")));
    TestEqual(TEXT("not below none"), USkirmishArrangeWidget::NoteFor(-3.f, false, false), FString(TEXT("Starts in 0:00.")));
    Versus->Ready(1);
    Arrange->ShowNote();
    TestTrue(TEXT("the other is ready"), Said(Arrange->NoteText).EndsWith(TEXT("The other player is ready.")));
    TestTrue(TEXT("or waited for"), USkirmishArrangeWidget::NoteFor(8.f, true, false).EndsWith(TEXT("Waiting for the other player.")));

    Versus->Leave(1);
    C->GetLink()->Follow();
    TestTrue(TEXT("the host waits again"), Flow->GetStep() == ESkirmishStep::HostWait && Versus->GetPhase() == ESkirmishPhase::Waiting);
    USkirmishHostWaitWidget* Host = NetScreen<USkirmishHostWaitWidget>(Net.World, TEXT("WBP_HostWait"));
    USkirmishMainMenuWidget* Main = NetScreen<USkirmishMainMenuWidget>(Net.World, TEXT("WBP_MainMenu"));
    if (!TestTrue(TEXT("screens"), Host && Main)) { return false; }
    Host->SetController(C);
    const FString Why = USkirmishFarewell::Take(*C);
    Host->Tell(Why);
    TestTrue(TEXT("and is told why"), Said(Host->MessageText).StartsWith(TEXT("The other player left. No result.")));
    // The guest finds itself at its main menu.
    Main->Tell(Why);
    TestTrue(TEXT("a guest too"), Main->Popup->IsOpen() && Said(Main->Popup->Message) == TEXT("The other player left. No result."));
    return true;
}

ORDER_TEST(FSteamMenusTest, "UI.SteamMenus")
bool FSteamMenusTest::RunTest(const FString&)
{
    FNetWorld Net;
    if (!TestNotNull(TEXT("world"), Net.Controller)) { return false; }
    ASkirmishController* C = Net.Controller;
    USkirmishSteam* Steam = USkirmishSteam::Find(*C);
    USkirmishHostWaitWidget* Host = NetScreen<USkirmishHostWaitWidget>(Net.World, TEXT("WBP_HostWait"));
    USkirmishJoinWidget* Join = NetScreen<USkirmishJoinWidget>(Net.World, TEXT("WBP_Join"));
    if (!TestTrue(TEXT("screens"), Steam && Host && Join)) { return false; }

    Steam->Pretend = true;
    Host->SetController(C);
    TestEqual(TEXT("Steam host: invite shown"), Host->InviteButton->GetVisibility(), ESlateVisibility::Visible);
    TestEqual(TEXT("Steam host: address label hidden"), Host->AddressLabel->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Steam host: address hidden"), Host->AddressText->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Steam host: help"), Said(Host->HelpText), FString(TEXT("Invite a friend from Steam.")));

    Join->SetController(C);
    TestEqual(TEXT("Steam join: box hidden"), Join->AddressBox->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Steam join: button hidden"), Join->JoinButton->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("Steam join: note"), Said(Join->NoteText), FString(TEXT("Ask your friend to invite you, then accept the invite in Steam.")));

    Steam->Pretend = false;
    Host->SetController(C);
    TestEqual(TEXT("IP host: invite hidden"), Host->InviteButton->GetVisibility(), ESlateVisibility::Collapsed);
    TestEqual(TEXT("IP host: address label shown"), Host->AddressLabel->GetVisibility(), ESlateVisibility::Visible);
    TestEqual(TEXT("IP host: address shown"), Host->AddressText->GetVisibility(), ESlateVisibility::Visible);
    TestTrue(TEXT("IP host: help names Steam absent"), Said(Host->HelpText).StartsWith(TEXT("Steam is not running.")));

    Join->SetController(C);
    TestEqual(TEXT("IP join: box shown"), Join->AddressBox->GetVisibility(), ESlateVisibility::Visible);
    TestEqual(TEXT("IP join: button shown"), Join->JoinButton->GetVisibility(), ESlateVisibility::Visible);
    TestTrue(TEXT("IP join: note names Steam absent"), Said(Join->NoteText).StartsWith(TEXT("Steam is not running.")));
    return true;
}

ORDER_TEST(FRejoinTest, "UI.Rejoin")
bool FRejoinTest::RunTest(const FString&)
{
    FNetWorld Net;
    if (!TestNotNull(TEXT("world"), Net.Controller)) { return false; }
    ASkirmishController* C = Net.Controller;
    USkirmishFlowComponent* Flow = C->GetFlow();
    const FString BeforeAddr = SkirmishLastAddress();
    ON_SCOPE_EXIT
    {
        SkirmishForgetRejoin();
        SkirmishKeepAddress(BeforeAddr);
    };

    const double Now = static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp());
    // Older than 60 s: collapsed.
    SkirmishKeepRejoin(TEXT("10.1.2.3:7777?Rejoin=abc"), Now - 61.0);
    TestTrue(TEXT("expired url is empty"), SkirmishRejoinUrl(Now).IsEmpty());
    USkirmishMainMenuWidget* OldMain = NetScreen<USkirmishMainMenuWidget>(Net.World, TEXT("WBP_MainMenu"));
    if (!TestNotNull(TEXT("main menu"), OldMain)) { return false; }
    TestEqual(TEXT("expired: Rejoin hidden"), OldMain->RejoinButton->GetVisibility(), ESlateVisibility::Collapsed);

    // Within 60 s: visible, clicking travels without changing LastAddress.
    SkirmishKeepRejoin(TEXT("10.1.2.3:7777?Rejoin=abc"), Now);
    TestEqual(TEXT("fresh url kept"), SkirmishRejoinUrl(Now), FString(TEXT("10.1.2.3:7777?Rejoin=abc")));
    USkirmishMainMenuWidget* Main = NetScreen<USkirmishMainMenuWidget>(Net.World, TEXT("WBP_MainMenu"));
    if (!TestNotNull(TEXT("main menu"), Main)) { return false; }
    TestEqual(TEXT("fresh: Rejoin shown"), Main->RejoinButton->GetVisibility(), ESlateVisibility::Visible);
    Main->RejoinButton->Button->OnClicked.Broadcast();
    TestTrue(TEXT("connecting to rejoin url"), Flow->IsConnecting() && Net.Travels.Num() == 1 && Net.Travels[0] == TEXT("10.1.2.3:7777?Rejoin=abc"));
    TestEqual(TEXT("last typed address untouched"), SkirmishLastAddress(), BeforeAddr);

    // Refused when the match is already gone: back at main menu, button gone, error shown.
    Net.Refuse(ENetworkFailure::PendingConnectionFailure, TEXT("That match is no longer there."));
    TestTrue(TEXT("back at main menu"), Flow->GetStep() == ESkirmishStep::MainMenu && !Flow->IsConnecting());
    TestTrue(TEXT("rejoin forgotten"), SkirmishRejoinUrl(Now).IsEmpty());
    USkirmishMainMenuWidget* After = NetScreen<USkirmishMainMenuWidget>(Net.World, TEXT("WBP_MainMenu"));
    if (!TestNotNull(TEXT("main menu after"), After)) { return false; }
    TestEqual(TEXT("button gone"), After->RejoinButton->GetVisibility(), ESlateVisibility::Collapsed);
    After->Tell(USkirmishFarewell::Take(*C));
    TestTrue(TEXT("error shown"), After->Popup->IsOpen() && Said(After->Popup->Message) == TEXT("That match is no longer there."));
    return true;
}

#endif
