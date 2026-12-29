#include "Player/SkirmishSelectionComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishTestWorld.h"
#include "Map/GeneratedMap.h"
#include "Sight/ScoutedGround.h"
#include "Sandbox/TestCourse.h"

// Which ground the player's Team has seen.

#define SCOUT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Sight.Scout." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

namespace
{
    // The Commander alone on the sandbox course, seeing as far as the map goes unless told otherwise.
    struct FScoutCourse
    {
        FSkirmishTestWorld Skirmish;
        AGeneratedMap* Map = nullptr;
        USkirmishSightComponent* Sight = nullptr;
        ASkirmishCharacter* Commander = nullptr;

        explicit FScoutCourse(int32 MetresPerPoint = 100) : Skirmish(true)
        {
            if (!Skirmish.IsReady()) { return; }
            SpawnCodes(Skirmish, TEXT("C1"));
            Map = AGeneratedMap::Find(Skirmish.World);
            Commander = Skirmish.Controller->GetSelection()->GetGroupAnchor(0);
            if (!Map || !Commander) { return; }
            const FMapRules& Rules = UMapGenSettings::GetRules();
            Map->Build(PlanTestCourse(Rules), Rules);
            GetMutableDefault<UArmyRulesSettings>()->Rules.Sight.SightMetresPerPoint = MetresPerPoint;
            Refit(Skirmish);
            Stand(TestCourseStart());
            Sight = Skirmish.Controller->GetMatch()->GetSight();
            Sight->bRevealAll = false;
            NewMatch();
        }
        bool IsReady() const { return Sight != nullptr; }
        void Stand(const FVector2D& At) const
        {
            Commander->SetActorLocation(Map->GroundPoint(At) + FVector(0, 0, Commander->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
        }
        void NewMatch() const { Sight->SetSides(Skirmish.Controller->GetMatch()->GetCommands()->GetRoster(), Skirmish.Controller->GetMatch()->GetEnemyCommands()->GetRoster()); }
        // One full look round.
        int32 Look() const { return Sight->ScoutGround(MAX_int32); }
        bool IsSeen(const FVector2D& At) const { return Sight->GetScouted().IsSeen(At); }
    };
}

#define SCOUT_SETUP(...) \
    FScoutCourse Course{ __VA_ARGS__ }; \
    if (!TestTrue(TEXT("course"), Course.IsReady())) { return false; }

SCOUT_TEST(FScoutDataTest, "Data")
bool FScoutDataTest::RunTest(const FString&)
{
    FScoutedGround Ground;
    TestTrue(TEXT("no map: nothing to hide"), Ground.IsSeen(FVector2D::ZeroVector));
    Ground.Reset(20000.f);
    TestEqual(TEXT("2 m cells"), Ground.Num(), 100 * 100);
    TestFalse(TEXT("starts unseen"), Ground.IsSeen(FVector2D(100, 100)));
    const uint32 Before = Ground.GetRevision();
    for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
    {
        if (Ground.Centre(Cell).Equals(FVector2D(100, 100), 1.0)) { Ground.MarkSeen(Cell); Ground.MarkSeen(Cell); }
    }
    TestTrue(TEXT("seen"), Ground.IsSeen(FVector2D(100, 100)));
    TestEqual(TEXT("one change"), Ground.GetRevision(), Before + 1);
    TestEqual(TEXT("clear at its middle"), Ground.Shade(FVector2D(100, 100)), 0.f);
    TestEqual(TEXT("half way to the next"), Ground.Shade(FVector2D(200, 100)), 0.5f, 0.01f);
    // The corners, and past them.
    TestEqual(TEXT("corner"), Ground.Shade(FVector2D(10000, 10000)), 1.f);
    TestEqual(TEXT("outside"), Ground.Shade(FVector2D(-99999, 99999)), 1.f);
    TestFalse(TEXT("outside is its nearest cell"), Ground.IsSeen(FVector2D(99999, 99999)));
    const uint32 Match = Ground.GetMatch();
    Ground.Reset(20000.f);
    TestEqual(TEXT("a new match"), Ground.GetMatch(), Match + 1);
    TestFalse(TEXT("forgotten"), Ground.IsSeen(FVector2D(100, 100)));
    TestTrue(TEXT("a reset is a change"), Ground.GetRevision() > Before + 1);
    return true;
}

SCOUT_TEST(FScoutLineOfSightTest, "LineOfSight")
bool FScoutLineOfSightTest::RunTest(const FString&)
{
    SCOUT_SETUP();
    TestFalse(TEXT("nothing seen yet"), Course.IsSeen(TestCourseStart()));
    Course.Look();
    TestTrue(TEXT("own feet"), Course.IsSeen(TestCourseStart()));
    TestTrue(TEXT("open ground"), Course.IsSeen(TestCourseFoeSpot(0, 2)));
    TestFalse(TEXT("behind the wall"), Course.IsSeen(TestCourseFoeSpot(0, 1)));
    // The near face of a solid object counts, or it would stay gray for good.
    const FScoutedGround& Ground = Course.Sight->GetScouted();
    int32 Solid = 0;
    for (const FMapObject& Object : Course.Map->GetPlan().Objects)
    {
        if (Object.Kind != EMapObjectKind::Boulder) { continue; }
        for (int32 Cell = 0; Cell < Ground.Num(); ++Cell)
        {
            const FVector2D At = Ground.Centre(Cell);
            if (FVector2D::Distance(At, Object.Position) > 150.0 || !(Course.Map->GetPlan().FlagsAt(At) & Cell_Blocked)) { continue; }
            ++Solid;
            TestTrue(TEXT("the boulder itself"), Ground.IsCellSeen(Cell));
        }
    }
    TestTrue(TEXT("the boulder covers a cell"), Solid > 0);
    return true;
}

SCOUT_TEST(FScoutStaysSeenTest, "StaysSeen")
bool FScoutStaysSeenTest::RunTest(const FString&)
{
    SCOUT_SETUP();
    Course.Look();
    Course.Stand(TestCourseFoeSpot(0, 1));
    Course.Look();
    TestTrue(TEXT("now seen"), Course.IsSeen(TestCourseFoeSpot(0, 1)));
    TestTrue(TEXT("still seen from before"), Course.IsSeen(TestCourseStart()));
    Course.NewMatch();
    TestFalse(TEXT("a new match forgets"), Course.IsSeen(TestCourseStart()));
    return true;
}

SCOUT_TEST(FScoutRangeTest, "Range")
bool FScoutRangeTest::RunTest(const FString&)
{
    SCOUT_SETUP(1);
    Course.Look();
    TestTrue(TEXT("near"), Course.IsSeen(TestCourseStart()));
    TestFalse(TEXT("too far"), Course.IsSeen(TestCourseFoeSpot(0, 2)));
    return true;
}

SCOUT_TEST(FScoutBudgetTest, "Budget")
bool FScoutBudgetTest::RunTest(const FString&)
{
    SCOUT_SETUP();
    TestTrue(TEXT("within the limit"), Course.Sight->ScoutGround(50) <= 50);
    for (int32 i = 0; i < 200; ++i) { Course.Sight->ScoutGround(50); }
    TestTrue(TEXT("small looks get there too"), Course.IsSeen(TestCourseFoeSpot(0, 2)));
    // The game looks every frame, not only when the figures are checked.
    Course.NewMatch();
    for (int32 i = 0; i < 20; ++i) { Course.Sight->Advance(0.001f); }
    TestTrue(TEXT("every frame"), Course.IsSeen(TestCourseStart()));
    return true;
}

SCOUT_TEST(FScoutWipedOutTest, "WipedOut")
bool FScoutWipedOutTest::RunTest(const FString&)
{
    SCOUT_SETUP();
    Course.Look();
    for (TActorIterator<ASkirmishCharacter> It(Course.Skirmish.World); It; ++It)
    {
        if (It->GetSide() == 0) { It->Destroy(); }
    }
    TestEqual(TEXT("nobody left to look"), Course.Look(), 0);
    TestTrue(TEXT("what they saw stays"), Course.IsSeen(TestCourseStart()));
    return true;
}

SCOUT_TEST(FScoutCornerTest, "Corner")
bool FScoutCornerTest::RunTest(const FString&)
{
    SCOUT_SETUP(1);
    Course.Stand(FVector2D(2400, 2400));
    Course.Look();
    TestTrue(TEXT("the corner"), Course.IsSeen(FVector2D(2499, 2499)));
    TestFalse(TEXT("not the far side"), Course.IsSeen(FVector2D(-2499, -2499)));
    return true;
}

SCOUT_TEST(FScoutNoMapTest, "NoMap")
bool FScoutNoMapTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    USkirmishSightComponent* Sight = Skirmish.Controller->GetMatch()->GetSight();
    Sight->SetSides(Skirmish.Controller->GetMatch()->GetCommands()->GetRoster(), Skirmish.Controller->GetMatch()->GetEnemyCommands()->GetRoster());
    TestEqual(TEXT("no cells"), Sight->GetScouted().Num(), 0);
    TestEqual(TEXT("no traces"), Sight->ScoutGround(MAX_int32), 0);
    return true;
}

#endif
