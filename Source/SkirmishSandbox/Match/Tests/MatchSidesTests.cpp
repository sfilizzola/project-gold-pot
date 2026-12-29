#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "GameFramework/GameStateBase.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Player/SkirmishAlertComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "UI/SkirmishHudState.h"

#if WITH_DEV_AUTOMATION_TESTS

#define SIDES_TEST(Class, Name) ORDER_TEST(Class, "Match.Sides." Name)

SIDES_TEST(FSidesOwnerTest, "MatchLivesOnTheGameState")
bool FSidesOwnerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    TestTrue(TEXT("found from the world"), Match && Match == USkirmishMatchComponent::Find(Skirmish.World));
    TestTrue(TEXT("owned by the game state"), Match && Match->GetOwner() == Skirmish.World->GetGameState());
    return true;
}

// The sandbox squad's world, then a real Team each side with this machine on side 1.
static void PlayAsSecond(FSkirmishTestWorld& Skirmish)
{
    Skirmish.Controller->GetMatch()->SetLocalSide(1);
    SpawnCodes(Skirmish, TEXT("C1,S1,M1"));
}

SIDES_TEST(FSidesSecondTest, "PlaysAsTheSecondSide")
bool FSidesSecondTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    ASkirmishController* C = Skirmish.Controller;
    const ASkirmishCharacter* Me = Cast<ASkirmishCharacter>(C->GetPawn());
    if (!TestNotNull(TEXT("possessed"), Me)) { return false; }
    TestEqual(TEXT("my side"), Me->GetSide(), 1);
    TestTrue(TEXT("at the +X end"), Me->GetActorLocation().X > 0.0);
    TestTrue(TEXT("facing the enemy"), FMath::IsNearlyEqual(FMath::Abs(FRotator::NormalizeAxis(C->GetControlRotation().Yaw)), 180.0, 1.0));
    TestTrue(TEXT("mine are side 1"), C->GetMatch()->GetCommands() == C->GetMatch()->GetSideCommands(1));
    TestTrue(TEXT("mine follow"), C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::Follow);
    TestTrue(TEXT("theirs defend"), C->GetMatch()->GetEnemyCommands()->GetOrder(1).Kind == EGroupOrder::Defend);
    return true;
}

SIDES_TEST(FSidesPickTest, "PickIsPerSide")
bool FSidesPickTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    USkirmishBattleComponent* Battle = Skirmish.Controller->GetMatch()->GetBattle();
    Battle->Pick(1, 1, 2);
    TestEqual(TEXT("side 1's pick"), Battle->GetPick(1, 1), 2);
    TestEqual(TEXT("side 0 untouched"), Battle->GetPick(0, 1), static_cast<int32>(INDEX_NONE));
    return true;
}

// Review focus: a target picked by click from side 1 is the one struck.
SIDES_TEST(FSidesClickTest, "ClickedTargetFromSideOneIsStruck")
bool FSidesClickTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    ASkirmishController* C = Skirmish.Controller;
    USkirmishMatchComponent* Match = C->GetMatch();
    MoveGroupTo(Match->GetCommands(), 2, FVector2D(0.0, 0.0));
    // The other Group is nearer, so only a pick sends the blow past it.
    MoveGroupTo(Match->GetEnemyCommands(), 1, FVector2D(-300.0, -200.0));
    MoveGroupTo(Match->GetEnemyCommands(), 2, FVector2D(-600.0, 200.0));
    C->GetSelection()->SelectGroup(2);
    TestTrue(TEXT("picked"), C->GetOrderInput()->PickEnemy(Match->GetEnemyCommands()->GetRoster()->GetAnchor(2)));
    TestEqual(TEXT("picked for side 1"), Match->GetBattle()->GetPick(1, 2), 2);
    Match->GetBattle()->Resolve();
    TestEqual(TEXT("struck"), Match->GetBattle()->GetTarget(1, 2), 2);
    return true;
}

SIDES_TEST(FSidesSightTest, "SeesFromTheLocalSide")
bool FSidesSightTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    for (int32 Group = 0; Group < 3; ++Group)
    {
        MoveGroupTo(Match->GetCommands(), Group, FVector2D(1900.0, -600.0 + 600.0 * Group));
        MoveGroupTo(Match->GetEnemyCommands(), Group, FVector2D(-1900.0, -600.0 + 600.0 * Group));
    }
    // Short sighted, so that the arena is long enough to hide in; the test world puts the rules back.
    GetMutableDefault<UArmyRulesSettings>()->Rules.Sight.SightMetresPerPoint = 5;
    Refit(Skirmish);
    Match->GetSight()->bRevealAll = false;
    Match->ResetSight();
    const ASkirmishCharacter* Mine = Match->GetCommands()->GetRoster()->GetAnchor(0);
    const ASkirmishCharacter* Theirs = Match->GetEnemyCommands()->GetRoster()->GetAnchor(0);
    TestTrue(TEXT("mine drawn though unseen"), Mine->IsDrawn());
    TestFalse(TEXT("theirs not drawn at 38 m"), Theirs->IsDrawn());

    // Back on side 0 the same figures swap.
    Match->SetLocalSide(0);
    Match->ResetSight();
    TestTrue(TEXT("side 0 drawn"), Theirs->IsDrawn());
    TestFalse(TEXT("side 1 not drawn"), Mine->IsDrawn());
    return true;
}

