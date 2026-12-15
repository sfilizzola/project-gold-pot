#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SkirmishRules.h"
#include "SkirmishTeam.h"

// Team rules are pure data, so these tests need no world.

namespace
{
    constexpr ESkirmishSelectionType SG = ESkirmishSelectionType::SmallGroup;
    constexpr ESkirmishSelectionType MG = ESkirmishSelectionType::MediumGroup;
    constexpr ESkirmishSelectionType LU = ESkirmishSelectionType::LargeUnit;
    constexpr ESkirmishSelectionType CMD = ESkirmishSelectionType::Commander;

    // A Commander plus Count selections of Type, all added through TryAdd. Returns false if any was rejected.
    bool BuildTeam(FSkirmishTeam& Team, const FSkirmishRules& Rules, ESkirmishSelectionType Type, int32 Count)
    {
        bool bAll = Team.TryAdd(Rules, CMD);
        for (int32 i = 0; i < Count; ++i) { bAll &= Team.TryAdd(Rules, Type); }
        return bAll;
    }
}

#define SKIRMISH_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Team." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

SKIRMISH_TEST(FSkirmishDefaultsTest, "DefaultRulesMatchTheBrief")
bool FSkirmishDefaultsTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    TestTrue(TEXT("default rules are valid"), Rules.Validate());
    TestEqual(TEXT("budget"), Rules.PointBudget, 1200);
    TestEqual(TEXT("slots"), Rules.MaxCommandSlots, 8);
    for (const ESkirmishSelectionType Type : { SG, MG, LU, CMD })
    {
        TestEqual(FString::Printf(TEXT("%s cost"), LexToString(Type)), Rules.GetDefinition(Type).Cost, 150);
        TestEqual(FString::Printf(TEXT("%s slots"), LexToString(Type)), Rules.GetDefinition(Type).CommandSlots, 1);
    }
    TestEqual(TEXT("small group size"), Rules.SmallGroup.CharacterCount, 4);
    TestEqual(TEXT("medium group size"), Rules.MediumGroup.CharacterCount, 3);
    TestEqual(TEXT("large unit size"), Rules.LargeUnit.CharacterCount, 1);
    TestEqual(TEXT("commander size"), Rules.Commander.CharacterCount, 1);

    TestTrue(TEXT("small is Small"), Rules.SmallGroup.Stats.Size == ESkirmishSize::Small);
    TestEqual(TEXT("small hp"), Rules.SmallGroup.Stats.HitPoints, 12);
    TestEqual(TEXT("medium hp"), Rules.MediumGroup.Stats.HitPoints, 18);
    TestEqual(TEXT("large hp"), Rules.LargeUnit.Stats.HitPoints, 54);
    TestEqual(TEXT("small speed in cm/s"), Rules.SmallGroup.Stats.SpeedCmPerSecond, 600.f);
    TestEqual(TEXT("medium speed in m/s"), Rules.MediumGroup.Stats.GetSpeedMetersPerSecond(), 4.5f);
    TestEqual(TEXT("large defense"), Rules.LargeUnit.Stats.Defense, 18);
    // Combined stats from the brief: 4 Small = 48 HP, 3 Medium = 54 HP, ranged 8 / 9 / 8.
    TestEqual(TEXT("4 small total hp"), Rules.SmallGroup.Stats.HitPoints * Rules.SmallGroup.CharacterCount, 48);
    TestEqual(TEXT("3 medium total hp"), Rules.MediumGroup.Stats.HitPoints * Rules.MediumGroup.CharacterCount, 54);
    TestEqual(TEXT("3 medium combined ranged"), Rules.MediumGroup.Stats.RangedAttack * Rules.MediumGroup.CharacterCount, 9);
    TestEqual(TEXT("4 small combined melee"), Rules.SmallGroup.Stats.MeleeAttack * Rules.SmallGroup.CharacterCount, 12);

    // Commander placeholder: Large numbers, Medium size, 4.5 m/s.
    TestTrue(TEXT("commander is Medium"), Rules.Commander.Stats.Size == ESkirmishSize::Medium);
    TestEqual(TEXT("commander hp is the Large Unit's"), Rules.Commander.Stats.HitPoints, Rules.LargeUnit.Stats.HitPoints);
    TestEqual(TEXT("commander melee is the Large Unit's"), Rules.Commander.Stats.MeleeAttack, Rules.LargeUnit.Stats.MeleeAttack);
    TestEqual(TEXT("commander speed"), Rules.Commander.Stats.SpeedCmPerSecond, 450.f);
    return true;
}

