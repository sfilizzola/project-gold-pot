#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Army/ArmyRules.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Sight/SkirmishSightComponent.h"
#include "Map/MapPlan.h"
#include "Sight/ScoutedGround.h"
#include "UI/SkirmishHudState.h"
#include "Sandbox/SandboxTestComponent.h"
#include "UI/SkirmishHudWidgets.h"
#include "UI/SkirmishIntelWidgets.h"
#include "UI/SkirmishHUD.h"
#include "Components/HorizontalBox.h"
#include "Player/SkirmishAlertComponent.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishHudMinimapTest, "SkirmishSandbox.UI.Hud.MinimapMath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishHudMinimapTest::RunTest(const FString&)
{
    TestEqual(TEXT("centre"), WorldToMinimap(FVector2D::ZeroVector, 2000.f), FVector2D(0.5, 0.5));
    TestEqual(TEXT("+X is up"), WorldToMinimap(FVector2D(1000, 0), 2000.f), FVector2D(0.5, 0.0));
    TestEqual(TEXT("+Y is right"), WorldToMinimap(FVector2D(0, 1000), 2000.f), FVector2D(1.0, 0.5));
    TestEqual(TEXT("outside is clamped"), WorldToMinimap(FVector2D(-9000, -9000), 2000.f), FVector2D(0.0, 1.0));
    const FMapPlan Plan = PlanMap(1, FMapRules());
    TestEqual(TEXT("one pixel per cell of the picture"), MinimapPixels(Plan, 64).Num(), 64 * 64);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishHudStateTest, "SkirmishSandbox.UI.Hud.StateFollowsTheSquad",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishHudStateTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1,L1"));
    Skirmish.Tick(5);

    FSkirmishHudState State = BuildHudState(*Skirmish.Controller);
    if (!TestEqual(TEXT("a card per group"), State.Groups.Num(), 3)) { return false; }
    int32 Commanders = 0;
    for (const FSkirmishGroupView& Group : State.Groups)
    {
        Commanders += Group.Portrait == ESkirmishPortrait::Commander ? 1 : 0;
        TestEqual(TEXT("unhurt"), Group.HealthFraction, 1.f);
    }
    TestEqual(TEXT("one commander portrait"), Commanders, 1);
    TestTrue(TEXT("first group is active"), State.Groups[0].bActive);
    // The controlled group stands on Defend, but it goes where the player walks it: no order to light.
    for (int32 i = 0; i < Order_HoldFire; ++i) { TestFalse(TEXT("nothing selected: no order is current"), State.Orders[i].bCurrent); }
    Skirmish.Controller->GetOrderInput()->ToggleHoldFire();
    State = BuildHudState(*Skirmish.Controller);
    TestTrue(TEXT("but its hold fire is"), State.Orders[Order_HoldFire].bCurrent && !State.Orders[Order_Charge].bCurrent);
    Skirmish.Controller->GetOrderInput()->ToggleHoldFire();
    TestFalse(TEXT("follow needs another group"), State.Orders[Order_Follow].bAvailable);

    Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
    TestEqual(TEXT("sent to attack"), Skirmish.Controller->GetOrderInput()->OrderMoveTo(FVector(0.f, 0.f, 0.f), 0.f, EGroupOrder::AttackMove), 1);
    State = BuildHudState(*Skirmish.Controller);
    TestTrue(TEXT("group 2 is commanded"), State.Groups[1].bCommanded);
    TestTrue(TEXT("follow is available"), State.Orders[Order_Follow].bAvailable);
    TestTrue(TEXT("attack is current"), State.Orders[Order_AttackMove].bCurrent);
    Skirmish.Controller->GetOrderInput()->StopSelected();
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
    State = BuildHudState(*Skirmish.Controller);
    for (int32 i = 0; i < Order_HoldFire; ++i) { TestFalse(TEXT("Defend lights no button"), State.Orders[i].bCurrent); }
    Skirmish.Controller->GetOrderInput()->ChargeSelected();
    Skirmish.Controller->GetSelection()->ToggleCommandGroup(1);
    TestTrue(TEXT("a selected group's charge is"), BuildHudState(*Skirmish.Controller).Orders[Order_Charge].bCurrent);
    return true;
}

