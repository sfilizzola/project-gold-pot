#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Map/GeneratedMap.h"
#include "Match/SkirmishMarch.h"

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

#endif
