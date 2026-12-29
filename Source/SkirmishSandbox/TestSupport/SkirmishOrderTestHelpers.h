#pragma once

#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Match/SkirmishFieldComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishTestWorld.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Characters/SkirmishProjectile.h"
#include "Blueprint/UserWidget.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"

#define ORDER_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// Shifts every member of the Group so that its anchor is at To, at the same height. No order is given.
inline void MoveGroupTo(UGroupCommandComponent* Side, int32 Group, const FVector2D& To)
{
    const FVector2D Delta = To - FVector2D(Side->GetRoster()->GetAnchor(Group)->GetActorLocation());
    for (ASkirmishCharacter* Member : Side->GetRoster()->GetMembers(Group)) { Member->SetActorLocation(Member->GetActorLocation() + FVector(Delta, 0.0)); }
}

// The Groups a team of these codes spawns. Without a 'C' in them, the Commander's Group is not there.
inline int32 ExpectedGroups(const TCHAR* Codes)
{
    return TeamFrom(Codes).NumGroups() - (FCString::Strchr(Codes, TEXT('C')) ? 0 : 1);
}

inline int32 CountProjectiles(UWorld* World)
{
    int32 Count = 0;
    for (TActorIterator<ASkirmishProjectile> It(World); It; ++It) { ++Count; }
    return Count;
}

// The team on the flat arena with no enemies, each group on its own spot along Y.
inline bool SpawnSpread(FSkirmishTestWorld& Skirmish, const TCHAR* Text)
{
    if (!Skirmish.IsReady()) { return false; }
    SpawnCodes(Skirmish, Text);
    RemoveEnemies(Skirmish);
    ASkirmishController* C = Skirmish.Controller;
    for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
    {
        MoveGroupTo(C->GetMatch()->GetCommands(), Group, FVector2D(-600.f, -1200.f + 600.f * Group));
        // Moved by hand: this is where it defends.
        if (Group == C->GetMatch()->GetCommands()->GetControlled()) { continue; }   // in hand
        FGroupOrder Hold;
        Hold.Goal = C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation();
        C->GetMatch()->GetCommands()->Issue(Group, Hold);
    }
    Skirmish.Tick(30);
    return C->GetSelection()->GetGroupCount() == ExpectedGroups(Text);
}

// A one-figure enemy Group that stands there and holds its fire.
inline ASkirmishCharacter* SpawnEnemy(FSkirmishTestWorld& Skirmish, const FVector2D& At)
{
    const FTransform Spot(FRotator(0.f, 180.f, 0.f), FVector(At.X, At.Y, 98.f));
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    ASkirmishCharacter* Enemy = Skirmish.World->SpawnActor<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), Spot, Params);
    if (!Enemy) { return nullptr; }
    static int32 NextGroup = 100;
    Enemy->SetSide(1);
    Enemy->SetGroupId(NextGroup++);
    Enlist(Skirmish);
    return Enemy;
}

// Whether any of the player's figures has struck or swung at it lately.
inline bool WasAttacked(const FSkirmishTestWorld& Skirmish, const ASkirmishCharacter* Enemy)
{
    for (const ASkirmishCharacter* Character : Skirmish.Controller->GetSelection()->GetSquad())
    {
        if (IsValid(Character) && Enemy && Character->GetAttack()->GetAttackedEnemy() == Enemy) { return true; }
    }
    return false;
}

inline AActor* SpawnWall(UWorld* World, const FVector& At, const FVector& Scale)
{
    AStaticMeshActor* Wall = World->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
    Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
    Wall->SetActorScale3D(Scale);
    return Wall;
}

inline FVector At(const ASkirmishController* C, int32 Group) { return C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation(); }

struct FStand
    {
        const TCHAR* Unit;
        FVector2D At;
        float Yaw = 0.f;
    };

// Clears the field and stands one figure per Group on it, so that a blow can be read off each Group's health.
inline bool Field(FSkirmishTestWorld& Skirmish, TConstArrayView<FStand> Ours, TConstArrayView<FStand> Theirs)
    {
        if (!Skirmish.IsReady()) { return false; }
        for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It) { It->Destroy(); }
        int32 NextGroup = 0;
        const auto Spawn = [&](const FStand& Stand, int32 Side)
        {
            FActorSpawnParameters Params;
            Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
            const FTransform Spot(FRotator(0.f, Stand.Yaw, 0.f), FVector(Stand.At.X, Stand.At.Y, 98.f));
            ASkirmishCharacter* Character = Skirmish.World->SpawnActor<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), Spot, Params);
            Character->SetSide(Side);
            Character->SetGroupId(NextGroup);
            Character->SetSlot(NextGroup++);
            Become(Character, Stand.Unit);
            return Character;
        };
        TArray<ASkirmishCharacter*> Player, Enemy;
        for (const FStand& Stand : Ours) { Player.Add(Spawn(Stand, 0)); }
        for (const FStand& Stand : Theirs) { Enemy.Add(Spawn(Stand, 1)); }
        Skirmish.Controller->GetSelection()->SetSquad(Player);
        Skirmish.Controller->GetMatch()->SetEnemySquad(Enemy);
        return true;
    }

inline int32 Lost(const UGroupCommandComponent* Commands, int32 Group) { return Commands->GetRoster()->GetMaxHealth(Group) - Commands->GetRoster()->GetHealth(Group); }

// From the builder to the arranging step, on a named map. Codes as in TeamFrom.
inline bool OpenArranging(FSkirmishTestWorld& Skirmish, const TCHAR* Codes, int32 Seed = 5)
{
    if (!Skirmish.IsReady()) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetBuilder()->EnterTeamBuilder();
    C->GetBuilder()->SetTeam(TeamFrom(Codes));
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(Seed);
    return C->GetBuilder()->BuilderStart() && C->GetFlow()->IsArranging();
}

template <class T>
T* MakeMenuWidget(UWorld* World, const TCHAR* Asset)
{
    UClass* Class = LoadClass<T>(nullptr, *FString::Printf(TEXT("/Game/UI/%s.%s_C"), Asset, Asset));
    return Class ? CreateWidget<T>(World, Class) : nullptr;
}

#define BATTLE_SETUP(...) \
    FSkirmishTestWorld Skirmish; \
    if (!TestTrue(TEXT("field"), Field(Skirmish, __VA_ARGS__))) { return false; } \
    ASkirmishController* C = Skirmish.Controller; \
    USkirmishBattleComponent* Battle = C->GetMatch()->GetBattle(); \
    const UGroupCommandComponent* Us = C->GetMatch()->GetCommands(); \
    const UGroupCommandComponent* Them = C->GetMatch()->GetEnemyCommands(); \
    (void)Us; (void)Them; (void)Battle

#endif
