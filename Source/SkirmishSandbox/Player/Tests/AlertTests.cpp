#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Sight/SkirmishSightComponent.h"
#include "Player/SkirmishAlertComponent.h"

namespace
{
    int32 Count(const USkirmishAlertComponent& Alerts, ESkirmishAlert Kind)
    {
        return Alerts.GetAlerts().FilterByPredicate([Kind](const FSkirmishAlertEntry& Entry) { return Entry.Kind == Kind; }).Num();
    }

    FSkirmishBlowReport Blow(int32 AttackerSide, int32 TargetGroup, ESkirmishSide Side)
    {
        FSkirmishBlowReport Report;
        Report.AttackerSide = AttackerSide;
        Report.TargetGroup = TargetGroup;
        Report.Context.Side = Side;
        return Report;
    }
}

ORDER_TEST(FSkirmishAlertsTest, "Player.Alerts")
bool FSkirmishAlertsTest::RunTest(const FString&)
{
    BATTLE_SETUP({ { TEXT("Warriors"), { -1900, 0 } }, { TEXT("Warriors"), { -1900, 800 } } }, { { TEXT("Warriors"), { 1900, 0 } } });
    USkirmishAlertComponent* Alerts = C->GetAlerts();
    const FString Name = TestUnit(TEXT("Warriors")).Name;
    C->GetMatch()->GetSight()->bRevealAll = false;
    // A wall between the sides, and the fight begun again: the enemy starts unseen.
    AActor* Wall = SpawnWall(Skirmish.World, FVector(0, 0, 250), FVector(1, 60, 5));
    C->GetMatch()->SetSides();
    C->GetMatch()->GetSight()->Advance(1.f);

    Alerts->Advance();
    TestEqual(TEXT("an unseen enemy"), Alerts->GetAlerts().Num(), 0);

    Alerts->NoteBlow(Blow(0, 0, ESkirmishSide::Behind));
    TestEqual(TEXT("your own blows say nothing"), Alerts->GetAlerts().Num(), 0);
    Alerts->NoteBlow(Blow(1, C->GetSelection()->GetActiveGroup(), ESkirmishSide::Front));
    TestEqual(TEXT("nor a front blow on the Group you control"), Alerts->GetAlerts().Num(), 0);

    const int32 Other = C->GetSelection()->GetActiveGroup() == 0 ? 1 : 0;
    Alerts->NoteBlow(Blow(1, Other, ESkirmishSide::Front));
    TestEqual(TEXT("under attack"), Count(*Alerts, ESkirmishAlert::UnderAttack), 1);
    TestTrue(TEXT("its text"), Alerts->GetAlerts()[0].Text.EndsWith(Name + TEXT(": under attack")));
    TestTrue(TEXT("on the Group"), FVector::Dist2D(Alerts->GetAlerts()[0].At, C->GetSelection()->GetGroupAnchor(Other)->GetActorLocation()) < 1.0);
    Skirmish.Tick(240);
    Alerts->NoteBlow(Blow(1, Other, ESkirmishSide::Front));
    Skirmish.Tick(300);
    Alerts->NoteBlow(Blow(1, Other, ESkirmishSide::Front));
    TestEqual(TEXT("one alert while the fight goes on, and it has aged out"), Count(*Alerts, ESkirmishAlert::UnderAttack), 0);
    Skirmish.Tick(540);
    Alerts->NoteBlow(Blow(1, Other, ESkirmishSide::Front));
    TestEqual(TEXT("again after 8 s of quiet"), Count(*Alerts, ESkirmishAlert::UnderAttack), 1);

    Alerts->Reset();
    Alerts->NoteBlow(Blow(1, Other, ESkirmishSide::Side));
    Alerts->NoteBlow(Blow(1, Other, ESkirmishSide::Side));
    TestEqual(TEXT("flanked once"), Count(*Alerts, ESkirmishAlert::Flanked), 1);
    TestEqual(TEXT("and only that"), Alerts->GetAlerts().Num(), 1);
    TestTrue(TEXT("flank text"), Alerts->GetAlerts()[0].Text.EndsWith(Name + TEXT(": flanked")));

    Alerts->NoteWiped(0, Other);
    TestEqual(TEXT("lost"), Count(*Alerts, ESkirmishAlert::Lost), 1);
    TestTrue(TEXT("where it fell, not the map centre"), FVector::Dist2D(Alerts->GetAlerts()[0].At, C->GetSelection()->GetGroupAnchor(Other)->GetActorLocation()) < 1.0);
    Alerts->NoteWiped(1, 0);
    TestEqual(TEXT("enemy destroyed"), Count(*Alerts, ESkirmishAlert::EnemyDestroyed), 1);
    Alerts->NoteBlow(Blow(1, C->GetSelection()->GetActiveGroup(), ESkirmishSide::Behind));
    TestEqual(TEXT("at most three"), Alerts->GetAlerts().Num(), 3);

    // Look there.
    const FVector There = Alerts->GetAlerts()[0].At;
    const FVector Here = C->GetSelection()->GetGroupAnchor(C->GetSelection()->GetActiveGroup())->GetActorLocation();
    C->SetControlRotation(FRotator(-20.f, 37.f, 0.f));
    Alerts->LookAtLatest();
    if (FVector::Dist2D(There, Here) > 1.0)
    {
        TestTrue(TEXT("faces it"), FMath::Abs(FMath::FindDeltaAngleDegrees(C->GetControlRotation().Yaw, (There - Here).Rotation().Yaw)) < 1.f);
    }
    TestTrue(TEXT("keeps the pitch"), FMath::Abs(FMath::FindDeltaAngleDegrees(C->GetControlRotation().Pitch, -20.f)) < 1.f);
    Alerts->NoteWiped(0, Other);
    C->SetControlRotation(FRotator(-20.f, 37.f, 0.f));
    Alerts->LookAtLatest();
    TestTrue(TEXT("faces the other Group"), FMath::Abs(FMath::FindDeltaAngleDegrees(C->GetControlRotation().Yaw, 90.f)) < 1.f);

    Skirmish.Tick(540);
    TestEqual(TEXT("gone after 8 s"), Alerts->GetAlerts().Num(), 0);
    C->SetControlRotation(FRotator(-20.f, 37.f, 0.f));
    Alerts->LookAtLatest();
    TestTrue(TEXT("nothing to look at"), FMath::Abs(FMath::FindDeltaAngleDegrees(C->GetControlRotation().Yaw, 37.f)) < 1.f);

    Wall->Destroy();
    MoveGroupTo(C->GetMatch()->GetEnemyCommands(), 0, FVector2D(-1000, 0));
    C->GetMatch()->GetSight()->Advance(1.f);
    Alerts->Advance();
    Alerts->Advance();
    TestEqual(TEXT("sighted once"), Count(*Alerts, ESkirmishAlert::Sighted), 1);
    Alerts->Reset();
    Alerts->Advance();
    TestEqual(TEXT("reset allows it again"), Count(*Alerts, ESkirmishAlert::Sighted), 1);
    // Seen once and gone again: saying it now would point at where it hides.
    for (ASkirmishCharacter* Hidden : EnemiesIn(Skirmish)) { Hidden->SetSeen(false); }
    Alerts->Reset();
    Alerts->Advance();
    TestEqual(TEXT("not while hidden"), Count(*Alerts, ESkirmishAlert::Sighted), 0);
    return true;
}

#endif
