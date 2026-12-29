#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Match/SkirmishMarch.h"
#include "Match/SkirmishOpponentComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "Sandbox/SandboxUnitTest.h"
#include "GameFramework/GameStateBase.h"

#if WITH_DEV_AUTOMATION_TESTS

#define OPPONENT_TEST(Class, Name) ORDER_TEST(Class, "Match." Name)

OPPONENT_TEST(FOrderOfMarchTest, "OrderOfMarch")
bool FOrderOfMarchTest::RunTest(const FString&)
{
    const TArray<FArmyUnitType> Groups = { TestUnit(TEXT("Commander")), TestUnit(TEXT("Brute")), TestUnit(TEXT("Warriors")),
        TestUnit(TEXT("Guards")), TestUnit(TEXT("Archers")) };
    TArray<bool> Alive = { true, true, true, true, true };
    FSkirmishMarch March = SkirmishOrderOfMarch(Groups, Alive);
    TestEqual(TEXT("Guards lead"), March.Lead, 3);
    TestEqual(TEXT("Commander"), March.Commander, 0);
    TestTrue(TEXT("leader, commander, melee, shooters"), March.Ordered() == TArray<int32>({ 3, 0, 1, 2, 4 }));
    Alive[3] = false;
    March = SkirmishOrderOfMarch(Groups, Alive);
    TestEqual(TEXT("then Warriors"), March.Lead, 2);
    TestFalse(TEXT("the dead are nowhere"), March.Ordered().Contains(3));
    Alive[2] = false;
    TestEqual(TEXT("then the Brute"), SkirmishOrderOfMarch(Groups, Alive).Lead, 1);
    Alive[1] = false;
    March = SkirmishOrderOfMarch(Groups, Alive);
    TestEqual(TEXT("with no melee the Commander leads"), March.Lead, 0);
    TestTrue(TEXT("and is named once"), March.Commander == INDEX_NONE && March.Ordered() == TArray<int32>({ 0, 4 }));
    Alive[0] = false;
    March = SkirmishOrderOfMarch(Groups, Alive);
    TestTrue(TEXT("shooters left alone still have a leader"), March.Lead == 4 && March.Ordered() == TArray<int32>({ 4 }));
    return true;
}

OPPONENT_TEST(FOpponentArrangesTest, "OpponentArrangesItsLeaderInFront")
bool FOpponentArrangesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    Match->SetOpponent(1);
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(5);
    SpawnCodes(Skirmish, TEXT("C1,L1,M2,S1"));
    const UGroupCommandComponent* Theirs = Match->GetSideCommands(1);
    const int32 Lead = 4;   // the Guards: bought last, so packed last unless ordered
    if (!TestEqual(TEXT("groups"), Theirs->GetRoster()->GetGroupCount(), 5)) { return false; }
    const double LeadX = Theirs->GetRoster()->GetAnchor(Lead)->GetActorLocation().X;
    for (int32 Group = 0; Group < 5; ++Group)
    {
        TestTrue(FString::Printf(TEXT("group %d is not ahead of the leader"), Group), Theirs->GetRoster()->GetAnchor(Group)->GetActorLocation().X >= LeadX - 1.0);
    }
    return true;
}

// The computer plays side 1 on a named map; the lane is straight on for seeds 1, 4, 7.
static bool StartOpponent(FSkirmishTestWorld& Skirmish, const TCHAR* Codes, int32 Seed = 4)
{
    if (!Skirmish.IsReady()) { return false; }
    Skirmish.Controller->GetMatch()->SetOpponent(1);
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(Seed);
    SpawnCodes(Skirmish, Codes);
    return AGeneratedMap::Find(Skirmish.World) != nullptr;
}

static void SightOn(FSkirmishTestWorld& Skirmish)
{
    Skirmish.Controller->GetMatch()->GetSight()->bRevealAll = false;
    Skirmish.Controller->GetMatch()->ResetSight();
}

static FVector2D GoalOf(const FSkirmishTestWorld& Skirmish)
{
    return FVector2D(Skirmish.World->GetGameState()->FindComponentByClass<USkirmishOpponentComponent>()->GetGoal());
}

static FVector2D AnchorAt(const UGroupCommandComponent* Side, int32 Group)
{
    return FVector2D(Side->GetRoster()->GetAnchor(Group)->GetActorLocation());
}

