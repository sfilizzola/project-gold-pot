#include "Characters/SandboxArmyBodies.h"
#include "TestSupport/SandboxOrderTestHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSandboxFieldDamageTest, "Orders.Field.FiguresFallWithHealth")
bool FSandboxFieldDamageTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("ready"), SpawnSpread(Sandbox, TEXT("C1,S1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    UGroupCommandComponent* Commands = C->GetCommands();
    // Guards: 4 figures share the pool.
    const int32 Full = Commands->GetMaxHealth(1);
    ASandboxDummy* Anchor = C->GetGroupAnchor(1);
    Commands->DamageGroup(1, Full / 4 - 1);
    TestEqual(TEXT("just short of a quarter: all stand"), C->GetGroupMembers(1).Num(), 4);
    Commands->DamageGroup(1, 1);
    TestEqual(TEXT("a quarter gone: three"), C->GetGroupMembers(1).Num(), 3);
    TestTrue(TEXT("hurt is noted"), Commands->GetSecondsSinceHurt(1) < 0.1);
    Commands->DamageGroup(1, Full / 2);
    TestEqual(TEXT("a quarter left: one"), C->GetGroupMembers(1).Num(), 1);
    TestTrue(TEXT("and it is the anchor"), C->GetGroupAnchor(1) == Anchor);

    // The one the player leads goes last.
    C->SelectGroup(2);
    APawn* Led = C->GetPawn();
    Commands->DamageGroup(2, Commands->GetMaxHealth(2) - 1);
    TestEqual(TEXT("one Archer left"), C->GetGroupMembers(2).Num(), 1);
    TestTrue(TEXT("the one being led"), C->GetPawn() == Led && C->GetGroupAnchor(2) == Led);
    Commands->DamageGroup(2, 1);
    TestEqual(TEXT("then the Group is gone"), C->GetGroupMembers(2).Num(), 0);
    Sandbox.Tick(2);
    TestTrue(TEXT("and control passes on"), C->GetPawn() && C->GetPawn() != Led);
    return true;
}

#endif