// The assets exist, compile against their C++ bases, and fill in with a full roster of eight groups.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishHudWidgetTest, "SkirmishSandbox.UI.Hud.WidgetAssetsFill",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishHudWidgetTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S7"));

    UClass* Class = LoadClass<USkirmishHudWidget>(nullptr, TEXT("/Game/UI/WBP_Hud.WBP_Hud_C"));
    if (!TestNotNull(TEXT("WBP_Hud"), Class)) { return false; }
    USkirmishHudWidget* Hud = CreateWidget<USkirmishHudWidget>(Skirmish.World, Class);
    if (!TestNotNull(TEXT("widget"), Hud)) { return false; }
    if (!TestTrue(TEXT("bindings"), Hud->Roster && Hud->ChargeOrder && Hud->AttackOrder && Hud->OrderTitleBar && Hud->OrderTitleText
        && Hud->ScoutOrder && Hud->FollowOrder && Hud->MoveOrder && Hud->StopOrder && Hud->HoldFireOrder && Hud->MarkerClass && Hud->Minimap && Hud->OverheadLayer && Hud->CardClass && Hud->OverheadClass)) { return false; }

    Hud->Refresh(BuildHudState(*Skirmish.Controller), *Skirmish.Controller);
    // Seven buttons, left to right as the keys table has them, each naming the key that works.
    USkirmishOrderWidget* const Ribbon[] = { Hud->MoveOrder, Hud->AttackOrder, Hud->ScoutOrder, Hud->ChargeOrder, Hud->StopOrder, Hud->FollowOrder, Hud->HoldFireOrder };
    const TCHAR* const RibbonKeys[] = { TEXT("T"), TEXT("E"), TEXT("V"), TEXT("C"), TEXT("X"), TEXT("F"), TEXT("H") };
    const TCHAR* const PadKeys[] = { TEXT("-"), TEXT("D-up"), TEXT("-"), TEXT("-"), TEXT("D-left"), TEXT("Y"), TEXT("-") };
    const TCHAR* const RibbonNames[] = { TEXT("Move"), TEXT("Attack-move"), TEXT("Scout"), TEXT("Charge"), TEXT("Stop"), TEXT("Follow"), TEXT("Hold fire") };
    const UPanelWidget* Row = Hud->ChargeOrder->GetParent();
    if (!TestEqual(TEXT("seven in the row"), Row->GetChildrenCount(), 7)) { return false; }
    for (int32 i = 0; i < 7; ++i)
    {
        TestTrue(TEXT("in order"), Row->GetChildAt(i) == Ribbon[i]);
        TestEqual(TEXT("key"), Ribbon[i]->KeyText->GetText().ToString(), FString(RibbonKeys[i]));
        TestEqual(TEXT("name"), Ribbon[i]->NameText->GetText().ToString(), FString(RibbonNames[i]));
        TestNotNull(TEXT("icon"), Ribbon[i]->Icon->GetBrush().GetResourceObject());
    }
    FSkirmishHudState Pad = BuildHudState(*Skirmish.Controller);
    Pad.bGamepad = true;
    Hud->Refresh(Pad, *Skirmish.Controller);
    for (int32 i = 0; i < 7; ++i) { TestEqual(TEXT("pad key"), Ribbon[i]->KeyText->GetText().ToString(), FString(PadKeys[i])); }
    TestEqual(TEXT("eight cards"), Hud->Roster->GetChildrenCount(), 8);
    const auto CardAt = [Hud](int32 i) { return Cast<USkirmishCardWidget>(Hud->Roster->GetChildAt(i)); };
    USkirmishCardWidget* First = CardAt(0);
    if (!TestNotNull(TEXT("first card"), First)) { return false; }
    TestEqual(TEXT("the Commander's card has a letter for a number"), First->NumberText->GetText().ToString(), FString(TEXT("C")));
    TestEqual(TEXT("health bar full"), First->Bars->HealthBar->GetPercent(), 1.f);
    TestTrue(TEXT("minimap has markers"), Hud->Minimap->GetMarkers().Num() >= 8);

    // The imported art is in use: panel and minimap frames, the serif font and both team emblems.
    const auto NameOf = [](const UObject* Object) { return Object ? Object->GetName() : FString(TEXT("none")); };
    const UBorder* Edge = Cast<UBorder>(First->WidgetTree->FindWidget(TEXT("Edge")));
    TestEqual(TEXT("card frame"), NameOf(Edge ? Edge->Background.GetResourceObject() : nullptr), FString(TEXT("T_Frame_Panel")));
    const UImage* MapFrame = Cast<UImage>(Hud->Minimap->WidgetTree->FindWidget(TEXT("FrameImage")));
    TestEqual(TEXT("minimap frame"), NameOf(MapFrame ? MapFrame->GetBrush().GetResourceObject() : nullptr), FString(TEXT("T_Frame_Minimap")));
    TestEqual(TEXT("font"), NameOf(First->NumberText->GetFont().FontObject), FString(TEXT("F_AlegreyaSC")));
    USkirmishOverheadWidget* Overhead = CreateWidget<USkirmishOverheadWidget>(Skirmish.World, Hud->OverheadClass);
    if (!TestTrue(TEXT("overhead has a role plate"), Overhead && Overhead->RoleIcon && Overhead->Plate)) { return false; }
    Overhead->ShowSide(false, EArmyRole::Warriors);
    TestEqual(TEXT("role on the plate"), NameOf(Overhead->RoleIcon->GetBrush().GetResourceObject()), FString(TEXT("T_Role_Warriors")));
    const FLinearColor Yours = Overhead->Plate->GetBrushColor();
    Overhead->ShowSide(true, EArmyRole::Riders);
    TestEqual(TEXT("another role on a kept widget"), NameOf(Overhead->RoleIcon->GetBrush().GetResourceObject()), FString(TEXT("T_Role_Riders")));
    TestFalse(TEXT("an enemy's plate has its own colour"), Overhead->Plate->GetBrushColor().Equals(Yours));
    FSkirmishGroupView View = BuildHudState(*Skirmish.Controller).Groups[0];
    View.bActive = false;
    View.Number = 1;
    View.Name = TEXT("Warriors");
    View.Role = EArmyRole::Warriors;
    View.Activity = ESkirmishActivity::Fighting;
    View.Against = TEXT("Brute");
    First->Show(View, ESkirmishArmy::Dwarves);
    TestEqual(TEXT("number"), First->NumberText->GetText().ToString(), FString(TEXT("1")));
    TestEqual(TEXT("name"), First->NameText->GetText().ToString(), FString(TEXT("Warriors")));
    TestEqual(TEXT("what it does"), First->StateText->GetText().ToString(), ActivityText(View));
    TestEqual(TEXT("role icon"), NameOf(First->RoleIcon->GetBrush().GetResourceObject()), FString(TEXT("T_Role_Warriors")));
    // Danger and hold fire are words, so that they read without colour, and both can show at once.
    const auto Shown = [](const UWidget* Widget) { return Widget->GetVisibility() == ESlateVisibility::HitTestInvisible; };
    First->Show(View, ESkirmishArmy::Dwarves);
    TestFalse(TEXT("no alerts"), Shown(First->HoldFireChip) || Shown(First->UnderFireChip));
    View.bHoldFire = View.bUnderFire = true;
    View.DistanceM = 34.4f;
    First->Show(View, ESkirmishArmy::Dwarves);
    TestTrue(TEXT("both alerts"), Shown(First->HoldFireChip) && Shown(First->UnderFireChip));
    TestEqual(TEXT("distance"), First->DistanceText->GetText().ToString(), FString(TEXT("34 m")));
    Overhead->ShowAlerts(true, true, false);
    TestTrue(TEXT("over its head too"), Shown(Overhead->HoldFireChip) && Shown(Overhead->UnderFireChip));
    Overhead->ShowAlerts(false, false, false);
    Overhead->ShowBrief(true);
    TestFalse(TEXT("far off: the tag alone"), Shown(Overhead->Bars) || Shown(Overhead->Plate));
    Overhead->ShowBrief(false);
    TestTrue(TEXT("near: all of it"), Shown(Overhead->Bars) && Shown(Overhead->Plate));
    USkirmishMarkerWidget* Marker = CreateWidget<USkirmishMarkerWidget>(Skirmish.World, Hud->MarkerClass);
    if (!TestNotNull(TEXT("marker"), Marker)) { return false; }
    View.Number = 3;
    View.Order = EGroupOrder::Scout;
    Marker->ShowGroup(View, TOptional<float>());
    TestEqual(TEXT("a destination has the number"), Marker->LabelText->GetText().ToString(), FString(TEXT("3")));
    TestEqual(TEXT("and the order"), NameOf(Marker->Icon->GetBrush().GetResourceObject()), FString(TEXT("T_Order_Scout")));
    TestFalse(TEXT("and no arrow"), Shown(Marker->Arrow));
    Marker->ShowGroup(View, 90.f);
    TestTrue(TEXT("off the screen: an arrow, and the alarm"), Shown(Marker->Arrow) && Marker->LabelText->GetText().ToString() == TEXT("3 !"));
    FSkirmishSightingView Sighting;
    Marker->ShowSighting(Sighting);
    TestEqual(TEXT("an enemy seen"), Marker->LabelText->GetText().ToString(), FString(TEXT("! Enemy")));
    Sighting.bEnemySeen = false;
    Marker->ShowSighting(Sighting);
    TestEqual(TEXT("one not seen"), Marker->LabelText->GetText().ToString(), FString(TEXT("?")));
    TestFalse(TEXT("and gone again"), Shown(Overhead->HoldFireChip) || Shown(Overhead->UnderFireChip));
    View.Unit = TEXT("NoSuchUnit");   // no art of its own: the shared face
    First->Show(View, ESkirmishArmy::Dwarves);
    const FString DwarfFace = NameOf(First->Portrait->GetBrush().GetResourceObject());
    First->Show(View, ESkirmishArmy::OrcsAndGoblins);
    const FString OrcFace = NameOf(First->Portrait->GetBrush().GetResourceObject());
    TestTrue(TEXT("dwarf face first"), !DwarfFace.StartsWith(TEXT("T_Portrait_Orc_")));
    TestTrue(TEXT("then an orc face"), OrcFace.StartsWith(TEXT("T_Portrait_Orc")));
    View.Unit = TEXT("Warriors");
    First->Show(View, ESkirmishArmy::Dwarves);
    TestEqual(TEXT("the Unit's own face"), NameOf(First->Portrait->GetBrush().GetResourceObject()), FString(TEXT("T_Portrait_Unit_Dwarves_Warriors")));
    View.bActive = View.bInHand = true;
    View.Activity = ESkirmishActivity::Order;
    First->Show(View, ESkirmishArmy::Dwarves);
    TestEqual(TEXT("the one you move"), First->StateText->GetText().ToString(), FString(TEXT("In hand")));
    TestTrue(TEXT("no order to show in hand"), First->OrderIcon->GetVisibility() == ESlateVisibility::Collapsed);
    TestTrue(TEXT("no distance to itself"), First->DistanceText->GetVisibility() == ESlateVisibility::Collapsed);
    View.Edge = ESkirmishEdge::Flanked;
    First->Show(View, ESkirmishArmy::Dwarves);
    TestEqual(TEXT("and what is being done to it"), First->StateText->GetText().ToString(), FString(TEXT("In hand \u00B7 Flanked")));
    View.Edge = ESkirmishEdge::None;
    View.bInHand = false;
    View.Order = EGroupOrder::Attack;
    First->Show(View, ESkirmishArmy::Dwarves);
    TestEqual(TEXT("its own order"), First->StateText->GetText().ToString(), FString(TEXT("Attack")));
    TestTrue(TEXT("with the icon"), Shown(First->OrderIcon));
    TestEqual(TEXT("the attack one"), NameOf(First->OrderIcon->GetBrush().GetResourceObject()), FString(TEXT("T_Order_Attack")));

    // A Group with nobody left keeps its place.
    FSkirmishHudState State = BuildHudState(*Skirmish.Controller);
    const FSkirmishGroupView Gone = State.Groups[1];
    State.Groups.RemoveAt(1);
    State.Fallen.Add({ Gone.Number, Gone.Name, Gone.Unit, Gone.Role, Gone.Portrait });
    Hud->Refresh(State, *Skirmish.Controller);
    USkirmishCardWidget* Lost = CardAt(1);
    TestEqual(TEXT("in its place"), Lost->NameText->GetText().ToString(), Gone.Name);
    TestEqual(TEXT("lost"), Lost->StateText->GetText().ToString(), FString(TEXT("Lost")));
    TestTrue(TEXT("grayed"), Lost->Portrait->GetColorAndOpacity().R < 1.f && Lost->GetRenderOpacity() < 1.f);
    TestEqual(TEXT("still eight"), Hud->Roster->GetChildrenCount(), 8);
    Hud->Refresh(BuildHudState(*Skirmish.Controller), *Skirmish.Controller);
    TestTrue(TEXT("and whole again"), CardAt(1)->Portrait->GetColorAndOpacity().R == 1.f && CardAt(1)->GetRenderOpacity() == 1.f);
    return true;
}

