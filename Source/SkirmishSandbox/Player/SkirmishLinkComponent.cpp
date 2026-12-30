#include "Player/SkirmishLinkComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishFieldComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Match/SkirmishRequests.h"
#include "Match/SkirmishVersusComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/UnrealNetwork.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishNetwork.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Sight/SkirmishSightComponent.h"

namespace
{
    constexpr float ViewSeconds = 0.1f;
    // A dragged Group is asked for no more often than this.
    constexpr double PlaceSeconds = 0.1;
}

USkirmishLinkComponent::USkirmishLinkComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
    SetIsReplicatedByDefault(true);
    Shown = ESkirmishPhase::Solo;
}

void USkirmishLinkComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(USkirmishLinkComponent, Player);
    DOREPLIFETIME(USkirmishLinkComponent, Side);
    DOREPLIFETIME(USkirmishLinkComponent, View);
}

APlayerController& USkirmishLinkComponent::PC() const { return *CastChecked<APlayerController>(GetOwner()); }
USkirmishMatchComponent& USkirmishLinkComponent::Match() const { return *USkirmishMatchComponent::Find(GetWorld()); }
USkirmishVersusComponent& USkirmishLinkComponent::Versus() const { return *USkirmishVersusComponent::Find(GetWorld()); }

bool USkirmishLinkComponent::IsFielded() const
{
    const USkirmishVersusComponent* V = USkirmishVersusComponent::Find(GetWorld());
    return V && (V->GetPhase() == ESkirmishPhase::Arranging || V->GetPhase() == ESkirmishPhase::Fighting);
}

// ---- The host, for its guest ----

void USkirmishLinkComponent::Welcome()
{
    Dismiss();
    Player = 1;
    bLeaving = false;
    Match().GetBattle()->OnBlow.AddUObject(this, &USkirmishLinkComponent::OnBlow);
    Match().GetSight()->OnNewEnemy.AddUObject(this, &USkirmishLinkComponent::OnNewEnemy);
    for (const int32 OfSide : { 0, 1 })
    {
        Match().GetSideCommands(OfSide)->GetRoster()->OnWiped.AddUObject(this, &USkirmishLinkComponent::OnWiped, OfSide);
        Match().GetSideCommands(OfSide)->OnSighting.AddUObject(this, &USkirmishLinkComponent::OnSighting, OfSide);
    }
}

void USkirmishLinkComponent::Dismiss()
{
    Player = INDEX_NONE;
    Match().GetBattle()->OnBlow.RemoveAll(this);
    Match().GetSight()->OnNewEnemy.RemoveAll(this);
    for (const int32 OfSide : { 0, 1 })
    {
        Match().GetSideCommands(OfSide)->GetRoster()->OnWiped.RemoveAll(this);
        Match().GetSideCommands(OfSide)->OnSighting.RemoveAll(this);
    }
}

void USkirmishLinkComponent::SetSide(int32 InSide)
{
    Side = InSide;
    // Figures picked for another match, or for the other side.
    if (Versus().GetPhase() != ESkirmishPhase::Fighting) { Led = INDEX_NONE; }
    if (!IsGuest() && Player == 1 && IsFielded()) { ExportView(); }
}

void USkirmishLinkComponent::ExportView()
{
    View = SkirmishExportSide(Match(), Side);
    View.Answered = Answered;
    View.MatchNumber = Versus().GetMatchNumber();
}

void USkirmishLinkComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (IsGuest() || Player != 1) { return; }
    // Its own machine picks another Group when this one is gone; within the Group the next figure takes over here.
    if (IsFielded() && Led != INDEX_NONE) { Lead(Led); }
    SinceView += DeltaTime;
    if (!GetWorld()->IsPaused() && SinceView < ViewSeconds) { return; }
    SinceView = 0.f;
    ExportView();
}

void USkirmishLinkComponent::Lead(int32 Group)
{
    UGroupCommandComponent& Commands = *Match().GetSideCommands(Side);
    ASkirmishCharacter* Anchor = Commands.GetRoster()->GetAnchor(Group);
    if (!Anchor || (Anchor == PC().GetPawn() && Commands.IsControlledInHand())) { return; }
    Led = Group;
    // Let go already: this runs every tick.
    if (!PC().GetPawn() && !Commands.IsControlledInHand() && Commands.GetControlled() == Group) { return; }
    Commands.SetControlled(Group);
    // Only noted: a body handed over now could walk out of the start area.
    if (Versus().GetPhase() == ESkirmishPhase::Arranging) { return; }
    // Not left crouching or jumping by a key still down.
    if (ACharacter* Before = Cast<ACharacter>(PC().GetPawn()))
    {
        Before->UnCrouch();
        Before->StopJumping();
    }
    // Carrying out an Order it is driven here like any other Group, so the guest lets go: a possessed figure moves
    // only as its player's machine says.
    if (!Commands.IsControlledInHand())
    {
        PC().UnPossess();
        return;
    }
    PC().Possess(Anchor);
    Anchor->UnCrouch();
}

