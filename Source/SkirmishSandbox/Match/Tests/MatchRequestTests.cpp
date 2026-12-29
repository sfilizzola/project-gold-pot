#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishRequests.h"

#define REQUEST_TEST(Class, Name) ORDER_TEST(Class, "Match." Name)

namespace
{
    FSkirmishRequest OrderFor(int32 Group, EGroupOrder Kind, const FVector& Goal = FVector::ZeroVector)
    {
        FSkirmishRequest Request;
        Request.Group = Group;
        Request.Order = static_cast<uint8>(Kind);
        Request.Goal = Goal;
        return Request;
    }

    FSkirmishRequest Of(ESkirmishRequest Kind, int32 Group)
    {
        FSkirmishRequest Request;
        Request.Kind = static_cast<uint8>(Kind);
        Request.Group = Group;
        return Request;
    }

    // Everything a refused request must leave alone.
    FString Snapshot(const UWorld* World, const USkirmishMatchComponent& Match)
    {
        FString Out;
        for (TActorIterator<ASkirmishCharacter> It(World); It; ++It) { Out += It->GetActorLocation().ToString() + It->GetActorRotation().ToString(); }
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const UGroupCommandComponent& Commands = *Match.GetSideCommands(Side);
            for (int32 Group = 0; Group < Commands.GetRoster()->GetGroupCount(); ++Group)
            {
                const FGroupOrder& Order = Commands.GetOrder(Group);
                Out += FString::Printf(TEXT("|%d %s %d %d %d %d"), static_cast<int32>(Order.Kind), *Order.Goal.ToString(), Order.Leader,
                    Order.Target.IsValid(), Commands.IsHoldingFire(Group), Match.GetBattle()->GetPick(Side, Group));
            }
        }
        return Out;
    }
}

