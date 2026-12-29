#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishVersusComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/CommandLine.h"
#include "Misc/ScopeExit.h"
#include "Player/SkirmishAlertComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishNetwork.h"

#define LINK_TEST(Class, Name) ORDER_TEST(Class, "Player." Name)

namespace
{
    const TCHAR* const HostTeam = TEXT("Elves:Guards");
    const TCHAR* const GuestTeam = TEXT("Dwarves:Guards,Warriors");

    // A host with the controller a guest would have on it. No connection: what the host would send is run here instead.
    struct FLinkedWorld : FSkirmishTestWorld
    {
        ASkirmishController* Guest = nullptr;
        USkirmishVersusComponent* Versus = nullptr;

        FLinkedWorld() : FSkirmishTestWorld(/*bGenerated=*/ true)
        {
            if (!IsReady()) { return; }
            Controller->GetMatch()->GetSight()->bRevealAll = false;
            Versus = USkirmishVersusComponent::Find(World);
            Guest = World->SpawnActor<ASkirmishController>();
            Versus->Join(0);
            GameMode->AcceptGuest(Guest);
        }
        USkirmishLinkComponent* Link() const { return Guest->GetLink(); }
        USkirmishRosterComponent* Theirs() const { return Controller->GetMatch()->GetSideCommands(1)->GetRoster(); }
        void Field()
        {
            Versus->SubmitTeam(0, HostTeam);
            Link()->ServerSubmitTeam(GuestTeam);
        }
        void TickLink() { Link()->TickComponent(0.2f, LEVELTICK_All, nullptr); }

        // Makes the local player the guest: its machine has side 1's figures and what the host last told it.
        void SwitchToGuest()
        {
            TickLink();
            const FSkirmishSideView Told = Link()->View;
            USkirmishMatchComponent* Match = Controller->GetMatch();
            for (const int32 Side : { 0, 1 }) { Match->GetSideCommands(Side)->SetCharacters({}); }
            for (TActorIterator<ASkirmishCharacter> It(World); It; ++It) { if (It->GetSide() == 0) { It->Destroy(); } }
            Match->GetOwner()->SetRole(ROLE_SimulatedProxy);
            Controller->SetRole(ROLE_AutonomousProxy);
            USkirmishLinkComponent* Mine = Controller->GetLink();
            Mine->Setup();
            Mine->Player = 1;
            Mine->SetSide(1);
            Tell(Told);
        }
        void Tell(const FSkirmishSideView& Told) const
        {
            Controller->GetLink()->View = Told;
            Controller->GetLink()->OnRep_View();
        }
    };

    FSkirmishRequest MoveOf(int32 Group, const FVector& Goal)
    {
        FSkirmishRequest Request;
        Request.Kind = static_cast<uint8>(ESkirmishRequest::Order);
        Request.Group = Group;
        Request.Order = static_cast<uint8>(EGroupOrder::Move);
        Request.Goal = Goal;
        return Request;
    }
}

LINK_TEST(FOnlyLocalBindsTest, "OnlyTheLocalControllerBinds")
bool FOnlyLocalBindsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    ASkirmishController* Guest = Skirmish.World->SpawnActor<ASkirmishController>();
    SpawnCodes(Skirmish, TEXT("C1,M1"));
    TestEqual(TEXT("it takes no figures"), Guest->GetSelection()->GetSquad().Num(), 0);
    Skirmish.Controller->GetMatch()->GetSideCommands(0)->GetRoster()->DamageGroup(1, 100000);
    TestEqual(TEXT("the host's player is told"), Skirmish.Controller->GetAlerts()->GetAlerts().Num(), 1);
    TestEqual(TEXT("the guest's copy is not"), Guest->GetAlerts()->GetAlerts().Num(), 0);
    return true;
}