ORDER_TEST(FHudIntelWidgetsTest, "UI.Hud.IntelWidgets")
bool FHudIntelWidgetsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    UClass* Class = LoadClass<USkirmishHudWidget>(nullptr, TEXT("/Game/UI/WBP_Hud.WBP_Hud_C"));
    USkirmishHudWidget* Hud = Class ? CreateWidget<USkirmishHudWidget>(Skirmish.World, Class) : nullptr;
    if (!TestTrue(TEXT("the HUD has the intel widgets"), Hud && Hud->Alerts && Hud->AlertClass && Hud->EnemyList && Hud->Forecast)) { return false; }
    const auto Words = [](const UTextBlock* Text) { return Text->GetText().ToString(); };
    const auto Gone = [](const UWidget* Widget) { return Widget->GetVisibility() == ESlateVisibility::Collapsed; };

    FSkirmishHudState State;
    State.Alerts = { { ESkirmishAlert::UnderAttack, TEXT("2 Berserkers: under attack") }, { ESkirmishAlert::Sighted, TEXT("Brute sighted") } };
    Hud->Refresh(State, *Skirmish.Controller);
    if (!TestEqual(TEXT("two lines"), Hud->Alerts->GetChildrenCount(), 2)) { return false; }
    const auto Line = [Hud](int32 i) { return Cast<USkirmishAlertLineWidget>(Hud->Alerts->GetChildAt(i)); };
    TestEqual(TEXT("the latest says how to look"), Words(Line(0)->LineText), FString(TEXT("2 Berserkers: under attack    Z: look")));
    TestEqual(TEXT("the older does not"), Words(Line(1)->LineText), FString(TEXT("Brute sighted")));
    TestTrue(TEXT("no enemy, no list"), Gone(Hud->EnemyList));
    TestTrue(TEXT("no aim, no forecast"), Gone(Hud->Forecast));

    State.Alerts.Reset();
    FSkirmishEnemyView Brute;
    Brute.Name = TEXT("Brute");
    Brute.Role = EArmyRole::Brute;
    Brute.HitPoints = 30;
    Brute.MaxHitPoints = 60;
    FSkirmishEnemyView Unseen;
    Unseen.bHidden = true;
    State.Enemies = { Brute, Unseen };
    Hud->Refresh(State, *Skirmish.Controller);
    TestTrue(TEXT("old lines go"), Gone(Line(0)) && Gone(Line(1)));
    TestFalse(TEXT("list shown"), Gone(Hud->EnemyList));
    if (!TestEqual(TEXT("a row for the seen one only"), Hud->EnemyList->Rows->GetChildrenCount(), 1)) { return false; }
    USkirmishEnemyRowWidget* Row = Cast<USkirmishEnemyRowWidget>(Hud->EnemyList->Rows->GetChildAt(0));
    TestEqual(TEXT("its name"), Words(Row->NameText), FString(TEXT("Brute")));
    TestEqual(TEXT("its health"), Row->Bars->HealthBar->GetPercent(), 0.5f);
    State.bSandbox = true;
    Hud->Refresh(State, *Skirmish.Controller);
    TestTrue(TEXT("the sandbox has its own log there"), Gone(Hud->EnemyList));

    FSkirmishForecastView View;
    View.Mine = TEXT("2 Berserkers");
    View.Theirs = TEXT("Brute");
    View.MyBlow.bContact = View.TheirBlow.bContact = true;
    View.Forecast.Result = ESkirmishForecast::Win;
    View.Forecast.Deal = 17;
    View.Forecast.Take = 23;
    USkirmishForecastWidget& Forecast = *Hud->Forecast;
    const auto Show = [&]() { State.Forecast = View; Hud->Refresh(State, *Skirmish.Controller); };
    Show();
    TestFalse(TEXT("forecast shown"), Gone(&Forecast));
    TestEqual(TEXT("heading"), Words(Forecast.TitleText), FString(TEXT("2 Berserkers \u2192 Brute")));
    TestEqual(TEXT("win"), Words(Forecast.VerdictText), FString(TEXT("You win")));
    TestTrue(TEXT("no reasons on level ground head on"), Gone(Forecast.ReasonsText));
    TestEqual(TEXT("its limit"), Words(Forecast.NoteText), FString(TEXT("One on one")));
    View.Forecast.bBarely = true;
    Show();
    TestEqual(TEXT("barely"), Words(Forecast.VerdictText), FString(TEXT("You barely win")));
    View.Forecast.Result = ESkirmishForecast::Lose;
    Show();
    TestEqual(TEXT("barely lose"), Words(Forecast.VerdictText), FString(TEXT("You barely lose")));
    View.Forecast.bBarely = false;
    Show();
    TestEqual(TEXT("lose"), Words(Forecast.VerdictText), FString(TEXT("You lose")));
    View.Forecast.Result = ESkirmishForecast::BothFall;
    Show();
    TestEqual(TEXT("both"), Words(Forecast.VerdictText), FString(TEXT("Both fall")));
    View.Forecast.Result = ESkirmishForecast::NoHarm;
    Show();
    TestEqual(TEXT("no harm"), Words(Forecast.VerdictText), FString(TEXT("Cannot hurt it")));
    View.MyBlow.Side = ESkirmishSide::Behind;
    View.TheirBlow.Side = ESkirmishSide::Side;
    View.MyBlow.bHigherGround = true;
    View.MyBlow.bTargetInTrees = true;   // trees do not help against close combat
    Show();
    TestEqual(TEXT("reasons"), Words(Forecast.ReasonsText), FString(TEXT("Attacking from behind\nYou have high ground\nAttacked from the side")));
    View.MyBlow = View.TheirBlow = FSkirmishBlowContext();
    View.MyBlow.bInRange = View.TheirBlow.bInRange = true;
    View.MyBlow.Side = ESkirmishSide::Side;
    View.TheirBlow.Side = ESkirmishSide::Behind;
    View.TheirBlow.bHigherGround = View.MyBlow.bTargetInTrees = View.TheirBlow.bTargetInTrees = true;
    Show();
    TestEqual(TEXT("the other reasons"), Words(Forecast.ReasonsText),
        FString(TEXT("Attacking from the side\nAttacked from behind\nThey have high ground\nThey are in cover\nYou are in cover")));
    View.TheirBlow.bInRange = false;
    Show();
    TestEqual(TEXT("nothing about a blow that never comes"), Words(Forecast.ReasonsText), FString(TEXT("Attacking from the side\nThey are in cover")));
    const FString All = Words(Forecast.TitleText) + Words(Forecast.VerdictText) + Words(Forecast.ReasonsText) + Words(Forecast.NoteText);
    TestFalse(TEXT("no damage or time figures"), All.Contains(TEXT("17")) || All.Contains(TEXT("23")));
    State.Forecast.Reset();
    Hud->Refresh(State, *Skirmish.Controller);
    TestTrue(TEXT("gone with the aim"), Gone(&Forecast));
    return true;
}

