#include "Player/SkirmishDebug.h"
#include "Orders/GroupCommandComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishMenu.h"

const TCHAR* SkirmishDebug::StepName(ESkirmishStep Step)
{
    switch (Step)
    {
    case ESkirmishStep::MainMenu: return TEXT("mainMenu");
    case ESkirmishStep::HostWait: return TEXT("hostWait");
    case ESkirmishStep::Join: return TEXT("join");
    case ESkirmishStep::NewGame: return TEXT("newGame");
    case ESkirmishStep::Builder: return TEXT("builder");
    case ESkirmishStep::Arrange: return TEXT("arrange");
    case ESkirmishStep::Match: return TEXT("match");
    case ESkirmishStep::Result: return TEXT("result");
    case ESkirmishStep::SandboxSetup: return TEXT("sandboxSetup");
    }
    return TEXT("unknown");
}

#if !UE_BUILD_SHIPPING

#include "GameFramework/PlayerController.h"
#include "Characters/SkirmishCharacter.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "Map/SkirmishArena.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogSkirmish, Log, All);

namespace
{
    UWorld* FindPlayWorld()
    {
        if (!GEngine) { return nullptr; }
        for (const FWorldContext& Context : GEngine->GetWorldContexts())
        {
            if (Context.World() && (Context.WorldType == EWorldType::Game || Context.WorldType == EWorldType::PIE))
            {
                return Context.World();
            }
        }
        return nullptr;
    }

    TSharedRef<FJsonValue> Vec3(const FVector& V)
    {
        return MakeShared<FJsonValueArray>(TArray<TSharedPtr<FJsonValue>>{
            MakeShared<FJsonValueNumber>(V.X), MakeShared<FJsonValueNumber>(V.Y), MakeShared<FJsonValueNumber>(V.Z)});
    }
}

