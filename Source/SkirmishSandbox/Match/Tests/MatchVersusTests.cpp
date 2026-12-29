#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Game/SkirmishGameState.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Match/SkirmishRequests.h"
#include "Match/SkirmishVersusComponent.h"
#include "Misc/CommandLine.h"
#include "Player/SkirmishLinkComponent.h"
#include "Sandbox/SandboxTestComponent.h"

#define VERSUS_TEST(Class, Name) ORDER_TEST(Class, "Match." Name)

namespace
{
    const TCHAR* const HostTeam = TEXT("Elves:Guards");
    const TCHAR* const GuestTeam = TEXT("Dwarves:Guards,Warriors");

    USkirmishVersusComponent* VersusOf(const FSkirmishTestWorld& Skirmish) { return USkirmishVersusComponent::Find(Skirmish.World); }

    int32 Figures(const UWorld* World)
    {
        int32 Count = 0;
        for (TActorIterator<ASkirmishCharacter> It(World); It; ++It) { ++Count; }
        return Count;
    }

    // Both in and both Teams submitted.
    bool ToArranging(const FSkirmishTestWorld& Skirmish)
    {
        USkirmishVersusComponent* Versus = VersusOf(Skirmish);
        if (!Skirmish.IsReady() || !Versus) { return false; }
        Versus->Join(0);
        Versus->Join(1);
        Versus->SubmitTeam(0, HostTeam);
        Versus->SubmitTeam(1, GuestTeam);
        return Versus->GetPhase() == ESkirmishPhase::Arranging;
    }
}