ORDER_TEST(FHudDeclutterTest, "UI.Hud.Declutter")
bool FHudDeclutterTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S2"));
    ASkirmishHUD* Screen = Skirmish.World->SpawnActor<ASkirmishHUD>();
    TestTrue(TEXT("the key guide is open at first"), Screen->IsShowingKeys());
    Screen->ToggleKeys();
    TestFalse(TEXT("K closes it"), Screen->IsShowingKeys());
    // A rematch or a return to the menu makes another HUD in the same game.
    ASkirmishHUD* Later = Skirmish.World->SpawnActor<ASkirmishHUD>();
    TestFalse(TEXT("and it stays closed"), Later->IsShowingKeys());
    Later->ToggleKeys();
    TestTrue(TEXT("until asked for"), Screen->IsShowingKeys());

    UClass* Class = LoadClass<USkirmishHudWidget>(nullptr, TEXT("/Game/UI/WBP_Hud.WBP_Hud_C"));
    USkirmishHudWidget* Hud = Class ? CreateWidget<USkirmishHudWidget>(Skirmish.World, Class) : nullptr;
    if (!TestTrue(TEXT("order bar"), Hud && Hud->OrderBar)) { return false; }
    FSkirmishHudState State = BuildHudState(*Skirmish.Controller);
    const auto Gone = [](const UWidget* Widget) { return Widget->GetVisibility() == ESlateVisibility::Collapsed; };
    const auto Show = [&](bool bShown, bool bHolding)
    {
        State.bOrdersShown = bShown;
        State.Orders[Order_HoldFire] = { true, bHolding };
        Hud->Refresh(State, *Skirmish.Controller);
    };
    Show(false, false);
    TestTrue(TEXT("nothing chosen and firing: no orders"), Gone(Hud->OrderBar));
    Show(false, true);
    TestFalse(TEXT("holding fire shows"), Gone(Hud->OrderBar) || Gone(Hud->HoldFireOrder));
    TestTrue(TEXT("alone"), Gone(Hud->ChargeOrder) && Gone(Hud->MoveOrder) && Gone(Hud->StopOrder) && Gone(Hud->OrderTitleBar));
    Show(true, false);
    TestFalse(TEXT("with recipients, all of them"), Gone(Hud->OrderBar) || Gone(Hud->ChargeOrder) || Gone(Hud->StopOrder) || Gone(Hud->HoldFireOrder) || Gone(Hud->OrderTitleBar));
    // Selected groups brighten the bar over your own group's.
    State.Orders[Order_Move] = { true, false, false };
    State.OrderBarState = ESkirmishOrderBarState::Controlled;
    State.OrderBarTitle = TEXT("ORDERS FOR: YOUR GROUP (Orc Commander)");
    Show(true, false);
    TestEqual(TEXT("the title"), Hud->OrderTitleText->GetText().ToString(), State.OrderBarTitle);
    const float Plain = Hud->MoveOrder->GetRenderOpacity();
    State.OrderBarState = ESkirmishOrderBarState::Selected;
    Show(true, false);
    TestTrue(TEXT("brighter"), Hud->MoveOrder->GetRenderOpacity() > Plain
        && Hud->MoveOrder->Frame->GetBrushColor().Equals(Hud->MoveOrder->SelectedFrameColor));
    // A waiting order stands out and the rest step back.
    State.OrderBarState = ESkirmishOrderBarState::Waiting;
    State.Orders[Order_AttackMove] = { true, false, true };
    Show(true, false);
    TestTrue(TEXT("the waiting one"), Hud->AttackOrder->Frame->GetBrushColor().Equals(Hud->AttackOrder->ArmedColor)
        && Hud->AttackOrder->GetRenderOpacity() == 1.f);
    TestTrue(TEXT("the others dimmed"), Hud->ChargeOrder->GetRenderOpacity() < 0.5f && Hud->MoveOrder->GetRenderOpacity() < 0.5f);

    const auto Labelled = [&](const TCHAR* Label)
    {
        return Hud->Minimap->GetMarkers().FilterByPredicate([Label](const FSkirmishMinimapMarker& Marker) { return Marker.Label == Label; }).Num();
    };
    TestEqual(TEXT("the Commander on the map"), Labelled(TEXT("C")), 1);
    TestEqual(TEXT("Group 1 on the map"), Labelled(TEXT("1")), 1);
    TestEqual(TEXT("Group 2 on the map"), Labelled(TEXT("2")), 1);
    return true;
}

