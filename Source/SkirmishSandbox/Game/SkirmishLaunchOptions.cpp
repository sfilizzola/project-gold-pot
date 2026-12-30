#include "Game/SkirmishLaunchOptions.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Camera/CameraActor.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Containers/Ticker.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "Game/SkirmishGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Match/SkirmishFieldComponent.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishMatchComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Game/SkirmishController.h"
#include "Orders/GroupCommandComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishDebug.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "TimerManager.h"

void FSkirmishLaunchOptions::Apply(ASkirmishGameMode& Mode)
{
#if !UE_BUILD_SHIPPING
    // Agent tooling: -SandboxDumpAfter=<seconds> logs the game state once the squad has spawned.
    float DumpAfterSeconds = 0.f;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxDumpAfter="), DumpAfterSeconds) && DumpAfterSeconds > 0.f)
    {
        FTimerHandle Unused;
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode]()
        {
            SkirmishDebug::DumpState(Mode.GetWorld());
        }), DumpAfterSeconds, false);
    }
    // -SandboxAutoWalk makes the possessed character walk along -X (clear of the other characters) with a side-on camera, so a screenshot shows the walk cycle.
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxAutoWalk")))
    {
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(&Mode, [&Mode, bFollowRequested = false](float) mutable
        {
            APlayerController* Player = Mode.GetWorld() ? Mode.GetWorld()->GetFirstPlayerController() : nullptr;
            if (Player && Player->GetPawn() && Mode.GetWorld()->GetTimeSeconds() > 1.f)
            {
                if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFollow")))
                {
                    ASkirmishController* Skirmish = Cast<ASkirmishController>(Player);
                    if (Skirmish && !Skirmish->GetSelection()->IsFollowing() && !bFollowRequested) { bFollowRequested = true; Skirmish->GetSelection()->SelectAllForCommand(); Skirmish->GetOrderInput()->FollowCommander(); }
                }
                Player->SetControlRotation(FRotator(-5.f, 90.f, 0.f));
                Player->GetPawn()->AddMovementInput(-FVector::XAxisVector, 1.f);
            }
            return true;
        }));
    }
    // -SandboxAttack sends every AI group fighting to the enemy line after a second (combat checks without keyboard input).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxAttack")))
    {
        FTimerHandle Unused;
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode]()
        {
            if (ASkirmishController* Skirmish = Cast<ASkirmishController>(Mode.GetWorld()->GetFirstPlayerController()))
            {
                Skirmish->GetSelection()->SelectAllForCommand();
                // Short of the blocks, which would be in the way.
                const float Turn = Skirmish->GetMatch()->GetLocalSide() == 0 ? 1.f : -1.f;
                Skirmish->GetOrderInput()->OrderMoveTo(FVector(USkirmishFieldComponent::Find(Mode.GetWorld())->EnemyLineX() - Turn * 500.f, 0.f, 0.f), Turn > 0.f ? 0.f : 180.f, EGroupOrder::AttackMove);
            }
        }), 1.5f, false);
    }
    // -SandboxDefend has them defend where they stand (guard pose check).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxDefend")))
    {
        FTimerHandle Unused;
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode]()
        {
            if (ASkirmishController* Skirmish = Cast<ASkirmishController>(Mode.GetWorld()->GetFirstPlayerController()))
            {
                Skirmish->GetSelection()->SelectAllForCommand();
                Skirmish->GetOrderInput()->StopSelected();
            }
        }), 1.5f, false);
    }
    // -SandboxOrders=<group><what>[x/y]+... sets groups to work, to see them all at once: C defend, E attack-move, V scout
    // and M move with metres ahead and to the right of you, X stop, H hold fire, ! one hit, S select (put these last). Group 0
    // is you, for H and !. For example 1E60/-20+2V40/30+3H.
    FString OrderList;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxOrders="), OrderList))
    {
        FTimerHandle Unused;
        float After = 1.5f;
        FParse::Value(FCommandLine::Get(), TEXT("SandboxOrdersAfter="), After);
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode, OrderList]()
        {
            if (ASkirmishController* Skirmish = Cast<ASkirmishController>(Mode.GetWorld()->GetFirstPlayerController())) { SkirmishDebug::GiveOrders(*Skirmish, OrderList); }
        }), After, false);
    }
    // -SandboxOverview views the squad from the fixed builder camera (screenshots of sizes side by side).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxOverview")))
    {
        FTimerHandle Unused;
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode]()
        {
            USkirmishFieldComponent::Find(Mode.GetWorld())->FocusBuilderCamera(Mode.GetWorld()->GetFirstPlayerController());
        }), 1.5f, false);
    }
    // -SandboxMapShot views the whole generated map from straight above (the player's end at the bottom of the picture).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxMapShot")))
    {
        FTimerHandle Unused;
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode]()
        {
            APlayerController* Player = Mode.GetWorld()->GetFirstPlayerController();
            const float Yaw = USkirmishMatchComponent::Find(Mode.GetWorld())->GetLocalSide() == 0 ? 0.f : 180.f;
            ACameraActor* Above = Mode.GetWorld()->SpawnActor<ACameraActor>(FVector(0.f, 0.f, 19000.f), FRotator(-90.f, Yaw, 0.f));
            if (Player && Above) { Player->SetViewTarget(Above); }
        }), 1.5f, false);
    }
    // -SandboxTactical raises the tactical view, for screenshots of it.
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxTactical")))
    {
        FTimerHandle Unused;
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode]()
        {
            if (ASkirmishController* Player = Cast<ASkirmishController>(Mode.GetWorld()->GetFirstPlayerController()))
            {
                // A tap: pressed and released at once.
                const double Now = Mode.GetWorld()->GetTimeSeconds();
                Player->GetView()->TacticalPressed(Now);
                Player->GetView()->TacticalReleased(Now);
            }
        }), 1.5f, false);
    }
    // -SandboxShotAfter=<seconds> requests a screenshot (saved under Saved/Screenshots).
    float ShotAfterSeconds = 0.f;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxShotAfter="), ShotAfterSeconds) && ShotAfterSeconds > 0.f)
    {
        FTimerHandle Unused;
        Mode.GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(&Mode, [&Mode]()
        {
            if (APlayerController* Player = Mode.GetWorld()->GetFirstPlayerController())
            {
                Player->ConsoleCommand(TEXT("Shot showui"));
            }
        }), ShotAfterSeconds, false);
    }
