#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxTestWorld.h"
#include "MapPlan.h"
#include "SkirmishTeam.h"
#include "SkirmishTeamSettings.h"
#include "UI/SandboxHudState.h"
#include "UI/SandboxHudWidgets.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxHudMinimapTest, "SkirmishSandbox.Hud.MinimapMath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxHudMinimapTest::RunTest(const FString&)
{
    TestEqual(TEXT("centre"), WorldToMinimap(FVector2D::ZeroVector, 2000.f), FVector2D(0.5, 0.5));
    TestEqual(TEXT("+X is up"), WorldToMinimap(FVector2D(1000, 0), 2000.f), FVector2D(0.5, 0.0));
    TestEqual(TEXT("+Y is right"), WorldToMinimap(FVector2D(0, 1000), 2000.f), FVector2D(1.0, 0.5));
    TestEqual(TEXT("outside is clamped"), WorldToMinimap(FVector2D(-9000, -9000), 2000.f), FVector2D(0.0, 1.0));
    const FMapPlan Plan = PlanMap(1, FMapRules());
    TestEqual(TEXT("one pixel per cell of the picture"), MinimapPixels(Plan, 64).Num(), 64 * 64);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxHudStateTest, "SkirmishSandbox.Hud.StateFollowsTheSquad",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxHudStateTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    FSkirmishTeam Team;
    if (!TestTrue(TEXT("team"), FSkirmishTeam::Parse(TEXT("C1,S1,L1"), USkirmishTeamSettings::GetRules(), Team))) { return false; }
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);
    Sandbox.Tick(5);

    FSandboxHudState State = BuildHudState(*Sandbox.Controller);
    if (!TestEqual(TEXT("a card per group"), State.Groups.Num(), 3)) { return false; }
    int32 Commanders = 0;
    for (const FSandboxGroupView& Group : State.Groups)
    {
        Commanders += Group.Portrait == ESandboxPortrait::Commander ? 1 : 0;
        TestEqual(TEXT("unhurt"), Group.HealthFraction, 1.f);
        TestTrue(TEXT("defense bar in range"), Group.DefenseFraction > 0.f && Group.DefenseFraction <= 1.f);
    }
    TestEqual(TEXT("one commander portrait"), Commanders, 1);
    TestTrue(TEXT("first group is active"), State.Groups[0].bActive);
    TestTrue(TEXT("defend is current"), State.Orders[Order_Defend].bCurrent);
    TestFalse(TEXT("follow needs another group"), State.Orders[Order_Follow].bAvailable);

    Sandbox.Controller->ToggleCommandGroup(1);
    TestEqual(TEXT("sent to attack"), Sandbox.Controller->OrderMoveTo(FVector(0.f, 0.f, 0.f), 0.f, EGroupOrder::AttackMove), 1);
    State = BuildHudState(*Sandbox.Controller);
    TestTrue(TEXT("group 2 is commanded"), State.Groups[1].bCommanded);
    TestTrue(TEXT("follow is available"), State.Orders[Order_Follow].bAvailable);
    TestTrue(TEXT("attack is current"), State.Orders[Order_Attack].bCurrent);
    return true;
}

