#include "Player/SkirmishSelectionComponent.h"
#include "Match/SkirmishFieldComponent.h"
#include "Sandbox/SandboxPostsComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishTestWorld.h"

#define UNIT_TEST(Class, Name) \
    IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "SkirmishSandbox.Sandbox.Unit." Name, \
        EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

namespace UnitBehaviour
{
    // One Group of a code on each side and no Commander, on the flat arena.
    struct FDuel
    {
        FSkirmishTestWorld Skirmish;
        UGroupCommandComponent* Mine = nullptr;
        UGroupCommandComponent* Theirs = nullptr;

        FDuel(const TCHAR* MyCode, const TCHAR* TheirCode)
        {
            USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), TeamFrom(MyCode), TeamFrom(TheirCode));
            TArray<ASkirmishCharacter*> Squad, Enemies;
            for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It)
            {
                if (!IsValid(*It)) { continue; }
                if (It->IsCommander()) { It->Destroy(); }
                else { (It->GetSide() == 0 ? Squad : Enemies).Add(*It); }
            }
            Skirmish.Controller->GetMatch()->SetEnemySquad(Enemies);
            Skirmish.Controller->GetSelection()->SetSquad(Squad);
            Mine = Skirmish.Controller->GetMatch()->GetCommands();
            Theirs = Skirmish.Controller->GetMatch()->GetEnemyCommands();
        }

        // Puts the Group's anchor at To, the others keeping their places around it.
        static void Put(UGroupCommandComponent& Side, const FVector2D& To)
        {
            const TArray<ASkirmishCharacter*> Members = Side.GetRoster()->GetMembers(0);
            const FVector Anchor = Members[0]->GetActorLocation();
            const FVector Delta(To.X - Anchor.X, To.Y - Anchor.Y, 0.0);
            for (ASkirmishCharacter* Member : Members) { Member->SetActorLocation(Member->GetActorLocation() + Delta); }
            FGroupOrder Hold;
            Hold.Goal = Members[0]->GetActorLocation();
            if (Side.GetControlled() != 0) { Side.Issue(0, Hold); }   // the controlled Group is in hand and needs none
        }

        FVector2D At(UGroupCommandComponent& Side) const { return FVector2D(Side.GetRoster()->GetAnchor(0)->GetActorLocation()); }
        void Post(ESandboxMove Move, const FVector2D& Goal = FVector2D::ZeroVector)
        {
            const FVector Spot = Theirs->GetRoster()->GetAnchor(0)->GetActorLocation();
            Skirmish.Controller->GetPosts()->SetPost(0, Spot, Move, FVector(Goal.X, Goal.Y, Spot.Z));
        }
        void Seconds(float Time) { Skirmish.Tick(FMath::RoundToInt32(Time * 60.f)); }
    };
}

using UnitBehaviour::FDuel;

UNIT_TEST(FUnitPassiveTest, "PassiveNeverStrikes")
bool FUnitPassiveTest::RunTest(const FString&)
{
    FDuel Duel(TEXT("S1"), TEXT("S1"));
    Duel.Put(*Duel.Theirs, FVector2D(0, 0));
    Duel.Put(*Duel.Mine, FVector2D(0, 150));   // at its side: turning to face would show
    Duel.Theirs->SetPassive(0, true);
    const double Yaw = Duel.Theirs->GetRoster()->GetAnchor(0)->GetActorRotation().Yaw;
    const int32 MyHealth = Duel.Mine->GetRoster()->GetHealth(0);
    const int32 TheirHealth = Duel.Theirs->GetRoster()->GetHealth(0);
    Duel.Seconds(5);
    TestEqual(TEXT("never strikes"), Duel.Mine->GetRoster()->GetHealth(0), MyHealth);
    TestTrue(TEXT("still a target"), Duel.Theirs->GetRoster()->GetHealth(0) < TheirHealth);
    TestEqual(TEXT("never turns"), Duel.Theirs->GetRoster()->GetAnchor(0)->GetActorRotation().Yaw, Yaw, 1.0);
    return true;
}

UNIT_TEST(FUnitRootedTest, "RootedStaysPut")
bool FUnitRootedTest::RunTest(const FString&)
{
    for (const TCHAR* Code : { TEXT("S1"), TEXT("M1") })
    {
        FDuel Duel(TEXT("S1"), Code);
        Duel.Put(*Duel.Theirs, FVector2D(0, 0));
        Duel.Put(*Duel.Mine, FVector2D(-600, 0));
        Duel.Post(ESandboxMove::No);
        const int32 MyHealth = Duel.Mine->GetRoster()->GetHealth(0);
        Duel.Seconds(5);
        TestTrue(TEXT("stays on its spot"), Duel.At(*Duel.Theirs).Size() < 20.0);
        if (Code[0] == TEXT('M')) { TestTrue(TEXT("still shoots"), Duel.Mine->GetRoster()->GetHealth(0) < MyHealth); }
    }
    return true;
}