#endif
}

#if !UE_BUILD_SHIPPING
namespace
{
    constexpr int32 NetRunner = 2;
    // shortcut: the guest gives up a fight this long. Two melee Groups in reach keep up with each other's drift and may
    // hardly strike for minutes (USkirmishAttackComponent::TickAttack, in solo matches too); drop this once that is mended.
    constexpr double NetGiveUpSeconds = 100.0;
    // The rematch only has to be fought at all.
    constexpr double NetRematchSeconds = 15.0;

    // The player that -SandboxNetAuto plays, on this machine.
    struct FNetAuto
    {
        TWeakObjectPtr<ASkirmishController> Player;
        ESkirmishPhase Phase = ESkirmishPhase::Solo;
        double PhaseAt = 0.0;       // when this phase was first seen here
        double LoggedAt = -1.0;
        double OrderedAt = -100.0;
        bool bPaused = false;
        bool bReady = false;
        bool bVoted = false;
        // A guest asks for one thing of each kind that the host refuses, shown here until it does.
        TOptional<FVector2D> StoodAt;
        bool bPlaceBack = false;
        bool bOrderAsked = false;
        bool bOrderBack = false;
        // And it walks its own figure a little way.
        TOptional<FVector> LedFrom;
        double LedAt = 0.0;
        bool bLed = false;
        // One Group of the host's runs from the first meeting: the guest must lose it and find it again.
        bool bRunning = false;
        bool bRan = false;
    };

