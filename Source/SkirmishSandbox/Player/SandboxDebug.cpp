#include "Player/SandboxDebug.h"
#include "Player/SandboxMenu.h"

const TCHAR* SandboxDebug::StepName(ESandboxStep Step)
{
    switch (Step)
    {
    case ESandboxStep::MainMenu: return TEXT("mainMenu");
    case ESandboxStep::NewGame: return TEXT("newGame");
    case ESandboxStep::Builder: return TEXT("builder");
    case ESandboxStep::Arrange: return TEXT("arrange");
    case ESandboxStep::Match: return TEXT("match");
    case ESandboxStep::Result: return TEXT("result");
    case ESandboxStep::SandboxSetup: return TEXT("sandboxSetup");
    }
    return TEXT("unknown");
}

#if !UE_BUILD_SHIPPING

#include "Player/SandboxController.h"
#include "Characters/SandboxDummy.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "Match/SandboxGameMode.h"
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

DEFINE_LOG_CATEGORY_STATIC(LogSandbox, Log, All);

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

void SandboxDebug::DumpState(UWorld* World)
{
    if (!World) { World = FindPlayWorld(); }
    if (!World)
    {
        UE_LOG(LogSandbox, Warning, TEXT("Sandbox.Dump: no game or PIE world is running."));
        return;
    }

    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    const ASandboxController* Controller = Cast<ASandboxController>(World->GetFirstPlayerController());
    Root->SetNumberField(TEXT("activeSlot"), Controller ? Controller->GetActiveSlot() : -1);
    Root->SetNumberField(TEXT("activeGroup"), Controller ? Controller->GetActiveGroup() : -1);

    Root->SetBoolField(TEXT("following"), Controller && Controller->IsFollowing());
    Root->SetBoolField(TEXT("inTeamBuilder"), Controller && Controller->IsInTeamBuilder());
    if (Controller)
    {
        Root->SetStringField(TEXT("step"), SandboxDebug::StepName(Controller->GetStep()));
        static const TCHAR* Armies[] = { TEXT("dwarves"), TEXT("orcsAndGoblins"), TEXT("elves") };
        Root->SetStringField(TEXT("army"), Armies[static_cast<int32>(Controller->GetArmy())]);
    }
    if (Controller) { Root->SetStringField(TEXT("team"), Controller->GetTeam().ToString()); }
    if (Controller && Controller->PlayerCameraManager)
    {
        TSharedRef<FJsonObject> Camera = MakeShared<FJsonObject>();
        Camera->SetField(TEXT("location"), Vec3(Controller->PlayerCameraManager->GetCameraLocation()));
        Camera->SetNumberField(TEXT("pitch"), FRotator::NormalizeAxis(Controller->GetControlRotation().Pitch));
        const ASandboxDummy* Pawn = Cast<ASandboxDummy>(Controller->GetPawn());
        Camera->SetNumberField(TEXT("distance"), Pawn ? Pawn->GetCameraArmLength() : 0.f);
        Camera->SetBoolField(TEXT("tactical"), Controller->IsTacticalView());
        Camera->SetBoolField(TEXT("cursor"), Controller->bShowMouseCursor);
        Root->SetObjectField(TEXT("camera"), Camera);
    }

    const AGeneratedMap* Map = AGeneratedMap::Find(World);
    const float SizeMeters = Map ? Map->GetPlan().SizeCm / 100.f : ASandboxGameMode::ArenaSizeMeters;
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

    TArray<TSharedPtr<FJsonValue>> Dummies;
    if (Controller)
    {
        for (const ASandboxDummy* Dummy : Controller->GetSquad())
        {
            if (!IsValid(Dummy)) { continue; }
            TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
            Entry->SetNumberField(TEXT("slot"), Dummy->GetSlot());
            Entry->SetNumberField(TEXT("group"), Controller->GroupIndexOf(Dummy));
            Entry->SetStringField(TEXT("unit"), Dummy->GetUnit().Id.ToString());
            Entry->SetNumberField(TEXT("scale"), Dummy->GetActorScale3D().X);
            Entry->SetNumberField(TEXT("hp"), Controller->GetCommands()->GetHealth(Controller->GroupIndexOf(Dummy)));
            Entry->SetNumberField(TEXT("maxWalkSpeed"), Dummy->GetCharacterMovement()->MaxWalkSpeed);
            Entry->SetNumberField(TEXT("ranged"), Dummy->GetUnit().Stats.Ranged);
            Entry->SetNumberField(TEXT("melee"), Dummy->GetUnit().Stats.Melee);
            Entry->SetNumberField(TEXT("defense"), Dummy->GetUnit().Stats.Defense);
            Entry->SetField(TEXT("location"), Vec3(Dummy->GetActorLocation()));
            Entry->SetNumberField(TEXT("yaw"), Dummy->GetActorRotation().Yaw);
            Entry->SetNumberField(TEXT("speed"), Dummy->GetVelocity().Size2D());
            Entry->SetStringField(TEXT("order"), GroupOrderName(Controller->GetCommands()->GetOrder(Controller->GroupIndexOf(Dummy)).Kind));
            Entry->SetStringField(TEXT("anim"), Dummy->GetAnimName());
            if (Dummy->HasMoveOrder()) { Entry->SetField(TEXT("moveGoal"), Vec3(Dummy->GetMoveGoal())); }
            Entry->SetBoolField(TEXT("crouched"), Dummy->bIsCrouched);
            Entry->SetBoolField(TEXT("possessed"), Controller->GetPawn() == Dummy);
            Dummies.Add(MakeShared<FJsonValueObject>(Entry));
        }
    }
    Root->SetArrayField(TEXT("dummies"), Dummies);

    TArray<TSharedPtr<FJsonValue>> Enemies;
    if (World)
    {
        for (TActorIterator<ASandboxDummy> It(World); It; ++It)
        {
            if (It->GetSide() == 0) { continue; }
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

    UE_LOG(LogSandbox, Display, TEXT("SANDBOX_DUMP_BEGIN"));
    UE_LOG(LogSandbox, Display, TEXT("%s"), *Json);
    UE_LOG(LogSandbox, Display, TEXT("SANDBOX_DUMP_END"));
    FFileHelper::SaveStringToFile(Json, *FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AgentLogs/state.json")));
}

void SandboxDebug::GiveOrders(ASandboxController& Controller, const FString& List)
{
    TArray<FString> Items;
    List.ParseIntoArray(Items, TEXT("+"));
    for (const FString& Item : Items)
    {
        const int32 Group = Item.Len() < 2 ? INDEX_NONE
            : Item[0] == TEXT('0') ? Controller.GetActiveGroup() : Controller.GroupForNumber(Item[0] - TEXT('0'));
        const APawn* You = Controller.GetPawn();
        if (!You || !Controller.GetGroupAnchor(Group))
        {
            UE_LOG(LogSandbox, Warning, TEXT("-SandboxOrders: no group for %s"), *Item);
            continue;
        }
        FString Ahead, Right;
        Item.Mid(2).Split(TEXT("/"), &Ahead, &Right);
        const FVector Goal = You->GetActorLocation() + FVector(FCString::Atof(*Ahead), FCString::Atof(*Right), 0.f) * 100.f;
        if (Item[1] == TEXT('S'))
        {
            Controller.ToggleCommandGroup(Group);
            continue;
        }
        Controller.ClickRecipient(Group, false);
        switch (Item[1])
        {
        case TEXT('C'): Controller.OrderMoveTo(Goal, 0.f, EGroupOrder::Defend); break;
        case TEXT('E'): Controller.OrderMoveTo(Goal, 0.f, EGroupOrder::AttackMove); break;
        case TEXT('V'): Controller.OrderMoveTo(Goal, 0.f, EGroupOrder::Scout); break;
        case TEXT('M'): Controller.OrderMoveTo(Goal, 0.f, EGroupOrder::Move); break;
        case TEXT('X'): Controller.StopSelected(); break;
        case TEXT('H'): Controller.ToggleHoldFire(); break;
        case TEXT('!'): Controller.GetCommands()->DamageGroup(Group, 1); break;
        default: UE_LOG(LogSandbox, Warning, TEXT("-SandboxOrders: unknown order in %s"), *Item); break;
        }
        Controller.ClickRecipient(INDEX_NONE, false);
    }
}

static FAutoConsoleCommandWithWorldAndArgs GSandboxDumpCommand(
    TEXT("Sandbox.Dump"),
    TEXT("Log the sandbox game state as JSON (agent tooling)."),
    FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
    {
        SandboxDebug::DumpState(World);
    }));

#else

void SandboxDebug::DumpState(UWorld*) {}

#endif
