#include "Player/SkirmishSelectionComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FPostureGaitTest, "SkirmishSandbox.Characters.PostureDecidesTheGait",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FPostureGaitTest::RunTest(const FString&)
{
    const FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Skirmish.Controller->GetSelection()->GetSquad().Num() > 1)) { return false; }
    // Not the one the player leads.
    ASkirmishCharacter* Figure = Skirmish.Controller->GetSelection()->GetSquad()[1];
    Figure->SetPosture(ESkirmishPosture::Guard);
    TestTrue(TEXT("on guard while it stands"), Figure->GetGait() == ESkirmishGait::Guard);
    Figure->SetPosture(ESkirmishPosture::Ready);
    TestTrue(TEXT("ready, it just stands"), Figure->GetGait() == ESkirmishGait::Idle);
    return true;
}

#endif