    // Group:figures:health, of one's own whether the other side sees it, and where its first figure is, in cm. "-" for none.
    FString NetGroups(const USkirmishRosterComponent& Roster, bool bOwn, int32& OutFigures)
    {
        TArray<FString> Parts;
        for (int32 Group = 0; Group < Roster.GetGroupCount(); ++Group)
        {
            const TArray<ASkirmishCharacter*> Members = Roster.GetMembers(Group);
            OutFigures += Members.Num();
            if (Members.IsEmpty()) { continue; }
            FString Part = FString::Printf(TEXT("%d:%d:%d"), Group, Members.Num(), Roster.GetHealth(Group));
            if (bOwn) { Part += Members.ContainsByPredicate([](const ASkirmishCharacter* Member) { return Member->IsSeen(); }) ? TEXT(":1") : TEXT(":0"); }
            const FVector At = Members[0]->GetActorLocation();
            Part += FString::Printf(TEXT(":%.0f:%.0f"), At.X, At.Y);
            Parts.Add(Part);
        }
        return Parts.IsEmpty() ? FString(TEXT("-")) : FString::Join(Parts, TEXT(","));
    }

    void LogNetState(const ASkirmishController& Player, ESkirmishPhase Phase)
    {
        const USkirmishMatchComponent& Match = *Player.GetMatch();
        const AGeneratedMap* Map = AGeneratedMap::Find(Player.GetWorld());
        int32 Mine = 0, Theirs = 0;
        const FString Own = NetGroups(*Match.GetCommands()->GetRoster(), true, Mine);
        const FString Enemy = NetGroups(*Match.GetEnemyCommands()->GetRoster(), false, Theirs);
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET match=%d phase=%s mine=%d enemy=%d map=%u own=%s theirs=%s"),
            USkirmishVersusComponent::Find(Player.GetWorld())->GetMatchNumber(), *StaticEnum<ESkirmishPhase>()->GetNameStringByValue(static_cast<int64>(Phase)), Mine, Theirs, Map ? SkirmishPlanChecksum(Map->GetPlan()) : 0, *Own, *Enemy);
        const UNetDriver* Driver = Player.GetNetMode() == NM_ListenServer ? Player.GetWorld()->GetNetDriver() : nullptr;
        if (!Driver) { return; }
        for (const UNetConnection* Connection : Driver->ClientConnections)
        {
            const ASkirmishController* Other = Connection ? Cast<ASkirmishController>(Connection->PlayerController) : nullptr;
            if (Other && Other->GetLink()->Player == 1) { UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET outBps=%d"), Connection->OutBytesPerSecond); }
        }
    }

    void PlayArranging(FNetAuto& Auto, ASkirmishController& Player, double Now)
    {
        if (Player.HasAuthority() || Auto.bPlaceBack)
        {
            if (!Auto.bReady) { Player.GetArrange()->BeginMatch(); }
            Auto.bReady = true;
            return;
        }
        const ASkirmishCharacter* Anchor = Player.GetMatch()->GetCommands()->GetRoster()->GetAnchor(1);
        const AGeneratedMap* Map = AGeneratedMap::Find(Player.GetWorld());
        // Long enough for the host's first states of it to be in.
        if (!Anchor || !Map || Now - Auto.PhaseAt < 2.0) { return; }
        const FVector2D At(Anchor->GetActorLocation());
        if (!Auto.StoodAt)
        {
            Auto.StoodAt = At;
            const FVector2D Wrong = Map->GetPlan().StartZones[1 - Player.GetMatch()->GetLocalSide()].GetCenter();
            Player.GetArrange()->Settle(1, Wrong, 0.f);
            Player.GetLink()->Place(1, Wrong, 0.f);
        }
        else if (FVector2D::Distance(At, *Auto.StoodAt) < 50.0)
        {
            Auto.bPlaceBack = true;
            UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET refused place=reverted"));
        }
    }