ORDER_TEST(FHudGroupStateTest, "UI.Hud.GroupState")
bool FHudGroupStateTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,S1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    FSkirmishHudState State = BuildHudState(*C);
    if (!TestEqual(TEXT("four groups"), State.Groups.Num(), 4)) { return false; }
    for (int32 Group = 0; Group < 4; ++Group)
    {
        const FSkirmishGroupView& View = State.Groups[Group];
        TestEqual(TEXT("number"), View.Number, Group);
        TestTrue(TEXT("defends, all quiet"), View.Order == EGroupOrder::Defend && !View.bHoldFire && !View.bUnderFire);
        TestFalse(TEXT("goes nowhere"), View.Destination.IsSet() || View.Route.Num() > 0);
        TestEqual(TEXT("distance"), View.DistanceM, static_cast<float>(FVector::Dist2D(At(C, 0), At(C, Group)) / 100.0), 0.01f);
    }
    TestFalse(TEXT("nobody holds fire"), State.Orders[Order_HoldFire].bCurrent);
    TestTrue(TEXT("H works with none selected"), State.Orders[Order_HoldFire].bAvailable);
    TestFalse(TEXT("X does not"), State.Orders[Order_Stop].bAvailable);

    // Each kind that goes to a place.
    const FVector Goal = At(C, 1) + FVector(1500.f, 0.f, 0.f);
    for (const EGroupOrder Kind : { EGroupOrder::Move, EGroupOrder::AttackMove, EGroupOrder::Scout, EGroupOrder::Defend })
    {
        FGroupOrder Order;
        Order.Kind = Kind;
        Order.Goal = Goal;
        Commands->Issue(1, Order);
        Skirmish.Tick(1);
        const FSkirmishGroupView View = BuildHudState(*C).Groups[1];
        const FString What = GroupOrderName(Kind);
        TestTrue(What, View.Order == Kind);
        TestTrue(What + TEXT(": bound for its goal"), View.Destination.IsSet() && View.Destination->Equals(Goal, 1.0));
        TestTrue(What + TEXT(": the route joins them"), View.Route.Num() >= 2 && FVector::Dist2D(View.Route[0], At(C, 1)) < 1.0 && FVector::Dist2D(View.Route.Last(), Goal) < 1.0);
    }
    for (int32 i = 0; i < 1200 && C->GetSelection()->GetGroupAnchor(1)->GetMover()->HasMoveOrder(); ++i) { Skirmish.Tick(1); }
    TestFalse(TEXT("there: nothing left to mark"), BuildHudState(*C).Groups[1].Destination.IsSet());

    // An attack is bound for the enemy.
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(1500.f, 1500.f));
    FGroupOrder Attack;
    Attack.Kind = EGroupOrder::AttackTarget;
    Attack.Target = Enemy;
    TestTrue(TEXT("attack"), Commands->Issue(3, Attack));
    State = BuildHudState(*C);
    TestTrue(TEXT("to the enemy"), State.Groups[3].Destination.IsSet() && FVector::Dist2D(*State.Groups[3].Destination, Enemy->GetActorLocation()) < 1.0);
    TestTrue(TEXT("by a route"), State.Groups[3].Route.Num() >= 2);
    // Holding fire it stands where it is: the enemy stays marked as its target, with no way drawn there.
    Commands->SetHoldFire(3, true);
    const FVector Stood = At(C, 3);
    Skirmish.Tick(60);
    State = BuildHudState(*C);
    TestTrue(TEXT("stands"), FVector::Dist2D(At(C, 3), Stood) < 10.0 && State.Groups[3].Order == EGroupOrder::AttackTarget);
    TestTrue(TEXT("no route, but the target is marked"), State.Groups[3].Route.Num() == 0 && State.Groups[3].Destination.IsSet());
    Commands->SetHoldFire(3, false);
    TestTrue(TEXT("the route is back"), BuildHudState(*C).Groups[3].Route.Num() >= 2);
    Enemy->Destroy();
    Skirmish.Tick(1);

    // One group hit: that group alone, for 3 s.
    C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 1);
    Skirmish.Tick(1);
    State = BuildHudState(*C);
    TestTrue(TEXT("under fire"), State.Groups[1].bUnderFire);
    TestFalse(TEXT("the others are not"), State.Groups[0].bUnderFire || State.Groups[2].bUnderFire || State.Groups[3].bUnderFire);
    Skirmish.Tick(168);
    TestTrue(TEXT("2.8 s later still"), BuildHudState(*C).Groups[1].bUnderFire);
    Skirmish.Tick(20);
    TestFalse(TEXT("3.1 s later no more"), BuildHudState(*C).Groups[1].bUnderFire);
    // A hit that kills leaves only survivors nobody hit.
    C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(2, C->GetMatch()->GetCommands()->GetRoster()->GetMaxHealth(2) / 4);
    Skirmish.Tick(1);
    State = BuildHudState(*C);
    TestEqual(TEXT("one of the four Guards down"), State.Groups[2].Members, 3);
    TestTrue(TEXT("a loss is fire too"), State.Groups[2].bUnderFire);
    // So is a hit on the group the player controls.
    C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(0, 1);
    Skirmish.Tick(1);
    TestTrue(TEXT("yours too"), BuildHudState(*C).Groups[0].bUnderFire);

    // Hold fire, on the card and on its button: for the selection, or your own group without one.
    Commands->SetHoldFire(2, true);
    State = BuildHudState(*C);
    TestTrue(TEXT("holds fire"), State.Groups[2].bHoldFire && !State.Groups[1].bHoldFire);
    TestFalse(TEXT("not the group you control"), State.Orders[Order_HoldFire].bCurrent);
    C->GetSelection()->ToggleCommandGroup(2);
    State = BuildHudState(*C);
    TestTrue(TEXT("the selected one does"), State.Orders[Order_HoldFire].bCurrent);
    TestTrue(TEXT("X works now"), State.Orders[Order_Stop].bAvailable);
    C->GetSelection()->ToggleCommandGroup(1);
    TestFalse(TEXT("not all of them"), BuildHudState(*C).Orders[Order_HoldFire].bCurrent);
    return true;
}

