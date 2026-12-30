#include "Match/SkirmishVersusComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishFieldComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Net/UnrealNetwork.h"
#include "Orders/GroupCommandComponent.h"

namespace
{
    constexpr float ArrangeSeconds = 90.f;
    constexpr double AwaySeconds = 60.0;
    constexpr double ResumeSeconds = 3.0;
}

FString SkirmishLeftText(ESkirmishPhase Was)
{
    return Was == ESkirmishPhase::Result ? TEXT("The other player left.") : TEXT("The other player left. No result.");
}

FString SkirmishTurnedAwayText() { return TEXT("The host is already in a match."); }

uint32 SkirmishPlanChecksum(const FMapPlan& Plan)
{
    uint32 Sum = FCrc::MemCrc32(Plan.Heights.GetData(), Plan.Heights.Num() * sizeof(float));
    Sum = FCrc::MemCrc32(Plan.Flags.GetData(), Plan.Flags.Num(), Sum);
    // Field by field: the padding between them is not the same everywhere.
    for (const FMapObject& Object : Plan.Objects)
    {
        Sum = FCrc::MemCrc32(&Object.Kind, sizeof(Object.Kind), Sum);
        Sum = FCrc::MemCrc32(&Object.Position, sizeof(Object.Position), Sum);
        Sum = FCrc::MemCrc32(&Object.YawDegrees, sizeof(Object.YawDegrees), Sum);
        Sum = FCrc::MemCrc32(&Object.Size, sizeof(Object.Size), Sum);
    }
    return Sum;
}

uint32 SkirmishRulesChecksum()
{
    FString Text;
    FArmyRules::StaticStruct()->ExportText(Text, &UArmyRulesSettings::GetRules(), nullptr, nullptr, PPF_None, nullptr);
    Text += FString::SanitizeFloat(UMapGenSettings::GetRules().SlowSpeedFactor);
    return FCrc::StrCrc32(*Text);
}

FString SkirmishRulesDifferText() { return TEXT("The two games have different balance rules."); }

USkirmishVersusComponent::USkirmishVersusComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
    SetIsReplicatedByDefault(true);
    for (int32 Player = 0; Player < 2; ++Player)
    {
        Armies[Player] = ESkirmishArmy::Dwarves;
        Sides[Player] = Player;
        bSubmitted[Player] = bReady[Player] = false;
        Votes[Player] = ESkirmishRematch::None;
    }
}

USkirmishVersusComponent* USkirmishVersusComponent::Find(const UWorld* World)
{
    const AGameStateBase* State = World ? World->GetGameState() : nullptr;
    return State ? State->FindComponentByClass<USkirmishVersusComponent>() : nullptr;
}

void USkirmishVersusComponent::Setup(USkirmishMatchComponent* InMatch)
{
    Match = InMatch;
    Match->OnOver.AddUObject(this, &USkirmishVersusComponent::OnMatchOver);
}

void USkirmishVersusComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(USkirmishVersusComponent, Phase);
    DOREPLIFETIME(USkirmishVersusComponent, MapSeed);
    DOREPLIFETIME(USkirmishVersusComponent, ArrangeEndsAt);
    DOREPLIFETIME(USkirmishVersusComponent, Outcome);
    DOREPLIFETIME(USkirmishVersusComponent, Armies);
    DOREPLIFETIME(USkirmishVersusComponent, Sides);
    DOREPLIFETIME(USkirmishVersusComponent, bSubmitted);
    DOREPLIFETIME(USkirmishVersusComponent, bReady);
    DOREPLIFETIME(USkirmishVersusComponent, Votes);
    DOREPLIFETIME(USkirmishVersusComponent, MatchNumber);
    DOREPLIFETIME(USkirmishVersusComponent, bAway);
    DOREPLIFETIME(USkirmishVersusComponent, ResumeIn);
}

void USkirmishVersusComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
    if (!GetOwner()->HasAuthority()) { return; }
    AdvanceTime(GetWorld()->GetTimeSeconds());
    AdvanceAway(GetWorld()->GetRealTimeSeconds());
    // World time stands still while paused, so the net driver would stop resending actors to a returning guest.
    if (GetWorld()->IsPaused() && (bAway || ResumeIn > 0))
    {
        for (FActorIterator It(GetWorld()); It; ++It)
        {
            if (It->GetIsReplicated()) { It->ForceNetUpdate(); }
        }
    }
}

void USkirmishVersusComponent::SetPhase(ESkirmishPhase InPhase)
{
    if (Phase == InPhase) { return; }
    Phase = InPhase;
    OnPhaseChanged.Broadcast();
}

void USkirmishVersusComponent::Join(int32 Player)
{
    Refusal.Reset();
    if (Player == 0 && Phase == ESkirmishPhase::Solo) { SetPhase(ESkirmishPhase::Waiting); }
    if (Player == 1 && Phase == ESkirmishPhase::Waiting)
    {
        RejoinToken = FGuid::NewGuid().ToString(EGuidFormats::Digits);
        Choose();
    }
}

void USkirmishVersusComponent::Choose()
{
    Clear();
    if (USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld()))
    {
        MapSeed = Field->PickSeed();
        if (Field->IsGeneratedMapEnabled())
        {
            if (AGeneratedMap* Map = Field->EnsureMap())
            {
                Map->Generate(MapSeed);
                Map->SetTwoViewers(true);
            }
        }
    }
    SetPhase(ESkirmishPhase::Choosing);
}

void USkirmishVersusComponent::Leave(int32 Player)
{
    if (!IsPlayer(Player) || Phase == ESkirmishPhase::Solo || (Player == 1 && Phase == ESkirmishPhase::Waiting)) { return; }
    ClearAway();
    RejoinToken.Reset();
    if (Phase != ESkirmishPhase::Waiting)
    {
        Clear();
        // The next match is a first one: the host at its own end, and nothing of this guest's kept.
        for (int32 Each = 0; Each < 2; ++Each)
        {
            Sides[Each] = Each;
            Layouts[Each] = FSkirmishLayout();
        }
        Match->SetLocalSide(0);
    }
    SetPhase(Player == 0 ? ESkirmishPhase::Solo : ESkirmishPhase::Waiting);
}

void USkirmishVersusComponent::ClearAway()
{
    bAway = false;
    bCountdownPending = false;
    AwayUntil = 0.0;
    ResumeAt = 0.0;
    ResumeIn = 0;
    SetPaused(false);
}

void USkirmishVersusComponent::SetPaused(bool bPause)
{
    UWorld* World = GetWorld();
    if (!World) { return; }
    UGameplayStatics::SetGamePaused(World, bPause);
    if (World->IsPaused() == bPause) { return; }
    // Test worlds without a local player still have WorldSettings.
    AWorldSettings* Settings = World->GetWorldSettings();
    if (!Settings) { return; }
    if (!bPause)
    {
        Settings->SetPauserPlayerState(nullptr);
        return;
    }
    APlayerController* PC = World->GetFirstPlayerController();
    APlayerState* Pauser = PC ? PC->PlayerState.Get() : nullptr;
    if (!Pauser) { Pauser = World->SpawnActor<APlayerState>(); }
    Settings->SetPauserPlayerState(Pauser);
}

void USkirmishVersusComponent::Clear()
{
    for (int32 Player = 0; Player < 2; ++Player)
    {
        Teams[Player] = FArmyTeam();
        Armies[Player] = ESkirmishArmy::Dwarves;
        bSubmitted[Player] = bReady[Player] = false;
        Votes[Player] = ESkirmishRematch::None;
    }
    Outcome = static_cast<uint8>(ESkirmishOutcome::Ongoing);
    ArrangeEndsAt = 0.f;
    Match->SetOutcome(ESkirmishOutcome::Ongoing);
    Match->SetOpponent({});
    if (USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld()))
    {
        Field->ClearCharacters();
        Field->ClearMatchActors();   // the shots
    }
    for (int32 Side = 0; Side < 2; ++Side) { Match->GetSideCommands(Side)->SetCharacters({}); }
    if (AGeneratedMap* Map = AGeneratedMap::Find(GetWorld())) { Map->SetTwoViewers(false); }
}

