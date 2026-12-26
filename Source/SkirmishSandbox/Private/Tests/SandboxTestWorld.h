#pragma once

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxController.h"
#include "SandboxDummy.h"
#include "SandboxEnemy.h"
#include "SandboxGameMode.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

// Matches start with the groups following the Commander; this has them stand where they are instead.
inline void DefendAll(ASandboxController* C)
{
    for (int32 Group = 0; Group < C->GetGroupCount(); ++Group)
    {
        const ASandboxDummy* Anchor = C->GetGroupAnchor(Group);
        if (!Anchor) { continue; }
        FGroupOrder Hold;
        Hold.Goal = Anchor->GetActorLocation();
        C->GetCommands()->Issue(Group, Hold);
    }
}

// A throwaway game world running the real ASandboxGameMode with one controller and its squad.
struct FSandboxTestWorld
{
    UWorld* World = nullptr;
    UGameInstance* GameInstance = nullptr;
    ASandboxGameMode* GameMode = nullptr;
    ASandboxController* Controller = nullptr;

    // bGenerated plays on a generated map, as the game does; the default is the flat arena. Enemies are stopped blocks
    // unless Mix says otherwise.
    explicit FSandboxTestWorld(bool bGenerated = false, EEnemyMix Mix = EEnemyMix::Stopped)
    {
        World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SandboxTestWorld"));
        if (!World) { return; }
        FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        GameInstance = NewObject<UGameInstance>(GEngine);
        GameInstance->AddToRoot();
        Context.OwningGameInstance = GameInstance;
        Context.SetCurrentWorld(World);
        World->SetGameInstance(GameInstance);
        World->SetGameMode(FURL());
        GameMode = Cast<ASandboxGameMode>(World->GetAuthGameMode());
        if (GameMode)
        {
            GameMode->SetTeamBuilderEnabled(false);   // the squad spawns at once (four Mediums)
            GameMode->SetGeneratedMapEnabled(bGenerated);
            GameMode->SetEnemyMix(Mix);
        }
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        if (!GameMode) { return; }
        Controller = World->SpawnActor<ASandboxController>();
        if (!Controller) { return; }
        // No ULocalPlayer exists here, so mark the controller local or CharacterMovement ignores its input.
        Controller->SetAsLocalPlayerController();
        GameMode->RestartPlayer(Controller);
    }

    ~FSandboxTestWorld()
    {
        if (!World) { return; }
        GEngine->DestroyWorldContext(World);
        for (TActorIterator<AActor> It(World); It; ++It) { It->RouteEndPlay(EEndPlayReason::EndPlayInEditor); }
        World->DestroyWorld(false);
        if (GameInstance) { GameInstance->RemoveFromRoot(); }
    }

    bool IsReady() const { return World && GameMode && Controller && Controller->GetSquad().Num() > 0; }
    void Tick(int32 Frames, float DeltaSeconds = 1.f / 60.f)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            World->Tick(LEVELTICK_All, DeltaSeconds);
            // PlayerTick does not run here either, so do what it does each frame.
            Controller->HandleLosses();
            Controller->TickFire();
            Controller->GetCommands()->TickOrders(DeltaSeconds);
            Controller->UpdateGroupCamera(DeltaSeconds);
            for (TActorIterator<ASandboxEnemy> It(World); It; ++It) { It->Tick(DeltaSeconds); }
            // In this bare test world the engine scheduler never ticks the actors' components
            // (measured: pending input is never consumed), so tick the movement explicitly.
            for (ASandboxDummy* Dummy : Controller->GetSquad())
            {
                if (!IsValid(Dummy)) { continue; }
                Dummy->Tick(DeltaSeconds);   // ground speed, and the input of follows, orders and attacks
                Dummy->GetCharacterMovement()->TickComponent(DeltaSeconds, LEVELTICK_All, nullptr);
                // Animation and its notifies. TickComponent would assert here: nothing registered a tick function.
                Dummy->GetMesh()->TickAnimation(DeltaSeconds, false);
                Dummy->GetMesh()->RefreshBoneTransforms();
                Dummy->GetMesh()->ConditionallyDispatchQueuedAnimEvents();
            }
        }
    }
};

#endif