void USkirmishLinkComponent::ServerSubmitTeam_Implementation(const FString& Team) { Versus().SubmitTeam(Player, Team); }
void USkirmishLinkComponent::ServerWithdrawTeam_Implementation() { Versus().WithdrawTeam(Player); }
void USkirmishLinkComponent::ServerReady_Implementation() { Versus().Ready(Player); }
void USkirmishLinkComponent::ServerGiveUp_Implementation() { Versus().GiveUp(Player); }
void USkirmishLinkComponent::ServerRematch_Implementation(uint8 Vote) { Versus().VoteRematch(Player, static_cast<ESkirmishRematch>(Vote)); }
// Other rules or a wrong map end the match, and the game mode puts the guest out.
void USkirmishLinkComponent::ServerMapReady_Implementation(uint32 Checksum, uint32 RulesChecksum)
{
    if (Versus().CheckRules(Player, RulesChecksum)) { Versus().CheckMap(Player, Checksum); }
}

void USkirmishLinkComponent::ServerControl_Implementation(int32 Group)
{
    ++Answered;
    if (Player == 1 && IsFielded()) { Lead(Group); }
}

void USkirmishLinkComponent::ServerLeaving_Implementation()
{
    if (Player == 1) { bLeaving = true; }
}

void USkirmishLinkComponent::SayGoodbye()
{
    if (!IsGuest()) { return; }
    RejoinUrl.Reset();
    SkirmishForgetRejoin();
    ServerLeaving();
    if (UNetConnection* Conn = PC().GetNetConnection()) { Conn->FlushNet(true); }
}

void USkirmishLinkComponent::ClientRejoinToken_Implementation(const FString& Token)
{
    if (Token.IsEmpty() || !GetWorld()) { return; }
    const UNetDriver* Driver = GetWorld()->GetNetDriver();
    const FURL& Url = Driver && Driver->ServerConnection ? Driver->ServerConnection->URL : GetWorld()->URL;
    if (Url.Host.IsEmpty()) { return; }
    RejoinUrl = FString::Printf(TEXT("%s:%d?Rejoin=%s"), *Url.Host, Url.Port, *Token);
    if (IsFielded()) { KeepRejoin(true); }
}

void USkirmishLinkComponent::KeepRejoin(bool bForce)
{
    if (RejoinUrl.IsEmpty()) { return; }
    const double Now = static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp());
    if (!bForce && Now - RejoinKeptAt < 10.0) { return; }
    RejoinKeptAt = Now;
    SkirmishKeepRejoin(RejoinUrl, Now);
}

void USkirmishLinkComponent::ServerRequest_Implementation(const FSkirmishRequest& Request)
{
    // Counted whatever comes of it: the next view then differs, so the guest is sent it and shows what really stands.
    if (Request.IsAnswered()) { ++Answered; }
    if (Player != 1 || !IsFielded()) { return; }
    const bool bArranging = Versus().GetPhase() == ESkirmishPhase::Arranging;
    SkirmishApplyRequest(Match(), Side, Request, bArranging);
    if (!bArranging || Request.Kind != static_cast<uint8>(ESkirmishRequest::Place)) { return; }
    if (const ASkirmishCharacter* Anchor = Match().GetSideCommands(Side)->GetRoster()->GetAnchor(Request.Group))
    {
        ClientPlaced(Request.Group, FVector2D(Anchor->GetActorLocation()), static_cast<float>(Anchor->GetActorRotation().Yaw));
    }
}

// Only blows taken: nothing is said of the ones dealt, and the view has those.
void USkirmishLinkComponent::OnBlow(const FSkirmishBlowReport& Blow) { if (Blow.AttackerSide != Side) { ClientBlow(Blow); } }
void USkirmishLinkComponent::OnWiped(int32 Group, int32 OfSide) { ClientWiped(OfSide, Group); }
void USkirmishLinkComponent::OnNewEnemy(int32 Viewer, int32 Spotter) { if (Viewer == Side) { ClientSpotted(Spotter); } }
void USkirmishLinkComponent::OnSighting(int32 Group, int32 OfSide)
{
    if (OfSide == Side) { ClientSighting(Match().GetSideCommands(Side)->GetSightings().Last()); }
}

// ---- The guest, told by the host. The match may not have arrived yet, or be gone. ----

bool USkirmishLinkComponent::HasField() const { return bFielded && USkirmishMatchComponent::Find(GetWorld()); }