// Groups of "C1,L1,M2,S1", in roster order.
namespace { constexpr int32 TheCommander = 0, TheBrute = 1, TheArchers = 2, TheGuards = 4; }

OPPONENT_TEST(FOpponentMarchesTest, "OpponentMarches")
bool FOpponentMarchesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,L1,M2,S1")))) { return false; }
    SightOn(Skirmish);
    const UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    const double From = AnchorAt(Theirs, TheGuards).X;
    Skirmish.Tick(200, 0.05f);
    TestTrue(TEXT("the leader attack-moves"), Theirs->GetOrder(TheGuards).Kind == EGroupOrder::AttackMove);
    TestTrue(TEXT("the Commander follows it"), Theirs->GetOrder(TheCommander).Kind == EGroupOrder::Follow && Theirs->GetOrder(TheCommander).Leader == TheGuards);
    TestTrue(TEXT("a shooting Group follows the Commander"), Theirs->GetOrder(TheArchers).Kind == EGroupOrder::Follow && Theirs->GetOrder(TheArchers).Leader == TheCommander);
    TestTrue(TEXT("25 m nearer"), From - AnchorAt(Theirs, TheGuards).X >= 2500.0);
    return true;
}

OPPONENT_TEST(FOpponentFinishedMarchTest, "OpponentGoesOnFromAFinishedAttackMove")
bool FOpponentFinishedMarchTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,S1")))) { return false; }
    SightOn(Skirmish);
    constexpr int32 Guards = 1;
    UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    Skirmish.Tick(12, 0.05f);
    const FVector2D First = GoalOf(Skirmish);
    // Its attack-move ends short of the goal, as one that got as near as it could does.
    FGroupOrder There;
    There.Kind = EGroupOrder::Attack;
    There.Goal = Theirs->GetRoster()->GetAnchor(Guards)->GetActorLocation();
    TestTrue(TEXT("ends in Attack"), Theirs->Issue(Guards, There));
    Skirmish.Tick(12, 0.05f);
    TestTrue(TEXT("on to the next route point"), FVector2D::Distance(GoalOf(Skirmish), First) > 500.0);
    return true;
}

OPPONENT_TEST(FOpponentRouteTest, "OpponentTakesTheRouteOfItsSeed")
bool FOpponentRouteTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    double Y[3] = {};
    for (int32 Seed = 0; Seed < 3; ++Seed)
    {
        if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,S1"), Seed))) { return false; }
        SightOn(Skirmish);
        Skirmish.Tick(1);
        Y[Seed] = GoalOf(Skirmish).Y;
    }
    TestTrue(TEXT("left"), Y[0] < -3000.0);
    TestTrue(TEXT("middle"), FMath::Abs(Y[1]) < 3000.0);
    TestTrue(TEXT("right"), Y[2] > 3000.0);
    return true;
}

OPPONENT_TEST(FOpponentCommitsTest, "OpponentCommits")
bool FOpponentCommitsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,L1,M2,S1")))) { return false; }
    Skirmish.bFight = false;   // trouble is what the test says it is
    UGroupCommandComponent* Mine = Skirmish.Controller->GetMatch()->GetSideCommands(0);
    UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    const FVector2D Spot = AnchorAt(Theirs, TheBrute) - FVector2D(600.0, 0.0);
    MoveGroupTo(Mine, TheGuards, Spot);
    MoveGroupTo(Theirs, TheCommander, Spot + FVector2D(6000.0, 0.0));
    Theirs->GetRoster()->DamageGroup(TheBrute, 1);
    Skirmish.Tick(12, 0.05f);
    for (int32 Group = TheBrute; Group < 5; ++Group)
    {
        const FGroupOrder& Order = Theirs->GetOrder(Group);
        TestTrue(FString::Printf(TEXT("group %d goes there"), Group), Order.Kind != EGroupOrder::Follow && FVector2D::Distance(FVector2D(Order.Goal), Spot) <= 500.0);
    }
    TestTrue(TEXT("the far Commander follows the leader"), Theirs->GetOrder(TheCommander).Kind == EGroupOrder::Follow && Theirs->GetOrder(TheCommander).Leader == TheGuards);
    MoveGroupTo(Theirs, TheCommander, Spot + FVector2D(2000.0, 0.0));
    Theirs->GetRoster()->DamageGroup(TheBrute, 1);
    Skirmish.Tick(12, 0.05f);
    TestTrue(TEXT("the near Commander attacks"), Theirs->GetOrder(TheCommander).Kind == EGroupOrder::AttackMove);
    return true;
}

