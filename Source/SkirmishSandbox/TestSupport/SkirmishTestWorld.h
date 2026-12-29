#pragma once

#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Army/ArmyRulesSettings.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Sight/SkirmishSightComponent.h"
#include "Game/SkirmishController.h"
#include "Characters/SkirmishCharacter.h"
#include "Game/SkirmishGameMode.h"
#include "Match/SkirmishFieldComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"

// Matches start with the groups following the Commander; this has them stand where they are instead.
inline void DefendAll(ASkirmishController* C)
{
    for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
    {
        const ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(Group);
        // The controlled Group is in hand, and an order would take it out.
        if (!Anchor || Group == C->GetMatch()->GetCommands()->GetControlled()) { continue; }
        FGroupOrder Hold;
        Hold.Goal = Anchor->GetActorLocation();
        C->GetMatch()->GetCommands()->Issue(Group, Hold, false);   // setup, not a player's order: switching in takes it in hand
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
        Rules.SpecialRules.Reset();
        Rules.Field.SpeedCm = { 150, 300, 450, 600, 750 };
        Rules.Combat.SecondsBetweenBlows = { 1.f, 1.f, 1.f, 1.f, 1.f };
    }
    ~FTestNumbers() { GetMutableDefault<UArmyRulesSettings>()->Rules = Shipped; }
};

// A throwaway game world running the real ASkirmishGameMode with one controller and its squad.
struct FSkirmishTestWorld
{
    FTestNumbers Numbers;
    UWorld* World = nullptr;
    UGameInstance* GameInstance = nullptr;
    ASkirmishGameMode* GameMode = nullptr;
    ASkirmishController* Controller = nullptr;
    // Off for tests of movement alone, where the enemy is only something in the way.
    bool bFight = true;

    // bGenerated plays on a generated map, as the game does; the default is the flat arena.
    explicit FSkirmishTestWorld(bool bGenerated = false)
    {
        World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("SkirmishTestWorld"));
        if (!World) { return; }
        FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
        GameInstance = NewObject<UGameInstance>(GEngine);
        GameInstance->AddToRoot();
        Context.OwningGameInstance = GameInstance;
        Context.SetCurrentWorld(World);
        World->SetGameInstance(GameInstance);
        World->SetGameMode(FURL());
        GameMode = Cast<ASkirmishGameMode>(World->GetAuthGameMode());
        if (GameMode)
        {
            GameMode->SetTeamBuilderEnabled(false);   // the squad spawns at once (four Mediums)
            USkirmishFieldComponent::Find(World)->SetGeneratedMapEnabled(bGenerated);
            USkirmishFieldComponent::Find(World)->SetOpponentEnabled(false);   // the enemy stands, unless a test says otherwise
        }
        World->InitializeActorsForPlay(FURL());
        World->BeginPlay();
        if (!GameMode) { return; }
        Controller = World->SpawnActor<ASkirmishController>();
        if (!Controller) { return; }
        // No ULocalPlayer exists here, so mark the controller local or CharacterMovement ignores its input.
        Controller->SetAsLocalPlayerController();
        Controller->BindMatch();
        // Sight is switched on by the tests that are about it.
        Controller->GetMatch()->GetSight()->bRevealAll = true;
        GameMode->RestartPlayer(Controller);
    }

    ~FSkirmishTestWorld()
    {
        if (!World) { return; }
        GEngine->DestroyWorldContext(World);
        for (TActorIterator<AActor> It(World); It; ++It) { It->RouteEndPlay(EEndPlayReason::EndPlayInEditor); }
        World->DestroyWorld(false);
        if (GameInstance) { GameInstance->RemoveFromRoot(); }
    }

    bool IsReady() const { return World && GameMode && Controller && Controller->GetSelection()->GetSquad().Num() > 0; }
    void Tick(int32 Frames, float DeltaSeconds = 1.f / 60.f)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            World->Tick(LEVELTICK_All, DeltaSeconds);
            // PlayerTick does not run here either, so do what it does each frame.
            Controller->GetSelection()->HandleLosses();
            if (!Controller->GetFlow()->IsArranging()) { Controller->GetMatch()->Advance(DeltaSeconds, bFight); }
            Controller->GetView()->UpdateGroupCamera(DeltaSeconds);
            // In this bare test world the engine scheduler never ticks the actors' components
            // (measured: pending input is never consumed), so tick the movement explicitly.
            // Both sides.
            for (TActorIterator<ASkirmishCharacter> It(World); It; ++It)
            {
                ASkirmishCharacter* Character = *It;
                if (!IsValid(Character)) { continue; }
                Character->Tick(DeltaSeconds);   // ground speed, and the input of follows, orders and attacks
                Character->GetCharacterMovement()->TickComponent(DeltaSeconds, LEVELTICK_All, nullptr);
                // Animation and its notifies. TickComponent would assert here: nothing registered a tick function.
                Character->GetMesh()->TickAnimation(DeltaSeconds, false);
                Character->GetMesh()->RefreshBoneTransforms();
                Character->GetMesh()->ConditionallyDispatchQueuedAnimEvents();
            }
        }
    }
};