SKIRMISH_TEST(FSkirmishSwarmTest, "ValidTeamCommanderAndSevenSmallGroups")
bool FSkirmishSwarmTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    TestTrue(TEXT("all additions accepted"), BuildTeam(Team, Rules, SG, 7));
    TestEqual(TEXT("characters"), Team.TotalCharacters(Rules), 29);
    TestEqual(TEXT("points"), Team.SpentPoints(Rules), 1200);
    TestEqual(TEXT("remaining"), Team.RemainingPoints(Rules), 0);
    TestEqual(TEXT("slots used"), Team.OccupiedSlots(Rules), 8);
    TestEqual(TEXT("slots free"), Team.AvailableSlots(Rules), 0);
    TestTrue(TEXT("one commander"), Team.HasExactlyOneCommander());
    TestTrue(TEXT("valid"), Team.Validate(Rules));
    TestTrue(TEXT("competitive ready"), Team.IsReadyForCompetitivePlay(Rules));
    return true;
}

SKIRMISH_TEST(FSkirmishBalancedTest, "ValidTeamCommanderAndSevenMediumGroups")
bool FSkirmishBalancedTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    TestTrue(TEXT("all additions accepted"), BuildTeam(Team, Rules, MG, 7));
    TestEqual(TEXT("characters"), Team.TotalCharacters(Rules), 22);
    TestEqual(TEXT("points"), Team.SpentPoints(Rules), 1200);
    TestTrue(TEXT("competitive ready"), Team.IsReadyForCompetitivePlay(Rules));
    return true;
}

SKIRMISH_TEST(FSkirmishHeavyTest, "ValidTeamCommanderAndSevenLargeUnits")
bool FSkirmishHeavyTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    TestTrue(TEXT("all additions accepted"), BuildTeam(Team, Rules, LU, 7));
    TestEqual(TEXT("characters"), Team.TotalCharacters(Rules), 8);
    TestEqual(TEXT("points"), Team.SpentPoints(Rules), 1200);
    TestTrue(TEXT("competitive ready"), Team.IsReadyForCompetitivePlay(Rules));
    return true;
}

SKIRMISH_TEST(FSkirmishMixedTest, "ValidMixedTeams")
bool FSkirmishMixedTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    struct FCase { const TCHAR* Text; int32 Characters; };
    // The Mixed, Mobile and Defensive examples from the brief.
    const FCase Cases[] = { { TEXT("C1,S3,M2,L2"), 21 }, { TEXT("C1,S5,M1,L1"), 25 }, { TEXT("C1,S1,M2,L4"), 15 } };
    for (const FCase& Case : Cases)
    {
        FSkirmishTeam Team;
        if (!TestTrue(FString::Printf(TEXT("%s parses"), Case.Text), FSkirmishTeam::Parse(Case.Text, Rules, Team))) { continue; }
        TestEqual(FString::Printf(TEXT("%s characters"), Case.Text), Team.TotalCharacters(Rules), Case.Characters);
        TestEqual(FString::Printf(TEXT("%s points"), Case.Text), Team.SpentPoints(Rules), 1200);
        TestTrue(FString::Printf(TEXT("%s ready"), Case.Text), Team.IsReadyForCompetitivePlay(Rules));
        TestEqual(FString::Printf(TEXT("%s round trips"), Case.Text), Team.ToString(), FString(Case.Text));
        TestEqual(TEXT("roster size matches the character count"), Team.BuildRoster(Rules).Num(), Case.Characters);
    }
    return true;
}

SKIRMISH_TEST(FSkirmishSecondCommanderTest, "RejectsASecondCommander")
bool FSkirmishSecondCommanderTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    TestTrue(TEXT("first commander"), Team.TryAdd(Rules, CMD));
    ESkirmishAddResult Result = ESkirmishAddResult::Ok;
    TestFalse(TEXT("second commander is rejected"), Team.TryAdd(Rules, CMD, &Result));
    TestTrue(TEXT("for the right reason"), Result == ESkirmishAddResult::SecondCommander);
    TestFalse(TEXT("CanAdd agrees"), Team.CanAdd(Rules, CMD));
    TestEqual(TEXT("team unchanged"), Team.Num(), 1);
    // A Commander is not an ordinary Medium: a Medium Group does not count as one.
    TestTrue(TEXT("a medium group is fine"), Team.TryAdd(Rules, MG));
    TestEqual(TEXT("still one commander"), Team.CommanderCount(), 1);

    // A hand-built team with two Commanders fails validation.
    FSkirmishTeam Bad;
    Bad.Selections = { CMD, CMD };
    TestFalse(TEXT("two commanders fail validation"), Bad.Validate(Rules));
    return true;
}