VERSUS_TEST(FVersusFlowTest, "VersusFlow")
bool FVersusFlowTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Versus)) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    TArray<ESkirmishPhase> Phases;
    Versus->OnPhaseChanged.AddLambda([&] { Phases.Add(Versus->GetPhase()); });
    TestTrue(TEXT("alone at first"), Versus->GetPhase() == ESkirmishPhase::Solo);

    Versus->Join(0);
    Versus->Join(1);
    const AGeneratedMap* Map = AGeneratedMap::Find(Skirmish.World);
    if (!TestNotNull(TEXT("map"), Map)) { return false; }
    TestTrue(TEXT("the seed is picked as the guest joins"), Versus->GetMapSeed() != 0 && Map->GetPlan().Seed == Versus->GetMapSeed());
    TestTrue(TEXT("two viewers"), Map->HasTwoViewers());
    TestEqual(TEXT("sides"), Versus->SideOf(0) + 10 * Versus->SideOf(1), 10);

    TestTrue(TEXT("host's Team"), Versus->SubmitTeam(0, HostTeam));
    TestTrue(TEXT("host is in"), Versus->HasSubmitted(0));
    TestFalse(TEXT("over budget"), Versus->SubmitTeam(1, TEXT("Elves:Guards,Guards,Guards,Guards,Guards,Guards,Guards,Guards,Guards,Guards,Guards,Guards")));
    TestFalse(TEXT("nobody"), Versus->SubmitTeam(2, GuestTeam));
    TestTrue(TEXT("still choosing"), Versus->GetPhase() == ESkirmishPhase::Choosing && !Versus->HasSubmitted(1));
    const float Start = Skirmish.World->GetTimeSeconds();
    TestTrue(TEXT("guest's Team"), Versus->SubmitTeam(1, GuestTeam));

    TestTrue(TEXT("arranging"), Versus->GetPhase() == ESkirmishPhase::Arranging);
    TestEqual(TEXT("armies"), Versus->GetArmy(0), ESkirmishArmy::Elves);
    TestEqual(TEXT("guest's army"), Versus->GetArmy(1), ESkirmishArmy::Dwarves);
    TestEqual(TEXT("host's Groups"), Match->GetSideCommands(0)->GetRoster()->GetGroupCount(), 2);
    TestEqual(TEXT("guest's Groups"), Match->GetSideCommands(1)->GetRoster()->GetGroupCount(), 3);
    TestTrue(TEXT("both held"), Match->GetSideCommands(0)->IsHeld() && Match->GetSideCommands(1)->IsHeld());
    for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It)
    {
        TestFalse(TEXT("unseen"), It->IsSeen());
        TestTrue(TEXT("no path walks round the unseen"), Map->GetPathfinder(1 - It->GetSide())
            .IsOpen(FVector2D(It->GetActorLocation()), 10.f, nullptr, 1.0));
    }

    // Side by side, and still nobody sees or strikes before the fight.
    ASkirmishCharacter* Ours = Match->GetSideCommands(0)->GetRoster()->GetAnchor(1);
    ASkirmishCharacter* Theirs = Match->GetSideCommands(1)->GetRoster()->GetAnchor(1);
    Theirs->SetActorLocation(Ours->GetActorLocation() + FVector(130.f, 0.f, 0.f));
    for (int32 i = 0; i < 120; ++i) { Match->Advance(1.f / 60.f); }
    TestTrue(TEXT("nothing while arranging"), !Theirs->IsSeen() && !Ours->IsSeen() && Lost(Match->GetSideCommands(1), 1) == 0);

    Versus->Ready(0);
    TestTrue(TEXT("one ready"), Versus->GetPhase() == ESkirmishPhase::Arranging && Versus->IsReady(0) && !Versus->IsReady(1));
    Versus->AdvanceTime(Start + 89.f);
    TestTrue(TEXT("not yet"), Versus->GetPhase() == ESkirmishPhase::Arranging);
    Versus->AdvanceTime(Start + 90.f);
    TestTrue(TEXT("time is up"), Versus->GetPhase() == ESkirmishPhase::Fighting);
    TestTrue(TEXT("both released"), !Match->GetSideCommands(0)->IsHeld() && !Match->GetSideCommands(1)->IsHeld());

    for (int32 Group = 0; Group < 3; ++Group)
    {
        for (ASkirmishCharacter* Member : Match->GetSideCommands(1)->GetRoster()->GetMembers(Group)) { Member->Destroy(); }
    }
    Match->UpdateOutcome();
    TestTrue(TEXT("result"), Versus->GetPhase() == ESkirmishPhase::Result);
    TestTrue(TEXT("side 0 wins"), Versus->GetOutcome() == ESkirmishOutcome::FirstWins);
    TestTrue(TEXT("in order"), Phases == TArray<ESkirmishPhase>({ ESkirmishPhase::Waiting, ESkirmishPhase::Choosing,
        ESkirmishPhase::Arranging, ESkirmishPhase::Fighting, ESkirmishPhase::Result }));

    // Both ready begins at once, and giving up is a loss.
    Versus->Leave(1);
    Versus->Join(1);
    Versus->SubmitTeam(0, HostTeam);
    Versus->SubmitTeam(1, GuestTeam);
    Versus->Ready(1);
    Versus->Ready(0);
    TestTrue(TEXT("both ready"), Versus->GetPhase() == ESkirmishPhase::Fighting);
    Versus->GiveUp(0);
    TestTrue(TEXT("gave up"), Versus->GetPhase() == ESkirmishPhase::Result && Versus->GetOutcome() == ESkirmishOutcome::SecondWins);
    return true;
}

VERSUS_TEST(FVersusLeaverTest, "VersusLeaver")
bool FVersusLeaverTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("arranging"), ToArranging(Skirmish))) { return false; }
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    const auto Gone = [&](const TCHAR* When)
    {
        TestTrue(FString::Printf(TEXT("%s: waiting with no result"), When),
            Versus->GetPhase() == ESkirmishPhase::Waiting && Versus->GetOutcome() == ESkirmishOutcome::Ongoing
            && Match->GetOutcome() == ESkirmishOutcome::Ongoing);
        TestEqual(FString::Printf(TEXT("%s: no figures"), When), Figures(Skirmish.World), 0);
        TestEqual(FString::Printf(TEXT("%s: no Groups"), When), Match->GetSideCommands(1)->GetRoster()->GetGroupCount(), 0);
        TestFalse(FString::Printf(TEXT("%s: one viewer"), When), AGeneratedMap::Find(Skirmish.World)->HasTwoViewers());
    };
    Skirmish.World->SpawnActor<ASkirmishProjectile>();
    Versus->Leave(1);
    Gone(TEXT("arranging"));
    TestEqual(TEXT("no shots"), CountProjectiles(Skirmish.World), 0);

    ToArranging(Skirmish);
    Versus->Ready(0);
    Versus->Ready(1);
    TestTrue(TEXT("fighting"), Versus->GetPhase() == ESkirmishPhase::Fighting);
    Versus->Leave(1);
    Gone(TEXT("fighting"));

    ToArranging(Skirmish);
    Versus->GiveUp(1);
    TestTrue(TEXT("result"), Versus->GetPhase() == ESkirmishPhase::Result);
    Versus->Leave(1);
    Gone(TEXT("result"));
    return true;
}