OPPONENT_TEST(FOpponentFirstFightTest, "OpponentStaysOnTheFirstFight")
bool FOpponentFirstFightTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,L1,M2,S1")))) { return false; }
    Skirmish.bFight = false;
    UGroupCommandComponent* Mine = Skirmish.Controller->GetMatch()->GetSideCommands(0);
    UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    const FVector2D First = AnchorAt(Theirs, TheBrute) - FVector2D(600.0, 0.0);
    const FVector2D Second = First + FVector2D(0.0, 6000.0);
    const FVector2D Home = AnchorAt(Mine, TheGuards);
    MoveGroupTo(Mine, TheGuards, First);
    MoveGroupTo(Mine, TheBrute, Second);
    MoveGroupTo(Theirs, TheGuards, Second + FVector2D(600.0, 0.0));
    for (int32 Step = 0; Step < 4; ++Step)
    {
        Theirs->GetRoster()->DamageGroup(TheBrute, 1);
        if (Step > 0) { Theirs->GetRoster()->DamageGroup(TheGuards, 1); }
        Skirmish.Tick(20, 0.05f);
        TestTrue(TEXT("stays on the first"), FVector2D::Distance(GoalOf(Skirmish), First) <= 500.0);
    }
    // The first fight ends: the enemy there is gone.
    MoveGroupTo(Mine, TheGuards, Home);
    for (int32 Step = 0; Step < 4; ++Step)
    {
        Theirs->GetRoster()->DamageGroup(TheGuards, 1);
        Skirmish.Tick(20, 0.05f);
    }
    // The enemy it goes for may have walked a little.
    TestTrue(TEXT("then turns to the second"), FVector2D::Distance(GoalOf(Skirmish), Second) <= 2000.0);
    return true;
}

OPPONENT_TEST(FOpponentLeaderTest, "OpponentReplacesItsLeader")
bool FOpponentLeaderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,L1,M2,S1")))) { return false; }
    Skirmish.bFight = false;
    SightOn(Skirmish);
    UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    Skirmish.Tick(40, 0.05f);
    Theirs->GetRoster()->DamageGroup(TheGuards, 100000);
    Skirmish.Tick(20, 0.05f);
    TestTrue(TEXT("the next melee Group leads"), Theirs->GetOrder(TheBrute).Kind == EGroupOrder::AttackMove);
    for (int32 Group = 0; Group < 4; ++Group)
    {
        const FGroupOrder& Order = Theirs->GetOrder(Group);
        TestTrue(TEXT("no ring"), Order.Kind != EGroupOrder::Follow || Theirs->CanFollow(Group, Order.Leader));
    }
    Theirs->GetRoster()->DamageGroup(TheBrute, 100000);
    Skirmish.Tick(20, 0.05f);
    TestTrue(TEXT("then the Commander"), Theirs->GetOrder(TheCommander).Kind == EGroupOrder::AttackMove);
    return true;
}

OPPONENT_TEST(FOpponentShootersTest, "OpponentOfShootersAdvances")
bool FOpponentShootersTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,M2")))) { return false; }
    SightOn(Skirmish);
    const UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    const double From = AnchorAt(Theirs, TheCommander).X;
    Skirmish.Tick(200, 0.05f);
    TestTrue(TEXT("25 m nearer"), From - AnchorAt(Theirs, TheCommander).X >= 2500.0);
    return true;
}

