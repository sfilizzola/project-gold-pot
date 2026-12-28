#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Player/SandboxDebug.h"
#include "Player/SandboxMenu.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDumpStepNamesTest, "SkirmishSandbox.Player.DumpStepNames",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FDumpStepNamesTest::RunTest(const FString&)
{
    const TPair<ESandboxStep, const TCHAR*> Names[] = {
        { ESandboxStep::MainMenu, TEXT("mainMenu") }, { ESandboxStep::NewGame, TEXT("newGame") },
        { ESandboxStep::Builder, TEXT("builder") }, { ESandboxStep::Arrange, TEXT("arrange") },
        { ESandboxStep::Match, TEXT("match") }, { ESandboxStep::Result, TEXT("result") },
        { ESandboxStep::SandboxSetup, TEXT("sandboxSetup") } };
    for (const TPair<ESandboxStep, const TCHAR*>& Name : Names)
    {
        TestEqual(Name.Value, FString(SandboxDebug::StepName(Name.Key)), FString(Name.Value));
    }
    return true;
}

#endif