SKIRMISH_TEST(FSkirmishNinthSelectionTest, "RejectsANinthSelection")
bool FSkirmishNinthSelectionTest::RunTest(const FString&)
{
    // Default rules: the budget also stops a ninth selection, so check the slot limit alone with a big budget.
    FSkirmishRules Rules;
    Rules.PointBudget = 5000;
    FSkirmishTeam Team;
    TestTrue(TEXT("eight selections fit"), BuildTeam(Team, Rules, SG, 7));
    TestEqual(TEXT("no free slots"), Team.AvailableSlots(Rules), 0);
    ESkirmishAddResult Result = ESkirmishAddResult::Ok;
    TestFalse(TEXT("a ninth is rejected"), Team.TryAdd(Rules, LU, &Result));
    TestTrue(TEXT("because no slot is free"), Result == ESkirmishAddResult::NoFreeSlot);
    TestEqual(TEXT("still eight"), Team.Num(), 8);

    // Under default rules a ninth is rejected too (by slots first).
    const FSkirmishRules Defaults;
    FSkirmishTeam Full;
    BuildTeam(Full, Defaults, LU, 7);
    TestFalse(TEXT("default rules reject a ninth"), Full.TryAdd(Defaults, SG));
    return true;
}

SKIRMISH_TEST(FSkirmishBudgetTest, "RejectsAdditionsOverBudget")
bool FSkirmishBudgetTest::RunTest(const FString&)
{
    // Slots to spare, little budget: 1000 points is 6 selections of 150, with 100 left over.
    FSkirmishRules Rules;
    Rules.PointBudget = 1000;
    FSkirmishTeam Team;
    TestTrue(TEXT("six fit"), BuildTeam(Team, Rules, MG, 5));
    TestEqual(TEXT("remaining"), Team.RemainingPoints(Rules), 100);
    ESkirmishAddResult Result = ESkirmishAddResult::Ok;
    TestFalse(TEXT("a seventh is over budget"), Team.TryAdd(Rules, MG, &Result));
    TestTrue(TEXT("reason is the budget"), Result == ESkirmishAddResult::OverBudget);
    TestEqual(TEXT("team unchanged"), Team.Num(), 6);
    TestEqual(TEXT("points unchanged"), Team.SpentPoints(Rules), 900);

    // A costlier selection type can also overshoot while a cheaper one still fits.
    Rules.LargeUnit.Cost = 200;
    Rules.PointBudget = 1250;
    FSkirmishTeam Other;
    Other.TryAdd(Rules, CMD);
    Other.TryAdd(Rules, SG);
    Other.TryAdd(Rules, SG);
    Other.TryAdd(Rules, SG);
    Other.TryAdd(Rules, SG);   // 750
    Other.TryAdd(Rules, LU);   // 950
    TestFalse(TEXT("another large unit would cost 1150 plus"), Other.TryAdd(Rules, LU) && Other.TryAdd(Rules, LU) && Other.TryAdd(Rules, LU));
    TestTrue(TEXT("never above the budget"), Other.SpentPoints(Rules) <= Rules.PointBudget);
    return true;
}

