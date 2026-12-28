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

#endif