LINK_TEST(FHostHearsTheGuestTest, "HostHearsTheGuestAlone")
bool FHostHearsTheGuestTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestTrue(TEXT("world"), Linked.Versus && Linked.Versus->GetPhase() == ESkirmishPhase::Choosing)) { return false; }
    ASkirmishController* Stranger = Linked.World->SpawnActor<ASkirmishController>();
    Stranger->GetLink()->ServerSubmitTeam(GuestTeam);
    TestFalse(TEXT("nobody's Team"), Linked.Versus->HasSubmitted(0) || Linked.Versus->HasSubmitted(1));
    TestEqual(TEXT("watches from its side before there are figures"), Linked.Guest->GetViewSide(), 1);
    Linked.Field();
    if (!TestTrue(TEXT("arranging"), Linked.Versus->GetPhase() == ESkirmishPhase::Arranging)) { return false; }
    Stranger->GetLink()->ServerReady();
    TestFalse(TEXT("nobody is ready"), Linked.Versus->IsReady(0) || Linked.Versus->IsReady(1));
    Linked.Link()->ServerReady();
    TestTrue(TEXT("the guest is"), Linked.Versus->IsReady(1) && !Linked.Versus->IsReady(0));
    Stranger->GetLink()->ServerGiveUp();
    TestTrue(TEXT("still arranging"), Linked.Versus->GetPhase() == ESkirmishPhase::Arranging);
    Linked.Link()->ServerGiveUp();
    TestTrue(TEXT("the guest gave up"), Linked.Versus->GetOutcome() == ESkirmishOutcome::FirstWins);

    Linked.Versus->Leave(1);
    TestNull(TEXT("put out"), Linked.GameMode->GetGuest());
    Linked.Versus->Join(1);
    Linked.Link()->ServerSubmitTeam(GuestTeam);
    TestFalse(TEXT("one put out is nobody"), Linked.Versus->HasSubmitted(1));
    return true;
}

LINK_TEST(FHostLeadsForTheGuestTest, "HostLeadsForTheGuest")
bool FHostLeadsForTheGuestTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Field();
    USkirmishRosterComponent* Theirs = Linked.Theirs();
    if (!TestEqual(TEXT("Groups"), Theirs->GetGroupCount(), 3)) { return false; }
    Linked.Link()->ServerControl(0);
    TestEqual(TEXT("noted while arranging"), Linked.Controller->GetMatch()->GetSideCommands(1)->GetControlled(), 0);
    Linked.TickLink();
    TestNull(TEXT("but no body to walk out of the start area with"), Linked.Guest->GetPawn());
    Linked.Link()->ServerReady();
    Linked.Versus->Ready(0);
    Linked.TickLink();
    TestTrue(TEXT("the Commander"), Linked.Guest->GetPawn() == Theirs->GetAnchor(0));
    Linked.Link()->ServerControl(1);
    ASkirmishCharacter* First = Theirs->GetAnchor(1);
    TestTrue(TEXT("the Guards"), Linked.Guest->GetPawn() == First);
    TestEqual(TEXT("controlled"), Linked.Controller->GetMatch()->GetSideCommands(1)->GetControlled(), 1);
    Linked.Link()->ServerControl(9);
    TestTrue(TEXT("no such Group"), Linked.Guest->GetPawn() == First);
    First->Fall();
    Linked.TickLink();
    TestTrue(TEXT("the next figure of the Group"), Theirs->GetAnchor(1) && Theirs->GetAnchor(1) != First && Linked.Guest->GetPawn() == Theirs->GetAnchor(1));
    TestTrue(TEXT("the host's own player keeps its figure"), Linked.Controller->GetPawn() == Linked.Controller->GetMatch()->GetSideCommands(0)->GetRoster()->GetAnchor(0));
    return true;
}

