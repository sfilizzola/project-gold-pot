#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UI/SkirmishUnitArt.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishUnitArtTest, "SkirmishSandbox.UI.UnitArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishUnitArtTest::RunTest(const FString&)
{
    TSet<FString> Icons;
    for (int32 i = 0; i < ArmyRoleCount; ++i)
    {
        const EArmyRole Role = static_cast<EArmyRole>(i);
        const FString Icon = RoleIconName(Role);
        Icons.Add(Icon);
        TestNotNull(Icon, LoadObject<UObject>(nullptr, *FString::Printf(TEXT("/Game/UI/Icons/%s.%s"), *Icon, *Icon), nullptr, LOAD_NoWarn));
        TestEqual(TEXT("name matches icon"), Icon, FString(TEXT("T_Role_")) + RoleDisplayName(Role));
    }
    TestEqual(TEXT("six different icons"), Icons.Num(), ArmyRoleCount);
    TestEqual(TEXT("dwarf guards"), UnitPortraitName(ESkirmishArmy::Dwarves, TEXT("Guards")), FString(TEXT("T_Portrait_Unit_Dwarves_Guards")));
    TestEqual(TEXT("orc brute"), UnitPortraitName(ESkirmishArmy::OrcsAndGoblins, TEXT("Brute")), FString(TEXT("T_Portrait_Unit_Orcs_Brute")));
    return true;
}

#endif