REQUEST_TEST(FBadRequestsTest, "BadRequestsAreRefused")
bool FBadRequestsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1,M2"));
    USkirmishMatchComponent& Match = *Skirmish.Controller->GetMatch();
    UGroupCommandComponent* Mine = Match.GetSideCommands(1);
    UGroupCommandComponent* Theirs = Match.GetSideCommands(0);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    ASkirmishCharacter* Friend = Mine->GetRoster()->GetAnchor(2);
    ASkirmishCharacter* Unseen = Theirs->GetRoster()->GetAnchor(1);
    ASkirmishCharacter* Dead = Theirs->GetRoster()->GetAnchor(2);
    Unseen->SetSeen(false);
    Dead->SetSeen(true);
    Dead->Fall();
    FGroupOrder Follow;
    Follow.Kind = EGroupOrder::Follow;
    Follow.Leader = 2;
    TestTrue(TEXT("1 follows 2"), Mine->Issue(1, Follow));
    // Group 3 is wiped out.
    Mine->GetRoster()->DamageGroup(3, Mine->GetRoster()->GetHealth(3));

    const FString Before = Snapshot(Skirmish.World, Match);
    const auto Refused = [&](const TCHAR* What, const FSkirmishRequest& Request, bool bArranging = true)
    {
        TestFalse(What, SkirmishApplyRequest(Match, 1, Request, bArranging));
        TestEqual(FString::Printf(TEXT("%s changes nothing"), What), Snapshot(Skirmish.World, Match), Before);
    };
    const double Nan = std::numeric_limits<double>::quiet_NaN();
    const double Inf = std::numeric_limits<double>::infinity();

    for (const int32 Side : { -1, 2 })
    {
        TestFalse(TEXT("no such side"), SkirmishApplyRequest(Match, Side, OrderFor(1, EGroupOrder::Move), true));
        TestEqual(TEXT("no such side changes nothing"), Snapshot(Skirmish.World, Match), Before);
    }
    Refused(TEXT("wiped Group"), OrderFor(3, EGroupOrder::Move));
    Refused(TEXT("Group past the end"), OrderFor(99, EGroupOrder::Move));
    Refused(TEXT("negative Group"), OrderFor(INDEX_NONE, EGroupOrder::Move));
    FSkirmishRequest Request = OrderFor(1, EGroupOrder::Move);
    Request.Kind = 200;
    Refused(TEXT("unknown kind"), Request);
    Request = OrderFor(1, EGroupOrder::Move);
    Request.Order = 6;
    Refused(TEXT("unknown order"), Request);

    Request = OrderFor(1, EGroupOrder::AttackTarget);
    Refused(TEXT("no target"), Request);
    Request.Target = Friend;
    Refused(TEXT("friendly target"), Request);
    Request.Target = Dead;
    Refused(TEXT("dead target"), Request);
    Request.Target = Unseen;
    Refused(TEXT("unseen target"), Request);

    Request = OrderFor(2, EGroupOrder::Follow);
    Request.Leader = 1;
    Refused(TEXT("a ring"), Request);
    Request.Leader = 2;
    Refused(TEXT("itself"), Request);
    Request.Leader = 99;
    Refused(TEXT("no such leader"), Request);

    Refused(TEXT("goal not a number"), OrderFor(1, EGroupOrder::Move, FVector(Nan, 0.0, 0.0)));
    Refused(TEXT("goal infinite"), OrderFor(1, EGroupOrder::Move, FVector(0.0, Inf, 0.0)));
    Request = OrderFor(1, EGroupOrder::Move);
    Request.bHasYaw = true;
    Request.Yaw = std::numeric_limits<float>::quiet_NaN();
    Refused(TEXT("yaw not a number"), Request);

    Refused(TEXT("hold fire on a wiped Group"), Of(ESkirmishRequest::HoldFire, 3));
    Request = Of(ESkirmishRequest::Pick, 1);
    Request.EnemyGroup = 99;
    Refused(TEXT("pick past the end"), Request);
    Request.EnemyGroup = -7;
    Refused(TEXT("pick negative"), Request);
    Request.EnemyGroup = 1;
    for (ASkirmishCharacter* Figure : Theirs->GetRoster()->GetMembers(1)) { Figure->SetSeen(false); }
    Refused(TEXT("pick unseen"), Request);

    Request = Of(ESkirmishRequest::Place, 1);
    Request.Goal = FVector(0.0, 0.0, 0.0);
    Refused(TEXT("outside the start area"), Request);
    Request.Goal = Mine->GetRoster()->GetAnchor(2)->GetActorLocation();
    Refused(TEXT("onto another Group"), Request);
    Request.Goal = FVector(Nan, Nan, 0.0);
    Refused(TEXT("place not a number"), Request);
    Request.Goal = Mine->GetRoster()->GetAnchor(1)->GetActorLocation();
    Refused(TEXT("not arranging"), Request, false);
    Request.bHasYaw = true;
    Request.Yaw = std::numeric_limits<float>::infinity();
    Refused(TEXT("place yaw infinite"), Request);

    // The legal ones.
    for (ASkirmishCharacter* Figure : Theirs->GetRoster()->GetMembers(1)) { Figure->SetSeen(true); }
    Request = Of(ESkirmishRequest::Pick, 1);
    Request.EnemyGroup = 1;
    TestTrue(TEXT("pick"), SkirmishApplyRequest(Match, 1, Request, false));
    TestEqual(TEXT("picked"), Match.GetBattle()->GetPick(1, 1), 1);
    Request.EnemyGroup = INDEX_NONE;
    TestTrue(TEXT("pick cleared"), SkirmishApplyRequest(Match, 1, Request, false));
    TestEqual(TEXT("cleared"), Match.GetBattle()->GetPick(1, 1), static_cast<int32>(INDEX_NONE));

    Request = Of(ESkirmishRequest::HoldFire, 1);
    Request.bOn = true;
    TestTrue(TEXT("hold fire"), SkirmishApplyRequest(Match, 1, Request, false));
    TestTrue(TEXT("holding"), Mine->IsHoldingFire(1));
    TestFalse(TEXT("the other side's is not"), Theirs->IsHoldingFire(1));

    Request = OrderFor(1, EGroupOrder::AttackTarget);
    Request.Target = Unseen;
    TestTrue(TEXT("a seen enemy"), SkirmishApplyRequest(Match, 1, Request, false));
    TestTrue(TEXT("targeted"), Mine->GetOrder(1).Target == Unseen);

    const double Edge = Map->GetPlan().SizeCm * 0.5;
    Request = OrderFor(1, EGroupOrder::Move, FVector(1.e9, -1.e9, 1.e9));
    Request.bHasYaw = true;
    Request.Yaw = 1.e30f;
    TestTrue(TEXT("move"), SkirmishApplyRequest(Match, 1, Request, false));
    TestEqual(TEXT("moving"), Mine->GetOrder(1).Kind, EGroupOrder::Move);
    TestEqual(TEXT("clamped x"), Mine->GetOrder(1).Goal.X, Edge, 0.1);
    TestEqual(TEXT("clamped y"), Mine->GetOrder(1).Goal.Y, -Edge, 0.1);
    TestEqual(TEXT("on the ground"), Mine->GetOrder(1).Goal.Z, Map->GroundPoint(FVector2D(Edge, -Edge)).Z, 0.1);
    TestTrue(TEXT("a sane yaw"), FMath::Abs(Mine->GetOrder(1).Yaw.Get(999.f)) <= 180.f);

    // A Group led by hand takes no orders; its fire is still its player's to hold.
    Mine->SetControlled(1);
    const FString Led = Snapshot(Skirmish.World, Match);
    TestFalse(TEXT("order to the controlled Group"), SkirmishApplyRequest(Match, 1, OrderFor(1, EGroupOrder::Move), false));
    TestEqual(TEXT("changes nothing"), Snapshot(Skirmish.World, Match), Led);
    Request = Of(ESkirmishRequest::HoldFire, 1);
    TestTrue(TEXT("its hold fire"), SkirmishApplyRequest(Match, 1, Request, false));
    TestFalse(TEXT("off"), Mine->IsHoldingFire(1));

    // A new place and facing, found by trying as a player would.
    const ASkirmishCharacter* Anchor = Mine->GetRoster()->GetAnchor(2);
    const FVector Was = Anchor->GetActorLocation();
    Request = Of(ESkirmishRequest::Place, 2);
    Request.bHasYaw = true;
    Request.Yaw = 90.f;
    bool bPlaced = false;
    for (double X = -600.0; X <= 600.0 && !bPlaced; X += 150.0)
    {
        for (double Y = -900.0; Y <= 900.0 && !bPlaced; Y += 150.0)
        {
            if (FMath::Abs(Y) < 150.0) { continue; }
            Request.Goal = Was + FVector(X, Y, 0.0);
            bPlaced = SkirmishApplyRequest(Match, 1, Request, true);
        }
    }
    if (!TestTrue(TEXT("placed"), bPlaced)) { return false; }
    TestTrue(TEXT("stands there"), FVector::Dist2D(Anchor->GetActorLocation(), Request.Goal) < 1.0);
    TestEqual(TEXT("faces so"), Anchor->GetActorRotation().Yaw, 90.0, 0.1);
    return true;
}

