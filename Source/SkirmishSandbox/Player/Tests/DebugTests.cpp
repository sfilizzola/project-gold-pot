#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Player/SkirmishDebug.h"
#include "Player/SkirmishMenu.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDumpStepNamesTest, "SkirmishSandbox.Player.DumpStepNames",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDumpStepNamesTest::RunTest(const FString&)
{
    const TPair<ESkirmishStep, const TCHAR*> Names[] = {
        { ESkirmishStep::MainMenu, TEXT("mainMenu") }, { ESkirmishStep::NewGame, TEXT("newGame") },
        { ESkirmishStep::Builder, TEXT("builder") }, { ESkirmishStep::Arrange, TEXT("arrange") },
        { ESkirmishStep::Match, TEXT("match") }, { ESkirmishStep::Result, TEXT("result") },
        { ESkirmishStep::HostWait, TEXT("hostWait") }, { ESkirmishStep::Join, TEXT("join") },
        { ESkirmishStep::SandboxSetup, TEXT("sandboxSetup") } };
    for (const TPair<ESkirmishStep, const TCHAR*>& Name : Names)
    {
        TestEqual(Name.Value, FString(SkirmishDebug::StepName(Name.Key)), FString(Name.Value));
    }
    return true;
}

#endif