LINK_TEST(FHostLetsGoTest, "HostLetsGoOfAnOrderedFigure")
bool FHostLetsGoTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.bFight = false;
    Linked.Field();
    Linked.Link()->ServerReady();
    Linked.Versus->Ready(0);
    Linked.TickLink();
    Linked.Link()->ServerControl(1);
    UGroupCommandComponent* Orders = Linked.Controller->GetMatch()->GetSideCommands(1);
    const auto Anchor = [&] { return Linked.Theirs()->GetAnchor(1); };
    const auto Ask = [&](const FSkirmishRequest& Request)
    {
        Linked.Link()->ServerRequest(Request);
        Linked.TickLink();
    };
    const auto Of = [](ESkirmishRequest Kind)
    {
        FSkirmishRequest Request;
        Request.Kind = static_cast<uint8>(Kind);
        Request.Group = 1;
        return Request;
    };
    if (!TestTrue(TEXT("leads it"), Linked.Guest->GetPawn() == Anchor())) { return false; }

    FSkirmishRequest Defend = MoveOf(1, Anchor()->GetActorLocation());
    Defend.Order = static_cast<uint8>(EGroupOrder::Defend);
    Ask(MoveOf(1, FVector::ZeroVector));
    TestNull(TEXT("let go to be driven here"), Linked.Guest->GetPawn());
    Linked.TickLink();
    TestTrue(TEXT("and left to it"), !Linked.Guest->GetPawn() && !Orders->IsControlledInHand() && Anchor()->GetMover()->HasMoveOrder());
    Ask(Of(ESkirmishRequest::TakeHand));
    TestTrue(TEXT("X: the guest's again"), Linked.Guest->GetPawn() == Anchor() && Anchor()->IsHandDriven());

    Ask(Defend);
    TestNull(TEXT("let go"), Linked.Guest->GetPawn());
    Ask(Of(ESkirmishRequest::MoveInput));
    TestTrue(TEXT("movement input: the guest's again"), Linked.Guest->GetPawn() == Anchor());
    const int32 Answered = Linked.Link()->View.Answered;
    FSkirmishRequest Still = Of(ESkirmishRequest::MoveInput);
    Still.bOn = true;
    Ask(Still);
    TestEqual(TEXT("input that goes on is not counted"), Linked.Link()->View.Answered, Answered);
    Linked.Tick(40);
    Linked.TickLink();
    TestTrue(TEXT("the Order taken up, let go again"), !Linked.Guest->GetPawn() && !Orders->IsControlledInHand());

    const ASkirmishCharacter* First = Anchor();
    Anchor()->Fall();
    Linked.TickLink();
    TestTrue(TEXT("the next figure carries it out by itself"), Anchor() && Anchor() != First && !Linked.Guest->GetPawn() && !Orders->IsControlledInHand());

    Linked.Link()->ServerControl(0);
    TestTrue(TEXT("a Group in hand is led"), Linked.Guest->GetPawn() == Linked.Theirs()->GetAnchor(0));
    Linked.Link()->ServerControl(1);
    TestTrue(TEXT("back to the ordered one: watched, not led"), !Linked.Guest->GetPawn() && Orders->GetControlled() == 1);
    return true;
}

LINK_TEST(FGuestWatchesOrderedTest, "GuestWatchesItsOrderedFigure")
bool FGuestWatchesOrderedTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Field();
    Linked.SwitchToGuest();
    ASkirmishController* C = Linked.Controller;
    C->GetLink()->Follow();
    Linked.Versus->Ready(0);
    Linked.Versus->Ready(1);
    C->GetLink()->Follow();
    UGroupCommandComponent* Mine = C->GetMatch()->GetCommands();
    ASkirmishCharacter* Commander = Mine->GetRoster()->GetAnchor(0);
    FGroupOrder Defend;
    Defend.Goal = Commander->GetActorLocation();
    TestTrue(TEXT("ordered"), Mine->Issue(0, Defend));
    C->SetViewTarget(C);
    C->GetLink()->Follow();
    TestTrue(TEXT("the camera stays on it"), C->GetViewTarget() == Commander);
    // On a real guest the figure is a copy with no controller; the camera arm still has to turn with the look.
    Commander->SetRole(ROLE_SimulatedProxy);
    C->SetControlRotation(FRotator(-30.0, 90.0, 0.0));
    TestNull(TEXT("nobody's figure"), Commander->GetController());
    TestTrue(TEXT("and turns with the look"), Commander->GetViewRotation().Equals(C->GetControlRotation()));
    // As the host leaves it: with no figure the guest still picks Groups on the gamepad.
    C->UnPossess();
    C->GetGamepad()->ToggleWheel();
    TestTrue(TEXT("the select wheel opens"), C->GetGamepad()->IsWheelOpen());

    // Walking on: two were counted so far (the Commander taken, the order), and the first input makes three.
    Mine->NotifyControlledMove(10.0);
    Mine->NotifyControlledMove(10.2);
    FSkirmishSideView Told = C->GetLink()->View;
    Told.Answered = 3;
    Told.Groups[0].bHoldFire = true;
    Linked.Tell(Told);
    C->GetLink()->Follow();
    TestTrue(TEXT("the host is still heard"), Mine->IsHoldingFire(0));
    return true;
}