SKIRMISH_TEST(FSkirmishInvalidSelectionTest, "RejectsInvalidSelectionTypes")
bool FSkirmishInvalidSelectionTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    const ESkirmishSelectionType Bogus = static_cast<ESkirmishSelectionType>(9);
    ESkirmishAddResult Result = ESkirmishAddResult::Ok;
    TestFalse(TEXT("an out-of-range type is rejected"), Team.TryAdd(Rules, Bogus, &Result));
    TestTrue(TEXT("as invalid"), Result == ESkirmishAddResult::InvalidSelection);
    TestEqual(TEXT("nothing added"), Team.Num(), 0);

    // A selection with a broken definition is also unusable.
    FSkirmishRules Broken;
    Broken.SmallGroup.Cost = 0;
    TestFalse(TEXT("zero cost group is rejected"), Team.TryAdd(Broken, SG, &Result));
    TestTrue(TEXT("as invalid"), Result == ESkirmishAddResult::InvalidSelection);

    // Bad data inside a team is reported rather than crashing.
    FSkirmishTeam Corrupt;
    Corrupt.Selections = { CMD, Bogus };
    TestFalse(TEXT("validation reports it"), Corrupt.Validate(Rules));
    TestFalse(TEXT("and it is not competitive ready"), Corrupt.IsReadyForCompetitivePlay(Rules));
    return true;
}

SKIRMISH_TEST(FSkirmishRemoveTest, "RemovingASelectionRecalculates")
bool FSkirmishRemoveTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    BuildTeam(Team, Rules, SG, 7);   // 29 characters, 1200 points
    TestTrue(TEXT("remove a small group"), Team.Remove(SG));
    TestEqual(TEXT("characters"), Team.TotalCharacters(Rules), 25);
    TestEqual(TEXT("points"), Team.SpentPoints(Rules), 1050);
    TestEqual(TEXT("remaining"), Team.RemainingPoints(Rules), 150);
    TestEqual(TEXT("slots"), Team.OccupiedSlots(Rules), 7);
    TestEqual(TEXT("free slots"), Team.AvailableSlots(Rules), 1);
    TestFalse(TEXT("no longer competitive ready"), Team.IsReadyForCompetitivePlay(Rules));
    TestTrue(TEXT("but still valid while editing"), Team.Validate(Rules));
    TestTrue(TEXT("the freed slot takes a large unit"), Team.TryAdd(Rules, LU));
    TestEqual(TEXT("characters after swap"), Team.TotalCharacters(Rules), 26);
    TestTrue(TEXT("remove the commander"), Team.Remove(CMD));
    TestFalse(TEXT("cannot remove what is not there"), Team.Remove(CMD));
    TestFalse(TEXT("no commander now"), Team.HasExactlyOneCommander());
    return true;
}

SKIRMISH_TEST(FSkirmishIncompleteTest, "IncompleteTeamIsNotCompetitiveReady")
bool FSkirmishIncompleteTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    TestTrue(TEXT("an empty team is valid for editing"), Team.Validate(Rules));
    TestFalse(TEXT("an empty team is not ready"), Team.IsReadyForCompetitivePlay(Rules));
    BuildTeam(Team, Rules, MG, 3);   // Commander + 3 groups
    TArray<FString> Problems;
    TestTrue(TEXT("a partial team is valid for editing"), Team.Validate(Rules));
    TestFalse(TEXT("a partial team is not ready"), Team.IsReadyForCompetitivePlay(Rules, &Problems));
    TestTrue(TEXT("with reasons (slots and points)"), Problems.Num() >= 2);
    TestTrue(TEXT("it has a commander"), Team.HasExactlyOneCommander());
    return true;
}

SKIRMISH_TEST(FSkirmishNoCommanderTest, "TeamWithoutCommanderIsNotCompetitiveReady")
bool FSkirmishNoCommanderTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    for (int32 i = 0; i < 8; ++i) { TestTrue(TEXT("add group"), Team.TryAdd(Rules, LU)); }
    TestEqual(TEXT("all slots used"), Team.OccupiedSlots(Rules), 8);
    TestEqual(TEXT("all points spent"), Team.SpentPoints(Rules), 1200);
    TestFalse(TEXT("no commander"), Team.HasExactlyOneCommander());
    TArray<FString> Problems;
    TestFalse(TEXT("not ready without a commander"), Team.IsReadyForCompetitivePlay(Rules, &Problems));
    TestEqual(TEXT("the only problem is the commander"), Problems.Num(), 1);
    return true;
}

SKIRMISH_TEST(FSkirmishRulesFollowConfigTest, "ReadinessFollowsConfiguredRules")
bool FSkirmishRulesFollowConfigTest::RunTest(const FString&)
{
    // Readiness is derived from the rules, not hard-coded to 8 slots and 1200 points.
    FSkirmishRules Rules;
    Rules.MaxCommandSlots = 4;
    Rules.PointBudget = 600;
    FSkirmishTeam Team;
    BuildTeam(Team, Rules, LU, 3);
    TestTrue(TEXT("4 slots and 600 points is ready under those rules"), Team.IsReadyForCompetitivePlay(Rules));
    TestFalse(TEXT("but not under the defaults"), Team.IsReadyForCompetitivePlay(FSkirmishRules()));
    return true;
}