REQUEST_TEST(FRequestNoMapTest, "RequestGoalNeedsAMap")
bool FRequestNoMapTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1"));
    USkirmishMatchComponent& Match = *Skirmish.Controller->GetMatch();
    const FString Before = Snapshot(Skirmish.World, Match);
    // With no map there is no edge to clamp a goal to.
    for (const EGroupOrder Kind : { EGroupOrder::Defend, EGroupOrder::Move, EGroupOrder::AttackMove, EGroupOrder::Scout })
    {
        TestFalse(TEXT("a goal"), SkirmishApplyRequest(Match, 0, OrderFor(1, Kind, FVector(100.0, 0.0, 0.0)), false));
    }
    TestEqual(TEXT("changes nothing"), Snapshot(Skirmish.World, Match), Before);
    FSkirmishRequest Follow = OrderFor(1, EGroupOrder::Follow);
    Follow.Leader = 0;
    TestTrue(TEXT("an order with no goal"), SkirmishApplyRequest(Match, 0, Follow, false));
    return true;
}

REQUEST_TEST(FGuestOrderTest, "GuestOrderIsSentNotCarriedOut")
bool FGuestOrderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,S1"));
    USkirmishMatchComponent& Match = *Skirmish.Controller->GetMatch();
    UGroupCommandComponent* Mine = Match.GetSideCommands(0);
    // Stand still, so that any move order afterwards is the request's.
    FGroupOrder Stop;
    Stop.Goal = Mine->GetRoster()->GetAnchor(1)->GetActorLocation();
    Mine->Issue(1, Stop);
    TArray<FSkirmishRequest> Sent;
    const auto Record = [&Sent](const FSkirmishRequest& Request) { Sent.Add(Request); };
    Mine->Send = Record;
    Match.GetBattle()->Send = Record;

    FGroupOrder Move;
    Move.Kind = EGroupOrder::AttackMove;
    Move.Goal = Stop.Goal + FVector(800.0, 0.0, 0.0);
    Move.Yaw = 45.f;
    TestTrue(TEXT("issued"), Mine->Issue(1, Move));
    if (!TestEqual(TEXT("sent once"), Sent.Num(), 1)) { return false; }
    TestTrue(TEXT("as an order"), Sent[0].Kind == static_cast<uint8>(ESkirmishRequest::Order) && Sent[0].Group == 1
        && Sent[0].Order == static_cast<uint8>(EGroupOrder::AttackMove) && Sent[0].Goal == Move.Goal && Sent[0].bHasYaw && Sent[0].Yaw == 45.f);
    TestEqual(TEXT("shown"), Mine->GetOrder(1).Kind, EGroupOrder::AttackMove);
    for (const ASkirmishCharacter* Figure : Mine->GetRoster()->GetMembers(1)) { TestFalse(TEXT("nobody sets off"), Figure->GetMover()->HasMoveOrder()); }

    Mine->SetHoldFire(1, true);
    Match.GetBattle()->Pick(0, 1, 0);
    TestTrue(TEXT("held here"), Mine->IsHoldingFire(1));
    TestEqual(TEXT("picked here"), Match.GetBattle()->GetPick(0, 1), 0);
    if (!TestEqual(TEXT("both sent"), Sent.Num(), 3)) { return false; }
    TestTrue(TEXT("hold fire"), Sent[1].Kind == static_cast<uint8>(ESkirmishRequest::HoldFire) && Sent[1].Group == 1 && Sent[1].bOn);
    TestTrue(TEXT("pick"), Sent[2].Kind == static_cast<uint8>(ESkirmishRequest::Pick) && Sent[2].Group == 1 && Sent[2].EnemyGroup == 0);

    // Taking the host's view sends nothing back.
    Mine->Mirror({ FGroupOrder(), FGroupOrder() }, 0);
    Match.GetBattle()->Mirror(0, 1, INDEX_NONE, FSkirmishBattleRecord());
    TestEqual(TEXT("mirroring is silent"), Sent.Num(), 3);

    // Nor is a new army's default "follow the Commander" the player's order.
    TArray<ASkirmishCharacter*> Army = Mine->GetRoster()->GetMembers(0);
    Army.Append(Mine->GetRoster()->GetMembers(1));
    Mine->SetCharacters(Army);
    TestEqual(TEXT("following"), Mine->GetOrder(1).Kind, EGroupOrder::Follow);
    TestEqual(TEXT("a new army is silent"), Sent.Num(), 3);
    Mine->Issue(1, Move);
    TestEqual(TEXT("the player's next order is sent"), Sent.Num(), 4);
    return true;
}

#endif