UNIT_TEST(FUnitPatrolTest, "Patrols")
bool FUnitPatrolTest::RunTest(const FString&)
{
    FDuel Duel(TEXT("S1"), TEXT("S1"));
    Duel.Put(*Duel.Theirs, FVector2D(0, 0));
    Duel.Put(*Duel.Mine, FVector2D(-1800, 0));
    Duel.Post(ESandboxMove::Patrol);
    double West = 0.0, East = 0.0;
    for (int32 i = 0; i < 80; ++i)
    {
        Duel.Seconds(0.1f);
        West = FMath::Min(West, Duel.At(*Duel.Theirs).Y);
        East = FMath::Max(East, Duel.At(*Duel.Theirs).Y);
    }
    TestTrue(TEXT("both ways"), West <= -400.0 && East >= 400.0);
    TestTrue(TEXT("no farther"), West >= -600.0 && East <= 600.0);
    return true;
}

UNIT_TEST(FUnitPatrolFightTest, "PatrolFights")
bool FUnitPatrolFightTest::RunTest(const FString&)
{
    FDuel Duel(TEXT("S1"), TEXT("S1"));
    Duel.Put(*Duel.Theirs, FVector2D(0, 0));
    Duel.Put(*Duel.Mine, FVector2D(-1500, 0));
    Duel.Post(ESandboxMove::Patrol);
    double Off = 0.0;
    for (int32 i = 0; i < 40; ++i)
    {
        Duel.Seconds(0.1f);
        Off = FMath::Max(Off, FMath::Abs(Duel.At(*Duel.Theirs).X));
    }
    TestTrue(TEXT("far off, it keeps to its line"), Off <= 100.0);
    const int32 MyHealth = Duel.Mine->GetRoster()->GetHealth(0);
    Duel.Put(*Duel.Mine, FVector2D(-700, 0));
    Duel.Seconds(8);
    TestTrue(TEXT("near, it goes for you"), Duel.Mine->GetRoster()->GetHealth(0) < MyHealth);
    Duel.Put(*Duel.Mine, FVector2D(-1800, 0));
    double Widest = 0.0;
    for (int32 i = 0; i < 80; ++i)
    {
        Duel.Seconds(0.1f);
        Widest = FMath::Max(Widest, FMath::Abs(Duel.At(*Duel.Theirs).Y));
    }
    TestTrue(TEXT("patrols again"), Widest >= 400.0);
    return true;
}

UNIT_TEST(FUnitAdvanceTest, "Advances")
bool FUnitAdvanceTest::RunTest(const FString&)
{
    {
        FDuel Duel(TEXT("S1"), TEXT("S1"));
        Duel.Skirmish.Controller->GetMatch()->GetSight()->bRevealAll = false;
        Duel.Put(*Duel.Theirs, FVector2D(1500, 0));
        Duel.Put(*Duel.Mine, FVector2D(-1800, 1500));   // beyond its 20 m sight, goal included
        const FVector2D Goal(1000, -1000);
        Duel.Mine->SetPassive(0, true);   // one that struck back would be Revealed, and followed
        Duel.Seconds(0.2f);   // a sight pass, as a held fight gives before Enter
        Duel.Post(ESandboxMove::Advance, Goal);
        Duel.Seconds(8);
        TestTrue(TEXT("walks to the goal and holds"), FVector2D::Distance(Duel.At(*Duel.Theirs), Goal) < 200.0);
        const int32 MyHealth = Duel.Mine->GetRoster()->GetHealth(0);
        Duel.Put(*Duel.Mine, FVector2D(0, -200));
        Duel.Seconds(8);
        TestTrue(TEXT("sees you and strikes"), Duel.Mine->GetRoster()->GetHealth(0) < MyHealth);
        const FVector2D LastSeen = Duel.At(*Duel.Mine);
        Duel.Put(*Duel.Mine, FVector2D(-1900, 1900));
        Duel.Seconds(10);
        TestTrue(TEXT("goes where it last saw you"), FVector2D::Distance(Duel.At(*Duel.Theirs), LastSeen) < 350.0);
    }
    {
        FDuel Duel(TEXT("S1"), TEXT("S1"));
        Duel.Put(*Duel.Theirs, FVector2D(1000, 0));
        Duel.Put(*Duel.Mine, FVector2D(0, 0));
        Duel.Theirs->SetPassive(0, true);
        Duel.Post(ESandboxMove::Advance, FVector2D(0, 0));
        const int32 MyHealth = Duel.Mine->GetRoster()->GetHealth(0);
        Duel.Seconds(6);
        TestTrue(TEXT("walks up"), Duel.At(*Duel.Theirs).Size() < 400.0);
        TestEqual(TEXT("and deals nothing"), Duel.Mine->GetRoster()->GetHealth(0), MyHealth);
    }
    return true;
}

#endif