LINK_TEST(FEveryRequestIsAnsweredTest, "EveryRequestIsAnswered")
bool FEveryRequestIsAnsweredTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    UGroupCommandComponent* Orders = Linked.Controller->GetMatch()->GetSideCommands(1);
    Linked.Link()->ServerRequest(MoveOf(1, FVector::ZeroVector));
    Linked.TickLink();
    TestEqual(TEXT("refused while choosing, and said so"), Linked.Link()->View.Answered, 1);
    Linked.Field();
    Linked.Link()->ServerRequest(MoveOf(1, FVector::ZeroVector));
    TestTrue(TEXT("taken"), Orders->GetOrder(1).Kind == EGroupOrder::Move);
    Linked.Link()->ServerRequest(MoveOf(7, FVector::ZeroVector));
    Linked.TickLink();
    TestEqual(TEXT("each is counted, the refused too"), Linked.Link()->View.Answered, 3);
    TestEqual(TEXT("and the view is side 1's"), Linked.Link()->View.Groups.Num(), 3);

    // Out of the start area: it stays, and nobody moves it once the fight is on.
    const FVector Stood = Linked.Theirs()->GetAnchor(1)->GetActorLocation();
    FSkirmishRequest Place;
    Place.Kind = static_cast<uint8>(ESkirmishRequest::Place);
    Place.Group = 1;
    Linked.Link()->ServerRequest(Place);
    TestTrue(TEXT("not to the middle of the map"), FVector::Dist2D(Linked.Theirs()->GetAnchor(1)->GetActorLocation(), Stood) < 1.0);
    return true;
}

LINK_TEST(FGuestTakesTheFieldTest, "GuestTakesTheField")
bool FGuestTakesTheFieldTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Field();
    Linked.SwitchToGuest();
    ASkirmishController* C = Linked.Controller;
    USkirmishMatchComponent* Match = C->GetMatch();
    const FSkirmishSideView Told = C->GetLink()->View;
    TArray<FSkirmishRequest> Sent;

    FSkirmishSideView Early = Told;
    Early.Groups[1].Figures += 1;
    Linked.Tell(Early);
    C->GetLink()->Follow();
    TestFalse(TEXT("it waits for its last figure"), C->GetFlow()->IsArranging());
    Linked.Tell(Told);
    C->GetLink()->Follow();
    if (!TestTrue(TEXT("arranging"), C->GetFlow()->IsArranging())) { return false; }
    TestEqual(TEXT("its side"), Match->GetLocalSide(), 1);
    TestEqual(TEXT("its Groups"), C->GetSelection()->GetGroupCount(), 3);
    TestEqual(TEXT("the Commander is picked"), C->GetSelection()->GetActiveGroup(), 0);
    TestNull(TEXT("the host possesses it, not this machine"), C->GetPawn());
    TestTrue(TEXT("the others follow, as the host has it"), Match->GetCommands()->GetOrder(1).Kind == EGroupOrder::Follow);

    // Sight is the host's: a figure it marked stays as marked.
    Match->GetCommands()->GetRoster()->GetAnchor(1)->SetSeen(false);
    Match->GetSight()->bRevealAll = true;
    Match->ResetSight();
    Match->GetSight()->Refresh(1.f);
    TestFalse(TEXT("nothing is worked out here"), Match->GetCommands()->GetRoster()->GetAnchor(1)->IsSeen());

    Linked.Versus->Ready(0);
    Linked.Versus->Ready(1);
    C->GetLink()->Follow();
    TestTrue(TEXT("fighting"), C->GetFlow()->GetStep() == ESkirmishStep::Match);
    TestTrue(TEXT("seen from the one it leads"), C->GetViewTarget() == Match->GetCommands()->GetRoster()->GetAnchor(0));
    C->GetSelection()->SelectGroup(1);
    TestEqual(TEXT("changes Group at once"), Match->GetCommands()->GetControlled(), 1);
    TestTrue(TEXT("and looks from it"), C->GetViewTarget() == Match->GetCommands()->GetRoster()->GetAnchor(1));
    Linked.Versus->GiveUp(0);
    C->GetLink()->Follow();
    TestTrue(TEXT("result"), C->GetFlow()->GetStep() == ESkirmishStep::Result);
    TestTrue(TEXT("side 1 won"), Match->GetOutcome() == ESkirmishOutcome::SecondWins);
    return true;
}

