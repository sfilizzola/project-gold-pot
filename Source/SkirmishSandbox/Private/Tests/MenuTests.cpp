#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "SandboxMenu.h"
#include "SkirmishTeam.h"
#include "GeneratedMap.h"
#include "SandboxEnemy.h"
#include "SandboxProjectile.h"
#include "UI/SandboxHudState.h"
#include "UI/SandboxHudWidgets.h"
#include "EngineUtils.h"
#include "Misc/CommandLine.h"

#define MENU_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Menu." Name, EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter) \
    bool Class::RunTest(const FString&)

MENU_TEST(FMenuStepsTest, "StepsForwardAndBack")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;

    C->EnterMainMenu();
    TestTrue(TEXT("main menu"), C->GetStep() == ESandboxStep::MainMenu);
    TestEqual(TEXT("no squad"), C->GetSquad().Num(), 0);
    TestTrue(TEXT("nobody possessed"), C->GetPawn() == nullptr);
    TestTrue(TEXT("cursor shown"), C->bShowMouseCursor);
    C->ContinueToBuilder();
    TestTrue(TEXT("continue does nothing on the main menu"), C->GetStep() == ESandboxStep::MainMenu);

    C->SetArmy(ESandboxArmy::OrcsAndGoblins);
    C->EnterNewGame();
    TestTrue(TEXT("new game"), C->GetStep() == ESandboxStep::NewGame);
    C->ContinueToBuilder();
    TestTrue(TEXT("builder"), C->GetStep() == ESandboxStep::Builder && C->IsInTeamBuilder());
    TestEqual(TEXT("only the Commander"), C->GetTeam().Num(), 1);
    const FString Team = C->GetTeam().ToString();

    C->MenuBack();
    TestTrue(TEXT("back to new game"), C->GetStep() == ESandboxStep::NewGame);
    C->MenuBack();
    TestTrue(TEXT("back to the main menu"), C->GetStep() == ESandboxStep::MainMenu);
    C->MenuBack();
    TestTrue(TEXT("no further back"), C->GetStep() == ESandboxStep::MainMenu);
    TestTrue(TEXT("the army is remembered"), C->GetArmy() == ESandboxArmy::OrcsAndGoblins);
    TestEqual(TEXT("the team is unchanged"), C->GetTeam().ToString(), Team);

    C->EnterNewGame();
    C->ContinueToBuilder();
    C->HandleGamepadKey(EKeys::Gamepad_FaceButton_Right, true);
    TestTrue(TEXT("controller B leaves the builder"), C->GetStep() == ESandboxStep::NewGame);
    C->ContinueToBuilder();
    C->CancelPressed();
    TestTrue(TEXT("Esc leaves the builder"), C->GetStep() == ESandboxStep::NewGame);

    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    TestTrue(TEXT("match"), C->GetStep() == ESandboxStep::Match);
    C->MenuBack();
    TestTrue(TEXT("no menu back in a match"), C->GetStep() == ESandboxStep::Match);
    return true;
}

MENU_TEST(FMenuInputTest, "MatchInputIgnored")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    for (const ESandboxStep Step : { ESandboxStep::MainMenu, ESandboxStep::NewGame })
    {
        if (Step == ESandboxStep::NewGame) { C->EnterNewGame(); }
        const FString Team = C->GetTeam().ToString();
        C->ReturnToTeamBuilder();
        C->GamepadMenuPressed();
        TestFalse(TEXT("no start"), C->BuilderStart());
        TestFalse(TEXT("no add"), C->BuilderAdd(ESkirmishSelectionType::SmallGroup));
        TestTrue(TEXT("same screen"), C->GetStep() == Step);
        TestEqual(TEXT("same team"), C->GetTeam().ToString(), Team);
    }
    return true;
}

namespace
{
    template <class T>
    TArray<T*> MenuActors(UWorld* World)
    {
        TArray<T*> Out;
        for (TActorIterator<T> It(World); It; ++It) { Out.Add(*It); }
        return Out;
    }

    // The seed of the only map in the world, or 0.
    int32 MapSeed(UWorld* World)
    {
        const TArray<AGeneratedMap*> Maps = MenuActors<AGeneratedMap>(World);
        return Maps.Num() == 1 ? Maps[0]->GetPlan().Seed : 0;
    }
}

MENU_TEST(FMenuSeedTest, "PreviewSeedIsPlayed")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    C->EnterNewGame();
    const int32 Seed = C->GetPreviewSeed();
    TestNotEqual(TEXT("a preview"), Seed, 0);
    TestEqual(TEXT("the preview is the map in the world"), MapSeed(Sandbox.World), Seed);
    C->ContinueToBuilder();
    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    TestEqual(TEXT("the match plays the shown seed"), MapSeed(Sandbox.World), Seed);
    C->ReturnToTeamBuilder();
    TestTrue(TEXT("rematch"), C->BuilderStart());
    TestNotEqual(TEXT("a rematch gets a new map"), MapSeed(Sandbox.World), Seed);
    return true;
}

