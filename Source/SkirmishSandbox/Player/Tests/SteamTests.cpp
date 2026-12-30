#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Engine/GameInstance.h"
#include "Misc/ScopeExit.h"
#include "Player/SkirmishSteam.h"

#define STEAM_TEST(Class, Name) ORDER_TEST(Class, "Player." Name)

STEAM_TEST(FSteamAbsentTest, "SteamIsAbsentInTests")
bool FSteamAbsentTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    Skirmish.GameInstance->Init();
    ON_SCOPE_EXIT { Skirmish.GameInstance->Shutdown(); };
    USkirmishSteam* Steam = USkirmishSteam::Find(*Skirmish.Controller);
    if (!TestNotNull(TEXT("subsystem"), Steam)) { return false; }
    TestFalse(TEXT("absent in tests"), Steam->IsAvailable());
    Steam->Pretend = true;
    TestTrue(TEXT("pretended present"), Steam->IsAvailable());
    Steam->Pretend = false;
    TestFalse(TEXT("pretended absent"), Steam->IsAvailable());
    return true;
}

#endif