    void PlayFighting(FNetAuto& Auto, ASkirmishController& Player, double Now)
    {
        UGroupCommandComponent& Commands = *Player.GetMatch()->GetCommands();
        const AGeneratedMap* Map = AGeneratedMap::Find(Player.GetWorld());
        if (!Map) { return; }
        const bool bFirst = USkirmishVersusComponent::Find(Player.GetWorld())->GetMatchNumber() == 1;
        if (!Player.HasAuthority() && !Auto.bOrderBack)
        {
            const int32 Group = Commands.GetControlled() == 1 ? 2 : 1;
            if (!Auto.bOrderAsked)
            {
                // Its own figure: only the host looks at whose it is.
                FGroupOrder Order;
                Order.Kind = EGroupOrder::AttackTarget;
                Order.Target = Commands.GetRoster()->GetAnchor(Commands.GetControlled());
                Auto.bOrderAsked = Commands.Issue(Group, Order) && Commands.GetOrder(Group).Kind == EGroupOrder::AttackTarget;
            }
            else if (Commands.GetOrder(Group).Kind != EGroupOrder::AttackTarget)
            {
                Auto.bOrderBack = true;
                UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET refused order=reverted"));
            }
            return;
        }
        if (!Player.HasAuthority() && !Auto.bLed && bFirst && FParse::Param(FCommandLine::Get(), TEXT("SandboxNetRejoin")))
        {
            // The first guest already walked forward 3 s before dropping; pace from where the figure stands.
            Auto.bLed = true;
            Auto.LedAt = Now - 4.0;
        }
        if (const APawn* Mine = Player.HasAuthority() || Auto.bLed ? nullptr : Player.GetPawn())
        {
            if (!Auto.LedFrom)
            {
                Auto.LedFrom = Mine->GetActorLocation();
                Auto.LedAt = Now;
            }
            // The last second is for the host to put it back, if it did not go along.
            if (Now - Auto.LedAt < 3.0) { Player.GetPawn()->AddMovementInput(FVector(Player.GetMatch()->GetLocalSide() == 0 ? 1.0 : -1.0, 0.0, 0.0)); }
            else if (Now - Auto.LedAt > 4.0)
            {
                Auto.bLed = true;
                UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET led=%.0f"), FVector::Dist2D(Mine->GetActorLocation(), *Auto.LedFrom));
            }
        }
        // Then to and fro for as long as the fight lasts: the run counts how often the host puts it back.
        if (Auto.bLed && Player.GetPawn())
        {
            // Back first and never far: it is not to walk into the fight.
            const double Way = FMath::Fmod(Now - Auto.LedAt - 4.0, 6.0) < 3.0 ? -1.0 : 1.0;
            Player.GetPawn()->AddMovementInput(FVector(Player.GetMatch()->GetLocalSide() == 0 ? Way : -Way, 0.0, 0.0));
        }
        const double Limit = !bFirst ? NetRematchSeconds
            : FParse::Param(FCommandLine::Get(), TEXT("SandboxNetRejoin")) ? NetGiveUpSeconds - 10.0 : NetGiveUpSeconds;
        if (!Player.HasAuthority() && Now - Auto.PhaseAt > Limit)
        {
            Player.GetFlow()->GiveUp();
            return;
        }
        const int32 Side = Player.GetMatch()->GetLocalSide();
        FGroupOrder Order;
        // Once it is seen, one Group of the host's goes home until it no longer is.
        const ASkirmishCharacter* Runner = Player.HasAuthority() ? Commands.GetRoster()->GetAnchor(NetRunner) : nullptr;
        if (Runner && !Auto.bRunning && !Auto.bRan && Runner->IsSeen())
        {
            Order.Kind = EGroupOrder::Move;
            Order.Goal = FVector(Map->GetPlan().StartZones[Side].GetCenter(), 0.0);
            Auto.bRunning = Commands.Issue(NetRunner, Order);
        }
        else if (Auto.bRunning && (!Runner || !Runner->IsSeen()))
        {
            Auto.bRunning = false;
            Auto.bRan = true;
        }
        if (Now - Auto.OrderedAt < 5.0) { return; }
        Auto.OrderedAt = Now;
        Order.Kind = EGroupOrder::AttackMove;
        Order.Goal = FVector(Map->GetPlan().StartZones[1 - Side].GetCenter(), 0.0);
        for (int32 Group = 0; Group < Commands.GetRoster()->GetGroupCount(); ++Group)
        {
            // Not again while it is under way: a new order goes back to enemies it had given up on. Nor the controlled
            // Group, whose figure is walked by hand above.
            if (Commands.GetOrder(Group).Kind != EGroupOrder::AttackMove && Group != Commands.GetControlled()
                && !(Auto.bRunning && Group == NetRunner)) { Commands.Issue(Group, Order); }
        }
    }
}
#endif