void SkirmishDebug::DumpState(UWorld* World)
{
    if (!World) { World = FindPlayWorld(); }
    if (!World)
    {
        UE_LOG(LogSkirmish, Warning, TEXT("Sandbox.Dump: no game or PIE world is running."));
        return;
    }

    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    const APlayerController* Controller = World->GetFirstPlayerController();
    if (Controller && !Controller->FindComponentByClass<USkirmishSelectionComponent>()) { Controller = nullptr; }
    Root->SetNumberField(TEXT("activeSlot"), Controller ? Controller->FindComponentByClass<USkirmishSelectionComponent>()->GetActiveSlot() : -1);
    Root->SetNumberField(TEXT("activeGroup"), Controller ? Controller->FindComponentByClass<USkirmishSelectionComponent>()->GetActiveGroup() : -1);

    Root->SetBoolField(TEXT("following"), Controller && Controller->FindComponentByClass<USkirmishSelectionComponent>()->IsFollowing());
    Root->SetBoolField(TEXT("inTeamBuilder"), Controller && Controller->FindComponentByClass<USkirmishFlowComponent>()->IsInTeamBuilder());
    if (Controller)
    {
        Root->SetStringField(TEXT("step"), SkirmishDebug::StepName(Controller->FindComponentByClass<USkirmishFlowComponent>()->GetStep()));
        static const TCHAR* Armies[] = { TEXT("dwarves"), TEXT("orcsAndGoblins"), TEXT("elves") };
        Root->SetStringField(TEXT("army"), Armies[static_cast<int32>(Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->GetArmy())]);
    }
    if (Controller) { Root->SetStringField(TEXT("team"), Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->GetTeam().ToString()); }
    if (Controller && Controller->PlayerCameraManager)
    {
        TSharedRef<FJsonObject> Camera = MakeShared<FJsonObject>();
        Camera->SetField(TEXT("location"), Vec3(Controller->PlayerCameraManager->GetCameraLocation()));
        Camera->SetNumberField(TEXT("pitch"), FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch));
        const ASkirmishCharacter* Pawn = Cast<ASkirmishCharacter>(Controller->GetPawn());
        Camera->SetNumberField(TEXT("distance"), Pawn ? Pawn->GetCameraRig()->GetCameraArmLength() : 0.f);
        Camera->SetBoolField(TEXT("tactical"), Controller->FindComponentByClass<USkirmishViewComponent>()->IsTacticalView());
        Camera->SetBoolField(TEXT("cursor"), Controller->bShowMouseCursor);
        Root->SetObjectField(TEXT("camera"), Camera);
    }

    const AGeneratedMap* Map = AGeneratedMap::Find(World);
    const float SizeMeters = Map ? Map->GetPlan().SizeCm / 100.f : ASkirmishArena::ArenaSizeMeters;
    if (Map)
    {
        TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
        Entry->SetNumberField(TEXT("seed"), Map->GetPlan().Seed);
        Entry->SetNumberField(TEXT("attempt"), Map->GetPlan().Attempt);
        Entry->SetNumberField(TEXT("planMs"), Map->GetPlanMs());
        Entry->SetNumberField(TEXT("buildMs"), Map->GetBuildMs());
        Entry->SetNumberField(TEXT("objects"), Map->GetPlan().Objects.Num());
        Root->SetObjectField(TEXT("map"), Entry);
    }

    TSharedRef<FJsonObject> Arena = MakeShared<FJsonObject>();
    Arena->SetArrayField(TEXT("sizeMeters"), { MakeShared<FJsonValueNumber>(SizeMeters), MakeShared<FJsonValueNumber>(SizeMeters) });
    Root->SetObjectField(TEXT("arena"), Arena);

    TArray<TSharedPtr<FJsonValue>> Characters;
    if (Controller)
    {
        for (const ASkirmishCharacter* Character : Controller->FindComponentByClass<USkirmishSelectionComponent>()->GetSquad())
        {
            if (!IsValid(Character)) { continue; }
            TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
            Entry->SetNumberField(TEXT("slot"), Character->GetSlot());
            Entry->SetNumberField(TEXT("group"), Controller->FindComponentByClass<USkirmishSelectionComponent>()->GroupIndexOf(Character));
            Entry->SetStringField(TEXT("unit"), Character->GetUnit().Id.ToString());
            Entry->SetNumberField(TEXT("scale"), Character->GetActorScale3D().X);
            Entry->SetNumberField(TEXT("hp"), USkirmishMatchComponent::Find(Controller->GetWorld())->GetCommands()->GetRoster()->GetHealth(Controller->FindComponentByClass<USkirmishSelectionComponent>()->GroupIndexOf(Character)));
            Entry->SetNumberField(TEXT("maxWalkSpeed"), Character->GetCharacterMovement()->MaxWalkSpeed);
            Entry->SetNumberField(TEXT("ranged"), Character->GetUnit().Stats.Ranged);
            Entry->SetNumberField(TEXT("melee"), Character->GetUnit().Stats.Melee);
            Entry->SetNumberField(TEXT("defense"), Character->GetUnit().Stats.Defense);
            Entry->SetField(TEXT("location"), Vec3(Character->GetActorLocation()));
            Entry->SetNumberField(TEXT("yaw"), Character->GetActorRotation().Yaw);
            Entry->SetNumberField(TEXT("speed"), Character->GetVelocity().Size2D());
            Entry->SetStringField(TEXT("order"), GroupOrderName(USkirmishMatchComponent::Find(Controller->GetWorld())->GetCommands()->GetOrder(Controller->FindComponentByClass<USkirmishSelectionComponent>()->GroupIndexOf(Character)).Kind));
            Entry->SetStringField(TEXT("anim"), Character->GetAnimName());
            if (Character->GetMover()->HasMoveOrder()) { Entry->SetField(TEXT("moveGoal"), Vec3(Character->GetMover()->GetMoveGoal())); }
            Entry->SetBoolField(TEXT("crouched"), Character->bIsCrouched);
            Entry->SetBoolField(TEXT("possessed"), Controller->GetPawn() == Character);
            Characters.Add(MakeShared<FJsonValueObject>(Entry));
        }
    }
    Root->SetArrayField(TEXT("characters"), Characters);

    TArray<TSharedPtr<FJsonValue>> Enemies;
    if (World)
    {
        for (TActorIterator<ASkirmishCharacter> It(World); It; ++It)
        {
            if (It->GetSide() == USkirmishMatchComponent::Find(World)->GetLocalSide()) { continue; }
            TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
            Entry->SetStringField(TEXT("unit"), It->GetUnit().Id.ToString());
            Entry->SetField(TEXT("location"), Vec3(It->GetActorLocation()));
            Enemies.Add(MakeShared<FJsonValueObject>(Entry));
        }
    }
    Root->SetArrayField(TEXT("enemies"), Enemies);

    FString Json;
    TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer =
        TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Json);
    FJsonSerializer::Serialize(Root, Writer);

    UE_LOG(LogSkirmish, Display, TEXT("SANDBOX_DUMP_BEGIN"));
    UE_LOG(LogSkirmish, Display, TEXT("%s"), *Json);
    UE_LOG(LogSkirmish, Display, TEXT("SANDBOX_DUMP_END"));
    FFileHelper::SaveStringToFile(Json, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AgentLogs/state.json")));
}