VERSUS_TEST(FVersusThirdPlayerTest, "VersusThirdPlayer")
bool FVersusThirdPlayerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Versus)) { return false; }
    const auto Refused = [&]
    {
        FString Error;
        Skirmish.GameMode->PreLogin(FString(), FString(), FUniqueNetIdRepl(), Error);
        return !Error.IsEmpty();
    };
    const int32 Before = Figures(Skirmish.World);
    TestTrue(TEXT("a solo match is running"), Refused());
    TestEqual(TEXT("which goes on"), Figures(Skirmish.World), Before);
    Versus->Join(0);
    TestFalse(TEXT("waited for"), Refused());
    Versus->Join(1);
    TestTrue(TEXT("two are in"), Refused());
    return true;
}

VERSUS_TEST(FVersusGuestPutOutTest, "VersusGuestPutOut")
bool FVersusGuestPutOutTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Versus)) { return false; }
    ASkirmishController* Guest = Skirmish.World->SpawnActor<ASkirmishController>();
    const auto Accept = [&]
    {
        Versus->Join(0);
        Skirmish.GameMode->AcceptGuest(Guest);
        return Skirmish.GameMode->GetGuest() == Guest && Versus->GetPhase() == ESkirmishPhase::Choosing;
    };
    TestTrue(TEXT("in"), Accept());
    Versus->CheckMap(1, SkirmishPlanChecksum(AGeneratedMap::Find(Skirmish.World)->GetPlan()) + 1);
    TestNull(TEXT("a wrong map puts the guest out"), Skirmish.GameMode->GetGuest());

    TestTrue(TEXT("in again"), Accept());
    Skirmish.GameMode->Logout(Guest);
    TestEqual(TEXT("nobody to its last words"), Guest->GetLink()->Player, static_cast<int32>(INDEX_NONE));
    TestTrue(TEXT("left"), !Skirmish.GameMode->GetGuest() && Versus->GetPhase() == ESkirmishPhase::Waiting);

    TestTrue(TEXT("in a third time"), Accept());
    Versus->SubmitTeam(0, HostTeam);
    Versus->SubmitTeam(1, GuestTeam);
    TestTrue(TEXT("a solo match starts over the two-player one"), Skirmish.Controller->GetFlow()->StartMatch());
    TestTrue(TEXT("solo"), Versus->GetPhase() == ESkirmishPhase::Solo);
    TestNull(TEXT("which puts the guest out"), Skirmish.GameMode->GetGuest());
    return true;
}

VERSUS_TEST(FVersusSandboxTest, "VersusSandboxStopsWaiting")
bool FVersusSandboxTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Versus)) { return false; }
    Versus->Join(0);
    Skirmish.Controller->GetSandbox()->StartSandboxTest(FSandboxTestSetup());
    FString Error;
    Skirmish.GameMode->PreLogin(FString(), FString(), FUniqueNetIdRepl(), Error);
    TestFalse(TEXT("no guest joins a sandbox fight"), Error.IsEmpty());
    TestTrue(TEXT("the fight is there"), Figures(Skirmish.World) > 0);
    return true;
}

