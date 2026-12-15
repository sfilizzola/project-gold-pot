#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SkirmishRules.h"
#include "SkirmishTeam.h"

// Team rules are pure data, so these tests need no world.

namespace
{
    constexpr ESkirmishSize S = ESkirmishSize::Small;
    constexpr ESkirmishSize M = ESkirmishSize::Medium;
    constexpr ESkirmishSize L = ESkirmishSize::Large;

    // Adds as many as fit, up to Count. Returns how many were added.
    int32 AddMany(FSkirmishTeam& Team, const FSkirmishRules& Rules, ESkirmishSize Size, int32 Count)
    {
        int32 Added = 0;
        for (int32 i = 0; i < Count; ++i)
        {
            if (Team.TryAdd(Rules, Size)) { ++Added; }
        }
        return Added;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishCostsTest, "SkirmishSandbox.Team.CostsAndDerivedMaximums",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishCostsTest::RunTest(const FString& Parameters)
{
    const FSkirmishRules Rules;
    TestEqual(TEXT("budget"), Rules.PointBudget, 1200);
    TestEqual(TEXT("small cost"), Rules.GetCost(S), 50);
    TestEqual(TEXT("medium cost"), Rules.GetCost(M), 100);
    TestEqual(TEXT("large cost"), Rules.GetCost(L), 200);
    TestEqual(TEXT("small max"), Rules.GetMaxPerTeam(S), 24);
    TestEqual(TEXT("medium max"), Rules.GetMaxPerTeam(M), 12);
    TestEqual(TEXT("large max"), Rules.GetMaxPerTeam(L), 6);

    // Brief stats, spot-checked per size.
    TestEqual(TEXT("small hp"), Rules.Small.HitPoints, 12);
    TestEqual(TEXT("medium defense"), Rules.Medium.Defense, 12);
    TestEqual(TEXT("large melee"), Rules.Large.MeleeAttack, 12);
    TestEqual(TEXT("large ranged"), Rules.Large.RangedAttack, 8);
    TestEqual(TEXT("small speed in cm/s"), Rules.Small.SpeedCmPerSecond, 600.f);
    TestEqual(TEXT("medium speed in m/s"), Rules.Medium.GetSpeedMetersPerSecond(), 4.5f);
    TestEqual(TEXT("large speed in m/s"), Rules.Large.GetSpeedMetersPerSecond(), 3.0f);

    // Maximums follow the budget and the costs; they are not stored.
    FSkirmishRules Tuned;
    Tuned.PointBudget = 1000;
    Tuned.Medium.Cost = 150;
    TestEqual(TEXT("small max at 1000"), Tuned.GetMaxPerTeam(S), 20);
    TestEqual(TEXT("medium max rounds down"), Tuned.GetMaxPerTeam(M), 6);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishFullTeamsTest, "SkirmishSandbox.Team.SingleSizeTeamsFillTheBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishFullTeamsTest::RunTest(const FString& Parameters)
{
    const FSkirmishRules Rules;
    for (const ESkirmishSize Size : { S, M, L })
    {
        FSkirmishTeam Team;
        const int32 Max = Rules.GetMaxPerTeam(Size);
        TestEqual(FString::Printf(TEXT("%s: all up to the maximum are accepted"), LexToString(Size)), AddMany(Team, Rules, Size, Max), Max);
        TestEqual(FString::Printf(TEXT("%s: budget fully spent"), LexToString(Size)), Team.SpentPoints(Rules), 1200);
        TestFalse(FString::Printf(TEXT("%s: one more is rejected"), LexToString(Size)), Team.TryAdd(Rules, Size));
        TestEqual(FString::Printf(TEXT("%s: rejected add changed nothing"), LexToString(Size)), Team.Num(), Max);
        TestTrue(FString::Printf(TEXT("%s: team is valid"), LexToString(Size)), Team.Validate(Rules));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishMixedTeamsTest, "SkirmishSandbox.Team.MixedTeams",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishMixedTeamsTest::RunTest(const FString& Parameters)
{
    const FSkirmishRules Rules;

    // 4 S + 4 M + 3 L = 200 + 400 + 600 = 1200.
    {
        FSkirmishTeam Team;
        AddMany(Team, Rules, S, 4);
        AddMany(Team, Rules, M, 4);
        AddMany(Team, Rules, L, 3);
        TestEqual(TEXT("4S+4M+3L spent"), Team.SpentPoints(Rules), 1200);
        TestEqual(TEXT("4S+4M+3L remaining"), Team.RemainingPoints(Rules), 0);
        TestEqual(TEXT("4S+4M+3L size"), Team.Num(), 11);
        TestTrue(TEXT("4S+4M+3L valid"), Team.Validate(Rules));
    }

    // 12 S + 4 M + 1 L = 600 + 400 + 200 = 1200.
    {
        FSkirmishTeam Team;
        AddMany(Team, Rules, S, 12);
        AddMany(Team, Rules, M, 4);
        AddMany(Team, Rules, L, 1);
        TestEqual(TEXT("12S+4M+1L spent"), Team.SpentPoints(Rules), 1200);
        TestEqual(TEXT("12S+4M+1L small count"), Team.CountOf(S), 12);
        TestTrue(TEXT("12S+4M+1L valid"), Team.Validate(Rules));
    }

    // Unused points are allowed.
    {
        FSkirmishTeam Team;
        AddMany(Team, Rules, M, 2);
        TestEqual(TEXT("2M spent"), Team.SpentPoints(Rules), 200);
        TestEqual(TEXT("2M remaining"), Team.RemainingPoints(Rules), 1000);
        TestTrue(TEXT("a mostly empty team is valid"), Team.Validate(Rules));
        TestTrue(TEXT("an empty team is valid"), FSkirmishTeam().Validate(Rules));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishBudgetLimitTest, "SkirmishSandbox.Team.RejectsAdditionsOverBudget",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishBudgetLimitTest::RunTest(const FString& Parameters)
{
    const FSkirmishRules Rules;

    // 5 L = 1000 leaves 200: one more L or M fits, then nothing larger than the rest.
    FSkirmishTeam Team;
    AddMany(Team, Rules, L, 5);
    TestEqual(TEXT("remaining after 5L"), Team.RemainingPoints(Rules), 200);
    TestTrue(TEXT("a medium fits"), Team.CanAdd(Rules, M));
    TestTrue(TEXT("a medium is added"), Team.TryAdd(Rules, M));
    TestEqual(TEXT("remaining after the medium"), Team.RemainingPoints(Rules), 100);
    TestFalse(TEXT("a large no longer fits"), Team.CanAdd(Rules, L));
    TestFalse(TEXT("a large is rejected"), Team.TryAdd(Rules, L));
    TestEqual(TEXT("rejection left the team alone"), Team.Num(), 6);
    TestEqual(TEXT("rejection left the points alone"), Team.SpentPoints(Rules), 1100);
    TestTrue(TEXT("a medium still fits"), Team.TryAdd(Rules, M));
    TestFalse(TEXT("a small does not fit at 0 remaining"), Team.TryAdd(Rules, S));

    // A mixed team can never beat the budget, whatever the order of adds.
    FSkirmishTeam Greedy;
    for (int32 i = 0; i < 100; ++i)
    {
        Greedy.TryAdd(Rules, (i % 2) ? M : L);
        Greedy.TryAdd(Rules, S);
    }
    TestTrue(TEXT("greedy team stays within budget"), Greedy.SpentPoints(Rules) <= Rules.PointBudget);
    TestTrue(TEXT("greedy team is valid"), Greedy.Validate(Rules));

    // A smaller configured budget is respected.
    FSkirmishRules Small;
    Small.PointBudget = 250;
    FSkirmishTeam Tiny;
    TestTrue(TEXT("L fits 250"), Tiny.TryAdd(Small, L));
    TestFalse(TEXT("second L does not"), Tiny.TryAdd(Small, L));
    TestTrue(TEXT("S fits the last 50"), Tiny.TryAdd(Small, S));
    TestFalse(TEXT("nothing fits at 0"), Tiny.TryAdd(Small, S));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishRemoveTest, "SkirmishSandbox.Team.RemovingFreesPoints",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishRemoveTest::RunTest(const FString& Parameters)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    AddMany(Team, Rules, L, 6);
    TestFalse(TEXT("full team rejects an add"), Team.TryAdd(Rules, L));

    TestTrue(TEXT("remove a large"), Team.Remove(L));
    TestEqual(TEXT("5 large left"), Team.CountOf(L), 5);
    TestEqual(TEXT("200 points freed"), Team.RemainingPoints(Rules), 200);
    TestTrue(TEXT("two smalls now fit"), Team.TryAdd(Rules, S) && Team.TryAdd(Rules, S));
    TestEqual(TEXT("two smalls added"), Team.CountOf(S), 2);

    TestFalse(TEXT("cannot remove a medium that is not there"), Team.Remove(M));
    TestEqual(TEXT("failed remove changed nothing"), Team.Num(), 7);

    while (Team.Remove(L)) {}
    while (Team.Remove(S)) {}
    TestEqual(TEXT("emptied"), Team.Num(), 0);
    TestEqual(TEXT("all points back"), Team.RemainingPoints(Rules), 1200);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishValidateTest, "SkirmishSandbox.Team.ValidationReportsProblems",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishValidateTest::RunTest(const FString& Parameters)
{
    const FSkirmishRules Rules;

    // A team made under looser rules fails when the budget is tightened.
    FSkirmishRules Loose;
    Loose.PointBudget = 2000;
    FSkirmishTeam Team;
    AddMany(Team, Loose, L, 10);
    TestTrue(TEXT("valid under the loose rules"), Team.Validate(Loose));

    TArray<FString> Problems;
    TestFalse(TEXT("invalid under the normal budget"), Team.Validate(Rules, &Problems));
    TestTrue(TEXT("the problems are listed"), Problems.Num() > 0);
    TestEqual(TEXT("remaining goes negative"), Team.RemainingPoints(Rules), -800);
    TestFalse(TEXT("an over-budget team accepts nothing"), Team.CanAdd(Rules, S));

    // Passing no output array still answers.
    TestFalse(TEXT("validate without an output array"), Team.Validate(Rules));

    // A zero cost would divide by zero and give away free characters; it is rejected, not trusted.
    FSkirmishRules Broken;
    Broken.Small.Cost = 0;
    FSkirmishTeam Empty;
    TestEqual(TEXT("max for a zero cost is 0"), Broken.GetMaxPerTeam(S), 0);
    TestFalse(TEXT("a zero-cost character cannot be added"), Empty.TryAdd(Broken, S));
    TestFalse(TEXT("zero costs fail validation"), Empty.Validate(Broken));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishParseTest, "SkirmishSandbox.Team.ParsesAndPrintsTeamText",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishParseTest::RunTest(const FString& Parameters)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    TestTrue(TEXT("parses S4,M4,L3"), FSkirmishTeam::Parse(TEXT("S4,M4,L3"), Rules, Team));
    TestEqual(TEXT("small"), Team.CountOf(S), 4);
    TestEqual(TEXT("medium"), Team.CountOf(M), 4);
    TestEqual(TEXT("large"), Team.CountOf(L), 3);
    TestEqual(TEXT("round trip"), Team.ToString(), FString(TEXT("S4,M4,L3")));

    TestTrue(TEXT("lowercase, spaces and any order"), FSkirmishTeam::Parse(TEXT(" l1 , s2"), Rules, Team));
    TestEqual(TEXT("reordered text prints in size order"), Team.ToString(), FString(TEXT("S2,L1")));

    for (const TCHAR* Bad : { TEXT("X3"), TEXT("S"), TEXT("S-1"), TEXT("S1.5"), TEXT("L7"), TEXT("L6,S1") })
    {
        FSkirmishTeam Out;
        Out.Members.Add(S);
        TestFalse(FString::Printf(TEXT("rejects '%s'"), Bad), FSkirmishTeam::Parse(Bad, Rules, Out));
        TestEqual(FString::Printf(TEXT("'%s' leaves an empty team"), Bad), Out.Num(), 0);
    }
    TestTrue(TEXT("empty text is an empty team"), FSkirmishTeam::Parse(TEXT(""), Rules, Team) && Team.Num() == 0);
    return true;
}

#endif