SKIRMISH_TEST(FSkirmishConfigValidationTest, "InvalidConfigurationIsReported")
bool FSkirmishConfigValidationTest::RunTest(const FString&)
{
    auto Invalid = [this](const TCHAR* What, TFunctionRef<void(FSkirmishRules&)> Break)
    {
        FSkirmishRules Rules;
        Break(Rules);
        TArray<FString> Problems;
        TestFalse(FString::Printf(TEXT("%s is invalid"), What), Rules.Validate(&Problems));
        TestTrue(FString::Printf(TEXT("%s is explained"), What), Problems.Num() > 0);
    };
    Invalid(TEXT("zero budget"), [](FSkirmishRules& R) { R.PointBudget = 0; });
    Invalid(TEXT("zero slots"), [](FSkirmishRules& R) { R.MaxCommandSlots = 0; });
    Invalid(TEXT("negative cost"), [](FSkirmishRules& R) { R.LargeUnit.Cost = -5; });
    Invalid(TEXT("empty group"), [](FSkirmishRules& R) { R.SmallGroup.CharacterCount = 0; });
    Invalid(TEXT("two-character Commander"), [](FSkirmishRules& R) { R.Commander.CharacterCount = 2; });
    Invalid(TEXT("Large Commander"), [](FSkirmishRules& R) { R.Commander.Stats.Size = ESkirmishSize::Large; });
    Invalid(TEXT("mixed-size group"), [](FSkirmishRules& R) { R.MediumGroup.Stats.Size = ESkirmishSize::Small; });
    Invalid(TEXT("zero hit points"), [](FSkirmishRules& R) { R.LargeUnit.Stats.HitPoints = 0; });
    Invalid(TEXT("zero speed"), [](FSkirmishRules& R) { R.SmallGroup.Stats.SpeedCmPerSecond = 0.f; });

    // Team validation also surfaces a bad configuration.
    FSkirmishRules Bad;
    Bad.PointBudget = 0;
    TestFalse(TEXT("team validation reports bad rules"), FSkirmishTeam().Validate(Bad));
    return true;
}

SKIRMISH_TEST(FSkirmishRosterTest, "RosterExpandsSelectionsIntoCharacters")
bool FSkirmishRosterTest::RunTest(const FString&)
{
    const FSkirmishRules Rules;
    FSkirmishTeam Team;
    FSkirmishTeam::Parse(TEXT("C1,S1,M1,L1"), Rules, Team);
    const TArray<FSkirmishRosterEntry> Roster = Team.BuildRoster(Rules);
    if (!TestEqual(TEXT("1 + 4 + 3 + 1 characters"), Roster.Num(), 9)) { return false; }
    int32 PerSize[SkirmishSizeCount] = {};
    for (const FSkirmishRosterEntry& Entry : Roster)
    {
        ++PerSize[static_cast<int32>(Entry.Stats.Size)];
        TestTrue(TEXT("every character has its selection's size"), Entry.Stats.Size == FSkirmishRules::RequiredSize(Entry.Type));
    }
    TestEqual(TEXT("4 small"), PerSize[0], 4);
    TestEqual(TEXT("4 medium (commander + 3)"), PerSize[1], 4);
    TestEqual(TEXT("1 large"), PerSize[2], 1);
    // Characters of one selection share a selection index; groups stay together.
    TestEqual(TEXT("first selection is the commander's"), Roster[0].SelectionIndex, 0);
    TestEqual(TEXT("small group members share an index"), Roster[1].SelectionIndex, Roster[4].SelectionIndex);

    FSkirmishTeam Bad;
    TestFalse(TEXT("malformed text is rejected"), FSkirmishTeam::Parse(TEXT("X3"), Rules, Bad));
    TestFalse(TEXT("two commanders in text are rejected"), FSkirmishTeam::Parse(TEXT("C2"), Rules, Bad));
    TestFalse(TEXT("nine selections in text are rejected"), FSkirmishTeam::Parse(TEXT("S9"), Rules, Bad));
    return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