VERSUS_TEST(FVersusHasNoComputerTest, "VersusHasNoComputer")
bool FVersusHasNoComputerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    USkirmishFieldComponent::Find(Skirmish.World)->SetOpponentEnabled(true);
    Match->SetOpponent(1);
    if (!TestTrue(TEXT("arranging"), ToArranging(Skirmish))) { return false; }
    TestFalse(TEXT("no computer"), Match->GetOpponentSide().IsSet());
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    Versus->Leave(1);
    TestTrue(TEXT("a solo match starts"), Skirmish.Controller->GetFlow()->StartMatch());
    TestTrue(TEXT("against the computer"), Match->GetOpponentSide().IsSet());
    TestTrue(TEXT("and no guest is waited for"), Versus->GetPhase() == ESkirmishPhase::Solo);
    return true;
}

VERSUS_TEST(FRematchVotesTest, "RematchVotes")
bool FRematchVotesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("arranging"), ToArranging(Skirmish))) { return false; }
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    const int32 Seed = Versus->GetMapSeed();
    Versus->VoteRematch(0, ESkirmishRematch::Swap);
    Versus->VoteRematch(1, ESkirmishRematch::Swap);
    TestTrue(TEXT("no vote before the result"), Versus->GetPhase() == ESkirmishPhase::Arranging && Versus->SideOf(0) == 0);
    Versus->GiveUp(0);

    Versus->VoteRematch(0, ESkirmishRematch::NewMap);
    TestTrue(TEXT("one vote waits"), Versus->GetPhase() == ESkirmishPhase::Result && Versus->GetVote(0) == ESkirmishRematch::NewMap);
    Versus->VoteRematch(1, static_cast<ESkirmishRematch>(9));
    Versus->VoteRematch(2, ESkirmishRematch::NewMap);
    Versus->VoteRematch(1, ESkirmishRematch::None);
    TestTrue(TEXT("nonsense is no vote"), Versus->GetPhase() == ESkirmishPhase::Result && Versus->GetVote(1) == ESkirmishRematch::None);
    Versus->VoteRematch(1, ESkirmishRematch::Swap);
    TestTrue(TEXT("one of each swaps, straight to arranging"), Versus->GetPhase() == ESkirmishPhase::Arranging);
    TestEqual(TEXT("sides exchanged"), Versus->SideOf(0) + 10 * Versus->SideOf(1), 1);
    TestEqual(TEXT("this machine's too"), Match->GetLocalSide(), 1);
    TestTrue(TEXT("the same map"), Versus->GetMapSeed() == Seed && AGeneratedMap::Find(Skirmish.World)->GetPlan().Seed == Seed);
    TestEqual(TEXT("the host's Team on side 1"), Match->GetSideCommands(1)->GetRoster()->GetGroupCount(), 2);
    TestEqual(TEXT("the guest's on side 0"), Match->GetSideCommands(0)->GetRoster()->GetGroupCount(), 3);
    TestTrue(TEXT("nothing left of the last one"), !Versus->IsReady(0) && !Versus->IsReady(1) && Versus->GetVote(0) == ESkirmishRematch::None
        && Versus->GetVote(1) == ESkirmishRematch::None && Versus->GetOutcome() == ESkirmishOutcome::Ongoing);
    Versus->GiveUp(0);
    TestTrue(TEXT("the host loses from side 1"), Versus->GetOutcome() == ESkirmishOutcome::FirstWins);

    Versus->VoteRematch(0, ESkirmishRematch::NewMap);
    Versus->VoteRematch(1, ESkirmishRematch::NewMap);
    TestTrue(TEXT("both for a new map choose again"), Versus->GetPhase() == ESkirmishPhase::Choosing && !Versus->HasSubmitted(0) && !Versus->HasSubmitted(1));
    TestTrue(TEXT("on another map"), Versus->GetMapSeed() != Seed && AGeneratedMap::Find(Skirmish.World)->GetPlan().Seed == Versus->GetMapSeed());
    TestEqual(TEXT("from the same sides"), Versus->SideOf(0), 1);

    Versus->SubmitTeam(0, HostTeam);
    Versus->SubmitTeam(1, GuestTeam);
    Versus->GiveUp(1);
    Versus->VoteRematch(0, ESkirmishRematch::Swap);
    Versus->Leave(1);
    TestTrue(TEXT("a leaver ends the wait"), Versus->GetPhase() == ESkirmishPhase::Waiting && Versus->GetVote(0) == ESkirmishRematch::None);
    TestTrue(TEXT("the next guest starts from side 1"), Versus->SideOf(1) == 1 && Match->GetLocalSide() == 0);
    return true;
}