// The assets exist, compile against their C++ bases, and fill in with a full roster of eight groups.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxHudWidgetTest, "SkirmishSandbox.Hud.WidgetAssetsFill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxHudWidgetTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    FSkirmishTeam Team;
    if (!TestTrue(TEXT("team"), FSkirmishTeam::Parse(TEXT("C1,S7"), USkirmishTeamSettings::GetRules(), Team))) { return false; }
    Sandbox.GameMode->SpawnTeam(Sandbox.Controller, Team);

    UClass* Class = LoadClass<USandboxHudWidget>(nullptr, TEXT("/Game/UI/WBP_Hud.WBP_Hud_C"));
    if (!TestNotNull(TEXT("WBP_Hud"), Class)) { return false; }
    USandboxHudWidget* Hud = CreateWidget<USandboxHudWidget>(Sandbox.World, Class);
    if (!TestNotNull(TEXT("widget"), Hud)) { return false; }
    if (!TestTrue(TEXT("bindings"), Hud->Roster && Hud->ActiveCard && Hud->IdleOrder && Hud->MoveOrder
        && Hud->Minimap && Hud->OverheadLayer && Hud->CardClass && Hud->OverheadClass)) { return false; }

    Hud->Refresh(BuildHudState(*Sandbox.Controller), *Sandbox.Controller);
    // The order buttons name the keys that work, and the order that is gone has no button.
    TestTrue(TEXT("no Idle button"), Hud->IdleOrder->GetVisibility() == ESlateVisibility::Collapsed);
    TestEqual(TEXT("Defend keys"), Hud->DefendOrder->KeyText->GetText().ToString(), FString(TEXT("C / X")));
    TestEqual(TEXT("Attack key"), Hud->AttackOrder->KeyText->GetText().ToString(), FString(TEXT("E")));
    TestEqual(TEXT("Follow key"), Hud->FollowOrder->KeyText->GetText().ToString(), FString(TEXT("F")));
    TestEqual(TEXT("Move key"), Hud->MoveOrder->KeyText->GetText().ToString(), FString(TEXT("Right click")));
    TestEqual(TEXT("eight cards"), Hud->Roster->GetChildrenCount(), 8);
    TestEqual(TEXT("the Commander's card has a letter for a number"), Hud->ActiveCard->NumberText->GetText().ToString(), FString(TEXT("C")));
    TestEqual(TEXT("health bar full"), Hud->ActiveCard->Bars->HealthBar->GetPercent(), 1.f);
    TestTrue(TEXT("minimap has markers"), Hud->Minimap->GetMarkers().Num() >= 8);

    // The imported art is in use: panel and minimap frames, the serif font and both team emblems.
    const auto NameOf = [](const UObject* Object) { return Object ? Object->GetName() : FString(TEXT("none")); };
    const UBorder* Edge = Cast<UBorder>(Hud->ActiveCard->WidgetTree->FindWidget(TEXT("Edge")));
    TestEqual(TEXT("card frame"), NameOf(Edge ? Edge->Background.GetResourceObject() : nullptr), FString(TEXT("T_Frame_Panel")));
    const UImage* MapFrame = Cast<UImage>(Hud->Minimap->WidgetTree->FindWidget(TEXT("FrameImage")));
    TestEqual(TEXT("minimap frame"), NameOf(MapFrame ? MapFrame->GetBrush().GetResourceObject() : nullptr), FString(TEXT("T_Frame_Minimap")));
    TestEqual(TEXT("font"), NameOf(Hud->ActiveCard->NumberText->GetFont().FontObject), FString(TEXT("F_AlegreyaSC")));
    USandboxOverheadWidget* Overhead = CreateWidget<USandboxOverheadWidget>(Sandbox.World, Hud->OverheadClass);
    if (!TestTrue(TEXT("overhead has an emblem"), Overhead && Overhead->Emblem)) { return false; }
    Overhead->ShowSide(false, ESandboxArmy::Dwarves);
    TestEqual(TEXT("friendly emblem"), NameOf(Overhead->Emblem->GetBrush().GetResourceObject()), FString(TEXT("T_Emblem_Dwarves")));
    Overhead->ShowSide(true, ESandboxArmy::Dwarves);
    TestEqual(TEXT("enemy emblem"), NameOf(Overhead->Emblem->GetBrush().GetResourceObject()), FString(TEXT("T_Emblem_Orcs")));
    // Another army on a widget that is kept: the art follows.
    Overhead->ShowSide(true, ESandboxArmy::OrcsAndGoblins);
    TestEqual(TEXT("enemy of the orcs"), NameOf(Overhead->Emblem->GetBrush().GetResourceObject()), FString(TEXT("T_Emblem_Dwarves_Red")));
    Overhead->ShowSide(false, ESandboxArmy::OrcsAndGoblins);
    TestEqual(TEXT("your orcs"), NameOf(Overhead->Emblem->GetBrush().GetResourceObject()), FString(TEXT("T_Emblem_Orcs_Blue")));
    FSandboxGroupView View = BuildHudState(*Sandbox.Controller).Groups[0];
    Hud->ActiveCard->Show(View, ESandboxArmy::Dwarves);
    const FString DwarfFace = NameOf(Hud->ActiveCard->Portrait->GetBrush().GetResourceObject());
    Hud->ActiveCard->Show(View, ESandboxArmy::OrcsAndGoblins);
    const FString OrcFace = NameOf(Hud->ActiveCard->Portrait->GetBrush().GetResourceObject());
    TestTrue(TEXT("dwarf face first"), !DwarfFace.StartsWith(TEXT("T_Portrait_Orc_")));
    TestTrue(TEXT("then an orc face"), OrcFace.StartsWith(TEXT("T_Portrait_Orc_")));
    return true;
}

#endif