// A bodyguard keeps its order to follow; the enemy it helps with is marked.
ORDER_TEST(FHudBodyguardTest, "UI.Hud.BodyguardTarget")
bool FHudBodyguardTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ToggleCommandGroup(1);
    C->GetOrderInput()->FollowCommander();
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(At(C, 0)) + FVector2D(600.f, 0.f));
    Skirmish.Tick(5);
    TestFalse(TEXT("nothing yet"), BuildHudState(*C).Groups[1].Helping.IsSet());
    C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
    Skirmish.Tick(2);
    const FSkirmishHudState State = BuildHudState(*C);
    TestTrue(TEXT("follows, and helps with this one"), State.Groups[1].Order == EGroupOrder::Follow
        && State.Groups[1].Helping.IsSet() && State.Groups[1].Helping->Equals(Enemy->GetActorLocation(), 1.0));
    TestFalse(TEXT("nobody else does"), State.Groups[0].Helping.IsSet() || State.Groups[2].Helping.IsSet());
    return true;
}

ORDER_TEST(FHudSightingsTest, "UI.Hud.Sightings")
bool FHudSightingsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const auto Scout = [C](int32 Group)
    {
        FGroupOrder Order;
        Order.Kind = EGroupOrder::Scout;
        Order.Goal = At(C, Group) + FVector(1500.f, 0.f, 0.f);
        C->GetMatch()->GetCommands()->Issue(Group, Order);
    };
    C->GetMatch()->GetSight()->bRevealAll = false;
    Scout(1);
    ASkirmishCharacter* First = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(1500.f, 0.f));
    Skirmish.Tick(10);
    FSkirmishHudState State = BuildHudState(*C);
    if (!TestEqual(TEXT("one mark"), State.Sightings.Num(), 1)) { return false; }
    TestTrue(TEXT("on the enemy"), State.Sightings[0].bEnemySeen && FVector::Dist2D(State.Sightings[0].At, First->GetActorLocation()) <= 1.0);
    TestTrue(TEXT("new"), State.Sightings[0].Fade > 0.95f);
    TestEqual(TEXT("and the player is told"), C->GetNotices()->GetNotice(), FString(TEXT("Group 1: enemy sighted")));
    First->Destroy();

    Skirmish.Tick(150);
    Scout(2);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(At(C, 2)) + FVector2D(1500.f, 0.f));
    Skirmish.Tick(10);
    State = BuildHudState(*C);
    if (!TestEqual(TEXT("two marks"), State.Sightings.Num(), 2)) { return false; }
    TestTrue(TEXT("this one is the enemy"), State.Sightings[1].bEnemySeen && FVector::Dist2D(State.Sightings[1].At, Enemy->GetActorLocation()) <= 1.0);
    TestTrue(TEXT("the old one is fading"), State.Sightings[0].Fade < 0.6f && State.Sightings[0].Fade > 0.3f);
    Skirmish.Tick(155);
    State = BuildHudState(*C);
    TestTrue(TEXT("past 5 s the old one is gone"), State.Sightings.Num() == 1 && State.Sightings[0].bEnemySeen);
    Skirmish.Tick(150);
    TestEqual(TEXT("then the other"), BuildHudState(*C).Sightings.Num(), 0);
    return true;
}

