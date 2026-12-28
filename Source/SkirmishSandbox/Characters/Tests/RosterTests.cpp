#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Characters/SkirmishRosterComponent.h"

#define ROSTER_TEST(Class, Name) ORDER_TEST(Class, "Characters.Roster." Name)

ROSTER_TEST(FRosterDamageTest, "TakesDamageWithoutOrders")
bool FRosterDamageTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishRosterComponent* Roster = NewObject<USkirmishRosterComponent>(Skirmish.Controller);
    Roster->RegisterComponent();
    TArray<ASkirmishCharacter*> Three;
    for (int32 i = 0; i < 3; ++i)
    {
        ASkirmishCharacter* Who = Skirmish.World->SpawnActor<ASkirmishCharacter>(FVector(0, 300 * i, 98), FRotator::ZeroRotator);
        Who->SetGroupId(7);
        Three.Add(Who);
    }
    Roster->SetCharacters(Three);
    TestEqual(TEXT("one Group"), Roster->GetGroupCount(), 1);
    TestEqual(TEXT("of three"), Roster->GetMembers(0).Num(), 3);
    Roster->DamageGroup(0, Roster->GetMaxHealth(0));
    TestEqual(TEXT("nobody left"), Roster->GetMembers(0).Num(), 0);
    return true;
}

#endif