OPPONENT_TEST(FOpponentLostYouTest, "OpponentGoesWhereItLostYou")
bool FOpponentLostYouTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    constexpr int32 Guards = 1;
    FVector2D Home = FVector2D::ZeroVector, Spot = FVector2D::ZeroVector;
    bool bShown = false;
    // A map on which 25 m ahead of the leader is in view.
    for (int32 Seed = 1; Seed < 100 && !bShown; Seed += 3)
    {
        if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,S1"), Seed))) { return false; }
        SightOn(Skirmish);
        UGroupCommandComponent* Player = Skirmish.Controller->GetMatch()->GetSideCommands(0);
        Home = AnchorAt(Player, Guards);
        Spot = AnchorAt(Skirmish.Controller->GetMatch()->GetSideCommands(1), Guards) - FVector2D(2500.0, 0.0);
        MoveGroupTo(Player, Guards, Spot);
        Skirmish.Controller->GetMatch()->GetSight()->Refresh(0.f);
        bShown = Player->GetRoster()->GetAnchor(Guards)->IsSeen();
    }
    if (!TestTrue(TEXT("it sees the Group"), bShown)) { return false; }
    UGroupCommandComponent* Mine = Skirmish.Controller->GetMatch()->GetSideCommands(0);
    const UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    Skirmish.Tick(12, 0.05f);
    const FVector2D Seen = GoalOf(Skirmish);
    TestTrue(TEXT("it goes for it"), FVector2D::Distance(Seen, Spot) <= 800.0);
    MoveGroupTo(Mine, Guards, Home);
    Skirmish.Controller->GetMatch()->GetSight()->Refresh(0.f);
    bool bArrived = false;
    for (int32 Second = 0; Second < 30 && !bArrived; ++Second)
    {
        Skirmish.Tick(20, 0.05f);
        bArrived = FVector2D::Distance(AnchorAt(Theirs, Guards), Seen) <= 400.0;
        if (!bArrived) { TestTrue(TEXT("still going to where it lost it"), FVector2D::Distance(GoalOf(Skirmish), Seen) <= 300.0); }
    }
    TestTrue(TEXT("it gets there"), bArrived);
    Skirmish.Tick(100, 0.05f);
    TestTrue(TEXT("then goes on"), FVector2D::Distance(GoalOf(Skirmish), Seen) > 500.0);
    return true;
}

OPPONENT_TEST(FOpponentSearchPointsTest, "OpponentSearchCoversTheMap")
bool FOpponentSearchPointsTest::RunTest(const FString&)
{
    const TArray<FVector2D> Points = USkirmishOpponentComponent::SearchPoints(20000.f);
    double Worst = 0.0;
    for (double X = -10000.0; X <= 10000.0; X += 100.0)
    {
        for (double Y = -10000.0; Y <= 10000.0; Y += 100.0)
        {
            double Nearest = TNumericLimits<double>::Max();
            for (const FVector2D& Point : Points) { Nearest = FMath::Min(Nearest, FVector2D::Distance(Point, FVector2D(X, Y))); }
            Worst = FMath::Max(Worst, Nearest);
        }
    }
    TestTrue(TEXT("within 29 m of a search point"), Worst <= 2900.0);
    return true;
}

OPPONENT_TEST(FOpponentCornerTest, "OpponentFindsACornerHider")
bool FOpponentCornerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    Match->SetOpponent(1);
    USkirmishFieldComponent* Ground = USkirmishFieldComponent::Find(Skirmish.World);
    Ground->SetNextSeed(4);
    Ground->SpawnTeams(*Match, TeamFrom(TEXT("C1")), TeamFrom(TEXT("C1,S2")));
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestTrue(TEXT("map"), Map != nullptr)) { return false; }
    UGroupCommandComponent* Mine = Match->GetSideCommands(0);
    const UGroupCommandComponent* Theirs = Match->GetSideCommands(1);
    MoveGroupTo(Mine, 0, Map->GetPathfinder(0).NearestOpen(FVector2D(-9500.0, 9500.0), 100.f));
    FGroupOrder Stay;
    Stay.Goal = Mine->GetRoster()->GetAnchor(0)->GetActorLocation();
    Mine->Issue(0, Stay);
    Mine->SetHoldFire(0, true);
    SightOn(Skirmish);
    bool bFound = false;
    for (int32 Second = 0; Second < 420 && !bFound; ++Second)
    {
        Skirmish.Tick(20, 0.05f);
        for (int32 Group = 0; Group < Theirs->GetRoster()->GetGroupCount(); ++Group)
        {
            for (const ASkirmishCharacter* Member : Theirs->GetRoster()->GetMembers(Group)) { bFound |= Member->GetAttack()->GetAttackedAt() > 0.0; }
        }
    }
    TestTrue(TEXT("it struck the hider"), bFound);
    return true;
}

