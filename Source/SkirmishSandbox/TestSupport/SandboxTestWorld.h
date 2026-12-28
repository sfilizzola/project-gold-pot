#pragma once

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Army/ArmyRulesSettings.h"
#include "Combat/ArmyBattleComponent.h"
#include "Sight/ArmySightComponent.h"
#include "Player/SandboxController.h"
#include "Characters/SandboxDummy.h"
#include "Match/SandboxGameMode.h"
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

// Behaviour tests place figures by these numbers, so tuning the balance does not move their distances. The values the
// game ships are checked by Army.DefaultsMatchTheSpec.
struct FTestNumbers
{
    FArmyRules Shipped;
    FTestNumbers()
    {
        FArmyRules& Rules = GetMutableDefault<UArmyRulesSettings>()->Rules;
        Shipped = Rules;
        Rules.Combat.DamagePerPoint = 10;
        Rules.Sight.SightMetresPerPoint = 10;
        Rules.Sight.RangeMetresPerPoint = 5;
    }
    ~FTestNumbers() { GetMutableDefault<UArmyRulesSettings>()->Rules = Shipped; }
};

// A throwaway game world running the real ASandboxGameMode with one controller and its squad.
struct FSandboxTestWorld
{
    FTestNumbers Numbers;
    UWorld* World = nullptr;
    UGameInstance* GameInstance = nullptr;
    ASandboxGameMode* GameMode = nullptr;
    ASandboxController* Controller = nullptr;
    // Off for tests of movement alone, where the enemy is only something in the way.
    bool bFight = true;

    // bGenerated plays on a generated map, as the game does; the default is the flat arena.
    explicit FSandboxTestWorld(bool bGenerated = false)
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
        }
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        if (!GameMode) { return; }
        Controller = World->SpawnActor<ASandboxController>();
        if (!Controller) { return; }
        // No ULocalPlayer exists here, so mark the controller local or CharacterMovement ignores its input.
        Controller->SetAsLocalPlayerController();
        // Sight is switched on by the tests that are about it.
        Controller->GetSight()->bRevealAll = true;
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
            const bool bRunning = !Controller->IsArranging();
            if (bRunning)
            {
                Controller->GetCommands()->TickOrders(DeltaSeconds);
                Controller->GetEnemyCommands()->TickOrders(DeltaSeconds);
            }
            if (bRunning && bFight)
            {
                Controller->GetSight()->Advance(DeltaSeconds);
                if (!Controller->IsSandboxHeld()) { Controller->GetBattle()->Advance(DeltaSeconds); }
                Controller->UpdateOutcome();
            }
            Controller->UpdateGroupCamera(DeltaSeconds);
            // In this bare test world the engine scheduler never ticks the actors' components
            // (measured: pending input is never consumed), so tick the movement explicitly.
            // Both sides.
            for (TActorIterator<ASandboxDummy> It(World); It; ++It)
            {
                ASandboxDummy* Dummy = *It;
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

constexpr float EnemySizeCm = 84.f;

// A short code for a test Team, on the Orc list unless told otherwise (Elves have no models: all stand-in bodies): M = Archers (3 figures, shoot and strike, 4.5 m/s), L = Brute (1),
// S = Guards (4), each with a count. The Commander always comes first; "C1" only says it is wanted. Prices are not
// checked: tests field more than a match allows.
inline FArmyTeam TeamFrom(const TCHAR* Codes, ESandboxArmy Army = ESandboxArmy::OrcsAndGoblins)
{
    FArmyTeam Team;
    Team.SetArmy(Army);
    TArray<FString> Items;
    FString(Codes).ParseIntoArray(Items, TEXT(","));
    for (const FString& Item : Items)
    {
        const TCHAR Code = Item[0];
        const FName Unit = Code == TEXT('M') ? FName(TEXT("Archers")) : Code == TEXT('L') ? FName(TEXT("Brute")) : Code == TEXT('S') ? FName(TEXT("Guards")) : FName();
        for (int32 i = 0; !Unit.IsNone() && i < FCString::Atoi(*Item + 1); ++i) { Team.Units.Add(Unit); }
    }
    return Team;
}

// Fields the Team of a code on both sides. A code without C leaves the player's Commander out.
inline void SpawnCodes(const FSandboxTestWorld& Sandbox, const TCHAR* Codes, ESandboxArmy Army = ESandboxArmy::OrcsAndGoblins)
{
    const FArmyTeam Team = TeamFrom(Codes, Army);
    Sandbox.GameMode->SpawnTeams(Sandbox.Controller, Team, Team);
    if (FCString::Strchr(Codes, TEXT('C'))) { return; }
    TArray<ASandboxDummy*> Rest;
    for (ASandboxDummy* Dummy : Sandbox.Controller->GetSquad())
    {
        if (!IsValid(Dummy)) { continue; }
        if (Dummy->IsCommander()) { Dummy->Destroy(); }
        else { Rest.Add(Dummy); }
    }
    Sandbox.Controller->SetSquad(Rest);
}

// A basic Unit type of the Orc list, or its Commander for "Commander".
inline FArmyUnitType TestUnit(const TCHAR* Id)
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const FArmyUnitType* Unit = FName(Id) == TEXT("Commander") ? Rules.FindCommander(ESandboxArmy::OrcsAndGoblins)
        : Rules.FindUnit(ESandboxArmy::OrcsAndGoblins, Id);
    return Unit ? *Unit : FArmyUnitType();
}

// Gives a figure already on the field another Unit type.
inline void Become(ASandboxDummy* Dummy, const TCHAR* Id) { Dummy->ApplyUnit(TestUnit(Id), UArmyRulesSettings::GetRules()); }

// Every figure of the other side.
inline TArray<ASandboxDummy*> EnemiesIn(const FSandboxTestWorld& Sandbox)
{
    TArray<ASandboxDummy*> Enemies;
    for (TActorIterator<ASandboxDummy> It(Sandbox.World); It; ++It)
    {
        if (IsValid(*It) && It->GetSide() != 0) { Enemies.Add(*It); }
    }
    return Enemies;
}

// Makes every lone figure of the other side a Group of its own army, so it can be fought. It holds its fire.
inline void Enlist(const FSandboxTestWorld& Sandbox)
{
    Sandbox.Controller->SetEnemySquad(EnemiesIn(Sandbox));
    UGroupCommandComponent* Theirs = Sandbox.Controller->GetEnemyCommands();
    for (int32 Group = 0; Group < Theirs->GetGroupCount(); ++Group) { Theirs->SetHoldFire(Group, true); }
}

inline void RemoveEnemies(const FSandboxTestWorld& Sandbox)
{
    for (ASandboxDummy* Enemy : EnemiesIn(Sandbox)) { Enemy->Destroy(); }
    Sandbox.Controller->SetEnemySquad({});
}

#endif