bool USkirmishVersusComponent::SubmitTeam(int32 Player, const FString& Team)
{
    FArmyTeam Parsed;
    if (!IsPlayer(Player) || Phase != ESkirmishPhase::Choosing || !FArmyTeam::Parse(Team, UArmyRulesSettings::GetRules(), Parsed)) { return false; }
    Teams[Player] = Parsed;
    bSubmitted[Player] = true;
    if (bSubmitted[0] && bSubmitted[1]) { Arrange(); }
    return true;
}

void USkirmishVersusComponent::WithdrawTeam(int32 Player)
{
    if (IsPlayer(Player) && Phase == ESkirmishPhase::Choosing) { bSubmitted[Player] = false; }
}

void USkirmishVersusComponent::Arrange()
{
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(GetWorld());
    if (!Field) { return; }
    Outcome = static_cast<uint8>(ESkirmishOutcome::Ongoing);
    Match->SetOutcome(ESkirmishOutcome::Ongoing);
    Match->SetOpponent({});
    Match->SetLocalSide(Sides[0]);
    for (int32 Player = 0; Player < 2; ++Player)
    {
        bReady[Player] = false;
        Votes[Player] = ESkirmishRematch::None;
    }
    ++MatchNumber;
    Field->SetNextSeed(MapSeed);
    Field->SpawnTeams(*Match, Teams[0], Teams[1]);
    // Fielded as a stand-in enemy, which stands its ground: the guest's Groups follow their Commander as the host's do.
    UGroupCommandComponent& Theirs = *Match->GetSideCommands(Sides[1]);
    TArray<ASkirmishCharacter*> Figures;
    for (int32 Group = 0; Group < Theirs.GetRoster()->GetGroupCount(); ++Group) { Figures.Append(Theirs.GetRoster()->GetMembers(Group)); }
    Theirs.SetCharacters(Figures);
    for (int32 Player = 0; Player < 2; ++Player) { Armies[Player] = Teams[Player].Army; }
    for (int32 Side = 0; Side < 2; ++Side) { Match->GetSideCommands(Side)->Hold(); }
    // In the frame they spawn, so that neither machine is ever sent the other's figures.
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It) { It->SetSeen(false); }
    // Also takes the hidden out of the paths. Again here: the map may be a new one.
    if (AGeneratedMap* Map = AGeneratedMap::Find(GetWorld())) { Map->SetTwoViewers(true); }
    // Here and not from the guest's machine: asked for one Group at a time, one could be refused for another yet to move.
    for (int32 Player = 0; Player < 2; ++Player) { SkirmishApplyLayout(*Match, Sides[Player], Teams[Player], Layouts[Player]); }
    ArrangeEndsAt = GetWorld()->GetTimeSeconds() + ArrangeSeconds;
    SetPhase(ESkirmishPhase::Arranging);
}

void USkirmishVersusComponent::Ready(int32 Player)
{
    if (!IsPlayer(Player) || Phase != ESkirmishPhase::Arranging || bAway || ResumeIn > 0) { return; }
    bReady[Player] = true;
    if (bReady[0] && bReady[1]) { Fight(); }
}

void USkirmishVersusComponent::AdvanceTime(float Now)
{
    if (Phase == ESkirmishPhase::Arranging && !bAway && ResumeIn == 0 && Now >= ArrangeEndsAt) { Fight(); }
}

void USkirmishVersusComponent::KeepLayouts()
{
    for (int32 Player = 0; Player < 2; ++Player) { Layouts[Player] = SkirmishLayoutOf(*Match, Sides[Player], Teams[Player]); }
}

