#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "GameFramework/GameStateBase.h"
#include "Match/SkirmishSideView.h"
#include "UI/SkirmishHudState.h"

#define SIDE_VIEW_TEST(Class, Name) ORDER_TEST(Class, "Match." Name)

SIDE_VIEW_TEST(FSideViewRoundTripTest, "SideViewRoundTrip")
bool FSideViewRoundTripTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishMatchComponent* Match = C->GetMatch();
    Match->SetLocalSide(1);
    SpawnCodes(Skirmish, TEXT("C1,S1,M2"));
    UGroupCommandComponent* Mine = Match->GetSideCommands(1);
    UGroupCommandComponent* Theirs = Match->GetSideCommands(0);
    USkirmishBattleComponent* Battle = Match->GetBattle();
    USkirmishSightComponent* Sight = Match->GetSight();
    for (int32 Group = 0; Group < 4; ++Group)
    {
        MoveGroupTo(Mine, Group, FVector2D(1900.0, -600.0 + 600.0 * Group));
        MoveGroupTo(Theirs, Group, FVector2D(-1900.0, -600.0 + 600.0 * Group));
    }
    // A blow each way, for the record.
    MoveGroupTo(Theirs, 2, FVector2D(1780.0, 600.0));
    Battle->Resolve();
    MoveGroupTo(Theirs, 2, FVector2D(-1900.0, 600.0));
    // Seen, then lost: a marker.
    GetMutableDefault<UArmyRulesSettings>()->Rules.Sight.SightMetresPerPoint = 5;
    Refit(Skirmish);
    MoveGroupTo(Theirs, 1, FVector2D(1600.0, -600.0));
    Sight->bRevealAll = false;
    Match->ResetSight();
    const double SeenZ = Theirs->GetRoster()->GetAnchor(1)->GetActorLocation().Z;
    MoveGroupTo(Theirs, 1, FVector2D(-1900.0, 0.0));
    Sight->Refresh(0.5f);
    // It climbs where nobody sees it: the marker must not follow.
    for (ASkirmishCharacter* Figure : Theirs->GetRoster()->GetMembers(1)) { Figure->AddActorWorldOffset(FVector(0.0, 0.0, 500.0)); }
    Sight->Refresh(0.1f);

    Mine->GetRoster()->DamageGroup(1, 1);
    const int32 DamagedHealth = Mine->GetRoster()->GetHealth(1);
    FGroupOrder Move;
    Move.Kind = EGroupOrder::Move;
    Move.Goal = FVector(500.0, 0.0, 98.0);
    Move.Yaw = 90.f;
    TestTrue(TEXT("issued"), Mine->Issue(1, Move));
    Mine->SetHoldFire(1, true);
    // A route with corners, a defender on its way to its post and a follower helping against a seen enemy.
    const TArray<FVector2D> Corners = { FVector2D(1200.0, -300.0), FVector2D(800.0, 200.0) };
    Mine->GetRoster()->GetAnchor(1)->GetMover()->MirrorRoute(true, Corners);
    FGroupOrder Post;
    Post.Goal = FVector(1000.0, 1200.0, 98.0);
    TestTrue(TEXT("posted"), Mine->Issue(3, Post));
    ASkirmishCharacter* Helped = Theirs->GetRoster()->GetAnchor(0);
    Helped->SetSeen(true);
    TestEqual(TEXT("following"), Mine->GetOrder(2).Kind, EGroupOrder::Follow);
    Mine->GetRoster()->GetAnchor(2)->GetAttack()->MirrorPriorityTarget(Helped);

    const FSkirmishBattleRecord Record = Battle->GetRecord(1, 2);
    if (!TestEqual(TEXT("a marker on the host"), Sight->GetMarkers(1).Num(), 1)) { return false; }
    const FSkirmishMarker Marker = Sight->GetMarkers(1)[0];
    TestEqual(TEXT("marker height is where it was seen"), Marker.At.Z, SeenZ, 1.0);
    TestTrue(TEXT("a blow was dealt"), Record.DealtTo != INDEX_NONE);
    const FSkirmishHudState Before = BuildHudState(*C);
    const uint8 Seen = Sight->GetEverSeen(1);

    // A charge crosses over too.
    Mine->Issue(3, FGroupOrder{ EGroupOrder::Charge });
    const FSkirmishSideView Charging = SkirmishExportSide(*Match, 1);
    Mine->Issue(3, Post);
    const FSkirmishSideView View = SkirmishExportSide(*Match, 1);
    // As on a machine that has only the figures.
    TestEqual(TEXT("the view's health"), View.Groups[1].Health, DamagedHealth);
    TestTrue(TEXT("the view says who gave the order"), View.Groups[1].bExplicit && View.Groups[3].bExplicit && !View.Groups[2].bExplicit);
    Mine->SetCharacters({});
    Battle->Reset();
    for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It) { It->GetMover()->MirrorRoute(false, {}); It->GetAttack()->MirrorPriorityTarget(nullptr); }
    Match->MirrorFigures();
    Match->ResetSight();
    TestEqual(TEXT("marker forgotten"), Sight->GetMarkers(1).Num(), 0);
    SkirmishApplySide(*Match, 1, Charging);
    TestTrue(TEXT("charge"), Mine->GetOrder(3).Kind == EGroupOrder::Charge);
    SkirmishApplySide(*Match, 1, View);

    TestEqual(TEXT("order"), Mine->GetOrder(1).Kind, EGroupOrder::Move);
    TestTrue(TEXT("who gave the order"), Mine->HasExplicitOrder(1) && Mine->HasExplicitOrder(3) && !Mine->HasExplicitOrder(2));
    TestEqual(TEXT("yaw"), Mine->GetOrder(1).Yaw.Get(0.f), 90.f);
    TestEqual(TEXT("health"), Mine->GetRoster()->GetHealth(1), DamagedHealth);
    TestTrue(TEXT("hold fire"), Mine->IsHoldingFire(1));
    TestEqual(TEXT("dealt to"), Battle->GetRecord(1, 2).DealtTo, Record.DealtTo);
    TestEqual(TEXT("dealt at"), Battle->GetRecord(1, 2).DealtAt, Record.DealtAt, 0.01);
    TestTrue(TEXT("dealt in contact"), Battle->GetRecord(1, 2).Dealt.bContact == Record.Dealt.bContact && Battle->GetRecord(1, 2).Dealt.Side == Record.Dealt.Side);
    TestEqual(TEXT("controlled"), Mine->GetControlled(), View.Controlled);
    if (!TestEqual(TEXT("markers"), Sight->GetMarkers(1).Num(), 1)) { return false; }
    TestTrue(TEXT("marker place"), Sight->GetMarkers(1)[0].At.Equals(Marker.At, 0.1));
    TestEqual(TEXT("marker fade"), Sight->GetMarkers(1)[0].Fade, Marker.Fade);
    TestEqual(TEXT("ever seen"), Sight->GetEverSeen(1), Seen);
    TestTrue(TEXT("and it was seen"), Sight->HasEverSeen(1));

    const FSkirmishHudState After = BuildHudState(*C);
    if (!TestEqual(TEXT("cards"), After.Groups.Num(), Before.Groups.Num()) || !TestEqual(TEXT("four"), After.Groups.Num(), 4)) { return false; }
    TestEqual(TEXT("route through both corners"), Before.Groups[1].Route.Num(), 4);
    TestTrue(TEXT("helping someone"), Before.Groups[2].Helping.IsSet());
    TestTrue(TEXT("a defender with somewhere to go"), Before.Groups[3].Order == EGroupOrder::Defend && Before.Groups[3].Destination.IsSet());
    for (int32 i = 0; i < After.Groups.Num(); ++i)
    {
        const FSkirmishGroupView& A = After.Groups[i];
        const FSkirmishGroupView& B = Before.Groups[i];
        TestEqual(TEXT("name"), A.Name, B.Name);
        TestEqual(TEXT("card order"), A.Order, B.Order);
        TestEqual(TEXT("hit points"), A.HitPoints, B.HitPoints);
        TestEqual(TEXT("card hold fire"), A.bHoldFire, B.bHoldFire);
        TestEqual(TEXT("has destination"), A.Destination.IsSet(), B.Destination.IsSet());
        TestTrue(TEXT("destination"), A.Destination.Get(FVector::ZeroVector).Equals(B.Destination.Get(FVector::ZeroVector), 1.0));
        if (TestEqual(TEXT("route"), A.Route.Num(), B.Route.Num()))
        {
            for (int32 Point = 0; Point < A.Route.Num(); ++Point) { TestTrue(TEXT("route point"), A.Route[Point].Equals(B.Route[Point], 1.0)); }
        }
        TestEqual(TEXT("helping"), A.Helping.IsSet(), B.Helping.IsSet());
        TestTrue(TEXT("whom"), A.Helping.Get(FVector::ZeroVector).Equals(B.Helping.Get(FVector::ZeroVector), 1.0));
    }
    return true;
}