LINK_TEST(FLatePlaceTest, "LatePlaceIsNotHeardInTheFight")
bool FLatePlaceTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Field();
    Linked.SwitchToGuest();
    USkirmishLinkComponent* Link = Linked.Controller->GetLink();
    Link->Follow();
    const ASkirmishCharacter* Anchor = Linked.Theirs()->GetAnchor(1);
    const FVector2D Stood(Anchor->GetActorLocation());
    Link->ClientPlaced(1, Stood + FVector2D(100.0, 0.0), 180.f);
    TestEqual(TEXT("moved while arranging"), FVector2D(Anchor->GetActorLocation()).X, Stood.X + 100.0, 1.0);
    Linked.Versus->Ready(0);
    Linked.Versus->Ready(1);
    Link->Follow();
    Link->ClientPlaced(1, Stood, 180.f);
    TestEqual(TEXT("not once they fight"), FVector2D(Anchor->GetActorLocation()).X, Stood.X + 100.0, 1.0);
    return true;
}

LINK_TEST(FMatchGoneTest, "GuestOutlivesTheMatch")
bool FMatchGoneTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Field();
    Linked.SwitchToGuest();
    Linked.Controller->GetLink()->Follow();
    // The connection is lost: the match goes before the player does.
    AGameStateBase* State = Linked.World->GetGameState();
    Linked.World->SetGameState(nullptr);
    Linked.Controller->GetLink()->ClientBlow(FSkirmishBlowReport());
    Linked.Controller->GetLink()->ClientWiped(1, 1);
    Linked.Controller->GetLink()->ClientSpotted(0);
    Linked.Controller->GetLink()->ClientSighting(FScoutSighting());
    Linked.Controller->GetLink()->ClientPlaced(1, FVector2D::ZeroVector, 0.f);
    static_cast<APlayerController*>(Linked.Controller)->PlayerTick(0.016f);
    Linked.World->SetGameState(State);
    TestTrue(TEXT("still here"), Linked.Controller->GetFlow()->IsArranging());
    return true;
}

LINK_TEST(FMenuAtTheStartTest, "TheFightClosesTheMenu")
bool FMenuAtTheStartTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    ASkirmishController* C = Linked.Controller;
    Linked.Field();
    C->GetLink()->Follow();
    C->GetArrange()->BeginMatch();
    C->CancelPressed();
    if (!TestTrue(TEXT("the menu is open"), C->GetFlow()->IsMatchMenuOpen())) { return false; }
    Linked.Link()->ServerReady();
    C->GetLink()->Follow();
    TestTrue(TEXT("the other's Ready starts the fight, with nothing over it"), C->GetFlow()->IsPlaying());
    return true;
}