SIDES_TEST(FSidesPathTest, "WalksRoundSeenEnemies")
bool FSidesPathTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    Match->SetLocalSide(1);
    const AGeneratedMap* Map = nullptr;
    FVector2D At = FVector2D::ZeroVector;
    // Start areas are ordinary map: take one with nothing solid around the enemy.
    bool bOpen = false;
    for (int32 Seed = 1; Seed < 200 && !bOpen; ++Seed)
    {
        USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(Seed);
        SpawnCodes(Skirmish, TEXT("C1,M1"));
        Map = AGeneratedMap::Find(Skirmish.World);
        if (!TestTrue(TEXT("map"), Map != nullptr)) { return false; }
        At = FVector2D(Match->GetEnemyCommands()->GetRoster()->GetAnchor(0)->GetActorLocation());
        const FBox2D Around(At - FVector2D(400, 400), At + FVector2D(400, 400));
        bOpen = true;
        const FMapPlan& Plan = Map->GetPlan();
        for (int32 X = 0; X < Plan.FlagSide(); ++X)
        {
            for (int32 Y = 0; Y < Plan.FlagSide(); ++Y)
            {
                if (Around.IsInside(Plan.CellCentre(X, Y)) && (Plan.FlagsAt(Plan.CellCentre(X, Y)) & Cell_Blocked)) { bOpen = false; }
            }
        }
    }
    if (!TestTrue(TEXT("open ground around the enemy"), bOpen)) { return false; }
    Match->GetSight()->bRevealAll = false;
    Match->ResetSight();
    const FVector2D From = At - FVector2D(200, 0), To = At + FVector2D(200, 0);
    TestTrue(TEXT("the way runs straight through a hidden enemy"), Map->GetPathfinder(1).IsWayOpen(From, To, 60.0));
    Match->GetSight()->bRevealAll = true;
    Match->GetSight()->Refresh(0.f);
    TestFalse(TEXT("and goes round a seen one"), Map->GetPathfinder(1).IsWayOpen(From, To, 60.0));
    return true;
}

SIDES_TEST(FSidesResultTest, "GivingUpOnSideOneIsADefeat")
bool FSidesResultTest::RunTest(const FString&)
{
    TestTrue(TEXT("swapped"), SkirmishOutcomeFor(ESkirmishOutcome::FirstWins, 1) == ESkirmishOutcome::SecondWins);
    TestTrue(TEXT("draw stays"), SkirmishOutcomeFor(ESkirmishOutcome::Draw, 1) == ESkirmishOutcome::Draw);
    TestTrue(TEXT("side 0 unchanged"), SkirmishOutcomeFor(ESkirmishOutcome::FirstWins, 0) == ESkirmishOutcome::FirstWins);
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    Skirmish.Controller->GetFlow()->GiveUp();
    TestTrue(TEXT("side 0 won"), Skirmish.Controller->GetMatch()->GetOutcome() == ESkirmishOutcome::FirstWins);
    return true;
}

SIDES_TEST(FSidesAlertTest, "OwnWipeOnSideOneIsALoss")
bool FSidesAlertTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    ASkirmishController* C = Skirmish.Controller;
    const auto Has = [C](ESkirmishAlert Kind)
    {
        return C->GetAlerts()->GetAlerts().ContainsByPredicate([Kind](const FSkirmishAlertEntry& A) { return A.Kind == Kind; });
    };
    C->GetAlerts()->NoteBlow({ 0, 0, 1, 1, {} });
    TestTrue(TEXT("told of a blow from side 0"), Has(ESkirmishAlert::UnderAttack));
    C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 100000);
    TestTrue(TEXT("lost"), Has(ESkirmishAlert::Lost));
    TestFalse(TEXT("not an enemy"), Has(ESkirmishAlert::EnemyDestroyed));
    return true;
}