void FSkirmishLaunchOptions::TickNet(ASkirmishController& Player)
{
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxNetRejoin")) && Player.GetFlow()->GetStep() == ESkirmishStep::MainMenu && !Player.GetFlow()->IsConnecting())
    {
        static bool bRejoinRequested = false;
        if (!bRejoinRequested)
        {
            bRejoinRequested = true;
            Player.GetFlow()->RejoinGame();
        }
        return;
    }
    const ESkirmishPhase Phase = USkirmishVersusComponent::Find(Player.GetWorld())->GetPhase();
    FArmyTeam Team;
    if (Phase == ESkirmishPhase::Choosing && Player.GetFlow()->GetStep() == ESkirmishStep::NewGame
        && USkirmishFieldComponent::ReadCommandLineTeam(TEXT("SandboxTeam="), Team))
    {
        Player.GetFlow()->ContinueToBuilder();
        Player.GetBuilder()->SetTeam(Team);
        Player.GetBuilder()->BuilderStart();
    }
    const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("SandboxNetAuto"));
    if (!bAuto) { return; }
    static FNetAuto Auto;
    const double Now = Player.GetWorld()->GetRealTimeSeconds();
    if (Auto.Player != &Player || Auto.Phase != Phase)
    {
        const bool bWasPaused = Auto.Player == &Player && Auto.bPaused;
        Auto = FNetAuto();
        Auto.Player = &Player;
        Auto.Phase = Phase;
        Auto.PhaseAt = Now;
        Auto.bPaused = bWasPaused;
    }
    const bool bPaused = Player.GetWorld()->IsPaused();
    if (Player.HasAuthority() && bPaused != Auto.bPaused)
    {
        Auto.bPaused = bPaused;
        if (!bPaused) { Auto.bRunning = false; Auto.bRan = false; }
        UE_LOG(LogTemp, Display, TEXT("SANDBOX_NET paused=%d"), bPaused ? 1 : 0);
    }
    if (!bPaused && Player.GetFlow()->IsArranging() && Phase == ESkirmishPhase::Arranging) { PlayArranging(Auto, Player, Now); }
    if (!bPaused && Player.GetFlow()->IsPlaying() && Phase == ESkirmishPhase::Fighting) { PlayFighting(Auto, Player, Now); }
    const int32 Number = USkirmishVersusComponent::Find(Player.GetWorld())->GetMatchNumber();
    // Twice more: from the other ends, then on a new map.
    if (Phase == ESkirmishPhase::Result && Player.GetFlow()->GetStep() == ESkirmishStep::Result && Now - Auto.PhaseAt > 2.0 && !Auto.bVoted)
    {
        Auto.bVoted = true;
        if (Number == 1) { Player.GetFlow()->Rematch(); }
        else if (Number == 2) { Player.GetFlow()->NewMap(); }
    }
    if (Now - Auto.LoggedAt < 1.0) { return; }
    if (!Player.HasAuthority() && Player.GetLink()->Player == INDEX_NONE) { return; }
    Auto.LoggedAt = Now;
    LogNetState(Player, Phase);
#endif
}