VERSUS_TEST(FSwappedEndsTest, "SwappedEndsKeepTheLayout")
bool FSwappedEndsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    // One map, on which the places below are open.
    const FString Launch = FCommandLine::Get();
    FCommandLine::Set(*(Launch + TEXT(" -SandboxSeed=5")));
    const bool bArranging = ToArranging(Skirmish);
    FCommandLine::Set(*Launch);
    if (!TestTrue(TEXT("arranging"), bArranging)) { return false; }
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    USkirmishMatchComponent* Match = Skirmish.Controller->GetMatch();
    const auto AnchorOf = [&](int32 Player, int32 Group) { return Match->GetSideCommands(Versus->SideOf(Player))->GetRoster()->GetAnchor(Group); };
    const auto OffsetOf = [&](int32 Player, int32 Group)
    {
        return FVector2D(AnchorOf(Player, Group)->GetActorLocation()) - AGeneratedMap::Find(Skirmish.World)->GetPlan().StartZones[Versus->SideOf(Player)].GetCenter();
    };
    // The guest's two Groups change places, which one at a time would be refused.
    const FVector2D First(AnchorOf(1, 1)->GetActorLocation()), Second(AnchorOf(1, 2)->GetActorLocation());
    SkirmishPlaceGroup(*Match, 1, 1, Second, 160.f);
    SkirmishPlaceGroup(*Match, 1, 2, First, 180.f);
    for (const int32 Group : { 1, 2 })
    {
        TestEqual(TEXT("allowed there"), static_cast<int32>(SkirmishCheckPlace(*Match, 1, Group, FVector2D(AnchorOf(1, Group)->GetActorLocation()),
            static_cast<float>(AnchorOf(1, Group)->GetActorRotation().Yaw))), static_cast<int32>(ESkirmishDrop::Ok));
    }
    SkirmishPlaceGroup(*Match, 0, 1, FVector2D(AnchorOf(0, 1)->GetActorLocation()) + FVector2D(-150.0, 100.0), 30.f);
    TArray<FVector2D> Offsets;
    TArray<double> Yaws;
    const TPair<int32, int32> All[] = { { 0, 0 }, { 0, 1 }, { 1, 0 }, { 1, 1 }, { 1, 2 } };
    for (const auto& [Player, Group] : All)
    {
        Offsets.Add(OffsetOf(Player, Group));
        Yaws.Add(AnchorOf(Player, Group)->GetActorRotation().Yaw);
    }
    Versus->Ready(0);
    Versus->Ready(1);
    Versus->GiveUp(1);
    Versus->VoteRematch(0, ESkirmishRematch::Swap);
    Versus->VoteRematch(1, ESkirmishRematch::Swap);
    if (!TestTrue(TEXT("swapped"), Versus->GetPhase() == ESkirmishPhase::Arranging && Versus->SideOf(0) == 1)) { return false; }
    for (int32 i = 0; i < UE_ARRAY_COUNT(All); ++i)
    {
        const auto& [Player, Group] = All[i];
        const FString Who = FString::Printf(TEXT("player %d Group %d"), Player, Group);
        TestTrue(FString::Printf(TEXT("%s stands as seen from the other end: %s, was %s"), *Who, *OffsetOf(Player, Group).ToString(), *Offsets[i].ToString()),
            OffsetOf(Player, Group).Equals(-Offsets[i], 1.0));
        TestEqual(Who + TEXT(" faces the other way"), FMath::Abs(FRotator::NormalizeAxis(AnchorOf(Player, Group)->GetActorRotation().Yaw - Yaws[i])), 180.0, 1.0);
        TestFalse(Who + TEXT(" unseen"), AnchorOf(Player, Group)->IsSeen());
    }
    return true;
}