OPPONENT_TEST(FOpponentUnreachableTest, "OpponentPassesWhatItCannotReach")
bool FOpponentUnreachableTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishMatchComponent* Match = Skirmish.IsReady() ? Skirmish.Controller->GetMatch() : nullptr;
    if (!TestTrue(TEXT("world"), Match != nullptr)) { return false; }
    constexpr int32 Guards = 1;
    UGroupCommandComponent* Mine = Match->GetSideCommands(0);
    FVector2D Home = FVector2D::ZeroVector;
    bool bShown = false;
    // A map with water the opponent's leader can see into.
    for (int32 Seed = 1; Seed < 200 && !bShown; ++Seed)
    {
        if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,S1"), Seed))) { return false; }
        SightOn(Skirmish);
        const FMapPlan& Plan = AGeneratedMap::Find(Skirmish.World)->GetPlan();
        const FVector2D Lead = AnchorAt(Match->GetSideCommands(1), Guards);
        Home = AnchorAt(Mine, Guards);
        for (int32 X = 0; X < Plan.FlagSide() && !bShown; ++X)
        {
            for (int32 Y = 0; Y < Plan.FlagSide() && !bShown; ++Y)
            {
                const FVector2D Cell = Plan.CellCentre(X, Y);
                const double Away = FVector2D::Distance(Cell, Lead);
                if (!(Plan.FlagsAt(Cell) & Cell_Water) || Away < 800.0 || Away > 2500.0) { continue; }
                MoveGroupTo(Mine, Guards, Cell);
                Match->GetSight()->Refresh(0.f);
                bShown = Mine->GetRoster()->GetAnchor(Guards)->IsSeen();
                if (!bShown) { MoveGroupTo(Mine, Guards, Home); }
            }
        }
    }
    if (!TestTrue(TEXT("water in view"), bShown)) { return false; }
    Skirmish.bFight = false;   // sight stays as it is until refreshed
    Skirmish.Tick(12, 0.05f);
    MoveGroupTo(Mine, Guards, Home);
    Match->GetSight()->Refresh(0.f);
    const FVector2D Lost = GoalOf(Skirmish);
    bool bMovedOn = false;
    for (int32 Second = 0; Second < 30 && !bMovedOn; ++Second)
    {
        Skirmish.Tick(20, 0.05f);
        bMovedOn = FVector2D::Distance(GoalOf(Skirmish), Lost) > 500.0;
    }
    TestTrue(TEXT("it moves on"), bMovedOn);
    return true;
}

// A match started through the builder, up to the arranging step.
static bool StartMenuMatch(FSkirmishTestWorld& Skirmish, int32 Seed = 4)
{
    if (!Skirmish.IsReady()) { return false; }
    USkirmishFieldComponent* Field = USkirmishFieldComponent::Find(Skirmish.World);
    Field->SetGeneratedMapEnabled(true);
    Field->SetOpponentEnabled(true);
    return OpenArranging(Skirmish, TEXT("C1,S1,M1"), Seed);
}

static int32 LeadOf(const UGroupCommandComponent* Side)
{
    TArray<FArmyUnitType> Units;
    TArray<bool> Alive;
    for (int32 Group = 0; Group < Side->GetRoster()->GetGroupCount(); ++Group)
    {
        Units.Add(*Side->GetRoster()->GetUnit(Group));
        Alive.Add(Side->GetRoster()->GetAnchor(Group) != nullptr);
    }
    return SkirmishOrderOfMarch(Units, Alive).Lead;
}

OPPONENT_TEST(FOpponentMenuTest, "MenuMatchHasAnOpponent")
bool FOpponentMenuTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("arranging"), StartMenuMatch(Skirmish))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishMatchComponent* Match = C->GetMatch();
    TestTrue(TEXT("the other side is the computer's"), Match->GetOpponentSide() == TOptional<int32>(1));
    const UGroupCommandComponent* Theirs = Match->GetSideCommands(1);
    const FVector2D Before = AnchorAt(Theirs, LeadOf(Theirs));
    // As the game does each frame, arranging or not.
    for (int32 Frame = 0; Frame < 40; ++Frame)
    {
        Match->Advance(0.05f);
        Skirmish.Tick(1, 0.05f);
    }
    TestTrue(TEXT("still while arranging"), FVector2D::Distance(AnchorAt(Theirs, LeadOf(Theirs)), Before) < 100.0);
    C->GetArrange()->BeginMatch();
    Skirmish.Tick(40, 0.05f);
    TestTrue(TEXT("then its leader attack-moves"), Theirs->GetOrder(LeadOf(Theirs)).Kind == EGroupOrder::AttackMove);
    return true;
}