ORDER_TEST(FHudEdgeArrowTest, "UI.Hud.EdgeArrow")
bool FHudEdgeArrowTest::RunTest(const FString&)
{
    const FVector2D Size(1000.0, 500.0);
    const auto Edge = [this, &Size](const TCHAR* What, const FVector2D& Screen, bool bBehind, const FVector2D& Expected)
    {
        FVector2D Out(-1.0, -1.0);
        TestTrue(What, EdgePoint(Screen, bBehind, Size, 50.f, Out));
        TestTrue(FString::Printf(TEXT("%s: %s, expected %s"), What, *Out.ToString(), *Expected.ToString()), Out.Equals(Expected, 0.01));
    };
    FVector2D Out;
    TestFalse(TEXT("on screen"), EdgePoint(FVector2D(400, 200), false, Size, 50.f, Out));
    TestFalse(TEXT("inside the margin is still on screen"), EdgePoint(FVector2D(10, 250), false, Size, 50.f, Out));
    Edge(TEXT("right"), FVector2D(2000, 250), false, FVector2D(950, 250));
    Edge(TEXT("just off the left"), FVector2D(-1, 250), false, FVector2D(50, 250));
    Edge(TEXT("above"), FVector2D(500, -1000), false, FVector2D(500, 50));
    Edge(TEXT("off the corner"), FVector2D(2500, 1250), false, FVector2D(900, 450));
    // Behind you to the left it projects to the right, on screen or not.
    Edge(TEXT("behind, on screen"), FVector2D(800, 250), true, FVector2D(50, 250));
    Edge(TEXT("behind, off screen"), FVector2D(500, -300), true, FVector2D(500, 450));
    Edge(TEXT("right behind"), FVector2D(500, 250), true, FVector2D(500, 450));
    return true;
}