void USkirmishVersusComponent::Fight()
{
    KeepLayouts();
    for (int32 Side = 0; Side < 2; ++Side) { Match->GetSideCommands(Side)->Release(); }
    // Sight starts now, from nothing.
    Match->ResetSight();
    SetPhase(ESkirmishPhase::Fighting);
}

void USkirmishVersusComponent::GiveUp(int32 Player)
{
    if (!IsPlayer(Player) || (Phase != ESkirmishPhase::Arranging && Phase != ESkirmishPhase::Fighting) || bAway || ResumeIn > 0) { return; }
    if (Phase == ESkirmishPhase::Arranging) { KeepLayouts(); }
    Finish(Sides[Player] == 0 ? ESkirmishOutcome::SecondWins : ESkirmishOutcome::FirstWins);
}

void USkirmishVersusComponent::VoteRematch(int32 Player, ESkirmishRematch Vote)
{
    if (!IsPlayer(Player) || Phase != ESkirmishPhase::Result || (Vote != ESkirmishRematch::Swap && Vote != ESkirmishRematch::NewMap)) { return; }
    Votes[Player] = Vote;
    if (Votes[1 - Player] == ESkirmishRematch::None) { return; }
    if (Votes[0] == ESkirmishRematch::NewMap && Votes[1] == ESkirmishRematch::NewMap)
    {
        Choose();
        return;
    }
    Swap(Sides[0], Sides[1]);
    Arrange();
}

void USkirmishVersusComponent::OnMatchOver(ESkirmishOutcome Result)
{
    // Reported every frame a side is gone, and by solo matches too.
    if (Phase == ESkirmishPhase::Fighting) { Finish(Result); }
}

void USkirmishVersusComponent::Finish(ESkirmishOutcome Result)
{
    Outcome = static_cast<uint8>(Result);
    Match->SetOutcome(Result);
    SetPhase(ESkirmishPhase::Result);
}

void USkirmishVersusComponent::Drop(double RealNow)
{
    if (Phase == ESkirmishPhase::Solo || Phase == ESkirmishPhase::Waiting) { return; }
    if (Phase != ESkirmishPhase::Arranging && Phase != ESkirmishPhase::Fighting)
    {
        Leave(1);
        return;
    }
    const bool bFirstDrop = !bAway && ResumeIn == 0;
    bAway = true;
    bCountdownPending = false;
    ResumeAt = 0.0;
    ResumeIn = 0;
    if (bFirstDrop) { AwayUntil = RealNow + AwaySeconds; }
    SetPaused(true);
}

void USkirmishVersusComponent::AdvanceAway(double RealNow)
{
    if (ResumeIn > 0)
    {
        if (bCountdownPending)
        {
            bCountdownPending = false;
            ResumeAt = RealNow + ResumeSeconds;
        }
        const double Left = ResumeAt - RealNow;
        if (Left <= 0.0)
        {
            ClearAway();
        }
        else { ResumeIn = FMath::Clamp(FMath::CeilToInt(Left), 1, 3); }
        return;
    }
    if (bAway && RealNow >= AwayUntil) { Leave(1); }
}

bool USkirmishVersusComponent::CheckMap(int32 Player, uint32 Checksum)
{
    if (!IsPlaying(Player)) { return false; }
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (Map && SkirmishPlanChecksum(Map->GetPlan()) == Checksum)
    {
        if (Player == 1 && bAway)
        {
            if (Phase == ESkirmishPhase::Arranging) { ClearAway(); }
            else if (Phase == ESkirmishPhase::Fighting)
            {
                bAway = false;
                ResumeIn = 3;
                bCountdownPending = true;
                ResumeAt = 0.0;
            }
        }
        return true;
    }
    Leave(1);
    return false;
}

bool USkirmishVersusComponent::CheckRules(int32 Player, uint32 Checksum)
{
    if (!IsPlaying(Player)) { return false; }
    if (Checksum == SkirmishRulesChecksum()) { return true; }
    Refusal = SkirmishRulesDifferText();
    Leave(1);
    return false;
}