void USkirmishLinkComponent::ClientPlaced_Implementation(int32 Group, FVector2D Anchor, float Yaw)
{
    // One still on its way when the fight began would throw the figures back.
    if (HasField() && Sibling<USkirmishFlowComponent>().IsArranging()) { Sibling<USkirmishArrangeComponent>().Settle(Group, Anchor, Yaw); }
}

void USkirmishLinkComponent::ClientBlow_Implementation(const FSkirmishBlowReport& Blow)
{
    if (HasField()) { Match().GetBattle()->OnBlow.Broadcast(Blow); }
}

void USkirmishLinkComponent::ClientWiped_Implementation(int32 OfSide, int32 Group)
{
    if (HasField() && (OfSide == 0 || OfSide == 1)) { Match().GetSideCommands(OfSide)->GetRoster()->OnWiped.Broadcast(Group); }
}

void USkirmishLinkComponent::ClientSighting_Implementation(const FScoutSighting& Sighting)
{
    if (!HasField()) { return; }
    FScoutSighting Here = Sighting;
    Here.Time = GetWorld()->GetTimeSeconds();   // the two clocks differ
    Match().GetCommands()->Report(Here);
}

void USkirmishLinkComponent::ClientSpotted_Implementation(int32 Spotter)
{
    if (HasField()) { Match().GetSight()->OnNewEnemy.Broadcast(Side, Spotter); }
}

// ---- The player at this machine ----

void USkirmishLinkComponent::Setup()
{
    if (!IsGuest())
    {
        Player = 0;
        return;
    }
    // Arrived: what goes wrong from here is not a failed join.
    if (USkirmishFarewell* Farewell = USkirmishFarewell::Find(*this))
    {
        Farewell->bJoining = false;
        Farewell->bRejoining = false;
    }
    const auto Ask = [WeakThis = TWeakObjectPtr<USkirmishLinkComponent>(this)](const FSkirmishRequest& Request)
    {
        if (!WeakThis.IsValid()) { return; }
        if (Request.IsAnswered()) { ++WeakThis->Asked; }
        WeakThis->ServerRequest(Request);
    };
    for (const int32 OfSide : { 0, 1 }) { Match().GetSideCommands(OfSide)->Send = Ask; }
}

void USkirmishLinkComponent::SubmitTeam(const FString& Team) { if (IsGuest()) { ServerSubmitTeam(Team); } else { Versus().SubmitTeam(Player, Team); } }
void USkirmishLinkComponent::WithdrawTeam() { if (IsGuest()) { ServerWithdrawTeam(); } else { Versus().WithdrawTeam(Player); } }
void USkirmishLinkComponent::GiveUp() { if (IsGuest()) { ServerGiveUp(); } else { Versus().GiveUp(Player); } }

void USkirmishLinkComponent::Rematch(ESkirmishRematch Vote)
{
    if (IsGuest()) { ServerRematch(static_cast<uint8>(Vote)); }
    else { Versus().VoteRematch(Player, Vote); }
}

void USkirmishLinkComponent::Ready()
{
    if (!IsGuest())
    {
        Versus().Ready(Player);
        return;
    }
    SendPlace();
    ServerReady();
}

void USkirmishLinkComponent::Control(int32 Group)
{
    ++Asked;
    ServerControl(Group);
}

void USkirmishLinkComponent::Place(int32 Group, const FVector2D& Anchor, float Yaw)
{
    if (Placing && Placing->Group != Group) { SendPlace(); }
    FSkirmishRequest Request;
    Request.Kind = static_cast<uint8>(ESkirmishRequest::Place);
    Request.Group = Group;
    Request.Goal = FVector(Anchor, 0.0);
    Request.bHasYaw = true;
    Request.Yaw = Yaw;
    Placing = Request;
}

void USkirmishLinkComponent::SendPlace()
{
    if (!Placing) { return; }
    ++Asked;
    ServerRequest(*Placing);
    Placing.Reset();
    PlacedAt = GetWorld()->GetTimeSeconds();
}

void USkirmishLinkComponent::BuildMap()
{
    if (Versus().GetPhase() < ESkirmishPhase::Choosing || BuiltSeed == Versus().GetMapSeed()) { return; }
    AGeneratedMap* Map = USkirmishFieldComponent::EnsureMapIn(GetWorld());
    if (!Map) { return; }
    BuiltSeed = Versus().GetMapSeed();
    Map->Generate(*BuiltSeed);
    uint32 Checksum = SkirmishPlanChecksum(Map->GetPlan());
#if !UE_BUILD_SHIPPING
    // scripts/ue net: a guest whose map is not the host's.
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxNetBadMap"))) { ++Checksum; }
#endif
    ServerMapReady(Checksum, SkirmishRulesChecksum());
}

