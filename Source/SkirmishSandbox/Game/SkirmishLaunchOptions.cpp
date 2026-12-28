#include "Game/SkirmishLaunchOptions.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Camera/CameraActor.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Game/SkirmishGameMode.h"
#include "GameFramework/PlayerController.h"
#include "Match/SkirmishFieldComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Game/SkirmishController.h"
#include "Player/SkirmishDebug.h"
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