constexpr float EnemySizeCm = 84.f;

// A short code for a test Team, on the Orc list unless told otherwise (only Elf Guards, Riders and Brute are stand-in bodies): M = Archers (3 figures, shoot and strike, 4.5 m/s), L = Brute (1),
// S = Guards (4), each with a count. The Commander always comes first; "C1" only says it is wanted. Prices are not
// checked: tests field more than a match allows.
inline FArmyTeam TeamFrom(const TCHAR* Codes, ESkirmishArmy Army = ESkirmishArmy::OrcsAndGoblins)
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
inline void SpawnCodes(const FSkirmishTestWorld& Skirmish, const TCHAR* Codes, ESkirmishArmy Army = ESkirmishArmy::OrcsAndGoblins)
{
    const FArmyTeam Team = TeamFrom(Codes, Army);
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), Team, Team);
    if (FCString::Strchr(Codes, TEXT('C'))) { return; }
    TArray<ASkirmishCharacter*> Rest;
    for (ASkirmishCharacter* Character : Skirmish.Controller->GetSelection()->GetSquad())
    {
        if (!IsValid(Character)) { continue; }
        if (Character->IsCommander()) { Character->Destroy(); }
        else { Rest.Add(Character); }
    }
    Skirmish.Controller->GetSelection()->SetSquad(Rest);
}

// A basic Unit type of the Orc list, or its Commander for "Commander".
inline FArmyUnitType TestUnit(const TCHAR* Id)
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const FArmyUnitType* Unit = FName(Id) == TEXT("Commander") ? Rules.FindCommander(ESkirmishArmy::OrcsAndGoblins)
        : Rules.FindUnit(ESkirmishArmy::OrcsAndGoblins, Id);
    return Unit ? *Unit : FArmyUnitType();
}

// Gives a figure already on the field another Unit type.
inline void Become(ASkirmishCharacter* Character, const TCHAR* Id) { Character->ApplyUnit(TestUnit(Id), UArmyRulesSettings::GetRules()); }

// Gives every figure its Unit type again, for a test that changes the rules after they are on the field.
inline void Refit(const FSkirmishTestWorld& Skirmish)
{
    for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It)
    {
        if (IsValid(*It)) { It->ApplyUnit(FArmyUnitType(It->GetUnit()), UArmyRulesSettings::GetRules()); }
    }
}

// Every figure of the other side.
inline TArray<ASkirmishCharacter*> EnemiesIn(const FSkirmishTestWorld& Skirmish)
{
    TArray<ASkirmishCharacter*> Enemies;
    for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It)
    {
        if (IsValid(*It) && It->GetSide() != 0) { Enemies.Add(*It); }
    }
    return Enemies;
}

// Makes every lone figure of the other side a Group of its own army, so it can be fought. It holds its fire.
inline void Enlist(const FSkirmishTestWorld& Skirmish)
{
    Skirmish.Controller->GetMatch()->SetEnemySquad(EnemiesIn(Skirmish));
    UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetEnemyCommands();
    for (int32 Group = 0; Group < Theirs->GetRoster()->GetGroupCount(); ++Group) { Theirs->SetHoldFire(Group, true); }
}

inline void RemoveEnemies(const FSkirmishTestWorld& Skirmish)
{
    for (ASkirmishCharacter* Enemy : EnemiesIn(Skirmish)) { Enemy->Destroy(); }
    Skirmish.Controller->GetMatch()->SetEnemySquad({});
}

#endif