SIDE_VIEW_TEST(FSideViewInHandTest, "SideViewSaysInHand")
bool FSideViewInHandTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1"));
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    UGroupCommandComponent* Mine = Match->GetSideCommands(0);
    Mine->SetControlled(1);
    FGroupOrder Defend;
    Defend.Goal = Mine->GetRoster()->GetAnchor(1)->GetActorLocation();
    Mine->Issue(1, Defend);
    const FSkirmishSideView Ordered = SkirmishExportSide(*Match, 0);
    TestFalse(TEXT("carried out"), Ordered.bControlledInHand);
    Mine->TakeControlledInHand();
    const FSkirmishSideView Held = SkirmishExportSide(*Match, 0);
    TestTrue(TEXT("in hand"), Held.bControlledInHand);
    SkirmishApplySide(*Match, 0, Ordered);
    TestFalse(TEXT("applied: carried out"), Mine->IsControlledInHand());
    SkirmishApplySide(*Match, 0, Held);
    TestTrue(TEXT("applied: in hand"), Mine->IsControlledInHand());
    return true;
}

// The Guest walks out of a Move that, on the Host, has just ended in Defend: there it waits, so the Guest goes on
// saying it is walking.
SIDE_VIEW_TEST(FSideViewMoveEndedTest, "SideViewKeepsAGuestReporting")
bool FSideViewMoveEndedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1"));
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    UGroupCommandComponent* Mine = Match->GetSideCommands(0);
    Mine->SetControlled(1);
    FGroupOrder Move;
    Move.Kind = EGroupOrder::Move;
    Move.Goal = Mine->GetRoster()->GetAnchor(1)->GetActorLocation() + FVector(600.0, 0.0, 0.0);
    TestTrue(TEXT("sent"), Mine->Issue(1, Move));
    const FSkirmishSideView Moving = SkirmishExportSide(*Match, 0);
    // The Host: arrived, then told of the input.
    Mine->GetRoster()->GetAnchor(1)->SetActorLocation(Move.Goal);
    Skirmish.Tick(5);
    TestEqual(TEXT("arrived"), Mine->GetOrder(1).Kind, EGroupOrder::Defend);
    Mine->NotifyControlledMove(Skirmish.World->GetTimeSeconds());
    const FSkirmishSideView Waiting = SkirmishExportSide(*Match, 0);
    TestTrue(TEXT("in hand, the Defend waiting"), Waiting.bControlledInHand && Waiting.Groups[1].bExplicit);

    // The Guest, which still saw the Move when the key went down.
    SkirmishApplySide(*Match, 0, Moving);
    TArray<FSkirmishRequest> Sent;
    Mine->Send = [&Sent](const FSkirmishRequest& Request) { Sent.Add(Request); };
    Mine->NotifyControlledMove(10.0);
    TestTrue(TEXT("a Move is cancelled"), Sent.Num() == 1 && !Sent[0].bOn && !Mine->HasExplicitOrder(1));
    SkirmishApplySide(*Match, 0, Waiting);
    Mine->NotifyControlledMove(10.1);
    TestTrue(TEXT("still walking is said"), Sent.Num() == 2 && Sent.Last().bOn);
    Mine->NotifyControlledMove(10.2);
    TestEqual(TEXT("not every frame"), Sent.Num(), 2);
    Mine->NotifyControlledMove(10.3);
    TestTrue(TEXT("and again"), Sent.Num() == 3 && Sent.Last().bOn);
    return true;
}