LINK_TEST(FWithdrawTest, "BackTakesTheTeamBack")
bool FWithdrawTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    ASkirmishController* C = Linked.Controller;
    C->GetLink()->Follow();
    C->GetFlow()->ContinueToBuilder();
    FArmyTeam Team;
    FArmyTeam::Parse(HostTeam, UArmyRulesSettings::GetRules(), Team);
    C->GetBuilder()->SetTeam(Team);
    C->GetBuilder()->BuilderStart();
    if (!TestTrue(TEXT("ready"), Linked.Versus->HasSubmitted(0))) { return false; }
    C->GetFlow()->MenuBack();
    TestFalse(TEXT("Back is not ready"), Linked.Versus->HasSubmitted(0));
    Linked.Link()->ServerSubmitTeam(GuestTeam);
    TestTrue(TEXT("so the other waits"), Linked.Versus->GetPhase() == ESkirmishPhase::Choosing);
    Linked.Link()->ServerWithdrawTeam();
    TestFalse(TEXT("a guest can too"), Linked.Versus->HasSubmitted(1));
    Linked.Field();
    Linked.Link()->ServerWithdrawTeam();
    TestTrue(TEXT("too late once on the field"), Linked.Versus->GetPhase() == ESkirmishPhase::Arranging && Linked.Versus->HasSubmitted(1));

    // The guest's went off too late: its builder shows an Army it does not have on the field.
    Linked.SwitchToGuest();
    C->GetBuilder()->SetArmy(ESkirmishArmy::OrcsAndGoblins);
    C->GetLink()->Follow();
    TestTrue(TEXT("cards of the Army on the field"), C->GetFlow()->IsArranging() && C->GetBuilder()->GetArmy() == ESkirmishArmy::Dwarves);
    return true;
}

LINK_TEST(FGuestRematchTest, "GuestWaitsForTheNextMatchsFigures")
bool FGuestRematchTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Field();
    Linked.SwitchToGuest();
    ASkirmishController* C = Linked.Controller;
    C->GetLink()->Follow();
    Linked.Versus->GiveUp(0);
    C->GetLink()->Follow();
    if (!TestTrue(TEXT("result"), C->GetFlow()->GetStep() == ESkirmishStep::Result)) { return false; }
    const FSkirmishSideView Old = C->GetLink()->View;

    // The host's rematch, whose news comes in any order: here the phase before the side, the view and the figures.
    Linked.Versus->VoteRematch(0, ESkirmishRematch::Swap);
    Linked.Versus->VoteRematch(1, ESkirmishRematch::Swap);
    Linked.TickLink();
    const FSkirmishSideView New = Linked.Link()->View;
    TestEqual(TEXT("a view says which match it is of"), New.MatchNumber, Old.MatchNumber + 1);
    C->GetLink()->Side = 0;
    Linked.Tell(Old);
    C->GetLink()->Follow();
    TestTrue(TEXT("the last match's view is not taken"), C->GetFlow()->GetStep() == ESkirmishStep::Result);
    Linked.Tell(New);
    C->GetLink()->Follow();
    TestTrue(TEXT("arranging"), C->GetFlow()->IsArranging());
    TestEqual(TEXT("its Groups"), C->GetSelection()->GetGroupCount(), 3);
    TestEqual(TEXT("from side 0"), C->GetMatch()->GetLocalSide(), 0);
    TestEqual(TEXT("looking at the enemy"), FRotator::NormalizeAxis(C->GetControlRotation().Yaw), 0.0, 1.0);
    return true;
}