bool USkirmishLinkComponent::AreFiguresHere() const
{
    // The phase, the view and the figures come each on their own.
    if (View.MatchNumber != Versus().GetMatchNumber()) { return false; }
    const USkirmishRosterComponent& Roster = *Match().GetSideCommands(Side)->GetRoster();
    for (int32 Group = 0; Group < View.Groups.Num(); ++Group)
    {
        const FSkirmishOwnGroup& Told = View.Groups[Group];
        // As many as the health left stands for: all of them, unless the fight is on already.
        const int32 Standing = Told.MaxHealth > 0 ? FMath::DivideAndRoundUp(Told.Health * Told.Figures, Told.MaxHealth) : 0;
        if (Roster.GetMembers(Group).Num() < Standing) { return false; }
    }
    return View.Groups.Num() > 0;
}

void USkirmishLinkComponent::TakeField()
{
    Match().SetOutcome(ESkirmishOutcome::Ongoing);
    SkirmishApplySide(Match(), Side, View);
    // A Team taken back too late is on the field all the same.
    Sibling<USkirmishTeamBuilderComponent>().SetArmy(Versus().GetArmy(GetSeat()));
    TArray<ASkirmishCharacter*> Mine;
    const USkirmishRosterComponent& Roster = *Match().GetSideCommands(Side)->GetRoster();
    for (int32 Group = 0; Group < Roster.GetGroupCount(); ++Group) { Mine.Append(Roster.GetMembers(Group)); }
    Match().OnSidesChanged.Broadcast(Mine, nullptr);
    bViewWaits = true;   // taking sides forgot part of it
}

void USkirmishLinkComponent::Follow()
{
    const ESkirmishPhase Phase = Versus().GetPhase();
    if (IsGuest())
    {
        // Wait until the host's Player/Side replication arrives so LocalSide and figures are not inverted on rejoin.
        if (Player == INDEX_NONE) { return; }
        BuildMap();
        if (IsFielded()) { KeepRejoin(false); }
        if (MatchNumber != Versus().GetMatchNumber())
        {
            // Another match: nothing of the last one's Groups stays.
            MatchNumber = Versus().GetMatchNumber();
            bFielded = false;
            Placing.Reset();
            for (const int32 OfSide : { 0, 1 }) { Match().GetSideCommands(OfSide)->SetCharacters({}); }
        }
        Match().SetLocalSide(Side);
        if (GetWorld()->GetTimeSeconds() - PlacedAt >= PlaceSeconds) { SendPlace(); }
        Match().MirrorFigures();
        if (IsFielded() && !bFielded && !AreFiguresHere()) { return; }
        if (IsFielded() && !bFielded) { TakeField(); }
        if (bFielded && bViewWaits && View.Answered == Asked)
        {
            bViewWaits = false;
            SkirmishApplySide(Match(), Side, View);
        }
        // Let go by the host while its Group carries out an Order: the camera stays on the figure.
        const USkirmishSelectionComponent& Selection = Sibling<USkirmishSelectionComponent>();
        const int32 Slot = Selection.GetActiveSlot();
        if (!PC().GetPawn() && Sibling<USkirmishFlowComponent>().GetStep() == ESkirmishStep::Match
            && Selection.GetSquad().IsValidIndex(Slot) && IsValid(Selection.GetSquad()[Slot]))
        {
            PC().SetViewTarget(Selection.GetSquad()[Slot]);
        }
    }
    bFielded |= IsFielded();
    if (Phase == Shown) { return; }
    const ESkirmishPhase Was = Shown;
    Shown = Phase;
    USkirmishFlowComponent& Flow = Sibling<USkirmishFlowComponent>();
    USkirmishArrangeComponent& Arrange = Sibling<USkirmishArrangeComponent>();
    switch (Phase)
    {
    case ESkirmishPhase::Waiting:
        // Left alone. A guest that sees this is being put out, and goes to its own main menu with the reason.
        if (Was > ESkirmishPhase::Waiting && !IsGuest())
        {
            USkirmishFarewell::Tell(*this, Versus().GetRefusal().IsEmpty() ? SkirmishLeftText(Was) : Versus().GetRefusal());
            Flow.EnterHostWait();
        }
        bFielded = false;
        break;
    case ESkirmishPhase::Choosing:
        bFielded = false;
        Flow.EnterNewGame();
        break;
    case ESkirmishPhase::Arranging:
        if (IsGuest()) { KeepRejoin(true); }
        Arrange.EnterArranging();
        break;
    case ESkirmishPhase::Fighting:
        if (IsGuest()) { KeepRejoin(true); }
        Arrange.EnterMatch();
        break;
    case ESkirmishPhase::Result:
        if (IsGuest()) { SkirmishForgetRejoin(); }
        Arrange.ForgetGesture();
        if (Flow.GetStep() != ESkirmishStep::Result) { Flow.EndMatch(Versus().GetOutcome()); }
        break;
    default: bFielded = false; break;
    }
}