SIDE_VIEW_TEST(FEnemyComesBackTest, "EnemyGroupComesBack")
bool FEnemyComesBackTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1,M1"));
    USkirmishRosterComponent* Enemy = Skirmish.Controller->GetMatch()->GetEnemyCommands()->GetRoster();
    const TArray<ASkirmishCharacter*> All = EnemiesIn(Skirmish);
    const TArray<ASkirmishCharacter*> Without = All.FilterByPredicate([](const ASkirmishCharacter* Figure) { return Figure->GetGroupId() != 2; });
    Enemy->Mirror(All, 8);
    TestEqual(TEXT("eight slots"), Enemy->GetGroupCount(), 8);
    TestEqual(TEXT("an empty one"), Enemy->GetHealth(7), 0);
    const ASkirmishCharacter* AnchorBefore = Enemy->GetAnchor(2);
    if (!TestNotNull(TEXT("anchor"), AnchorBefore)) { return false; }
    Enemy->Mirror(Without, 8);
    TestEqual(TEXT("gone"), Enemy->GetMembers(2).Num(), 0);
    TestEqual(TEXT("no health while gone"), Enemy->GetHealth(2), 0);
    Enemy->Mirror(All, 8);
    TestTrue(TEXT("same Group, same anchor"), Enemy->GetAnchor(2) == AnchorBefore);
    TestEqual(TEXT("health from the figure"), Enemy->GetHealth(2), AnchorBefore->GroupHealth);
    TestTrue(TEXT("coming back is no blow"), Enemy->GetSecondsSinceHurt(2) > 1000.0);
    for (ASkirmishCharacter* Figure : Enemy->GetMembers(2)) { --Figure->GroupHealth; }
    Enemy->Mirror(All, 8);
    TestTrue(TEXT("less health is one"), Enemy->GetSecondsSinceHurt(2) < 1.0);
    return true;
}

