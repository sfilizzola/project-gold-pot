#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "GameFramework/GameStateBase.h"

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

#endif