LINK_TEST(FRefusedOrderIsRevertedTest, "RefusedOrderIsReverted")
bool FRefusedOrderIsRevertedTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Field();
    Linked.SwitchToGuest();
    ASkirmishController* C = Linked.Controller;
    C->GetLink()->Follow();
    FSkirmishSideView Told = C->GetLink()->View;
    const auto Kind = [C] { return C->GetMatch()->GetCommands()->GetOrder(1).Kind; };
    // The Commander taken at the start was asked for too.
    Told.Answered = 1;
    Linked.Tell(Told);
    C->GetLink()->Follow();
    FGroupOrder Move;
    Move.Kind = EGroupOrder::Move;
    TestTrue(TEXT("shown at once"), C->GetMatch()->GetCommands()->Issue(1, Move) && Kind() == EGroupOrder::Move);
    // One on its way from before the order.
    Linked.Tell(Told);
    C->GetLink()->Follow();
    TestTrue(TEXT("an older view does not undo it"), Kind() == EGroupOrder::Move);
    Told.Answered = 2;
    Linked.Tell(Told);
    C->GetLink()->Follow();
    TestTrue(TEXT("the host's answer does"), Kind() == EGroupOrder::Follow);
    // Each view counts once.
    C->GetMatch()->GetCommands()->GetRoster()->At(1).bHoldFire = true;
    C->GetLink()->Follow();
    TestTrue(TEXT("not applied again"), C->GetMatch()->GetCommands()->IsHoldingFire(1));
    return true;
}

LINK_TEST(FHostScreensTest, "HostFollowsThePhases")
bool FHostScreensTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    ASkirmishController* C = Linked.Controller;
    USkirmishFlowComponent* Flow = C->GetFlow();
    C->GetLink()->Follow();
    TestTrue(TEXT("an army is chosen first"), Flow->GetStep() == ESkirmishStep::NewGame);
    TestEqual(TEXT("on the match's map"), Flow->GetPreviewSeed(), Linked.Versus->GetMapSeed());
    TestFalse(TEXT("which neither may change"), Flow->CanRegenerate());
    Flow->ContinueToBuilder();
    FArmyTeam Team;
    FArmyTeam::Parse(HostTeam, UArmyRulesSettings::GetRules(), Team);
    C->GetBuilder()->SetTeam(Team);
    TestTrue(TEXT("Start"), C->GetBuilder()->BuilderStart());
    TestTrue(TEXT("hands the Team in"), Linked.Versus->HasSubmitted(0) && Flow->GetStep() == ESkirmishStep::Builder);
    Linked.Link()->ServerSubmitTeam(GuestTeam);
    C->GetLink()->Follow();
    if (!TestTrue(TEXT("arranging"), Flow->IsArranging())) { return false; }
    TestTrue(TEXT("against the guest's army"), Flow->GetEnemyArmy() == ESkirmishArmy::Dwarves);

    C->CancelPressed();
    TestTrue(TEXT("Esc opens the menu"), Flow->IsArranging() && Flow->IsMatchMenuOpen());
    Flow->CloseMatchMenu();
    C->GetArrange()->BeginMatch();
    TestTrue(TEXT("Enter says ready"), Linked.Versus->IsReady(0) && Flow->IsArranging());
    TestTrue(TEXT("and lets nobody go"), C->GetMatch()->GetSideCommands(1)->IsHeld());
    Linked.Link()->ServerReady();
    C->GetLink()->Follow();
    TestTrue(TEXT("fighting"), Flow->GetStep() == ESkirmishStep::Match);
    C->GetBuilder()->ReturnToTeamBuilder();
    TestTrue(TEXT("no way back to the builder"), Flow->GetStep() == ESkirmishStep::Match);
    Flow->GiveUp();
    C->GetLink()->Follow();
    TestTrue(TEXT("the match is over for both"), Linked.Versus->GetPhase() == ESkirmishPhase::Result && Flow->GetStep() == ESkirmishStep::Result);
    Flow->Rematch();
    TestTrue(TEXT("a rematch waits for the guest's word"), Linked.Versus->GetPhase() == ESkirmishPhase::Result && Linked.Versus->GetVote(0) == ESkirmishRematch::Swap);
    Linked.Link()->ServerRematch(static_cast<uint8>(ESkirmishRematch::Swap));
    C->GetLink()->Follow();
    TestTrue(TEXT("arranging again"), Flow->IsArranging());
    TestTrue(TEXT("from the other end"), C->GetMatch()->GetLocalSide() == 1 && Linked.Guest->GetViewSide() == 0 && Linked.Link()->Side == 0);
    TestTrue(TEXT("with its own figures"), C->GetSelection()->GetGroupCount() == 2 && Cast<ASkirmishCharacter>(C->GetPawn()) && Cast<ASkirmishCharacter>(C->GetPawn())->GetSide() == 1);
    TestEqual(TEXT("looking at the enemy"), FMath::Abs(FRotator::NormalizeAxis(C->GetControlRotation().Yaw)), 180.0, 1.0);
    Flow->GiveUp();
    C->GetLink()->Follow();
    Flow->NewMap();
    Linked.Link()->ServerRematch(static_cast<uint8>(ESkirmishRematch::NewMap));
    C->GetLink()->Follow();
    TestTrue(TEXT("a new map begins with the armies"), Flow->GetStep() == ESkirmishStep::NewGame && Flow->GetPreviewSeed() == Linked.Versus->GetMapSeed());
    Linked.Versus->Leave(1);
    C->GetLink()->Follow();
    TestTrue(TEXT("left alone: waiting for another"), Flow->GetStep() == ESkirmishStep::HostWait && Linked.Versus->GetPhase() == ESkirmishPhase::Waiting);
    return true;
}