MENU_TEST(FMenuRegenerateTest, "Regenerate")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    C->EnterNewGame();
    TestTrue(TEXT("can regenerate"), C->CanRegenerate());
    int32 Last = C->GetPreviewSeed();
    for (int32 i = 0; i < 2; ++i)
    {
        C->RegenerateMap();
        TestNotEqual(TEXT("a new seed"), C->GetPreviewSeed(), Last);
        Last = C->GetPreviewSeed();
        TestEqual(TEXT("one map, of that seed"), MapSeed(Sandbox.World), Last);
    }
    TestEqual(TEXT("no enemies"), MenuActors<ASandboxEnemy>(Sandbox.World).Num(), 0);
    TestEqual(TEXT("no shots"), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), 0);
    C->ContinueToBuilder();
    C->RegenerateMap();
    TestEqual(TEXT("not from the builder"), C->GetPreviewSeed(), Last);
    C->MenuBack();
    TestEqual(TEXT("back keeps the map"), C->GetPreviewSeed(), Last);
    return true;
}

MENU_TEST(FMenuFixedSeedTest, "FixedSeed")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=31")));
    C->EnterMainMenu();
    C->EnterNewGame();
    TestEqual(TEXT("the flag is previewed"), C->GetPreviewSeed(), 31);
    TestFalse(TEXT("no regenerate"), C->CanRegenerate());
    C->RegenerateMap();
    TestEqual(TEXT("kept"), C->GetPreviewSeed(), 31);
    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    TestEqual(TEXT("and played"), MapSeed(Sandbox.World), 31);
    FCommandLine::Set(*Launch);
    return true;
}

MENU_TEST(FMenuAfterMatchTest, "NewGameAfterMatch")
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterTeamBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    const int32 Played = MapSeed(Sandbox.World);
    TestTrue(TEXT("enemies in the match"), MenuActors<ASandboxEnemy>(Sandbox.World).Num() > 0);
    Sandbox.World->SpawnActor<ASandboxProjectile>(FVector(0, 0, 2000), FRotator::ZeroRotator);
    C->ReturnToTeamBuilder();
    C->MenuBack();
    TestEqual(TEXT("New game shows the map just played"), C->GetPreviewSeed(), Played);
    C->MenuBack();
    C->EnterNewGame();
    TestNotEqual(TEXT("a new map"), C->GetPreviewSeed(), Played);
    TestEqual(TEXT("no enemies"), MenuActors<ASandboxEnemy>(Sandbox.World).Num(), 0);
    TestEqual(TEXT("no shots"), MenuActors<ASandboxProjectile>(Sandbox.World).Num(), 0);
    return true;
}

MENU_TEST(FMenuFlatArenaTest, "FlatArena")
{
    FSandboxTestWorld Sandbox(false);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->EnterMainMenu();
    C->EnterNewGame();
    TestEqual(TEXT("no map to preview"), C->GetPreviewSeed(), 0);
    TestFalse(TEXT("no regenerate"), C->CanRegenerate());
    C->ContinueToBuilder();
    TestTrue(TEXT("start"), C->BuilderStart());
    return true;
}

MENU_TEST(FMenuArmyArtTest, "ArmyArt")
{
    TestEqual(TEXT("dwarves, yours"), EmblemTextureName(ESandboxArmy::Dwarves, false), FString(TEXT("T_Emblem_Dwarves")));
    TestEqual(TEXT("dwarves, theirs"), EmblemTextureName(ESandboxArmy::Dwarves, true), FString(TEXT("T_Emblem_Orcs")));
    TestEqual(TEXT("orcs, yours"), EmblemTextureName(ESandboxArmy::OrcsAndGoblins, false), FString(TEXT("T_Emblem_Orcs_Blue")));
    TestEqual(TEXT("orcs, theirs"), EmblemTextureName(ESandboxArmy::OrcsAndGoblins, true), FString(TEXT("T_Emblem_Dwarves_Red")));
    TestEqual(TEXT("dwarf portrait"), PortraitTextureName(ESandboxArmy::Dwarves, ESandboxPortrait::Small), FString(TEXT("T_Portrait_Small")));
    TestEqual(TEXT("orc portrait"), PortraitTextureName(ESandboxArmy::OrcsAndGoblins, ESandboxPortrait::Commander),
        FString(TEXT("T_Portrait_Orc_Commander")));

    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    Sandbox.Controller->SetArmy(ESandboxArmy::OrcsAndGoblins);
    TestTrue(TEXT("the HUD gets the army"), BuildHudState(*Sandbox.Controller).Army == ESandboxArmy::OrcsAndGoblins);
    return true;
}

#endif