OPPONENT_TEST(FOpponentForgottenTest, "OpponentIsForgotten")
bool FOpponentForgottenTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("arranging"), StartMenuMatch(Skirmish))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishMatchComponent* Match = C->GetMatch();
    UGroupCommandComponent* Theirs = Match->GetSideCommands(1);
    C->GetArrange()->BeginMatch();
    SightOn(Skirmish);
    Skirmish.Tick(12, 0.05f);
    TestTrue(TEXT("first the middle"), FMath::Abs(GoalOf(Skirmish).X) < 2000.0);
    MoveGroupTo(Theirs, LeadOf(Theirs), GoalOf(Skirmish));
    Skirmish.Tick(12, 0.05f);
    TestTrue(TEXT("then the other end"), GoalOf(Skirmish).X < -6000.0);
    C->GetFlow()->GiveUp();
    C->GetFlow()->Rematch();
    C->GetArrange()->BeginMatch();
    SightOn(Skirmish);
    Skirmish.Tick(12, 0.05f);
    TestTrue(TEXT("a rematch starts the route over"), FMath::Abs(GoalOf(Skirmish).X) < 2000.0);
    C->GetFlow()->EnterMainMenu();
    TestFalse(TEXT("none in the menu"), Match->GetOpponentSide().IsSet());
    Match->SetOpponent(1);
    C->GetSandbox()->StartSandboxTest(FSandboxTestSetup());
    TestFalse(TEXT("none in the sandbox"), Match->GetOpponentSide().IsSet());
    return true;
}

OPPONENT_TEST(FOpponentOtherSideTest, "OpponentPlaysTheOtherSide")
bool FOpponentOtherSideTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    Match->SetLocalSide(1);
    if (!TestTrue(TEXT("arranging"), StartMenuMatch(Skirmish))) { return false; }
    TestTrue(TEXT("side 0 is the computer's"), Match->GetOpponentSide() == TOptional<int32>(0));
    const UGroupCommandComponent* Theirs = Match->GetSideCommands(0);
    const int32 Lead = LeadOf(Theirs);
    const double From = AnchorAt(Theirs, Lead).X;
    Skirmish.Controller->GetArrange()->BeginMatch();
    SightOn(Skirmish);
    Skirmish.Tick(200, 0.05f);
    TestTrue(TEXT("it comes toward +X"), AnchorAt(Theirs, Lead).X - From >= 1500.0);
    return true;
}

// Both Teams on the field, the player's told to stand where it is, sight as in a match.
static bool StartStandingMatch(FSkirmishTestWorld& Skirmish, int32 Seed)
{
    if (!StartOpponent(Skirmish, TEXT("C1,S2,M1"), Seed)) { return false; }
    DefendAll(Skirmish.Controller);
    SightOn(Skirmish);
    return true;
}

OPPONENT_TEST(FOpponentAttacksTest, "OpponentAttacksAStandingTeam")
bool FOpponentAttacksTest::RunTest(const FString&)
{
    for (int32 Seed = 1; Seed <= 3; ++Seed)
    {
        FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
        if (!TestTrue(TEXT("start"), StartStandingMatch(Skirmish, Seed))) { return false; }
        const UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
        bool bStruck = false;
        for (int32 Second = 0; Second < 120 && !bStruck; ++Second)
        {
            Skirmish.Tick(20, 0.05f);
            for (int32 Group = 0; Group < Theirs->GetRoster()->GetGroupCount(); ++Group)
            {
                for (const ASkirmishCharacter* Member : Theirs->GetRoster()->GetMembers(Group)) { bStruck |= Member->GetAttack()->GetAttackedAt() > 0.0; }
            }
        }
        TestTrue(FString::Printf(TEXT("it attacks on seed %d"), Seed), bStruck);
    }
    return true;
}