SIDE_VIEW_TEST(FGuestAdvanceTest, "GuestAdvanceOnlyMirrors")
bool FGuestAdvanceTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,M1"));
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    UGroupCommandComponent* Mine = Match->GetSideCommands(0);
    MoveGroupTo(Match->GetSideCommands(1), 1, FVector2D(Mine->GetRoster()->GetAnchor(1)->GetActorLocation()) + FVector2D(120.0, 0.0));
    const int32 Health = Mine->GetRoster()->GetHealth(1);
    Mine->SetCharacters({});
    Match->GetOwner()->SetRole(ROLE_SimulatedProxy);
    Match->GetSight()->bRevealAll = false;
    for (int32 i = 0; i < 180; ++i) { Match->Advance(1.f / 60.f); }
    TestEqual(TEXT("the roster is filled from the figures"), Mine->GetRoster()->GetGroupCount(), 2);
    TestEqual(TEXT("no blows"), Mine->GetRoster()->GetHealth(1), Health);
    TestEqual(TEXT("eight enemy slots"), Match->GetSideCommands(1)->GetRoster()->GetGroupCount(), 8);
    TestTrue(TEXT("scouting ran"), Match->GetSight()->GetScouted().IsSeen(FVector2D(Mine->GetRoster()->GetAnchor(0)->GetActorLocation())));
    // With no enemy figure left a host would call it won.
    bool bCalled = false;
    Match->OnOver.AddLambda([&bCalled](ESkirmishOutcome) { bCalled = true; });
    for (ASkirmishCharacter* Enemy : EnemiesIn(Skirmish)) { Enemy->Destroy(); }
    Match->Advance(1.f / 60.f);
    TestFalse(TEXT("no result called"), bCalled);
    TestTrue(TEXT("still going"), Match->GetOutcome() == ESkirmishOutcome::Ongoing);
    return true;
}

SIDE_VIEW_TEST(FBothSidesSightTest, "BothSidesHearOfFirstSightings")
bool FBothSidesSightTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1"));
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    MoveGroupTo(Match->GetSideCommands(1), 0, FVector2D(Match->GetSideCommands(0)->GetRoster()->GetAnchor(0)->GetActorLocation()) + FVector2D(200.0, 0.0));
    TSet<int32> Told;
    Match->GetSight()->OnNewEnemy.AddLambda([&Told](int32 Viewer, int32) { Told.Add(Viewer); });
    Match->GetSight()->bRevealAll = false;
    Match->ResetSight();
    TestTrue(TEXT("side 0 told"), Told.Contains(0));
    TestTrue(TEXT("side 1 told"), Told.Contains(1));
    return true;
}

SIDE_VIEW_TEST(FSideViewHitTest, "SideViewMarksAHit")
bool FSideViewHitTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1"));
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    USkirmishRosterComponent* Roster = Match->GetSideCommands(0)->GetRoster();
    FSkirmishSideView View = SkirmishExportSide(*Match, 0);
    // The view and the figures bring the same blow, the view first.
    const int32 Left = --View.Groups[1].Health;
    SkirmishApplySide(*Match, 0, View);
    for (ASkirmishCharacter* Figure : Roster->GetMembers(1)) { Figure->GroupHealth = Left; }
    Match->MirrorFigures();
    TestTrue(TEXT("under fire"), Roster->GetSecondsSinceHurt(1) < 1.0);
    TestTrue(TEXT("the other is not"), Roster->GetSecondsSinceHurt(0) > 1000.0);
    return true;
}

SIDE_VIEW_TEST(FSideViewTargetTest, "SideViewHidesAnUnseenTarget")
bool FSideViewTargetTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1"));
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    UGroupCommandComponent* Mine = Match->GetSideCommands(0);
    ASkirmishCharacter* Foe = Match->GetSideCommands(1)->GetRoster()->GetAnchor(0);
    FGroupOrder Attack;
    Attack.Kind = EGroupOrder::AttackTarget;
    Attack.Target = Foe;
    if (!TestTrue(TEXT("issued"), Mine->Issue(1, Attack))) { return false; }
    const FSkirmishSideView While = SkirmishExportSide(*Match, 0);
    TestTrue(TEXT("carried while seen"), While.Groups[1].Target == Foe);
    SkirmishApplySide(*Match, 0, While);
    TestTrue(TEXT("and applied"), Mine->GetOrder(1).Target == Foe);
    Foe->SetSeen(false);
    TestNull(TEXT("withheld once lost"), SkirmishExportSide(*Match, 0).Groups[1].Target.Get());
    return true;
}

#endif