VERSUS_TEST(FMapChecksumTest, "MapChecksum")
bool FMapChecksumTest::RunTest(const FString&)
{
    const FMapRules& Rules = UMapGenSettings::GetRules();
    TestEqual(TEXT("same seed"), SkirmishPlanChecksum(PlanMap(5, Rules)), SkirmishPlanChecksum(PlanMap(5, Rules)));
    TestNotEqual(TEXT("next seed"), SkirmishPlanChecksum(PlanMap(5, Rules)), SkirmishPlanChecksum(PlanMap(6, Rules)));

    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Versus)) { return false; }
    Versus->Join(0);
    Versus->Join(1);
    const uint32 Right = SkirmishPlanChecksum(AGeneratedMap::Find(Skirmish.World)->GetPlan());
    TestTrue(TEXT("the same map"), Versus->CheckMap(1, Right) && Versus->GetPhase() == ESkirmishPhase::Choosing);
    TestFalse(TEXT("another map"), Versus->CheckMap(1, Right + 1));
    TestTrue(TEXT("back to waiting"), Versus->GetPhase() == ESkirmishPhase::Waiting);
    return true;
}

VERSUS_TEST(FRulesChecksumTest, "RulesChecksum")
bool FRulesChecksumTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;   // puts the rules back afterwards
    FArmyRules& Rules = GetMutableDefault<UArmyRulesSettings>()->Rules;
    Rules.SpecialRules = FArmyRules().SpecialRules;
    const uint32 Before = SkirmishRulesChecksum();
    TestEqual(TEXT("the same twice"), SkirmishRulesChecksum(), Before);
    Rules.SpecialRules[0].Amount += 1;
    TestNotEqual(TEXT("a special rule"), SkirmishRulesChecksum(), Before);
    Rules.SpecialRules[0].Amount -= 1;
    Rules.Field.SpeedCm[2] += 1;
    TestNotEqual(TEXT("a speed"), SkirmishRulesChecksum(), Before);
    Rules.Field.SpeedCm[2] -= 1;
    float& Slow = GetMutableDefault<UMapGenSettings>()->Rules.SlowSpeedFactor;
    TGuardValue<float> Keep(Slow, Slow + 0.01f);
    TestNotEqual(TEXT("the pace on slow ground"), SkirmishRulesChecksum(), Before);
    return true;
}

VERSUS_TEST(FRulesDifferTest, "RulesDiffer")
bool FRulesDifferTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    USkirmishVersusComponent* Versus = VersusOf(Skirmish);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady() && Versus)) { return false; }
    Versus->Join(0);
    Versus->Join(1);
    const uint32 Right = SkirmishRulesChecksum();
    TestTrue(TEXT("the same rules"), Versus->CheckRules(1, Right) && Versus->GetPhase() == ESkirmishPhase::Choosing);
    TestFalse(TEXT("a stranger's word"), Versus->CheckRules(INDEX_NONE, Right + 1));
    TestTrue(TEXT("changes nothing"), Versus->GetPhase() == ESkirmishPhase::Choosing && Versus->GetRefusal().IsEmpty());
    TestFalse(TEXT("other rules"), Versus->CheckRules(1, Right + 1));
    TestTrue(TEXT("back to waiting"), Versus->GetPhase() == ESkirmishPhase::Waiting);
    TestEqual(TEXT("and why"), Versus->GetRefusal(), SkirmishRulesDifferText());
    Versus->Join(1);
    TestTrue(TEXT("forgotten with the next guest"), Versus->GetPhase() == ESkirmishPhase::Choosing && Versus->GetRefusal().IsEmpty());
    return true;
}

VERSUS_TEST(FVersusLeftTextTest, "LeavingAfterTheResultKeepsIt")
bool FVersusLeftTextTest::RunTest(const FString&)
{
    TestEqual(TEXT("before a result"), SkirmishLeftText(ESkirmishPhase::Fighting), FString(TEXT("The other player left. No result.")));
    TestEqual(TEXT("after one"), SkirmishLeftText(ESkirmishPhase::Result), FString(TEXT("The other player left.")));
    return true;
}

#endif