ORDER_TEST(FHudPlaceClearTest, "UI.Hud.MarksKeepApart")
bool FHudPlaceClearTest::RunTest(const FString&)
{
    const FVector2D Size(20.0, 10.0);
    TArray<FBox2D> Taken;
    TestEqual(TEXT("free"), PlaceClear(Taken, FVector2D(50, 50), Size, FVector2D(0, -12)), FVector2D(50, 50));
    Taken.Emplace(FVector2D(40, 45), FVector2D(60, 55));
    TestEqual(TEXT("moves up"), PlaceClear(Taken, FVector2D(50, 50), Size, FVector2D(0, -12)), FVector2D(50, 38));
    const FBox2D Within(FVector2D(0, 0), FVector2D(70, 100));
    TestEqual(TEXT("the other way where the first leaves the box"), PlaceClear(Taken, FVector2D(50, 50), Size, FVector2D(22, 0), &Within), FVector2D(28, 50));
    const FBox2D Tight(FVector2D(38, 0), FVector2D(62, 100));
    TestEqual(TEXT("no room: stays"), PlaceClear(Taken, FVector2D(50, 50), Size, FVector2D(22, 0), &Tight), FVector2D(50, 50));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishHudGrayUnseenTest, "SkirmishSandbox.UI.Hud.GrayUnseen",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishHudGrayUnseenTest::RunTest(const FString&)
{
    FScoutedGround Ground;
    Ground.Reset(20000.f);
    TArray<FColor> Pixels;
    Pixels.Init(FColor(208, 110, 12), 200 * 200);
    const TArray<FColor> Gray = GrayUnseen(Pixels, 200, Ground);
    TestEqual(TEXT("45% towards the gray"), Gray[0], FColor(172, 119, 66));
    for (int32 Cell = 0; Cell < Ground.Num(); ++Cell) { Ground.MarkSeen(Cell); }
    TestTrue(TEXT("all seen: the plain picture"), GrayUnseen(Pixels, 200, Ground) == Pixels);
    // Only the +X, -Y corner unseen, which is the top left of the picture.
    Ground.Reset(20000.f);
    for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
    {
        const FVector2D At = Ground.Centre(Cell);
        if (At.X < 5000.0 || At.Y > -5000.0) { Ground.MarkSeen(Cell); }
    }
    const TArray<FColor> Corner = GrayUnseen(Pixels, 200, Ground);
    TestTrue(TEXT("top left gray"), Corner[0] != Pixels[0]);
    TestTrue(TEXT("bottom right clear"), Corner.Last() == Pixels.Last());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishHudWhenGrayTest, "SkirmishSandbox.UI.Hud.WhenGray",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishHudWhenGrayTest::RunTest(const FString&)
{
    {
        FSkirmishTestWorld Skirmish(true);
        if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetSight()->bRevealAll = false;
        SpawnCodes(Skirmish, TEXT("C1"));
        TestNotNull(TEXT("in a match"), BuildHudState(*C).Scouted);
        C->GetMatch()->GetSight()->bRevealAll = true;
        TestNull(TEXT("everything revealed"), BuildHudState(*C).Scouted);
        C->GetMatch()->GetSight()->bRevealAll = false;
        if (!TestTrue(TEXT("arranging opens"), OpenArranging(Skirmish, TEXT("M1")))) { return false; }
        TestNull(TEXT("arranging"), BuildHudState(*C).Scouted);
    }
    FSkirmishTestWorld Flat;
    if (!TestTrue(TEXT("flat world is ready"), Flat.IsReady())) { return false; }
    Flat.Controller->GetMatch()->GetSight()->bRevealAll = false;
    SpawnCodes(Flat, TEXT("C1"));
    TestNull(TEXT("no map"), BuildHudState(*Flat.Controller).Scouted);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishHudSeenEnemiesTest, "SkirmishSandbox.UI.HudStateHoldsOnlySeenEnemies",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishHudSeenEnemiesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSandbox()->StartSandboxTest(FSandboxTestSetup());
    const UGroupCommandComponent* Enemy = C->GetMatch()->GetEnemyCommands();
    const int32 Groups = Enemy->GetRoster()->GetGroupCount();
    if (!TestTrue(TEXT("there are foes"), Groups > 0)) { return false; }
    for (int32 Group = 0; Group < Groups; ++Group)
    {
        for (ASkirmishCharacter* Member : Enemy->GetRoster()->GetMembers(Group)) { Member->SetSeen(false); }
    }
    FSkirmishHudState State = BuildHudState(*C);
    TestEqual(TEXT("no dot for a hidden figure"), State.SeenEnemies.Num(), 0);
    TestEqual(TEXT("no bar for a hidden Group"), State.Enemies.Num(), 0);
    TestTrue(TEXT("the size of the map"), State.MapSizeCm > 0.f);

    C->GetSandbox()->ToggleShowHidden();
    State = BuildHudState(*C);
    TestEqual(TEXT("shown on request"), State.Enemies.Num(), Groups);
    TestTrue(TEXT("and marked hidden"), State.Enemies.Num() > 0 && State.Enemies[0].bHidden);

    Enemy->GetRoster()->GetMembers(0)[0]->SetSeen(true);
    State = BuildHudState(*C);
    TestEqual(TEXT("a dot for the seen figure only"), State.SeenEnemies.Num(), 1);
    TestTrue(TEXT("its Group is not marked hidden"), State.Enemies.Num() > 0 && !State.Enemies[0].bHidden && State.Enemies[0].HitPoints > 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishHudMinimapGrayTest, "SkirmishSandbox.UI.Hud.MinimapGray",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishHudMinimapGrayTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->GetSight()->bRevealAll = false;
    SpawnCodes(Skirmish, TEXT("C1"));
    USkirmishMinimapWidget* Map = MakeMenuWidget<USkirmishMinimapWidget>(Skirmish.World, TEXT("WBP_Minimap"));
    if (!TestNotNull(TEXT("run scripts/ue py scripts/create_hud_assets.py"), Map)) { return false; }
    Map->ShowMapOnly();
    const TArray<FColor> Plain = Map->GetPicture();
    TestEqual(TEXT("a picture"), Plain.Num(), 200 * 200);
    Map->Refresh(BuildHudState(*C));
    const TArray<FColor> AtStart = Map->GetPicture();
    TestTrue(TEXT("gray at the start"), AtStart != Plain);

    // An enemy shown over gray ground keeps its dot.
    const TArray<ASkirmishCharacter*> Enemies = EnemiesIn(Skirmish);
    if (!TestTrue(TEXT("an enemy"), Enemies.Num() > 0)) { return false; }
    Enemies[0]->SetSeen(true);
    TestFalse(TEXT("on gray ground"), C->GetMatch()->GetSight()->GetScouted().IsSeen(FVector2D(Enemies[0]->GetActorLocation())));
    Map->Refresh(BuildHudState(*C));
    TestTrue(TEXT("its dot is still drawn"), Map->GetMarkers().ContainsByPredicate(
        [](const FSkirmishMinimapMarker& M) { return M.Color == FLinearColor(0.9f, 0.05f, 0.03f); }));

    C->GetMatch()->GetSight()->ScoutGround(MAX_int32);
    Map->Refresh(BuildHudState(*C));
    TestTrue(TEXT("not remade every frame"), Map->GetPicture() == AtStart);
    Skirmish.Tick(30);
    Map->Refresh(BuildHudState(*C));
    const TArray<FColor> Scouted = Map->GetPicture();
    TestTrue(TEXT("clears where they looked"), Scouted != AtStart);

    // The same map in a new match.
    C->GetMatch()->GetSight()->SetSides(C->GetMatch()->GetCommands()->GetRoster(), C->GetMatch()->GetEnemyCommands()->GetRoster());
    Map->Refresh(BuildHudState(*C));
    TestTrue(TEXT("gray again at once"), Map->GetPicture() == AtStart);
    Map->ShowMapOnly();
    TestTrue(TEXT("the preview is plain"), Map->GetPicture() == Plain);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPortraitByRoleTest, "SkirmishSandbox.UI.PortraitByRole",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FPortraitByRoleTest::RunTest(const FString&)
{
    TestTrue(TEXT("guards"), PortraitOf(EArmyRole::Guards) == ESkirmishPortrait::Small);
    TestTrue(TEXT("warriors"), PortraitOf(EArmyRole::Warriors) == ESkirmishPortrait::Medium);
    TestTrue(TEXT("brute"), PortraitOf(EArmyRole::Brute) == ESkirmishPortrait::Large);
    TestTrue(TEXT("commander"), PortraitOf(EArmyRole::Commander) == ESkirmishPortrait::Commander);
    return true;
}

#endif