LINK_TEST(FRulesRefusedTest, "OtherRulesPutTheGuestOut")
bool FRulesRefusedTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    // It keeps why a game ended, and a test world does not start it by itself.
    Linked.GameInstance->Init();
    ON_SCOPE_EXIT { Linked.GameInstance->Shutdown(); };
    ASkirmishController* C = Linked.Controller;
    C->GetLink()->Follow();
    const uint32 Map = SkirmishPlanChecksum(AGeneratedMap::Find(Linked.World)->GetPlan());
    Linked.Link()->ServerMapReady(Map, SkirmishRulesChecksum());
    TestTrue(TEXT("the same map and rules"), Linked.GameMode->GetGuest() == Linked.Guest);
    // Both wrong: other rules may well make another map, and are the reason to give.
    Linked.Link()->ServerMapReady(Map + 1, SkirmishRulesChecksum() + 1);
    TestNull(TEXT("put out"), Linked.GameMode->GetGuest());
    C->GetLink()->Follow();
    TestTrue(TEXT("the host waits again"), C->GetFlow()->GetStep() == ESkirmishStep::HostWait);
    TestEqual(TEXT("and is told why"), USkirmishFarewell::Take(*C), SkirmishRulesDifferText());
    return true;
}

LINK_TEST(FLeavingEndsItTest, "LeavingForTheMenuPutsTheGuestOut")
bool FLeavingEndsItTest::RunTest(const FString&)
{
    FLinkedWorld Linked;
    if (!TestNotNull(TEXT("world"), Linked.Versus)) { return false; }
    Linked.Controller->GetLink()->Follow();
    Linked.Controller->GetFlow()->MenuBack();
    TestTrue(TEXT("main menu"), Linked.Controller->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    TestTrue(TEXT("the match is off"), Linked.Versus->GetPhase() == ESkirmishPhase::Solo && !Linked.GameMode->GetGuest());
    return true;
}

LINK_TEST(FNetAutoFieldsNobodyTest, "NetAutoOnlySubmitsTheTeam")
bool FNetAutoFieldsNobodyTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->UnPossess();
    Skirmish.GameMode->SetTeamBuilderEnabled(true);
    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxNetAuto -SandboxTeam=Elves:Guards")));
    Skirmish.GameMode->RestartPlayer(C);
    FCommandLine::Set(*Launch);
    TestTrue(TEXT("the menu, and no match"), C->GetFlow()->GetStep() == ESkirmishStep::MainMenu);
    return true;
}

#endif