SIDES_TEST(FSidesHudTest, "HudShowsSideZeroAsTheEnemy")
bool FSidesHudTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    PlayAsSecond(Skirmish);
    Skirmish.Tick(5);
    ASkirmishController* C = Skirmish.Controller;
    const FSkirmishHudState State = BuildHudState(*C);
    TestEqual(TEXT("enemy groups"), State.Enemies.Num(), 3);
    if (!TestTrue(TEXT("seen enemies"), State.SeenEnemies.Num() > 0)) { return false; }
    for (const FVector& At : State.SeenEnemies) { TestTrue(TEXT("at the -X end"), At.X < 0.0); }
    // The pointer over a side-0 figure finds an enemy.
    const ASkirmishCharacter* Foe = C->GetMatch()->GetEnemyCommands()->GetRoster()->GetAnchor(0);
    const FSkirmishAim Aim = C->GetOrderInput()->ResolveAim(Foe->GetActorLocation() + FVector(0, 0, 2000), FVector(0, 0, -1));
    TestTrue(TEXT("aimed at it"), Aim.Kind == ESkirmishAim::Enemy && Aim.Enemy.Get() == Foe);
    return true;
}

SIDES_TEST(FSidesArrangeTest, "ArrangesInItsOwnArea")
bool FSidesArrangeTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->SetLocalSide(1);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("C1,S1,M1")))) { return false; }
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    const auto AllInZone = [&]()
    {
        const FBox2D Zone = Map->GetPlan().StartZones[1];
        for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
        {
            if (!Zone.IsInside(FVector2D(C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation()))) { return false; }
        }
        return true;
    };
    TestTrue(TEXT("placed in zone 1"), AllInZone());
    const AActor* View = C->GetViewTarget();
    TestTrue(TEXT("camera over zone 1"), View->GetActorLocation().X > 0.0);
    TestTrue(TEXT("enemy end up"), FMath::IsNearlyEqual(FMath::Abs(FRotator::NormalizeAxis(View->GetActorRotation().Yaw)), 180.0, 1.0));
    const double Before = View->GetActorLocation().X;
    Skirmish.World->DeltaTimeSeconds = 0.1f;
    C->GetArrange()->PanArrange(FVector2D(1.0, 0.0));
    TestTrue(TEXT("forward is toward the enemy"), View->GetActorLocation().X < Before);
    C->GetArrange()->BeginMatch();
    C->GetFlow()->GiveUp();
    C->GetFlow()->Rematch();
    TestTrue(TEXT("rematch keeps zone 1"), C->GetFlow()->IsArranging() && AllInZone());
    USkirmishFieldComponent::Find(Skirmish.World)->FocusBuilderCamera(C);
    const AActor* Builder = C->GetViewTarget();
    TestTrue(TEXT("builder camera behind side 1"), Builder->GetActorLocation().X > 0.0);
    TestTrue(TEXT("builder camera faces the enemy"), FMath::IsNearlyEqual(FMath::Abs(FRotator::NormalizeAxis(Builder->GetActorRotation().Yaw)), 180.0, 1.0));
    return true;
}

SIDES_TEST(FSidesMinimapTest, "MinimapTurnsForSideOne")
bool FSidesMinimapTest::RunTest(const FString&)
{
    const FVector2D At(1000.0, 500.0);
    TestTrue(TEXT("turned is the opposite point"), WorldToMinimap(At, 4000.f, true).Equals(FVector2D(1.0, 1.0) - WorldToMinimap(At, 4000.f), 1e-6));
    return true;
}

// The viewer's paths hold enemies where they were last redone; nothing about the viewer's own figures redoes them.
SIDES_TEST(FSidesBlocksTest, "OwnFiguresDoNotRedoTheBlocks")
bool FSidesBlocksTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    SpawnCodes(Skirmish, TEXT("C1,M1"));
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestTrue(TEXT("map"), Map != nullptr)) { return false; }
    ASkirmishCharacter* Foe = Match->GetEnemyCommands()->GetRoster()->GetAnchor(0);
    const FVector Start = Foe->GetActorLocation();
    // Gone from there without anyone being told.
    Foe->SetActorLocation(Start + FVector(0.0, 1500.0, 0.0));
    const auto StillHeld = [&]() { return !Map->GetPathfinder(0).IsOpen(FVector2D(Start), 40.0, nullptr, 1.0); };
    if (!TestTrue(TEXT("held where it was"), StillHeld())) { return false; }
    for (ASkirmishCharacter* Mine : Match->GetCommands()->GetRoster()->GetMembers(1)) { Mine->SetSeen(false); }
    Match->GetSight()->Refresh(0.f);
    TestTrue(TEXT("sighting my figures redoes nothing"), StillHeld());
    Match->GetCommands()->GetRoster()->GetAnchor(1)->Destroy();
    TestTrue(TEXT("losing my figure redoes nothing"), StillHeld());
    return true;
}

#endif
