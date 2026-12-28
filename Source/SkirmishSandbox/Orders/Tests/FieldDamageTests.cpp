#include "Player/SkirmishSelectionComponent.h"
#include "Characters/SkirmishArmyBodies.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSkirmishFieldDamageTest, "Orders.Field.FiguresFallWithHealth")
bool FSkirmishFieldDamageTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), SpawnSpread(Skirmish, TEXT("C1,S1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    // Guards: 4 figures share the pool.
    const int32 Full = Commands->GetRoster()->GetMaxHealth(1);
    ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(1);
    Commands->GetRoster()->DamageGroup(1, Full / 4 - 1);
    TestEqual(TEXT("just short of a quarter: all stand"), C->GetSelection()->GetGroupMembers(1).Num(), 4);
    Commands->GetRoster()->DamageGroup(1, 1);
    TestEqual(TEXT("a quarter gone: three"), C->GetSelection()->GetGroupMembers(1).Num(), 3);
    TestTrue(TEXT("hurt is noted"), Commands->GetRoster()->GetSecondsSinceHurt(1) < 0.1);
    Commands->GetRoster()->DamageGroup(1, Full / 2);
    TestEqual(TEXT("a quarter left: one"), C->GetSelection()->GetGroupMembers(1).Num(), 1);
    TestTrue(TEXT("and it is the anchor"), C->GetSelection()->GetGroupAnchor(1) == Anchor);

    // The one the player leads goes last.
    C->GetSelection()->SelectGroup(2);
    APawn* Led = C->GetPawn();
    Commands->GetRoster()->DamageGroup(2, Commands->GetRoster()->GetMaxHealth(2) - 1);
    TestEqual(TEXT("one Archer left"), C->GetSelection()->GetGroupMembers(2).Num(), 1);
    TestTrue(TEXT("the one being led"), C->GetPawn() == Led && C->GetSelection()->GetGroupAnchor(2) == Led);
    Commands->GetRoster()->DamageGroup(2, 1);
    TestEqual(TEXT("then the Group is gone"), C->GetSelection()->GetGroupMembers(2).Num(), 0);
    Skirmish.Tick(2);
    TestTrue(TEXT("and control passes on"), C->GetPawn() && C->GetPawn() != Led);
    return true;
}

#endif