OPPONENT_TEST(FOpponentRepeatsTest, "OpponentRepeatsItself")
bool FOpponentRepeatsTest::RunTest(const FString&)
{
    TArray<FVector> At[2];
    TArray<int32> Health[2];
    bool bHurt = false;
    for (int32 Run = 0; Run < 2; ++Run)
    {
        FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
        if (!TestTrue(TEXT("start"), StartStandingMatch(Skirmish, 4))) { return false; }
        Skirmish.Tick(1800, 0.05f);
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const USkirmishRosterComponent* Roster = Skirmish.Controller->GetMatch()->GetSideCommands(Side)->GetRoster();
            for (int32 Group = 0; Group < Roster->GetGroupCount(); ++Group)
            {
                Health[Run].Add(Roster->GetHealth(Group));
                bHurt |= Roster->GetHealth(Group) < Roster->GetMaxHealth(Group);
                for (const ASkirmishCharacter* Member : Roster->GetMembers(Group)) { At[Run].Add(Member->GetActorLocation()); }
            }
        }
    }
    TestTrue(TEXT("blows were struck"), bHurt);
    TestTrue(TEXT("same health"), Health[0] == Health[1]);
    if (!TestEqual(TEXT("same figures"), At[0].Num(), At[1].Num())) { return false; }
    double Worst = 0.0;
    for (int32 i = 0; i < At[0].Num(); ++i) { Worst = FMath::Max(Worst, FVector::Distance(At[0][i], At[1][i])); }
    TestTrue(FString::Printf(TEXT("same places (worst %.2f cm)"), Worst), Worst <= 1.0);
    return true;
}

OPPONENT_TEST(FOpponentRetreatingFightTest, "OpponentStaysWithARetreatingFoe")
bool FOpponentRetreatingFightTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,L1,M2,S1")))) { return false; }
    Skirmish.bFight = false;
    UGroupCommandComponent* Mine = Skirmish.Controller->GetMatch()->GetSideCommands(0);
    UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    const FVector2D First = AnchorAt(Theirs, TheGuards) - FVector2D(600.0, 0.0);
    const FVector2D Second = First + FVector2D(0.0, 6000.0);
    MoveGroupTo(Mine, TheGuards, First);
    MoveGroupTo(Mine, TheBrute, Second);
    MoveGroupTo(Theirs, TheCommander, Second + FVector2D(600.0, 0.0));
    Theirs->GetRoster()->DamageGroup(TheGuards, 1);
    Skirmish.Tick(12, 0.05f);
    // The first foe backs off past 30 m and goes on shooting while a second fight starts.
    const FVector2D Back = First - FVector2D(3500.0, 0.0);
    MoveGroupTo(Mine, TheGuards, Back);
    Theirs->GetRoster()->DamageGroup(TheGuards, 1);
    Theirs->GetRoster()->DamageGroup(TheCommander, 1);
    Skirmish.Tick(12, 0.05f);
    TestTrue(TEXT("still on the first"), FVector2D::Distance(GoalOf(Skirmish), Back) <= 1000.0);
    return true;
}

OPPONENT_TEST(FOpponentFledTest, "OpponentRemembersAFoeThatFled")
bool FOpponentFledTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("start"), StartOpponent(Skirmish, TEXT("C1,L1,M2,S1")))) { return false; }
    Skirmish.bFight = false;   // who is seen is what the test says
    UGroupCommandComponent* Mine = Skirmish.Controller->GetMatch()->GetSideCommands(0);
    UGroupCommandComponent* Theirs = Skirmish.Controller->GetMatch()->GetSideCommands(1);
    const auto HideAll = [Mine]()
    {
        for (int32 Group = 0; Group < Mine->GetRoster()->GetGroupCount(); ++Group)
        {
            for (ASkirmishCharacter* Member : Mine->GetRoster()->GetMembers(Group)) { Member->SetSeen(false); }
        }
    };
    HideAll();
    const FVector2D First = AnchorAt(Theirs, TheBrute) - FVector2D(1500.0, 0.0);
    MoveGroupTo(Mine, TheGuards, First);
    for (ASkirmishCharacter* Member : Mine->GetRoster()->GetMembers(TheGuards)) { Member->SetSeen(true); }
    Theirs->GetRoster()->DamageGroup(TheBrute, 1);
    Skirmish.Tick(12, 0.05f);
    const FVector2D Fled = First + FVector2D(0.0, 2000.0);
    MoveGroupTo(Mine, TheGuards, Fled);
    Skirmish.Tick(12, 0.05f);
    HideAll();
    Skirmish.Tick(70, 0.05f);
    TestTrue(TEXT("goes to where it last saw them"), FVector2D::Distance(GoalOf(Skirmish), Fled) <= 500.0);
    return true;
}

#endif