void SkirmishDebug::GiveOrders(APlayerController& Controller, const FString& List)
{
    TArray<FString> Items;
    List.ParseIntoArray(Items, TEXT("+"));
    for (const FString& Item : Items)
    {
        const int32 Group = Item.Len() < 2 ? INDEX_NONE
            : Item[0] == TEXT('0') ? Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetActiveGroup() : Controller.FindComponentByClass<USkirmishSelectionComponent>()->GroupForNumber(Item[0] - TEXT('0'));
        const APawn* You = Controller.GetPawn();
        if (!You || !Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetGroupAnchor(Group))
        {
            UE_LOG(LogSkirmish, Warning, TEXT("-SandboxOrders: no group for %s"), *Item);
            continue;
        }
        FString Ahead, Right;
        Item.Mid(2).Split(TEXT("/"), &Ahead, &Right);
        const float Turn = USkirmishMatchComponent::Find(Controller.GetWorld())->GetLocalSide() == 0 ? 1.f : -1.f;
        const float Yaw = Turn > 0.f ? 0.f : 180.f;
        const FVector Goal = You->GetActorLocation() + FVector(FCString::Atof(*Ahead), FCString::Atof(*Right), 0.f) * Turn * 100.f;
        if (Item[1] == TEXT('S'))
        {
            Controller.FindComponentByClass<USkirmishSelectionComponent>()->ToggleCommandGroup(Group);
            continue;
        }
        Controller.FindComponentByClass<USkirmishSelectionComponent>()->ClickRecipient(Group, false);
        switch (Item[1])
        {
        case TEXT('C'): Controller.FindComponentByClass<USkirmishOrderInputComponent>()->OrderMoveTo(Goal, Yaw, EGroupOrder::Defend); break;
        case TEXT('E'): Controller.FindComponentByClass<USkirmishOrderInputComponent>()->OrderMoveTo(Goal, Yaw, EGroupOrder::AttackMove); break;
        case TEXT('V'): Controller.FindComponentByClass<USkirmishOrderInputComponent>()->OrderMoveTo(Goal, Yaw, EGroupOrder::Scout); break;
        case TEXT('M'): Controller.FindComponentByClass<USkirmishOrderInputComponent>()->OrderMoveTo(Goal, Yaw, EGroupOrder::Move); break;
        case TEXT('X'): Controller.FindComponentByClass<USkirmishOrderInputComponent>()->StopSelected(); break;
        case TEXT('H'): Controller.FindComponentByClass<USkirmishOrderInputComponent>()->ToggleHoldFire(); break;
        case TEXT('!'): USkirmishMatchComponent::Find(Controller.GetWorld())->GetSideCommands(USkirmishMatchComponent::Find(Controller.GetWorld())->GetLocalSide())->GetRoster()->DamageGroup(Group, 1); break;
        default: UE_LOG(LogSkirmish, Warning, TEXT("-SandboxOrders: unknown order in %s"), *Item); break;
        }
        Controller.FindComponentByClass<USkirmishSelectionComponent>()->ClickRecipient(INDEX_NONE, false);
    }
}

static FAutoConsoleCommandWithWorldAndArgs GSkirmishDumpCommand(
    TEXT("Sandbox.Dump"),
    TEXT("Log the sandbox game state as JSON (agent tooling)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
    {
        SkirmishDebug::DumpState(World);
    }));

#else

void SkirmishDebug::DumpState(UWorld*) {}

#endif
