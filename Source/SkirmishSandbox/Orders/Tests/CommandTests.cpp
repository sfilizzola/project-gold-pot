#include "Sandbox/SandboxTestComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Sight/SkirmishSightComponent.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Engine/TargetPoint.h"
#include "Characters/SkirmishProjectile.h"
#include "Map/GeneratedMap.h"
#include "Orders/GroupTargeting.h"
#include "Orders/GroupCommandComponent.h"
#include "Map/MapPath.h"
#include "Components/InputComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/InputSettings.h"
#include "Movement/SkirmishFormation.h"
#include "UI/SkirmishHudState.h"
#include "GameFramework/ProjectileMovementComponent.h"

namespace
{
    // Ticks the world and flies the shots, which bare test worlds do not do.
    void Run(FSkirmishTestWorld& Skirmish, int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Skirmish.Tick(1);
            TArray<ASkirmishProjectile*> Shots;
            for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It) { Shots.Add(*It); }
            for (ASkirmishProjectile* Shot : Shots)
            {
                Shot->FindComponentByClass<UProjectileMovementComponent>()->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
            }
        }
    }

    int32 GroupHp(ASkirmishController* C, int32 Group) { return C->GetMatch()->GetCommands()->GetRoster()->GetHealth(Group); }

    // One Medium group, holding fire, and one enemy Away cm ahead of its anchor.
    ASkirmishCharacter* Face(FSkirmishTestWorld& Skirmish, float Away = 600.f)
    {
        if (!SpawnSpread(Skirmish, TEXT("M1"))) { return nullptr; }
        Skirmish.Controller->GetMatch()->GetCommands()->SetHoldFire(0, true);
        const FVector Anchor = At(Skirmish.Controller, 0);
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Anchor.X + Away, Anchor.Y));
        return Enemy;
    }

    void Defend(ASkirmishController* C, int32 Group)
    {
        C->GetSelection()->ClickRecipient(INDEX_NONE, false);
        C->GetSelection()->ToggleCommandGroup(Group);
        C->GetOrderInput()->StopSelected();
        C->GetSelection()->ToggleCommandGroup(Group);   // the order cleared it
    }
}

ORDER_TEST(FDefendShootsTest, "Orders.Command.DefendShoots")
bool FDefendShootsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,L1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;

    Defend(C, 1);
    TestTrue(TEXT("Defend fires from the spot"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetFireRule() == EFireRule::FromSpot);
    // Behind the group, so that turning to shoot swings the formation round.
    ASkirmishCharacter* Behind = SpawnEnemy(Skirmish, FVector2D(At(C, 1).X - 600.f, At(C, 1).Y));
    TMap<ASkirmishCharacter*, FVector> Stood;
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { Stood.Add(Member, Member->GetActorLocation()); }
    Run(Skirmish, 120);
    TestTrue(TEXT("ranged defenders shoot"), WasAttacked(Skirmish, Behind));
    for (const TPair<ASkirmishCharacter*, FVector>& Member : Stood)
    {
        TestTrue(TEXT("and do not move"), FVector::Dist2D(Member.Key->GetActorLocation(), Member.Value) < 20.0);
    }
    Behind->Destroy();

    Defend(C, 2);
    Skirmish.Tick(30);
    ASkirmishCharacter* Brute = C->GetSelection()->GetGroupAnchor(2);
    const FVector Spot = Brute->GetActorLocation();
    const float Yaw = Brute->GetActorRotation().Yaw;
    // The block's surface 200 cm from the spot.
    ASkirmishCharacter* Near = SpawnEnemy(Skirmish, FVector2D(Spot.X, Spot.Y + 280.f + 0.5f * EnemySizeCm));
    double Farthest = 0.0;
    for (int32 i = 0; i < 18; ++i)
    {
        Skirmish.Tick(10);
        Farthest = FMath::Max(Farthest, FVector::Dist2D(Brute->GetActorLocation(), Spot));
    }
    TestTrue(TEXT("the melee defender steps out"), Farthest > 50.0);
    TestTrue(TEXT("and hits"), WasAttacked(Skirmish, Near));
    TestFalse(TEXT("on its feet"), Brute->bIsCrouched);
    Near->Destroy();
    Skirmish.Tick(180);
    TestTrue(TEXT("then walks back"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 50.0);
    TestTrue(TEXT("faces the way it did"), FMath::Abs(FMath::FindDeltaAngleDegrees(Brute->GetActorRotation().Yaw, Yaw)) < 5.f);
    TestTrue(TEXT("and crouches again"), Brute->bIsCrouched);

    const FVector Settled = Brute->GetActorLocation();
    // Past half its sight, which Defend ignores but Attack takes on: it goes and fights, and comes back once that one is gone.
    FGroupOrder FromHere;
    FromHere.Kind = EGroupOrder::Attack;
    FromHere.Goal = Settled;
    TestTrue(TEXT("attack from here"), C->GetMatch()->GetCommands()->Issue(2, FromHere));
    // The others would bring it down before the Brute got there.
    for (const int32 Other : { 0, 1 }) { C->GetMatch()->GetCommands()->SetHoldFire(Other, true); }
    ASkirmishCharacter* Seen = SpawnEnemy(Skirmish, FVector2D(Settled.X + 800.f, Settled.Y));
    for (int32 i = 0; i < 60 && Brute->GetAttack()->GetAttackedEnemy() != Seen; ++i) { Run(Skirmish, 10); }
    TestTrue(TEXT("an enemy in sight draws it out"), FVector::Dist2D(Brute->GetActorLocation(), Settled) > 400.0);
    TestTrue(TEXT("and is struck by it"), Brute->GetAttack()->GetAttackedEnemy() == Seen);
    Seen->Destroy();
    Skirmish.Tick(600);
    TestTrue(TEXT("back again"), FVector::Dist2D(Brute->GetActorLocation(), Settled) < 50.0);

    const FVector Again = Brute->GetActorLocation();
    ASkirmishCharacter* Far = SpawnEnemy(Skirmish, FVector2D(Again.X + Brute->GetReach().SightCm + 500.f, Again.Y));
    Skirmish.Tick(120);
    TestTrue(TEXT("an enemy past its sight does not"), FVector::Dist2D(Brute->GetActorLocation(), Again) < 20.0);
    TestTrue(TEXT("and it does not swing at it"), Brute->GetAttack()->GetAttackedEnemy() != Far);
    return true;
}

ORDER_TEST(FDefendFormsUpTest, "Orders.Command.DefendFormsUp")
bool FDefendFormsUpTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Defend(C, 1);
    const FVector Goal(400.f, -600.f, At(C, 1).Z);
    const float Yaw = 90.f;
    // Behind the ordered facing and in range all the way, so that turning to shoot would swing the formation.
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Goal.X, Goal.Y - 600.f));
    if (!TestEqual(TEXT("ordered"), C->GetOrderInput()->OrderMoveTo(Goal, Yaw), 1)) { return false; }
    Run(Skirmish, 360);
    TestTrue(TEXT("shooting"), WasAttacked(Skirmish, Enemy));
    const TArray<ASkirmishCharacter*> Members = C->GetSelection()->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Members[0]->GetBodyScale());
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        const FVector Spot = At(C, 1) + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Offsets[i].X, Offsets[i].Y, 0.f));
        const double Off = FVector::Dist2D(Members[i]->GetActorLocation(), Spot);
        TestTrue(FString::Printf(TEXT("follower %d holds its ordered spot (%.0f cm off)"), i, Off), Off < 40.0);
    }
    return true;
}

ORDER_TEST(FSeekEngageTest, "Orders.Command.SeekEngageDistance")
bool FSeekEngageTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1")))) { return false; }
    ASkirmishCharacter* Brute = Skirmish.Controller->GetSelection()->GetGroupAnchor(1);
    const FVector Spot = Brute->GetActorLocation();
    Brute->GetAttack()->SetFireRule(EFireRule::Seek, 500.f);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot.X + 700.f, Spot.Y));
    Skirmish.Tick(60);
    TestTrue(TEXT("an enemy beyond the engage distance is left alone"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 20.0);
    Enemy->SetActorLocation(FVector(Spot.X + 450.f, Spot.Y, Enemy->GetActorLocation().Z));
    Skirmish.Tick(60);
    TestTrue(TEXT("one within it is taken on"), FVector::Dist2D(Brute->GetActorLocation(), Spot) > 100.0);
    return true;
}

ORDER_TEST(FAnchorDiesMidOrderTest, "Orders.Command.AnchorDiesMidOrder")
bool FAnchorDiesMidOrderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ClickRecipient(INDEX_NONE, false);
    C->GetSelection()->ToggleCommandGroup(1);
    const FVector Goal(400.f, -600.f, At(C, 1).Z);
    const float Yaw = 90.f;
    if (!TestEqual(TEXT("ordered"), C->GetOrderInput()->OrderMoveTo(Goal, Yaw), 1)) { return false; }
    // The point ordered is the middle of the formation, so the anchor's spot is ahead of it.
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(C->GetSelection()->GetGroupMembers(1).Num(), SkirmishSpacingCm * C->GetSelection()->GetGroupAnchor(1)->GetBodyScale());
    const FVector2D Middle = FBox2D(Offsets).GetCenter();
    const FVector Spot = Goal - FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Middle.X, Middle.Y, 0.f));
    Skirmish.Tick(30);
    TestTrue(TEXT("still on the way"), FVector::Dist2D(At(C, 1), Spot) > 500.0);
    C->GetSelection()->GetGroupAnchor(1)->Fall();
    Skirmish.Tick(360);
    const TArray<ASkirmishCharacter*> Members = C->GetSelection()->GetGroupMembers(1);
    if (!TestEqual(TEXT("two left"), Members.Num(), 2)) { return false; }
    const double Short = FVector::Dist2D(At(C, 1), Spot);
    TestTrue(FString::Printf(TEXT("the group still arrives (%.0f cm short)"), Short), Short < 60.0);
    for (const ASkirmishCharacter* Member : Members)
    {
        const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(Member->GetActorRotation().Yaw, Yaw));
        TestTrue(FString::Printf(TEXT("facing as ordered (%.0f degrees off)"), Off), Off < 5.f);
    }
    return true;
}

namespace
{
    FGroupOrder Order(EGroupOrder Kind, const FVector& Goal = FVector::ZeroVector, TOptional<float> Yaw = TOptional<float>())
    {
        FGroupOrder Out;
        Out.Kind = Kind; Out.Goal = Goal; Out.Yaw = Yaw;
        return Out;
    }

    FGroupOrder Attack(ASkirmishCharacter* Target)
    {
        FGroupOrder Out;
        Out.Kind = EGroupOrder::AttackTarget; Out.Target = Target;
        return Out;
    }

    bool Is(const ASkirmishController* C, int32 Group, EGroupOrder Kind) { return C->GetMatch()->GetCommands()->GetOrder(Group).Kind == Kind; }
    bool IsGone(const ASkirmishCharacter* Enemy) { return !IsValid(Enemy) || Enemy->IsDead(); }
    // Enough for a few hits.
}

ORDER_TEST(FOrdersTest, "Orders.Command.Orders")
bool FOrdersTest::RunTest(const FString&)
{
    const TCHAR* Team = TEXT("C1,M1,L1,S1");
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, Team))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        for (int32 Group = 0; Group < 4; ++Group) { TestTrue(TEXT("defends where it was put"), Is(C, Group, EGroupOrder::Defend)); }
        TestTrue(TEXT("crouched"), C->GetSelection()->GetGroupAnchor(1)->bIsCrouched);

        // Past an enemy 600 cm off the route and still in range of it at the end.
        const FVector Goal(800.f, -600.f, 0.f);
        TestTrue(TEXT("move"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Move, Goal)));
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(200.f, -1200.f));
        TestTrue(TEXT("moving"), Is(C, 1, EGroupOrder::Move));
        bool bAttackedOnTheWay = false;
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::Move); ++i)
        {
            Run(Skirmish, 1);
            bAttackedOnTheWay |= Is(C, 1, EGroupOrder::Move) && WasAttacked(Skirmish, Enemy);
        }
        TestFalse(TEXT("a move does not attack"), bAttackedOnTheWay);
        TestTrue(TEXT("then defends"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("at the goal"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
        Run(Skirmish, 180);
        TestTrue(TEXT("and shoots"), WasAttacked(Skirmish, Enemy));
    }
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, Team))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const FVector Goal(1200.f, -600.f, 0.f);
        TestTrue(TEXT("attack-move"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, Goal, 90.f)));
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(900.f, -1100.f));
        for (int32 i = 0; i < 1200 && !WasAttacked(Skirmish, Enemy); ++i) { Run(Skirmish, 1); }
        TestTrue(TEXT("ranged: the enemy is attacked"), WasAttacked(Skirmish, Enemy));
        TestTrue(TEXT("having stopped short of the goal"), FVector::Dist2D(At(C, 1), Goal) > 500.0);
        TestTrue(TEXT("and the order goes on"), Is(C, 1, EGroupOrder::AttackMove));
        Enemy->Fall();   // blows do no damage yet
        Run(Skirmish, 480);
        TestTrue(TEXT("then it arrives"), FVector::Dist2D(At(C, 1), Goal) < 100.0);
        TestTrue(TEXT("and attacks from there"), Is(C, 1, EGroupOrder::Attack));
        TestEqual(TEXT("facing as ordered"), C->GetSelection()->GetGroupAnchor(1)->GetActorRotation().Yaw, 90.0, 5.0);
    }
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, Team))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetCommands()->SetHoldFire(3, true);
        const FVector Goal(1000.f, 0.f, 0.f);
        ASkirmishCharacter* Aside = SpawnEnemy(Skirmish, FVector2D(200.f, 1500.f));
        TestTrue(TEXT("melee attack-move"), C->GetMatch()->GetCommands()->Issue(2, Order(EGroupOrder::AttackMove, Goal)));
        double Strayed = 0.0;
        for (int32 i = 0; i < 1200 && Is(C, 2, EGroupOrder::AttackMove); ++i)
        {
            Run(Skirmish, 1);
            Strayed = FMath::Max(Strayed, FMath::Abs(At(C, 2).Y));
        }
        TestTrue(FString::Printf(TEXT("an enemy 15 m aside is ignored (strayed %.0f cm)"), Strayed), Strayed < 50.0);
        TestTrue(TEXT("and the goal reached"), FVector::Dist2D(At(C, 2), Goal) < 100.0);
        TestFalse(TEXT("unhurt"), WasAttacked(Skirmish, Aside));

        const FVector Back(-600.f, 0.f, 0.f);
        ASkirmishCharacter* Close = SpawnEnemy(Skirmish, FVector2D(200.f, 500.f));
        C->GetMatch()->GetCommands()->Issue(2, Order(EGroupOrder::AttackMove, Back));
        for (int32 i = 0; i < 1800 && !WasAttacked(Skirmish, Close); ++i) { Run(Skirmish, 1); }
        TestTrue(TEXT("one 5 m aside is attacked"), WasAttacked(Skirmish, Close));
        Close->Fall();
        for (int32 i = 0; i < 1800 && Is(C, 2, EGroupOrder::AttackMove); ++i) { Run(Skirmish, 1); }
        TestTrue(TEXT("before it arrives"), FVector::Dist2D(At(C, 2), Back) < 100.0);
    }
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, Team))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        ASkirmishCharacter* Target = SpawnEnemy(Skirmish, FVector2D(900.f, 0.f));
        C->GetMatch()->GetCommands()->SetHoldFire(1, true);
        C->GetMatch()->GetCommands()->SetHoldFire(3, true);
        TestTrue(TEXT("attack target"), C->GetMatch()->GetCommands()->Issue(2, Attack(Target)));
        for (int32 i = 0; i < 1200 && !WasAttacked(Skirmish, Target); ++i) { Run(Skirmish, 1); }
        TestTrue(TEXT("attacked"), WasAttacked(Skirmish, Target));
        Target->Fall();
        Run(Skirmish, 30);
        TestTrue(TEXT("then attacks from there"), Is(C, 2, EGroupOrder::Attack));
        const FVector Ended = At(C, 2);
        TestTrue(TEXT("away from where it began"), Ended.X > 0.0);
        Run(Skirmish, 90);
        TestTrue(TEXT("where it stands"), FVector::Dist2D(At(C, 2), Ended) < 20.0);
        TestFalse(TEXT("on its feet"), C->GetSelection()->GetGroupAnchor(2)->bIsCrouched);
        TestFalse(TEXT("a dead target is refused"), C->GetMatch()->GetCommands()->Issue(2, Attack(nullptr)));
    }
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, Team))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetCommands()->SetHoldFire(1, true);
        TestTrue(TEXT("holding fire"), C->GetMatch()->GetCommands()->IsHoldingFire(1));
        // Nor may the others, who would go for an enemy they see.
        for (const int32 Other : { 0, 2, 3 }) { C->GetMatch()->GetCommands()->SetHoldFire(Other, true); }
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(100.f, -900.f));
        Run(Skirmish, 180);
        TestFalse(TEXT("no shot on hold fire"), WasAttacked(Skirmish, Enemy));
        C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, FVector(0.f, -600.f, 0.f)));
        C->GetMatch()->GetCommands()->SetHoldFire(1, true);   // the attack order ended it
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::AttackMove); ++i) { Run(Skirmish, 1); }
        TestTrue(TEXT("it goes straight through"), FVector::Dist2D(At(C, 1), FVector(0.f, -600.f, 0.f)) < 100.0);
        TestFalse(TEXT("still no shot"), WasAttacked(Skirmish, Enemy));
        C->GetMatch()->GetCommands()->SetHoldFire(1, false);
        Run(Skirmish, 180);
        TestTrue(TEXT("shoots once released"), WasAttacked(Skirmish, Enemy));
    }
    return true;
}

// Seen over a low wall but out of a melee unit's reach: it must not stand there for good.
ORDER_TEST(FAttackMovePassesTest, "Orders.Command.AttackMovePassesUnreachable")
bool FAttackMovePassesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FVector2D Middle(200.f, -1000.f);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, Middle);
    for (const float Side : { -1.f, 1.f })
    {
        SpawnWall(Skirmish.World, FVector(Middle.X + Side * 200.f, Middle.Y, 40.f), FVector(0.2f, 4.2f, 0.8f));
        SpawnWall(Skirmish.World, FVector(Middle.X, Middle.Y + Side * 200.f, 40.f), FVector(4.2f, 0.2f, 0.8f));
    }
    const FVector Goal(1200.f, -600.f, 0.f);
    TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, Goal)));
    bool bTookOn = false;
    for (int32 i = 0; i < 40 * 60 && Is(C, 1, EGroupOrder::AttackMove); ++i)
    {
        Run(Skirmish, 1);
        bTookOn |= C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetAttackTarget() == Enemy;
    }
    TestTrue(TEXT("tried"), bTookOn);
    TestFalse(TEXT("could not reach it"), WasAttacked(Skirmish, Enemy));
    TestTrue(TEXT("and went on to the goal"), FVector::Dist2D(At(C, 1), Goal) < 100.0);
    return true;
}

ORDER_TEST(FAnchorDiesDefendingTest, "Orders.Command.AnchorDiesDefending")
bool FAnchorDiesDefendingTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FVector Goal(0.f, -600.f, 0.f);
    TestTrue(TEXT("defend there"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Defend, Goal, 90.f)));
    Skirmish.Tick(300);
    TestTrue(TEXT("went there"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
    C->GetSelection()->GetGroupAnchor(1)->Fall();
    Skirmish.Tick(240);
    TestTrue(TEXT("the next in line holds the spot"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
    TestTrue(TEXT("still defending"), Is(C, 1, EGroupOrder::Defend));
    for (const ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { TestEqual(TEXT("facing as ordered"), Member->GetActorRotation().Yaw, 90.0, 5.0); }

    // An attack and an attack-move go on too.
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(1700.f, -600.f));
    TestTrue(TEXT("attack"), C->GetMatch()->GetCommands()->Issue(1, Attack(Enemy)));
    Skirmish.Tick(10);
    C->GetSelection()->GetGroupAnchor(1)->Fall();
    Skirmish.Tick(10);
    TestTrue(TEXT("the attack goes on"), Is(C, 1, EGroupOrder::AttackTarget) && C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget() == Enemy);
    return true;
}

// Whatever changes the rule, a unit's posture fits it: one called off while it was out of its post crouches again.
ORDER_TEST(FPostureTest, "Orders.Command.PostureFollowsTheRule")
bool FPostureTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Defend, At(C, 1)));
    ASkirmishCharacter* Brute = C->GetSelection()->GetGroupAnchor(1);
    const FVector Spot = Brute->GetActorLocation();
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot.X, Spot.Y + 320.f));
    Skirmish.Tick(60);
    TestFalse(TEXT("out of its post it stands"), Brute->bIsCrouched);
    Enemy->Destroy();
    Brute->GetAttack()->SetFireRule(EFireRule::FromSpot);
    Skirmish.Tick(30);
    TestTrue(TEXT("called off, it crouches"), Brute->bIsCrouched);
    Brute->GetAttack()->SetFireRule(EFireRule::Seek);
    Skirmish.Tick(30);
    TestFalse(TEXT("a hunter stands"), Brute->bIsCrouched);

    // Holding fire calls it back.
    C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Defend, Spot));
    Skirmish.Tick(120);
    SpawnEnemy(Skirmish, FVector2D(Spot.X, Spot.Y + 320.f));
    Skirmish.Tick(60);
    TestTrue(TEXT("out again"), FVector::Dist2D(Brute->GetActorLocation(), Spot) > 50.0);
    C->GetMatch()->GetCommands()->SetHoldFire(1, true);
    Skirmish.Tick(120);
    TestTrue(TEXT("back at its spot"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 60.0);
    TestTrue(TEXT("crouched there"), Brute->bIsCrouched);
    return true;
}

ORDER_TEST(FControlledOrdersTest, "Orders.Command.ControlledTakesOrders")
bool FControlledOrdersTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FVector Goal(800.f, -600.f, 0.f);
    TestTrue(TEXT("the controlled group takes one"), C->GetMatch()->GetCommands()->Issue(0, Order(EGroupOrder::Move, Goal)));
    TestFalse(TEXT("one that does not exist does not"), C->GetMatch()->GetCommands()->Issue(7, Order(EGroupOrder::Move, Goal)));
    TestTrue(TEXT("another does"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Move, Goal)));
    Skirmish.Tick(30);
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("taking control keeps the walk"), C->GetSelection()->GetGroupAnchor(1)->GetMover()->HasMoveOrder());
    C->GetMatch()->GetCommands()->TakeControlledInHand();
    TestFalse(TEXT("X ends it"), C->GetSelection()->GetGroupAnchor(1)->GetMover()->HasMoveOrder());
    C->GetSelection()->SelectGroup(0);
    TestTrue(TEXT("let go, it defends"), Is(C, 1, EGroupOrder::Defend));
    const FVector Left = At(C, 1);
    Skirmish.Tick(120);
    TestTrue(TEXT("where it stands"), FVector::Dist2D(At(C, 1), Left) < 20.0);
    FGroupOrder Follow = Order(EGroupOrder::Follow);
    Follow.Leader = 2;
    TestTrue(TEXT("follow"), C->GetMatch()->GetCommands()->Issue(1, Follow));
    Follow.Leader = 1;
    TestFalse(TEXT("no ring of followers"), C->GetMatch()->GetCommands()->Issue(2, Follow));
    TestFalse(TEXT("nor itself"), C->GetMatch()->GetCommands()->Issue(1, Follow));
    C->GetMatch()->GetCommands()->Hold();
    TestFalse(TEXT("held, the controlled group is only placed"), C->GetMatch()->GetCommands()->Issue(0, Order(EGroupOrder::Move, Goal)));
    return true;
}

namespace
{
    // The team as a match spawns it, on the flat arena with no enemies.
    bool SpawnFresh(FSkirmishTestWorld& Skirmish, const TCHAR* Text)
    {
        if (!Skirmish.IsReady()) { return false; }
        for (TActorIterator<ASkirmishCharacter> It(Skirmish.World); It; ++It) { It->Destroy(); }
        SpawnCodes(Skirmish, Text);
        RemoveEnemies(Skirmish);
        Skirmish.Tick(300);
        return Skirmish.Controller->GetSelection()->GetGroupCount() == ExpectedGroups(Text);
    }

    // Moves the whole group by hand and has it defend there.
    void Place(ASkirmishController* C, int32 Group, const FVector2D& Where)
    {
        MoveGroupTo(C->GetMatch()->GetCommands(), Group, Where);
        C->GetMatch()->GetCommands()->Issue(Group, Order(EGroupOrder::Defend, C->GetSelection()->GetGroupAnchor(Group)->GetActorLocation()));
    }

    bool Follows(const ASkirmishController* C, int32 Group, int32 Leader)
    {
        return Is(C, Group, EGroupOrder::Follow) && C->GetMatch()->GetCommands()->GetOrder(Group).Leader == Leader;
    }
}

ORDER_TEST(FFollowTest, "Orders.Command.Follow")
bool FFollowTest::RunTest(const FString&)
{
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        TestEqual(TEXT("the Commander's group"), C->GetSelection()->GetCommanderGroup(), 0);
        TestTrue(TEXT("group 1 follows the Commander after spawn"), Follows(C, 1, 0));
        TestTrue(TEXT("so does group 2"), Follows(C, 2, 0));
        TestTrue(TEXT("the Commander defends"), Is(C, 0, EGroupOrder::Defend));
        TestTrue(TEXT("fire from the spot"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetFireRule() == EFireRule::FromSpot);

        C->GetSelection()->SelectGroup(2);
        const FVector Goal = At(C, 0) + FVector(800.f, 0.f, 0.f);
        TestTrue(TEXT("the Commander is sent on"), C->GetMatch()->GetCommands()->Issue(0, Order(EGroupOrder::Move, Goal)));
        Skirmish.Tick(480);
        const double Follower = FVector::Dist2D(At(C, 1), At(C, 0));
        const double Left = FVector::Dist2D(At(C, 2), At(C, 0));
        TestTrue(FString::Printf(TEXT("the follower keeps up (%.0f against %.0f cm)"), Follower, Left), Follower < Left - 300.0);

        // F is the Commander, whoever is controlled.
        C->GetSelection()->ClickRecipient(1, false);
        C->GetOrderInput()->StopSelected();
        C->GetSelection()->ClickRecipient(1, false);
        C->GetOrderInput()->FollowCommander();
        TestTrue(TEXT("F follows the Commander"), Follows(C, 1, 0));
        TestEqual(TEXT("which is not a named group"), C->GetOrderInput()->GetFollowLeader(1), static_cast<int32>(INDEX_NONE));

        C->GetSelection()->GetGroupAnchor(0)->Fall();
        Skirmish.Tick(5);
        TestEqual(TEXT("no Commander"), C->GetSelection()->GetCommanderGroup(), static_cast<int32>(INDEX_NONE));
        TestTrue(TEXT("a lost leader means defend"), Is(C, 1, EGroupOrder::Defend));
        TestEqual(TEXT("the player is told"), C->GetNotices()->GetNotice(), FString(TEXT("The Commander is lost")));
        Skirmish.Tick(200);
        TestTrue(TEXT("once"), C->GetNotices()->GetNotice().IsEmpty());
        C->GetSelection()->ClickRecipient(1, false);
        C->GetOrderInput()->FollowCommander();
        TestTrue(TEXT("F has nobody to follow"), Is(C, 1, EGroupOrder::Defend));
        TestFalse(TEXT("and says so"), C->GetNotices()->GetNotice().IsEmpty());
    }
    for (const TCHAR* Team : { TEXT("C1,M1"), TEXT("C1,L1") })
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, Team))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetCommands()->SetHoldFire(0, true);
        const bool bMelee = !C->GetSelection()->GetGroupAnchor(1)->GetReach().bShoots;
        TMap<ASkirmishCharacter*, FVector> Stood;
        for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { Stood.Add(Member, Member->GetActorLocation()); }
        // Behind the group. For the melee unit: out of its reach but near enough for a defender to step out to.
        const FVector Spot = At(C, 1);
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot.X - (bMelee ? 0.f : 600.f), Spot.Y + (bMelee ? 260.f : 0.f)));
        Run(Skirmish, 180);
        TestTrue(TEXT("still following"), Follows(C, 1, 0));
        if (!bMelee) { TestTrue(TEXT("a follower shoots"), WasAttacked(Skirmish, Enemy)); }
        for (const TPair<ASkirmishCharacter*, FVector>& Member : Stood)
        {
            const double Moved = FVector::Dist2D(Member.Key->GetActorLocation(), Member.Value);
            TestTrue(FString::Printf(TEXT("%s: without leaving its spot (%.0f cm)"), Team, Moved), Moved < 20.0);
        }
    }
    return true;
}

// Whatever the mix, the groups behind the Commander have room of their own, and one leaving moves nobody across.
ORDER_TEST(FFollowSlotsTest, "Orders.Command.FollowSlots")
bool FFollowSlotsTest::RunTest(const FString&)
{
    for (const TCHAR* Team : { TEXT("C1,S1,M1,L1"), TEXT("C1,L1,M1,S1"), TEXT("S1,M1,C1,L1,S1"), TEXT("C1,S1,M1,L1,S1,M1,L1,S1"),
        TEXT("C1,L1,L1,M1,M1,S1,S1,M1"), TEXT("C1,S7"), TEXT("C1,M7") })
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, Team))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const int32 Leader = C->GetSelection()->GetCommanderGroup();
        FGroupOrder Follow = Order(EGroupOrder::Follow);
        Follow.Leader = Leader;
        for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group) { if (Group != Leader) { C->GetMatch()->GetCommands()->Issue(Group, Follow); } }

        // Every assigned spot in the Commander's frame, with the body's radius as Z.
        const auto Check = [&](const FString& What)
        {
            TArray<TPair<int32, FVector>> Spots;
            Spots.Emplace(Leader, FVector(0.0, 0.0, C->GetSelection()->GetGroupAnchor(Leader)->GetCapsuleComponent()->GetScaledCapsuleRadius()));
            for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
            {
                if (!Follows(C, Group, Leader)) { continue; }
                const TArray<ASkirmishCharacter*> Members = C->GetSelection()->GetGroupMembers(Group);
                for (const ASkirmishCharacter* Member : Members)
                {
                    const FVector2D Spot = Members[0]->GetMover()->GetFollowOffset() + (Member == Members[0] ? FVector2D::ZeroVector : Member->GetMover()->GetFollowOffset());
                    Spots.Emplace(Group, FVector(Spot.X, Spot.Y, Member->GetCapsuleComponent()->GetScaledCapsuleRadius()));
                }
            }
            double Least = TNumericLimits<double>::Max();
            for (const TPair<int32, FVector>& A : Spots)
            {
                for (const TPair<int32, FVector>& B : Spots)
                {
                    if (A.Key < B.Key) { Least = FMath::Min(Least, FVector::Dist2D(A.Value, B.Value) - A.Value.Z - B.Value.Z); }
                }
            }
            TestTrue(FString::Printf(TEXT("%s: %s, groups keep apart (%.0f cm)"), Team, *What, Least), Least >= 50.0);
        };
        Check(TEXT("all following"));
        for (int32 Gone = 0; Gone < C->GetSelection()->GetGroupCount(); ++Gone)
        {
            if (Gone == Leader) { continue; }
            TMap<int32, double> Before;
            for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group) { Before.Add(Group, C->GetSelection()->GetGroupAnchor(Group)->GetMover()->GetFollowOffset().Y); }
            C->GetMatch()->GetCommands()->Issue(Gone, Order(EGroupOrder::Defend, At(C, Gone)));
            for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
            {
                if (Group == Gone || Group == Leader) { continue; }
                TestTrue(FString::Printf(TEXT("%s: group %d keeps its side without %d"), Team, Group, Gone),
                    C->GetSelection()->GetGroupAnchor(Group)->GetMover()->GetFollowOffset().Y * Before[Group] > 0.0);
            }
            Check(FString::Printf(TEXT("without %d"), Gone));
            C->GetMatch()->GetCommands()->Issue(Gone, Follow);
        }
    }
    return true;
}

// A melee group on an attack order turns on whatever it sees, not only what is close to its way.
ORDER_TEST(FAttackMoveSeesTest, "Orders.Command.AttackMoveEngagesInSight")
bool FAttackMoveSeesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,S1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->GetCommands()->SetHoldFire(0, true);
    const FVector Start = At(C, 1);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Start.X + 500.f, Start.Y + 1500.f));
    TestTrue(TEXT("sent"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, Start + FVector(2000.f, 0.f, 0.f))));
    for (int32 i = 0; i < 90 && !WasAttacked(Skirmish, Enemy); ++i) { Run(Skirmish, 10); }
    TestTrue(TEXT("it turns aside and strikes"), WasAttacked(Skirmish, Enemy));
    return true;
}

ORDER_TEST(FScoutTest, "Orders.Command.Scout")
bool FScoutTest::RunTest(const FString&)
{
    const auto Sightings = [](const ASkirmishController* C) { return C->GetMatch()->GetCommands()->GetSightings(); };
    // From Follow, an enemy comes into view ahead of it.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetSight()->bRevealAll = false;
        C->GetMatch()->GetCommands()->SetHoldFire(0, true);
        const FVector Start = At(C, 1);
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Start.X + 3500.f, Start.Y));
        TestTrue(TEXT("scout"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Scout, FVector(Start.X + 1500.f, Start.Y, 0.f))));
        TestTrue(TEXT("scouting"), Is(C, 1, EGroupOrder::Scout) && C->GetSelection()->GetGroupAnchor(1)->GetMover()->HasMoveOrder());
        TestTrue(TEXT("without firing"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetFireRule() == EFireRule::None);
        C->GetMatch()->GetSight()->Refresh(0.f);
        TestFalse(TEXT("nobody sees it yet"), Enemy->IsSeen());
        Enemy->SetActorLocation(FVector(Start.X + 1500.f, Start.Y, Enemy->GetActorLocation().Z));
        Run(Skirmish, 10);
        TestTrue(TEXT("follows again"), Follows(C, 1, 0));
        if (!TestEqual(TEXT("one sighting"), Sightings(C).Num(), 1)) { return false; }
        TestTrue(TEXT("at the enemy"), FVector::Dist2D(Sightings(C)[0].At, Enemy->GetActorLocation()) <= 1.0);
        TestEqual(TEXT("by the scout"), Sightings(C)[0].Group, 1);
        TestEqual(TEXT("the player is told"), C->GetNotices()->GetNotice(), FString(TEXT("Group 1: enemy sighted")));
        TestEqual(TEXT("now"), Sightings(C)[0].Time, Skirmish.World->GetTimeSeconds(), 0.2);
    }
    // One the Team already sees is no news.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetSight()->bRevealAll = false;
        C->GetMatch()->GetCommands()->SetHoldFire(0, true);
        const FVector Start = At(C, 1);
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Start.X + 1500.f, Start.Y + 600.f));
        TestTrue(TEXT("seen before"), Enemy->IsSeen());
        C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Scout, FVector(Start.X + 800.f, Start.Y, 0.f)));
        Run(Skirmish, 60);
        TestTrue(TEXT("scouts on"), Is(C, 1, EGroupOrder::Scout) && Sightings(C).Num() == 0);
    }
    // Hit by one too far for it to see.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetSight()->bRevealAll = false;
        const FVector Start = At(C, 1);
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Start.X + 3000.f, Start.Y));
        // A pine beside it, or the Commander would see it.
        ATargetPoint* Pine = Skirmish.World->SpawnActor<ATargetPoint>(Enemy->GetActorLocation() + FVector(0.f, 120.f, 0.f), FRotator::ZeroRotator);
        Pine->Tags.Add(TEXT("SkirmishPine"));
        C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 1);   // before the order: not this scout's contact
        TestTrue(TEXT("sent"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Scout, FVector(Start.X, Start.Y + 300.f, 0.f))));
        Run(Skirmish, 2);
        TestTrue(TEXT("still scouting"), Is(C, 1, EGroupOrder::Scout));
        C->GetMatch()->GetSight()->Refresh(0.f);
        TestFalse(TEXT("out of sight"), Enemy->IsSeen());
        C->GetMatch()->GetSight()->NoteAttack(1, 0);
        C->GetMatch()->GetSight()->Refresh(0.f);
        TestTrue(TEXT("seen as it attacks"), Enemy->IsSeen());
        C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 1);
        Skirmish.Tick(1);
        if (!TestEqual(TEXT("marked"), Sightings(C).Num(), 1)) { return false; }
        TestTrue(TEXT("at the attacker"), Sightings(C)[0].bEnemySeen && FVector::Dist2D(Sightings(C)[0].At, Enemy->GetActorLocation()) <= 1.0);
    }
    // From Defend, out of sight range at the start: it walks up, never fires and goes back to its post.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        C->GetMatch()->GetCommands()->SetHoldFire(0, true);
        Place(C, 1, FVector2D(-1800.f, -600.f));
        Skirmish.Tick(30);
        const FVector Post = At(C, 1);
        C->GetMatch()->GetSight()->bRevealAll = false;
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(1400.f, -600.f));
        // A pine beside it, so that only a scout coming close finds it.
        Skirmish.World->SpawnActor<ATargetPoint>(Enemy->GetActorLocation() + FVector(0.f, 120.f, 0.f), FRotator::ZeroRotator)->Tags.Add(TEXT("SkirmishPine"));
        const FGroupOrder Ahead = Order(EGroupOrder::Scout, FVector(1000.f, -600.f, 0.f));
        TestTrue(TEXT("scout"), C->GetMatch()->GetCommands()->Issue(1, Ahead));
        Run(Skirmish, 30);
        TestTrue(TEXT("nothing seen yet"), Is(C, 1, EGroupOrder::Scout) && Sightings(C).Num() == 0);
        // Told again: what it goes back to is still the defence.
        TestTrue(TEXT("scout again"), C->GetMatch()->GetCommands()->Issue(1, Ahead));
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::Scout); ++i) { Run(Skirmish, 1); }
        TestTrue(TEXT("defends again"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("having gone forward"), At(C, 1).X - Post.X > 300.0);
        TestEqual(TEXT("one sighting"), Sightings(C).Num(), 1);
        TestFalse(TEXT("never fired"), WasAttacked(Skirmish, Enemy));
        Run(Skirmish, 360);
        TestTrue(TEXT("back at its post"), FVector::Dist2D(At(C, 1), Post) < 150.0);
    }
    // No contact.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const FVector Goal = At(C, 1) + FVector(1200.f, 0.f, 0.f);
        C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Scout, Goal));
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::Scout); ++i) { Skirmish.Tick(1); }
        TestTrue(TEXT("arrives and defends"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("there"), FVector::Dist2D(At(C, 1), Goal) < 60.0);
        TestEqual(TEXT("nothing to report"), Sightings(C).Num(), 0);
    }
    // The order held before can no longer be carried out: its leader now follows the scout.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        FGroupOrder Behind = Order(EGroupOrder::Follow);
        Behind.Leader = 2;
        C->GetMatch()->GetCommands()->Issue(1, Behind);
        C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Scout, At(C, 1) + FVector(1200.f, 0.f, 0.f)));
        Behind.Leader = 1;
        TestTrue(TEXT("its old leader follows the scout"), C->GetMatch()->GetCommands()->Issue(2, Behind));
        C->GetMatch()->GetCommands()->GetRoster()->DamageGroup(1, 1);
        Skirmish.Tick(1);
        TestTrue(TEXT("no ring of followers: it defends"), Is(C, 1, EGroupOrder::Defend));
    }
    return true;
}

ORDER_TEST(FNumbersTest, "Orders.Command.Numbers")
bool FNumbersTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    // The Commander is group 0 and has no number.
    if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const auto Chosen = [C](std::initializer_list<int32> Groups) { return C->GetSelection()->GetRecipients() == TArray<int32>(Groups); };
    const int32 None = INDEX_NONE;

    TestEqual(TEXT("a match starts as the Commander"), C->GetSelection()->GetActiveGroup(), 0);
    TestEqual(TEXT("1"), C->GetSelection()->GroupForNumber(1), 1);
    TestEqual(TEXT("2"), C->GetSelection()->GroupForNumber(2), 2);
    TestEqual(TEXT("3"), C->GetSelection()->GroupForNumber(3), 3);
    TestEqual(TEXT("no fourth"), C->GetSelection()->GroupForNumber(4), None);
    TestEqual(TEXT("0 is no group"), C->GetSelection()->GroupForNumber(0), None);
    TestEqual(TEXT("the Commander has no number"), C->GetSelection()->NumberForGroup(0), 0);
    TestEqual(TEXT("the last group"), C->GetSelection()->NumberForGroup(3), 3);

    C->GetSelection()->TapNumber(2, false, 0.0);
    TestTrue(TEXT("a tap selects"), Chosen({ 2 }));
    TestEqual(TEXT("control unchanged"), C->GetSelection()->GetActiveGroup(), 0);
    C->GetSelection()->TapNumber(1, true, 1.0);
    TestTrue(TEXT("Shift adds"), Chosen({ 1, 2 }));
    C->GetSelection()->TapNumber(1, true, 1.1);
    TestTrue(TEXT("Shift removes"), Chosen({ 2 }));
    TestEqual(TEXT("Shift twice takes nobody over"), C->GetSelection()->GetActiveGroup(), 0);
    C->GetSelection()->TapNumber(1, false, 1.2);
    TestEqual(TEXT("nor does a tap after Shift"), C->GetSelection()->GetActiveGroup(), 0);
    C->GetSelection()->TapNumber(0, false, 2.0);
    TestTrue(TEXT("0 selects all but the Commander"), Chosen({ 1, 2, 3 }));

    C->GetSelection()->TapNumber(2, false, 10.0);
    C->GetSelection()->TapNumber(2, false, 10.4);
    TestEqual(TEXT("two slow taps only select"), C->GetSelection()->GetActiveGroup(), 0);
    TestTrue(TEXT("still selected"), Chosen({ 2 }));
    C->GetSelection()->TapNumber(2, false, 20.0);
    C->GetSelection()->TapNumber(3, false, 20.1);
    C->GetSelection()->TapNumber(2, false, 20.2);
    TestEqual(TEXT("another number in between breaks the double tap"), C->GetSelection()->GetActiveGroup(), 0);

    C->GetSelection()->TapNumber(2, false, 30.0);
    C->GetSelection()->TapNumber(2, false, 30.2);
    TestEqual(TEXT("a double tap takes control"), C->GetSelection()->GetActiveGroup(), 2);
    TestTrue(TEXT("its anchor possessed"), C->GetPawn() == C->GetSelection()->GetGroupAnchor(2));
    TestEqual(TEXT("selection empty"), C->GetSelection()->GetRecipients().Num(), 0);
    TestTrue(TEXT("the Commander defends"), Is(C, 0, EGroupOrder::Defend));
    TestTrue(TEXT("where it was left"), FVector::Dist2D(C->GetMatch()->GetCommands()->GetOrder(0).Goal, At(C, 0)) < 1.0);
    C->GetSelection()->TapNumber(2, false, 31.0);
    TestEqual(TEXT("the controlled group cannot be selected"), C->GetSelection()->GetRecipients().Num(), 0);
    C->GetSelection()->TapNumber(0, false, 32.0);
    TestTrue(TEXT("0 skips the controlled group and the Commander"), Chosen({ 1, 3 }));

    // Click, box and the wheel skip the Commander too.
    C->GetSelection()->ClickRecipient(0, false);
    TestTrue(TEXT("a click on the Commander does nothing"), Chosen({ 1, 3 }));
    C->GetSelection()->ClickRecipient(0, true);
    C->GetSelection()->ToggleCommandGroup(0);
    TestTrue(TEXT("nor can it be added"), Chosen({ 1, 3 }));
    C->GetSelection()->BoxRecipients({ 0, 1 }, false);
    TestTrue(TEXT("a box skips it"), Chosen({ 1 }));
    const auto Flat = [](const FVector& W, FVector2D& S) { S = FVector2D(W); return true; };
    TestTrue(TEXT("and does not list it"), C->GetSelection()->GroupsInBox(FBox2D(FVector2D(-5000, -5000), FVector2D(5000, 5000)), Flat) == TArray<int32>({ 1, 3 }));

    C->GetSelection()->GetGroupAnchor(2)->SetActorLocation(C->GetSelection()->GetGroupAnchor(2)->GetActorLocation() + FVector(300.f, 0.f, 0.f));
    const FVector Stood = At(C, 2);
    C->GetSelection()->TakeCommander();
    TestEqual(TEXT("Tab takes the Commander"), C->GetSelection()->GetActiveGroup(), 0);
    TestTrue(TEXT("the group left defends"), Is(C, 2, EGroupOrder::Defend));
    TestTrue(TEXT("where it stands"), FVector::Dist2D(C->GetMatch()->GetCommands()->GetOrder(2).Goal, Stood) < 1.0);

    C->GetSelection()->ClickRecipient(1, false);
    C->GetSelection()->TapNumber(7, false, 40.0);
    C->GetSelection()->TapNumber(7, false, 40.1);
    TestTrue(TEXT("a number with no group changes nothing"), C->GetSelection()->GetActiveGroup() == 0 && Chosen({ 1 }));
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(3)) { Member->Destroy(); }
    Skirmish.Tick(5);
    C->GetSelection()->TapNumber(3, false, 50.0);
    C->GetSelection()->TapNumber(3, false, 50.1);
    TestTrue(TEXT("nor does a wiped group"), C->GetSelection()->GetActiveGroup() == 0 && Chosen({ 1 }));

    C->GetSelection()->TapNumber(2, false, 60.0);
    C->GetSelection()->TapNumber(2, false, 60.1);
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(2)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestEqual(TEXT("the controlled group wiped out: back to the Commander"), C->GetSelection()->GetActiveGroup(), 0);

    C->GetSelection()->TapNumber(1, false, 70.0);
    C->GetSelection()->TapNumber(1, false, 70.1);
    C->GetSelection()->GetGroupAnchor(0)->Fall();
    Skirmish.Tick(5);
    TestEqual(TEXT("numbers stay without the Commander"), C->GetSelection()->GroupForNumber(2), 2);
    TestEqual(TEXT("as before"), C->GetSelection()->NumberForGroup(0), 0);
    C->GetSelection()->TakeCommander();
    TestEqual(TEXT("Tab keeps control"), C->GetSelection()->GetActiveGroup(), 1);
    TestFalse(TEXT("and says why"), C->GetNotices()->GetNotice().IsEmpty());
    return true;
}

// The keys themselves: 0-7 and Tab are bound, and the old selection keys are not.
ORDER_TEST(FNumberKeysTest, "Orders.Command.NumberKeys")
bool FNumberKeysTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    // The engine has set the input up by now; a second set-up would bind every key twice.
    if (!TestNotNull(TEXT("input"), C->InputComponent.Get())) { return false; }
    const auto Press = [C](const FKey& Key)
    {
        int32 Bound = 0;
        for (FInputKeyBinding& Binding : C->InputComponent->KeyBindings)
        {
            if (Binding.Chord.Key == Key && Binding.KeyEvent == IE_Pressed) { Binding.KeyDelegate.Execute(Key); ++Bound; }
        }
        return Bound;
    };
    for (const FKey& Key : { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Tab })
    {
        TestEqual(Key.ToString() + TEXT(" is bound once"), Press(Key), 1);
    }
    for (const FKey& Key : { EKeys::Eight, EKeys::Nine }) { TestEqual(Key.ToString() + TEXT(" is free"), Press(Key), 0); }
    // R restarts a unit sandbox fight; in a match it does nothing.
    const FVector Stood = C->GetSelection()->GetGroupAnchor(1)->GetActorLocation();
    TestEqual(TEXT("R is bound once"), Press(EKeys::R), 1);
    TestTrue(TEXT("R does nothing in a match"), !C->GetSandbox()->IsSandboxTest() && C->GetSelection()->GetGroupAnchor(1)->GetActorLocation() == Stood);
    for (const FInputActionKeyMapping& Mapping : GetDefault<UInputSettings>()->GetActionMappings())
    {
        TestFalse(Mapping.ActionName.ToString() + TEXT(" is gone"), Mapping.ActionName.ToString().StartsWith(TEXT("Select")) && Mapping.Key.IsDigital() && !Mapping.Key.IsGamepadKey());
    }

    Skirmish.Tick(200);   // the notices of those presses are gone
    Press(EKeys::Zero);
    TestEqual(TEXT("0 selects both"), C->GetSelection()->GetRecipients().Num(), 2);
    Press(EKeys::Two);
    TestTrue(TEXT("2 selects the second"), C->GetSelection()->GetRecipients() == TArray<int32>({ 2 }));
    Press(EKeys::Two);
    TestEqual(TEXT("twice takes it"), C->GetSelection()->GetActiveGroup(), 2);
    Press(EKeys::Tab);
    TestEqual(TEXT("Tab returns"), C->GetSelection()->GetActiveGroup(), 0);
    TestTrue(TEXT("without a word"), C->GetNotices()->GetNotice().IsEmpty());
    Press(EKeys::One);
    Press(EKeys::Tab);
    TestEqual(TEXT("Tab as the Commander stays"), C->GetSelection()->GetActiveGroup(), 0);
    TestEqual(TEXT("and says so"), C->GetNotices()->GetNotice(), FString(TEXT("You already control the Commander")));
    TestTrue(TEXT("keeping the selection"), C->GetSelection()->GetRecipients() == TArray<int32>({ 1 }));
    Press(EKeys::Two);
    Press(EKeys::Two);
    TestEqual(TEXT("off to another group"), C->GetSelection()->GetActiveGroup(), 2);
    TestTrue(TEXT("which ends that notice"), C->GetNotices()->GetNotice().IsEmpty());
    return true;
}

namespace
{
    FSkirmishAim Aimed(ESkirmishAim Kind, const FVector& Point, int32 Group = INDEX_NONE, ASkirmishCharacter* Enemy = nullptr)
    {
        FSkirmishAim Aim;
        Aim.Kind = Kind; Aim.Point = Point; Aim.Group = Group; Aim.Enemy = Enemy;
        return Aim;
    }

    FSkirmishAim OnGround(float X, float Y) { return Aimed(ESkirmishAim::Ground, FVector(X, Y, 0.f)); }

    void Select(ASkirmishController* C, std::initializer_list<int32> Groups)
    {
        C->GetSelection()->ClickRecipient(INDEX_NONE, false);
        for (const int32 Group : Groups) { C->GetSelection()->ToggleCommandGroup(Group); }
    }

    FString OrdersText(const ASkirmishController* C)
    {
        FString Out;
        for (int32 Group = 0; Group < C->GetSelection()->GetGroupCount(); ++Group)
        {
            const FGroupOrder& Held = C->GetMatch()->GetCommands()->GetOrder(Group);
            Out += FString::Printf(TEXT("%s %s %d|"), GroupOrderName(Held.Kind), *Held.Goal.ToString(), Held.Leader);
        }
        return Out;
    }

    constexpr EOrderVerb TestedVerbs[] = { EOrderVerb::Smart, EOrderVerb::Move, EOrderVerb::AttackMove, EOrderVerb::Scout };
    constexpr EGroupOrder VerbKinds[] = { EGroupOrder::Move, EGroupOrder::Move, EGroupOrder::AttackMove, EGroupOrder::Scout };
    const TCHAR* VerbNames[] = { TEXT("Move"), TEXT("Move"), TEXT("Attack-move"), TEXT("scout") };
}

ORDER_TEST(FGestureTest, "Orders.Command.Gesture")
bool FGestureTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1,M1")))) { return false; }
    Skirmish.bFight = false;   // the orders alone: nobody falls, so the match does not end
    ASkirmishController* C = Skirmish.Controller;
    const auto Nobody = [this, C](const TCHAR* After)
    {
        TestEqual(FString::Printf(TEXT("%s: selection cleared"), After), C->GetSelection()->GetRecipients().Num(), 0);
    };

    // Each verb on ground, facing as dragged.
    for (int32 i = 0; i < 4; ++i)
    {
        const FString What = VerbNames[i];
        Select(C, { 1, 2 });
        const FSkirmishAim Ground = OnGround(400.f, -300.f);
        bool bValid = false;
        const FString Prompt = C->GetOrderInput()->DescribeOrder(Ground, bValid, TestedVerbs[i]);
        TestTrue(What + TEXT(": the prompt names the verb, got ") + Prompt, bValid && Prompt.Contains(VerbNames[i]));
        C->GetOrderInput()->BeginOrder(Ground, TestedVerbs[i]);
        C->GetOrderInput()->DragOrder(Ground.Point + FVector(0.f, 500.f, 0.f));
        TestTrue(What + TEXT(": ordered"), C->GetOrderInput()->EndOrder());
        for (const int32 Group : { 1, 2 })
        {
            const FGroupOrder& Held = C->GetMatch()->GetCommands()->GetOrder(Group);
            TestTrue(What + TEXT(": the order"), Held.Kind == VerbKinds[i]);
            TestEqual(What + TEXT(": the facing"), Held.Yaw.Get(-999.f), 90.f, 0.5f);
        }
        TestTrue(What + TEXT(": not group 3"), Is(C, 3, EGroupOrder::Defend));
        Nobody(VerbNames[i]);
    }

    // At an enemy: Smart and attack-move attack it, the others go to the ground beside it.
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(600.f, -600.f));
    const FSkirmishAim AtEnemy = Aimed(ESkirmishAim::Enemy, Enemy->GetActorLocation(), INDEX_NONE, Enemy);
    for (const EOrderVerb Verb : { EOrderVerb::Smart, EOrderVerb::AttackMove })
    {
        Select(C, { 1 });
        C->GetOrderInput()->BeginOrder(AtEnemy, Verb);
        TestFalse(TEXT("an attack is not placed"), C->GetOrderInput()->IsPlacing());
        TestTrue(TEXT("attack"), C->GetOrderInput()->EndOrder());
        TestTrue(TEXT("the target"), Is(C, 1, EGroupOrder::AttackTarget) && C->GetMatch()->GetCommands()->GetOrder(1).Target == Enemy);
        Nobody(TEXT("attack"));
    }
    for (const int32 i : { 1, 3 })
    {
        const FString What = FString(VerbNames[i]) + TEXT(" at an enemy");
        Select(C, { 1 });
        bool bValid = false;
        TestTrue(What + TEXT(": prompt"), C->GetOrderInput()->DescribeOrder(AtEnemy, bValid, TestedVerbs[i]).Contains(VerbNames[i]) && bValid);
        C->GetOrderInput()->BeginOrder(AtEnemy, TestedVerbs[i]);
        TestTrue(What + TEXT(": placed"), C->GetOrderInput()->IsPlacing());
        // The crosshair on a body meets the ground beyond it: resting there is not a drag.
        C->GetOrderInput()->DragOrder(AtEnemy.Point + FVector(0.f, 300.f, 0.f));
        TestTrue(What + TEXT(": ordered"), C->GetOrderInput()->EndOrder());
        const FGroupOrder& Held = C->GetMatch()->GetCommands()->GetOrder(1);
        const double Away = FVector::Dist2D(Held.Goal, Enemy->GetActorLocation());
        TestTrue(What + TEXT(": the order"), Held.Kind == VerbKinds[i]);
        TestTrue(FString::Printf(TEXT("%s: beside it (%.0f cm)"), *What, Away), Away > 80.0 && Away < 500.0);
        TestTrue(What + TEXT(": on the ground"), FMath::Abs(Held.Goal.Z) < 20.0);
        TestTrue(What + TEXT(": no facing was forced"), FMath::Abs(FMath::FindDeltaAngleDegrees(Held.Yaw.Get(-999.f), 90.f)) > 20.f);
        Nobody(*What);
    }
    // Moving the pointer from there does face.
    Select(C, { 1 });
    C->GetOrderInput()->BeginOrder(AtEnemy, EOrderVerb::Move);
    C->GetOrderInput()->DragOrder(AtEnemy.Point + FVector(0.f, 300.f, 0.f));
    C->GetOrderInput()->DragOrder(AtEnemy.Point + FVector(0.f, 800.f, 0.f));
    TestTrue(TEXT("dragged from an enemy"), C->GetOrderInput()->EndOrder());
    TestEqual(TEXT("faces the drag"), C->GetMatch()->GetCommands()->GetOrder(1).Yaw.Get(-999.f), 90.f, 0.5f);
    Enemy->Destroy();
    Skirmish.Tick(5);

    // At a friendly group: Smart follows it, and no ring of followers.
    Select(C, { 2 });
    C->GetOrderInput()->BeginOrder(Aimed(ESkirmishAim::Friendly, At(C, 1), 1));
    TestTrue(TEXT("follow"), C->GetOrderInput()->EndOrder());
    TestTrue(TEXT("its leader"), Follows(C, 2, 1));
    Nobody(TEXT("follow a group"));
    Select(C, { 1 });
    FString Before = OrdersText(C);
    C->GetOrderInput()->BeginOrder(Aimed(ESkirmishAim::Friendly, At(C, 2), 2));
    TestFalse(TEXT("a follow cycle is refused"), C->GetOrderInput()->EndOrder());
    TestEqual(TEXT("and changes nothing"), OrdersText(C), Before);
    // The other verbs go to where the friend stands.
    Select(C, { 1 });
    const FVector Friend = At(C, 3);
    C->GetOrderInput()->BeginOrder(Aimed(ESkirmishAim::Friendly, Friend, 3), EOrderVerb::AttackMove);
    TestTrue(TEXT("attack-move by a friend"), C->GetOrderInput()->EndOrder() && Is(C, 1, EGroupOrder::AttackMove));
    TestTrue(TEXT("near it"), FVector::Dist2D(C->GetMatch()->GetCommands()->GetOrder(1).Goal, Friend) < 500.0);
    FGroupOrder Stay = C->GetMatch()->GetCommands()->GetOrder(1);
    Stay.Kind = EGroupOrder::Defend;   // so that its goal stays put from here on
    C->GetMatch()->GetCommands()->Issue(1, Stay);

    Before = OrdersText(C);
    const auto Refused = [&](const TCHAR* What, TFunctionRef<void()> Act)
    {
        Skirmish.Tick(200);   // the last notice is gone
        Before = OrdersText(C);
        Act();
        TestEqual(FString(What) + TEXT(": nothing changes"), OrdersText(C), Before);
        TestFalse(FString(What) + TEXT(": a notice says why"), C->GetNotices()->GetNotice().IsEmpty());
    };
    // Nothing selected: the orders are the controlled group's alone, the Commander's here.
    Select(C, {});
    const auto Others = [C]() { FString Out = OrdersText(C); Out.Split(TEXT("|"), nullptr, &Out); return Out; };
    const FString Theirs = Others();
    for (int32 i = 0; i < 4; ++i)
    {
        C->GetOrderInput()->BeginOrder(OnGround(0.f, 0.f), TestedVerbs[i]);
        TestTrue(FString(VerbNames[i]) + TEXT(" with nobody"), C->GetOrderInput()->EndOrder() && Is(C, 0, VerbKinds[i]));
    }
    C->GetOrderInput()->StopSelected();
    TestTrue(TEXT("X with nobody: in hand"), C->GetMatch()->GetCommands()->IsControlledInHand() && Is(C, 0, EGroupOrder::Defend));
    Refused(TEXT("F on the Commander"), [C]() { C->GetOrderInput()->FollowCommander(); });
    TestEqual(TEXT("the others are not touched"), Others(), Theirs);
    TestTrue(TEXT("says to select a group"), C->GetGamepad()->SelectHint().StartsWith(TEXT("Select a group first")));

    // X and F.
    Select(C, { 1, 2 });
    C->GetMatch()->GetCommands()->Issue(3, Order(EGroupOrder::Move, FVector(800.f, 600.f, 0.f)));
    C->GetOrderInput()->StopSelected();
    TestTrue(TEXT("X defends"), Is(C, 1, EGroupOrder::Defend) && Is(C, 2, EGroupOrder::Defend) && Is(C, 3, EGroupOrder::Move));
    TestTrue(TEXT("where each stands"), FVector::Dist2D(C->GetMatch()->GetCommands()->GetOrder(2).Goal, At(C, 2)) < 1.0);
    Nobody(TEXT("X"));
    Select(C, { 1, 2 });
    C->GetOrderInput()->FollowCommander();
    TestTrue(TEXT("F follows the Commander"), Follows(C, 1, 0) && Follows(C, 2, 0));
    Nobody(TEXT("F"));
    Select(C, { 1, 2 });
    C->GetOrderInput()->FollowCommander();
    TestTrue(TEXT("F again keeps following"), Follows(C, 1, 0) && Follows(C, 2, 0));
    Nobody(TEXT("F again"));

    // H: the recipients, all one way.
    const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    C->GetMatch()->GetCommands()->SetHoldFire(1, true);
    Select(C, { 1, 2 });
    C->GetOrderInput()->ToggleHoldFire();
    TestEqual(TEXT("H says so"), C->GetNotices()->GetNotice(), FString(TEXT("1, 2: holding fire")));
    TestTrue(TEXT("one holding: both hold"), Commands->IsHoldingFire(1) && Commands->IsHoldingFire(2) && !Commands->IsHoldingFire(0));
    TestEqual(TEXT("H keeps the selection"), C->GetSelection()->GetRecipients().Num(), 2);
    Select(C, { 1, 2 });
    C->GetOrderInput()->ToggleHoldFire();
    TestEqual(TEXT("and when it is off"), C->GetNotices()->GetNotice(), FString(TEXT("1, 2: free to fire")));
    TestTrue(TEXT("again: both fire"), !Commands->IsHoldingFire(1) && !Commands->IsHoldingFire(2));
    Select(C, {});
    C->GetOrderInput()->ToggleHoldFire();
    TestEqual(TEXT("H names the controlled group"), C->GetNotices()->GetNotice(), FString(TEXT("C: holding fire")));
    TestTrue(TEXT("nobody selected: the controlled group"), Commands->IsHoldingFire(0) && !Commands->IsHoldingFire(1));
    C->GetOrderInput()->ToggleHoldFire();
    TestFalse(TEXT("and back"), Commands->IsHoldingFire(0));

    // A target gone while the button is held.
    Skirmish.Tick(200);
    ASkirmishCharacter* Doomed = SpawnEnemy(Skirmish, FVector2D(600.f, -600.f));
    Select(C, { 1 });
    C->GetOrderInput()->BeginOrder(Aimed(ESkirmishAim::Enemy, Doomed->GetActorLocation(), INDEX_NONE, Doomed));
    Doomed->Destroy();
    Refused(TEXT("target lost"), [&]() { TestFalse(TEXT("no order"), C->GetOrderInput()->EndOrder()); });

    // Gestures that are dropped, and a second key while one is held.
    Select(C, { 1, 2 });
    Before = OrdersText(C);
    const auto Dropped = [&](const TCHAR* How, TFunctionRef<void()> Cancel)
    {
        C->GetOrderInput()->BeginOrder(OnGround(500.f, 500.f), EOrderVerb::AttackMove);
        Cancel();
        TestFalse(FString(How) + TEXT(": release does nothing"), C->GetOrderInput()->EndOrder());
        TestEqual(FString(How) + TEXT(": orders unchanged"), OrdersText(C), Before);
    };
    Dropped(TEXT("lost focus"), [C]() { C->FlushPressedKeys(); });
    Dropped(TEXT("Esc"), [C]() { C->CancelPressed(); });
    Dropped(TEXT("to tactical"), [C]() { C->GetView()->TacticalPressed(0.0); });
    Dropped(TEXT("from tactical"), [C]() { C->GetView()->TacticalReleased(1.0); });
    C->GetOrderInput()->BeginOrder(OnGround(400.f, -300.f), EOrderVerb::Move);
    C->GetOrderInput()->BeginOrder(OnGround(-1000.f, 1000.f), EOrderVerb::Scout);
    TestTrue(TEXT("the first key's order"), C->GetOrderInput()->EndOrder() && Is(C, 1, EGroupOrder::Move));
    TestTrue(TEXT("at the first key's place"), C->GetMatch()->GetCommands()->GetOrder(1).Goal.X > 0.0);

    // A recipient lost while the button is held.
    Select(C, { 1, 2 });
    C->GetOrderInput()->BeginOrder(OnGround(400.f, -300.f), EOrderVerb::AttackMove);
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { Member->Destroy(); }
    Skirmish.Tick(5);
    TestTrue(TEXT("the other is ordered"), C->GetOrderInput()->EndOrder() && Is(C, 2, EGroupOrder::AttackMove));
    return true;
}

// What an order would do stays on the screen beside a notice, and the hint to select a group goes once one is.
ORDER_TEST(FPromptBesideNoticeTest, "Orders.Command.PromptBesideNotice")
bool FPromptBesideNoticeTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    bool bValid = false;
    const TPair<const TCHAR*, TFunction<void()>> Ways[] = {
        { TEXT("a number key"), [C]() { C->GetSelection()->TapNumber(1, false, 100.0); } },
        { TEXT("Shift and a number"), [C]() { C->GetSelection()->TapNumber(1, true, 200.0); } },
        { TEXT("0"), [C]() { C->GetSelection()->TapNumber(0, false, 300.0); } },
        { TEXT("a click"), [C]() { C->GetSelection()->ClickRecipient(1, false); } },
        { TEXT("a box"), [C]() { C->GetSelection()->BoxRecipients({ 1, 2 }, false); } } };
    for (const TPair<const TCHAR*, TFunction<void()>>& Way : Ways)
    {
        Select(C, {});
        C->GetNotices()->NotifySelectFirst();
        TestTrue(FString(Way.Key) + TEXT(": the hint first"), C->GetNotices()->GetNotice() == C->GetGamepad()->SelectHint());
        Way.Value();
        TestTrue(FString(Way.Key) + TEXT(" ends the hint"), C->GetSelection()->GetRecipients().Num() > 0 && C->GetNotices()->GetNotice().IsEmpty());
        C->GetOrderInput()->StopSelected();
        TestTrue(FString(Way.Key) + TEXT(": gone for good"), C->GetSelection()->GetRecipients().Num() == 0 && C->GetNotices()->GetNotice().IsEmpty());
    }

    // Another notice outlasts a selection, and hides nothing.
    Select(C, { 2 });
    C->GetOrderInput()->ToggleHoldFire();
    const FString Held = TEXT("2: holding fire");
    Select(C, {});
    TestTrue(TEXT("nobody selected: no prompt"), C->GetOrderInput()->OrderPrompt(bValid).IsEmpty());
    Select(C, { 1 });
    TestEqual(TEXT("the notice stays"), C->GetNotices()->GetNotice(), Held);
    TestFalse(TEXT("a prompt beside it"), C->GetOrderInput()->OrderPrompt(bValid).IsEmpty());
    C->GetOrderInput()->BeginOrder(OnGround(400.f, -300.f), EOrderVerb::Move);
    C->GetOrderInput()->UpdateOrderPreview();
    TestEqual(TEXT("placing"), C->GetOrderInput()->OrderPrompt(bValid), FString(TEXT("Release to move; drag to face")));
    TestTrue(TEXT("can be given"), bValid);
    C->CancelPressed();
    C->GetOrderInput()->BeginOrder(OnGround(9000.f, 0.f));
    C->GetOrderInput()->UpdateOrderPreview();
    const FString Blocked = C->GetOrderInput()->OrderPrompt(bValid);
    TestTrue(TEXT("why not: ") + Blocked, Blocked.StartsWith(TEXT("X  ")) && Blocked.Len() > 3 && !bValid);
    TestEqual(TEXT("and the notice is still there"), C->GetNotices()->GetNotice(), Held);
    return true;
}

// Crouch is a held key. Losing the keyboard, to the match menu or another window, lets go of it like any other.
ORDER_TEST(FCrouchLetGoTest, "Orders.Command.CrouchLetGoWithTheKeys")
bool FCrouchLetGoTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->StartCrouch();
    Skirmish.Tick(5);
    TestTrue(TEXT("crouched"), C->GetSelection()->GetGroupAnchor(0)->bIsCrouched);
    C->FlushPressedKeys();
    Skirmish.Tick(5);
    TestFalse(TEXT("stands again"), C->GetSelection()->GetGroupAnchor(0)->bIsCrouched);
    return true;
}

// Told to attack, a group on hold fire attacks. No other order touches the switch.
ORDER_TEST(FAttackEndsHoldFireTest, "Orders.Command.AttackEndsHoldFire")
bool FAttackEndsHoldFireTest::RunTest(const FString&)
{
    for (const bool bTarget : { false, true })
    {
        const FString What = bTarget ? TEXT("attack target") : TEXT("attack-move");
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(600.f, -600.f));
        Select(C, { 1, 3 });
        C->GetOrderInput()->ToggleHoldFire();
        Select(C, { 1, 2 });
        C->GetOrderInput()->BeginOrder(bTarget ? Aimed(ESkirmishAim::Enemy, Enemy->GetActorLocation(), INDEX_NONE, Enemy) : OnGround(600.f, -300.f),
            bTarget ? EOrderVerb::Smart : EOrderVerb::AttackMove);
        TestTrue(What + TEXT(": ordered"), C->GetOrderInput()->EndOrder());
        TestFalse(What + TEXT(": hold fire is off"), Commands->IsHoldingFire(1));
        TestTrue(What + TEXT(": not for a group that got no order"), Commands->IsHoldingFire(3));
        TestEqual(What + TEXT(": the notice names the group released"), C->GetNotices()->GetNotice(), FString(TEXT("1: attacking, hold fire off")));
        C->GetMatch()->GetCommands()->SetHoldFire(2, true);   // so that any damage is group 1's
        C->GetMatch()->GetCommands()->SetHoldFire(0, true);
        for (int32 i = 0; i < 900 && !WasAttacked(Skirmish, Enemy); ++i) { Run(Skirmish, 1); }
        TestTrue(What + TEXT(": it attacks"), WasAttacked(Skirmish, Enemy));

        Skirmish.Tick(200);
        Select(C, { 1 });
        C->GetOrderInput()->BeginOrder(OnGround(-600.f, -300.f), EOrderVerb::AttackMove);
        TestTrue(What + TEXT(": again"), C->GetOrderInput()->EndOrder());
        TestTrue(What + TEXT(": nothing to say when it was off"), C->GetNotices()->GetNotice().IsEmpty());
    }

    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetMatch()->GetCommands()->SetHoldFire(1, true);
    const FVector Goal(500.f, -300.f, 0.f);
    for (const EGroupOrder Kind : { EGroupOrder::Move, EGroupOrder::Defend, EGroupOrder::Scout })
    {
        TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, Order(Kind, Goal)));
        TestTrue(FString(GroupOrderName(Kind)) + TEXT(" keeps hold fire"), C->GetMatch()->GetCommands()->IsHoldingFire(1));
    }
    Select(C, { 1 });
    C->GetOrderInput()->FollowCommander();
    TestTrue(TEXT("Follow keeps it"), Follows(C, 1, 0) && C->GetMatch()->GetCommands()->IsHoldingFire(1));
    TestFalse(TEXT("a refused attack"), C->GetMatch()->GetCommands()->Issue(1, Attack(nullptr)));
    TestTrue(TEXT("keeps it"), C->GetMatch()->GetCommands()->IsHoldingFire(1));

    // A scout going back to its attack was not told to attack anew.
    C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::AttackMove, FVector(1500.f, -600.f, 0.f)));
    C->GetMatch()->GetCommands()->SetHoldFire(1, true);
    C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Scout, Goal));
    C->GetMatch()->GetSight()->bRevealAll = false;
    ASkirmishCharacter* Seen = SpawnEnemy(Skirmish, FVector2D(At(C, 1).X + 800.f, At(C, 1).Y));
    Run(Skirmish, 10);
    TestTrue(TEXT("back to its attack-move"), Is(C, 1, EGroupOrder::AttackMove));
    TestTrue(TEXT("still holding fire"), C->GetMatch()->GetCommands()->IsHoldingFire(1));
    TestTrue(TEXT("in its members too"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetFireRule() == EFireRule::None);
    TestNotNull(TEXT("the enemy seen"), Seen);
    return true;
}

// F must never stop the Commander. No key can select it, so the flag is moved onto a group already selected.
ORDER_TEST(FFollowSparesCommanderTest, "Orders.Command.FollowSparesCommander")
bool FFollowSparesCommanderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FVector Goal(800.f, 600.f, 0.f);
    Select(C, { 2 });
    C->GetMatch()->GetCommands()->Issue(2, Order(EGroupOrder::Move, Goal));
    Become(C->GetSelection()->GetGroupAnchor(0), TEXT("Archers"));
    Become(C->GetSelection()->GetGroupAnchor(2), TEXT("Commander"));
    TestTrue(TEXT("only the Commander is selected"), C->GetSelection()->GetRecipients() == TArray<int32>({ 2 }) && C->GetSelection()->GetCommanderGroup() == 2);
    C->GetOrderInput()->FollowCommander();
    TestTrue(TEXT("it keeps its move"), Is(C, 2, EGroupOrder::Move) && C->GetSelection()->GetGroupAnchor(2)->GetMover()->HasMoveOrder());
    TestFalse(TEXT("and says why"), C->GetNotices()->GetNotice().IsEmpty());

    Select(C, { 1 });
    C->GetSelection()->ToggleCommandGroup(2);   // no effect: the Commander
    C->GetOrderInput()->FollowCommander();
    TestTrue(TEXT("the others follow it"), Follows(C, 1, 2));
    TestTrue(TEXT("it still moves"), Is(C, 2, EGroupOrder::Move));
    return true;
}

// The keys themselves: each order is bound, a release only ends its own key's gesture, and the old keys do nothing.
ORDER_TEST(FOrderKeysTest, "Orders.Command.OrderKeys")
bool FOrderKeysTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    if (!TestNotNull(TEXT("input"), C->InputComponent.Get())) { return false; }
    const auto Fire = [C](const FKey& Key, EInputEvent Event)
    {
        int32 Bound = 0;
        for (FInputKeyBinding& Binding : C->InputComponent->KeyBindings)
        {
            if (Binding.Chord.Key == Key && Binding.KeyEvent == Event) { Binding.KeyDelegate.Execute(Key); ++Bound; }
        }
        return Bound;
    };
    for (const FKey& Key : { EKeys::RightMouseButton, EKeys::LeftMouseButton, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_DPad_Up })
    {
        TestEqual(Key.ToString() + TEXT(" press"), Fire(Key, IE_Pressed), 1);
        TestEqual(Key.ToString() + TEXT(" release"), Fire(Key, IE_Released), 1);
    }
    for (const FKey& Key : { EKeys::T, EKeys::E, EKeys::V })
    {
        TestEqual(Key.ToString() + TEXT(" press"), Fire(Key, IE_Pressed), 1);
        TestEqual(Key.ToString() + TEXT(" release"), Fire(Key, IE_Released), 1);
    }
    TestEqual(TEXT("C press"), Fire(EKeys::C, IE_Pressed), 1);
    TestEqual(TEXT("C has no release"), Fire(EKeys::C, IE_Released), 0);
    C->GetOrderInput()->Disarm();
    for (const FKey& Key : { EKeys::X, EKeys::F, EKeys::H, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_FaceButton_Top })
    {
        TestEqual(Key.ToString() + TEXT(" is bound"), Fire(Key, IE_Pressed), 1);
    }
    for (const FKey& Key : { EKeys::B, EKeys::Gamepad_DPad_Down }) { TestEqual(Key.ToString() + TEXT(" is free"), Fire(Key, IE_Pressed), 0); }
    TestEqual(TEXT("G shows hidden enemies in the sandbox"), Fire(EKeys::G, IE_Pressed), 1);
    for (const FInputActionKeyMapping& Mapping : GetDefault<UInputSettings>()->GetActionMappings())
    {
        const FString Name = Mapping.ActionName.ToString();
        TestFalse(Name + TEXT(" is gone"), Name.StartsWith(TEXT("Stance")) || Name == TEXT("MoveOrder") || Name == TEXT("ToggleFollow"));
    }

    // Look at the floor ahead, so that a key has something to aim at.
    C->SetControlRotation(FRotator(-40.f, 0.f, 0.f));
    Skirmish.Tick(30);
    C->SetControlRotation(FRotator(-40.f, 0.f, 0.f));
    if (C->PlayerCameraManager) { C->PlayerCameraManager->UpdateCamera(0.1f); }
    C->GetSelection()->ClickRecipient(1, false);
    Fire(EKeys::E, IE_Pressed);
    Fire(EKeys::E, IE_Released);
    TestTrue(TEXT("E arms"), C->GetOrderInput()->GetArmedVerb() == EOrderVerb::AttackMove && !C->GetOrderInput()->IsGesturing());
    Fire(EKeys::LeftMouseButton, IE_Pressed);
    if (!TestNotNull(TEXT("the left button holds a gesture"), C->GetOrderInput()->GetPressAim())) { return false; }
    Fire(EKeys::C, IE_Pressed);
    TestTrue(TEXT("a key under it is ignored"), C->GetOrderInput()->GetArmedVerb() == EOrderVerb::AttackMove);
    Fire(EKeys::RightMouseButton, IE_Released);
    TestNotNull(TEXT("another button's release leaves it"), C->GetOrderInput()->GetPressAim());
    TestTrue(TEXT("nothing issued yet"), Is(C, 1, EGroupOrder::Defend));
    Fire(EKeys::LeftMouseButton, IE_Released);
    TestTrue(TEXT("E and a click attack-move"), Is(C, 1, EGroupOrder::AttackMove));

    const FString Keys = USkirmishGamepadComponent::ControlHints(false);
    for (const TCHAR* Part : { TEXT("Right click"), TEXT("Left click place a waiting order"), TEXT("T move"), TEXT("E attack-move"), TEXT("V scout (same key or click to place)"), TEXT("C charge"), TEXT("X stop / in hand"), TEXT("F follow"), TEXT("H hold fire"), TEXT("Q tactical view"), TEXT("menu"), TEXT("Z look at alert"), TEXT("K keys") })
    {
        TestTrue(FString::Printf(TEXT("keyboard hints name %s"), Part), Keys.Contains(Part));
    }
    const FString Pad = USkirmishGamepadComponent::ControlHints(true);
    for (const TCHAR* Part : { TEXT("RT / X"), TEXT("D-pad up attack-move"), TEXT("D-pad left stop / in hand"), TEXT("Y follow") })
    {
        TestTrue(FString::Printf(TEXT("pad hints name %s"), Part), Pad.Contains(Part));
    }
    return true;
}

namespace
{
    // Runs the world and counts the shots each unit fires.
    TMap<const AActor*, int32> CountShots(FSkirmishTestWorld& Skirmish, int32 Frames)
    {
        TMap<const AActor*, int32> Fired;
        TSet<const ASkirmishProjectile*> Seen;
        for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It) { Seen.Add(*It); }
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Run(Skirmish, 1);
            for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It)
            {
                if (!Seen.Contains(*It)) { Seen.Add(*It); ++Fired.FindOrAdd(It->GetOwner()); }
            }
        }
        return Fired;
    }

    // Turns the view so that the crosshair is on At.
    void LookAt(FSkirmishTestWorld& Skirmish, const FVector& Where)
    {
        ASkirmishController* C = Skirmish.Controller;
        for (int32 i = 0; i < 20; ++i)
        {
            FVector Eye; FRotator Look;
            C->GetPlayerViewPoint(Eye, Look);
            C->SetControlRotation((Where - Eye).Rotation());
            Run(Skirmish, 1);
            if (C->PlayerCameraManager) { C->PlayerCameraManager->UpdateCamera(1.f / 60.f); }
        }
    }
}

ORDER_TEST(FBodyguardTest, "Orders.Command.Bodyguard")
bool FBodyguardTest::RunTest(const FString&)
{
    // The Commander attacks an enemy Away cm ahead of it (to its middle) once; the melee group is group 1.
    const auto Start = [this](FSkirmishTestWorld& Skirmish, const TCHAR* Team, float Away) -> ASkirmishCharacter*
    {
        if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, Team))) { return nullptr; }
        return SpawnEnemy(Skirmish, FVector2D(At(Skirmish.Controller, 0).X + Away, At(Skirmish.Controller, 0).Y));
    };
    const auto Strayed = [](FSkirmishTestWorld& Skirmish, const FVector& Spot, int32 Frames)
    {
        double Farthest = 0.0;
        for (int32 i = 0; i < Frames; ++i)
        {
            Run(Skirmish, 1);
            Farthest = FMath::Max(Farthest, FVector::Dist2D(At(Skirmish.Controller, 1), Spot));
        }
        return Farthest;
    };
    {
        FSkirmishTestWorld Skirmish;
        ASkirmishCharacter* Enemy = Start(Skirmish, TEXT("C1,L1,M1"), 700.f);
        if (!Enemy) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const FVector Melee = At(C, 1), Ranged = At(C, 2);
        TestTrue(TEXT("before the attack the melee group stays"), Strayed(Skirmish, Melee, 60) < 20.0);
        C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
        bool bStruck = false, bShot = false;
        double Farthest = 0.0;
        for (int32 i = 0; i < 600; ++i)
        {
            C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
            Run(Skirmish, 1);
            Farthest = FMath::Max(Farthest, FVector::Dist2D(At(C, 1), Melee));
            for (const ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { bStruck |= Member->GetAttack()->GetAttackedEnemy() == Enemy; }
            for (const ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(2)) { bShot |= Member->GetAttack()->GetAttackedEnemy() == Enemy; }
        }
        TestTrue(FString::Printf(TEXT("the melee group ran to it (%.0f cm)"), Farthest), Farthest > 300.0);
        TestTrue(TEXT("and struck at it"), bStruck);
        TestTrue(TEXT("the ranged group shot at it"), bShot);
        Enemy->Destroy();
        Run(Skirmish, 600);
        TestTrue(TEXT("both follow still"), Follows(C, 1, 0) && Follows(C, 2, 0));
        const double MeleeOff = FVector::Dist2D(At(C, 1), Melee), RangedOff = FVector::Dist2D(At(C, 2), Ranged);
        TestTrue(FString::Printf(TEXT("the melee group is back (%.0f cm off)"), MeleeOff), MeleeOff < 60.0);
        TestTrue(FString::Printf(TEXT("so is the ranged one (%.0f cm off)"), RangedOff), RangedOff < 60.0);
    }
    {
        FSkirmishTestWorld Skirmish;
        ASkirmishCharacter* Enemy = Start(Skirmish, TEXT("C1,L1"), 900.f);
        if (!Enemy) { return false; }
        const FVector Spot = At(Skirmish.Controller, 1);
        Skirmish.Controller->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
        TestTrue(TEXT("an enemy 9 m off is not run to"), Strayed(Skirmish, Spot, 180) < 20.0);
    }
    {
        FSkirmishTestWorld Skirmish;
        ASkirmishCharacter* Enemy = Start(Skirmish, TEXT("C1,L1"), 700.f);
        if (!Enemy) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const FVector Spot = At(C, 1);
        C->GetMatch()->GetCommands()->SetHoldFire(1, true);
        C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
        TestTrue(TEXT("a group on hold fire stays"), Strayed(Skirmish, Spot, 180) < 20.0);
        C->GetMatch()->GetCommands()->SetHoldFire(1, false);
        TestTrue(TEXT("let loose it goes"), Strayed(Skirmish, Spot, 120) > 100.0);
        C->GetMatch()->GetCommands()->SetHoldFire(1, true);
        Run(Skirmish, 300);
        TestTrue(TEXT("called off it comes back"), FVector::Dist2D(At(C, 1), Spot) < 60.0);
        C->GetMatch()->GetCommands()->SetHoldFire(1, false);
        Run(Skirmish, 60);
        // The Commander walks away from the enemy: its guards come along.
        C->GetSelection()->GetGroupAnchor(0)->SetActorLocation(At(C, 0) - FVector(600.f, 0.f, 0.f));
        Run(Skirmish, 2);
        TestNull(TEXT("too far from the Commander, it lets go"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget());
        C->GetSelection()->GetGroupAnchor(0)->SetActorLocation(At(C, 0) + FVector(600.f, 0.f, 0.f));
        Run(Skirmish, 2);
        TestNull(TEXT("for good, until the next attack"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget());
        C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
        Run(Skirmish, 2);
        TestTrue(TEXT("and it joins again"), C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget() == Enemy);
    }
    {
        FSkirmishTestWorld Skirmish;
        ASkirmishCharacter* Enemy = Start(Skirmish, TEXT("C1,L1,M1"), 700.f);
        if (!Enemy) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        FGroupOrder Follow;
        Follow.Kind = EGroupOrder::Follow;
        Follow.Leader = 2;
        TestTrue(TEXT("follow a named group"), C->GetMatch()->GetCommands()->Issue(1, Follow));
        Run(Skirmish, 300);
        const FVector Spot = At(C, 1);
        C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
        TestTrue(TEXT("a group following another does not join"), Strayed(Skirmish, Spot, 180) < 20.0);
    }
    {
        // Behind low walls: it can be shot at but not reached.
        FSkirmishTestWorld Skirmish;
        ASkirmishCharacter* Enemy = Start(Skirmish, TEXT("C1,L1"), 400.f);
        if (!Enemy) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const FVector Middle = Enemy->GetActorLocation();
        for (const float Side : { -1.f, 1.f })
        {
            SpawnWall(Skirmish.World, FVector(Middle.X + Side * 200.f, Middle.Y, 40.f), FVector(0.2f, 4.2f, 0.8f));
            SpawnWall(Skirmish.World, FVector(Middle.X, Middle.Y + Side * 200.f, 40.f), FVector(4.2f, 0.2f, 0.8f));
        }
        const FVector Spot = At(C, 1);
        bool bTried = false, bLetGo = false;
        for (int32 i = 0; i < 30 * 60 && !bLetGo; ++i)
        {
            C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
            Run(Skirmish, 1);
            bTried |= C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget() == Enemy;
            bLetGo = bTried && !C->GetSelection()->GetGroupAnchor(1)->GetAttack()->GetPriorityTarget();
        }
        TestTrue(TEXT("tries the unreachable one, then lets go"), bLetGo);
        for (int32 i = 0; i < 8 * 60; ++i)
        {
            C->GetSelection()->GetGroupAnchor(0)->GetAttack()->NoteAttack(Enemy);
            Run(Skirmish, 1);
        }
        const double Off = FVector::Dist2D(At(C, 1), Spot);
        TestTrue(FString::Printf(TEXT("and is back though the attack goes on (%.0f cm off)"), Off), Off < 60.0);
    }
    return true;
}

ORDER_TEST(FEnemyTeamTest, "Orders.Command.EnemyTeam")
bool FEnemyTeamTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    SpawnCodes(Skirmish, TEXT("C1,M1"));
    const UGroupCommandComponent* Enemy = C->GetMatch()->GetEnemyCommands();
    TestEqual(TEXT("as many Groups as ours"), Enemy->GetRoster()->GetGroupCount(), C->GetSelection()->GetGroupCount());
    for (int32 Group = 0; Group < Enemy->GetRoster()->GetGroupCount(); ++Group)
    {
        TestTrue(TEXT("stands its ground"), Enemy->GetOrder(Group).Kind == EGroupOrder::Defend);
        for (const ASkirmishCharacter* Member : Enemy->GetRoster()->GetMembers(Group))
        {
            TestEqual(TEXT("enemy side"), Member->GetSide(), 1);
            TestTrue(TEXT("at the far end"), Member->GetActorLocation().X > 0.f);
        }
    }
    const ASkirmishCharacter* Ours = C->GetSelection()->GetGroupAnchor(1);
    const ASkirmishCharacter* Closest = Ours->GetAttack()->FindClosestEnemy();
    TestTrue(TEXT("never takes a friend for a target"), Closest && Closest->GetSide() == 1);
    return true;
}

ORDER_TEST(FAttackSurvivesDeathTest, "Orders.Command.AttackMovesToTheNextFigure")
bool FAttackSurvivesDeathTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    ASkirmishCharacter* First = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(900.f, 0.f));
    ASkirmishCharacter* Second = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(900.f, 150.f));
    Second->SetGroupId(First->GetGroupId());
    FGroupOrder Order;
    Order.Kind = EGroupOrder::AttackTarget;
    Order.Target = First;
    TestTrue(TEXT("ordered"), C->GetMatch()->GetCommands()->Issue(1, Order));
    First->Fall();
    Skirmish.Tick(2);
    TestTrue(TEXT("the order is on the other figure"), C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::AttackTarget
        && C->GetMatch()->GetCommands()->GetOrder(1).Target.Get() == Second);
    Second->Fall();
    Skirmish.Tick(2);
    TestTrue(TEXT("and ends with the Group"), C->GetMatch()->GetCommands()->GetOrder(1).Kind == EGroupOrder::Attack);
    return true;
}

namespace
{
    // Stands a seen enemy so that the ground between it and By, were By on Spot, is GapCm, along Way.
    void StandAtGap(ASkirmishCharacter* Enemy, const ASkirmishCharacter* By, const FVector& Spot, double GapCm, const FVector& Way = FVector::ForwardVector)
    {
        const FVector To = Spot + Way * (GapCm + SkirmishBodyRadiusCm(*By) + SkirmishBodyRadiusCm(*Enemy));
        Enemy->SetActorLocation(FVector(To.X, To.Y, Enemy->GetActorLocation().Z));
        Enemy->SetSeen(true);
    }
}

ORDER_TEST(FGuardZoneTest, "Orders.Command.DefendGuardZoneAndAttackZone")
bool FGuardZoneTest::RunTest(const FString&)
{
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1")))) { return false; }
        Skirmish.bFight = false;   // movement alone: nobody falls
        ASkirmishController* C = Skirmish.Controller;
        ASkirmishCharacter* Brute = C->GetSelection()->GetGroupAnchor(1);
        const FVector Spot = Brute->GetActorLocation();
        const double Sight = Brute->GetReach().SightCm;
        const auto Strayed = [Brute, Spot]() { return FVector::Dist2D(Brute->GetActorLocation(), Spot); };
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(2.0 * Sight, 0.0));

        StandAtGap(Enemy, Brute, Spot, 0.75 * Sight);
        Skirmish.Tick(180);
        TestTrue(TEXT("Defend ignores one at three quarters of its sight"), Strayed() < 20.0);
        StandAtGap(Enemy, Brute, Spot, 0.4 * Sight);
        Skirmish.Tick(120);
        TestTrue(TEXT("and takes on one inside half of it"), Strayed() > 100.0);
        StandAtGap(Enemy, Brute, Spot, 0.5 * Sight + 150.0);
        Skirmish.Tick(180);
        TestTrue(FString::Printf(TEXT("holds on through the break-off margin (%.0f cm out)"), Strayed()), Strayed() > 200.0);
        StandAtGap(Enemy, Brute, Spot, 0.5 * Sight + 600.0);
        Skirmish.Tick(360);
        TestTrue(FString::Printf(TEXT("and returns past it (%.0f cm off)"), Strayed()), Strayed() < 50.0);

        TestTrue(TEXT("attack"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Attack, Spot)));
        StandAtGap(Enemy, Brute, Spot, 0.85 * Sight);
        Skirmish.Tick(120);
        TestTrue(TEXT("Attack takes on one near the edge of its sight"), Strayed() > 100.0);
        StandAtGap(Enemy, Brute, Spot, 2.0 * Sight);
        Skirmish.Tick(480);
        TestTrue(FString::Printf(TEXT("and returns once it is gone (%.0f cm off)"), Strayed()), Strayed() < 50.0);
    }
    // Marksmen reach farther than they see: an ally's sighting past their sight is still theirs to shoot.
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { Become(Member, TEXT("Marksmen")); }
    ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(1);
    const FVector Spot = Anchor->GetActorLocation();
    if (!TestTrue(TEXT("range past sight"), Anchor->GetReach().RangeCm > Anchor->GetReach().SightCm + 300.f)) { return false; }
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(3000.0, 0.0));
    StandAtGap(Enemy, Anchor, Spot, Anchor->GetReach().SightCm + 300.0);
    TestTrue(TEXT("attack"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Attack, Spot)));
    Skirmish.Tick(30);
    TestTrue(TEXT("engaged"), Anchor->GetAttack()->GetAttackTarget() == Enemy);
    TestTrue(TEXT("from where it stands"), FVector::Dist2D(Anchor->GetActorLocation(), Spot) < 20.0);
    return true;
}

ORDER_TEST(FGroupAsOneTest, "Orders.Command.GroupEngagesAsOne")
bool FGroupAsOneTest::RunTest(const FString&)
{
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,S1")))) { return false; }
        Skirmish.bFight = false;
        ASkirmishController* C = Skirmish.Controller;
        const TArray<ASkirmishCharacter*> Members = C->GetSelection()->GetGroupMembers(1);
        ASkirmishCharacter* Anchor = Members[0];
        const FVector Spot = Anchor->GetActorLocation();
        const double Zone = 0.5 * Anchor->GetReach().SightCm;
        ASkirmishCharacter* Side = Members[0];
        for (ASkirmishCharacter* Member : Members) { if (Member->GetActorLocation().Y > Side->GetActorLocation().Y) { Side = Member; } }
        // Within the zone of the member on that side, out of the anchor's.
        ASkirmishCharacter* First = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(0.0, 3000.0));
        StandAtGap(First, Side, Side->GetActorLocation(), Zone - 50.0, FVector::RightVector);
        TestTrue(TEXT("out of the anchor's zone"), SkirmishGapCm(*Anchor, *First) > Zone);
        Skirmish.Tick(60);
        for (const ASkirmishCharacter* Member : Members) { TestTrue(TEXT("the whole Group takes it on"), Member->GetAttack()->GetAttackTarget() == First); }
        TestTrue(TEXT("the anchor goes for it"), FVector::Dist2D(Anchor->GetActorLocation(), Spot) > 100.0);

        // A nearer one turns up beside a formation member.
        ASkirmishCharacter* Second = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(0.0, -3000.0));
        StandAtGap(Second, Members[1], Members[1]->GetActorLocation(), 200.0, -FVector::ForwardVector);
        First->SetSeen(true);
        for (int32 i = 0; i < 60; ++i)
        {
            Skirmish.Tick(1);
            for (const ASkirmishCharacter* Member : Members)
            {
                if (Member->GetAttack()->GetAttackTarget() == Second) { AddError(TEXT("a member split onto the nearer one")); return false; }
            }
        }
        for (const ASkirmishCharacter* Member : Members)
        {
            const double Apart = FVector::Dist2D(Member->GetActorLocation(), Anchor->GetActorLocation());
            TestTrue(FString::Printf(TEXT("in formation behind the anchor (%.0f cm)"), Apart), Apart < 700.0);
        }
    }
    // A figure behind the anchor has a shot: nobody walks nearer.
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    const TArray<ASkirmishCharacter*> Members = C->GetSelection()->GetGroupMembers(1);
    ASkirmishCharacter* Anchor = Members[0];
    const FVector Spot = Anchor->GetActorLocation();
    const double Range = Anchor->GetReach().RangeCm;
    ASkirmishCharacter* Side = Members[0];
    for (ASkirmishCharacter* Member : Members) { if (Member->GetActorLocation().Y > Side->GetActorLocation().Y) { Side = Member; } }
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(0.0, 1500.0));
    StandAtGap(Enemy, Side, Side->GetActorLocation(), Range - 30.0, FVector::RightVector);
    TestTrue(TEXT("out of the anchor's range"), SkirmishGapCm(*Anchor, *Enemy) > Range);
    TestTrue(TEXT("attack"), C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Attack, Spot)));
    Skirmish.Tick(120);
    TestTrue(TEXT("engaged"), Anchor->GetAttack()->GetAttackTarget() == Enemy);
    TestTrue(FString::Printf(TEXT("the anchor stands (%.0f cm)"), FVector::Dist2D(Anchor->GetActorLocation(), Spot)), FVector::Dist2D(Anchor->GetActorLocation(), Spot) < 20.0);
    return true;
}

ORDER_TEST(FTeamSightTest, "Orders.Command.TeamSightAcrossOrders")
bool FTeamSightTest::RunTest(const FString&)
{
    for (const EGroupOrder Kind : { EGroupOrder::Defend, EGroupOrder::Attack, EGroupOrder::AttackMove })
    {
        const FString What = GroupOrderName(Kind);
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
        ASkirmishCharacter* Brute = C->GetSelection()->GetGroupAnchor(1);
        const FVector Spot = Brute->GetActorLocation();
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(2000.0, 0.0));
        StandAtGap(Enemy, Brute, Spot, 0.35 * Brute->GetReach().SightCm);
        const FVector Middle = 0.5 * (Spot + Enemy->GetActorLocation());
        SpawnWall(Skirmish.World, FVector(Middle.X, Middle.Y, 150.f), FVector(0.2f, 3.f, 3.f));
        // The Commander, past the enemy, is the one that sees it.
        MoveGroupTo(Commands, 0, FVector2D(Enemy->GetActorLocation()) + FVector2D(600.0, 0.0));
        Commands->Issue(0, Order(EGroupOrder::Defend, At(C, 0)));
        Commands->SetHoldFire(0, true);
        C->GetMatch()->GetSight()->bRevealAll = false;
        C->GetMatch()->GetSight()->Refresh(0.f);
        Skirmish.bFight = false;   // sight stays as it is
        if (!TestTrue(What + TEXT(": the ally sees it"), Enemy->IsSeen() && !Brute->GetAttack()->CanSee(Enemy))) { return false; }
        TestTrue(What, Commands->Issue(1, Order(Kind, Kind == EGroupOrder::AttackMove ? Spot + FVector(0.0, 1500.0, 0.0) : Spot)));
        Skirmish.Tick(5);
        TestTrue(What + TEXT(": engaged through the wall"), Brute->GetAttack()->GetAttackTarget() == Enemy);
    }
    return true;
}

ORDER_TEST(FShotOutOfZoneTest, "Orders.Command.DefenderShotOutOfZoneStays")
bool FShotOutOfZoneTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    ASkirmishCharacter* Brute = C->GetSelection()->GetGroupAnchor(1);
    const FVector Spot = Brute->GetActorLocation();
    ASkirmishCharacter* Archer = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(2000.0, 0.0));
    Become(Archer, TEXT("Archers"));
    StandAtGap(Archer, Brute, Spot, 0.9 * Brute->GetReach().SightCm);
    Enlist(Skirmish);
    C->GetMatch()->GetEnemyCommands()->SetHoldFire(0, false);
    Run(Skirmish, 180);
    TestTrue(TEXT("shot at"), Lost(C->GetMatch()->GetCommands(), 1) > 0);
    TestTrue(FString::Printf(TEXT("and it holds its ground (%.0f cm)"), FVector::Dist2D(Brute->GetActorLocation(), Spot)), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 20.0);
    return true;
}

ORDER_TEST(FEndInAttackTest, "Orders.Command.AttackOrdersEndInAttack")
bool FEndInAttackTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,L1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();

    const FVector Goal = At(C, 1) + FVector(600.0, 0.0, 0.0);
    TestTrue(TEXT("attack-move"), Commands->Issue(1, Order(EGroupOrder::AttackMove, Goal, 90.f)));
    for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::AttackMove); ++i) { Skirmish.Tick(1); }
    TestTrue(TEXT("arrived, it attacks"), Is(C, 1, EGroupOrder::Attack));
    TestTrue(TEXT("there"), FVector::Dist2D(Commands->GetOrder(1).Goal, Goal) < 60.0);
    TestEqual(TEXT("facing as ordered"), Commands->GetOrder(1).Yaw.Get(-999.f), 90.f, 5.f);

    ASkirmishCharacter* Doomed = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(900.0, 0.0));
    Doomed->SetSeen(true);
    TestTrue(TEXT("attack it"), Commands->Issue(1, Attack(Doomed)));
    Doomed->Fall();
    Skirmish.Tick(5);
    TestTrue(TEXT("killed, it attacks"), Is(C, 1, EGroupOrder::Attack));

    ASkirmishCharacter* Runner = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(1500.0, 0.0));
    Runner->SetSeen(true);
    const FVector LastSeen = Runner->GetActorLocation();
    TestTrue(TEXT("attack the runner"), Commands->Issue(1, Attack(Runner)));
    Commands->SetHoldFire(1, true);
    Runner->SetActorLocation(LastSeen + FVector(0.0, 3000.0, 0.0));
    Runner->SetSeen(false);
    Skirmish.Tick(2);
    TestTrue(TEXT("lost from sight: an attack-move"), Is(C, 1, EGroupOrder::AttackMove));
    TestTrue(TEXT("to where it was last seen"), FVector::Dist2D(Commands->GetOrder(1).Goal, LastSeen) < 1.0);
    TestTrue(TEXT("hold fire as it was"), Commands->IsHoldingFire(1));
    for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::AttackMove); ++i) { Skirmish.Tick(1); }
    TestTrue(TEXT("which ends in attack"), Is(C, 1, EGroupOrder::Attack));
    return true;
}

namespace
{
    // Holds the movement key down for this many frames.
    void Drive(FSkirmishTestWorld& Skirmish, int32 Frames)
    {
        for (int32 i = 0; i < Frames; ++i)
        {
            Skirmish.Controller->MoveForward(1.f);
            Skirmish.Tick(1);
        }
    }
}

ORDER_TEST(FInHandStaysTest, "Orders.Command.ControlledInHandDoesNotCharge")
bool FInHandStaysTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,L1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("starts in hand"), Commands->IsControlledInHand() && !Commands->HasExplicitOrder(1));
    ASkirmishCharacter* Brute = C->GetSelection()->GetGroupAnchor(1);
    Drive(Skirmish, 60);
    Skirmish.Tick(30);
    const FVector Spot = Brute->GetActorLocation();
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot) + FVector2D(2000.0, 0.0));
    StandAtGap(Enemy, Brute, Spot, 0.3 * Brute->GetReach().SightCm);
    Skirmish.Tick(180);
    TestTrue(FString::Printf(TEXT("stays put (%.0f cm)"), FVector::Dist2D(Brute->GetActorLocation(), Spot)), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 20.0);
    TestTrue(TEXT("still in hand"), Commands->IsControlledInHand());
    return true;
}

ORDER_TEST(FControlledSwitchTest, "Orders.Command.ControlledOrderAndSwitchLifecycle")
bool FControlledSwitchTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    TestTrue(TEXT("the Commander starts in hand"), Commands->IsControlledInHand());

    const FVector Start = At(C, 0);
    TestTrue(TEXT("attack-move"), Commands->Issue(0, Order(EGroupOrder::AttackMove, Start + FVector(2000.0, 0.0, 0.0))));
    TestFalse(TEXT("out of hand"), Commands->IsControlledInHand());
    Skirmish.Tick(60);
    TestTrue(TEXT("the anchor walks"), At(C, 0).X - Start.X > 100.0);
    TestTrue(TEXT("with the camera's body"), C->GetPawn() == C->GetSelection()->GetGroupAnchor(0));

    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("a group that only followed is taken in hand"), Commands->IsControlledInHand() && Is(C, 1, EGroupOrder::Defend));
    TestTrue(TEXT("the one left keeps its order"), Is(C, 0, EGroupOrder::AttackMove));
    const double Left = At(C, 0).X;
    Skirmish.Tick(30);
    TestTrue(TEXT("and walks on"), At(C, 0).X - Left > 50.0);
    C->GetSelection()->SelectGroup(0);
    TestTrue(TEXT("back to it: still under the order"), !Commands->IsControlledInHand() && Is(C, 0, EGroupOrder::AttackMove));

    Commands->TakeControlledInHand();
    TestTrue(TEXT("X: in hand"), Commands->IsControlledInHand() && !Commands->HasExplicitOrder(0));
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("left in hand, it defends"), Is(C, 0, EGroupOrder::Defend) && !Commands->HasExplicitOrder(0));
    C->GetSelection()->SelectGroup(0);
    TestTrue(TEXT("and is in hand again"), Commands->IsControlledInHand());

    // The next figure takes up the order, and then being in hand.
    C->GetSelection()->SelectGroup(1);
    TestTrue(TEXT("sent"), Commands->Issue(1, Order(EGroupOrder::AttackMove, At(C, 1) + FVector(0.0, 2000.0, 0.0))));
    Skirmish.Tick(10);
    C->GetSelection()->GetGroupAnchor(1)->Fall();
    Skirmish.Tick(5);
    ASkirmishCharacter* Next = C->GetSelection()->GetGroupAnchor(1);
    TestTrue(TEXT("possessed"), C->GetPawn() == Next);
    TestTrue(TEXT("still carrying it out"), !Commands->IsControlledInHand() && Is(C, 1, EGroupOrder::AttackMove) && !Next->IsHandDriven());
    const double From = Next->GetActorLocation().Y;
    Skirmish.Tick(60);
    TestTrue(TEXT("and walking"), Next->GetActorLocation().Y - From > 100.0);
    Commands->TakeControlledInHand();
    Next->Fall();
    Skirmish.Tick(5);
    TestTrue(TEXT("in hand passes on too"), Commands->IsControlledInHand() && C->GetSelection()->GetGroupAnchor(1)->IsHandDriven());

    // A scout sent from hand goes back to where it was sent from, not to where it was taken over.
    Drive(Skirmish, 60);
    Skirmish.Tick(30);
    const FVector Sent = At(C, 1);
    TestTrue(TEXT("scout"), Commands->Issue(1, Order(EGroupOrder::Scout, Sent + FVector(1000.0, 0.0, 0.0))));
    Skirmish.Tick(30);
    Commands->GetRoster()->DamageGroup(1, 1);
    Skirmish.Tick(2);
    TestTrue(TEXT("hit: it defends"), Is(C, 1, EGroupOrder::Defend));
    TestTrue(TEXT("the spot it was sent from"), FVector::Dist2D(Commands->GetOrder(1).Goal, Sent) < 20.0);
    return true;
}

ORDER_TEST(FWasdTakeoverTest, "Orders.Command.WasdTakeoverRules")
bool FWasdTakeoverTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnFresh(Skirmish, TEXT("C1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    C->GetSelection()->SelectGroup(1);
    const auto Anchor = [C]() { return C->GetSelection()->GetGroupAnchor(1); };

    FGroupOrder Follow = Order(EGroupOrder::Follow);
    Follow.Leader = 0;
    for (const FGroupOrder& Journey : { Order(EGroupOrder::Move, At(C, 1) + FVector(2000.0, 0.0, 0.0)),
        Order(EGroupOrder::Scout, At(C, 1) + FVector(2000.0, 0.0, 0.0)), Follow })
    {
        const FString What = GroupOrderName(Journey.Kind);
        TestTrue(What, Commands->Issue(1, Journey));
        Skirmish.Tick(10);
        C->MoveForward(0.1f);
        TestFalse(What + TEXT(": a drifting stick does not take over"), Commands->IsControlledInHand());
        C->MoveForward(1.f);
        TestTrue(What + TEXT(": a key does, for good"), Commands->IsControlledInHand() && !Commands->HasExplicitOrder(1));
        TestTrue(What + TEXT(": cancelled"), Is(C, 1, EGroupOrder::Defend) && !Anchor()->GetMover()->HasMoveOrder());
        Skirmish.Tick(60);
        TestTrue(What + TEXT(": and it stays in hand"), Commands->IsControlledInHand());
    }

    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(0.0, 6000.0));
    Enemy->SetSeen(true);
    for (const FGroupOrder& Given : { Order(EGroupOrder::AttackMove, At(C, 1) + FVector(0.0, 2000.0, 0.0)),
        Attack(Enemy), Order(EGroupOrder::Attack, At(C, 1)), Order(EGroupOrder::Defend, At(C, 1)) })
    {
        const FString What = FString::Printf(TEXT("%s (%d)"), GroupOrderName(Given.Kind), static_cast<int32>(Given.Kind));
        const EGroupOrder Held = Given.Kind == EGroupOrder::Defend ? EGroupOrder::Defend : EGroupOrder::Attack;
        TestTrue(What, Commands->Issue(1, Given));
        Skirmish.Tick(30);
        C->MoveForward(1.f);
        TestTrue(What + TEXT(": taken in hand"), Commands->IsControlledInHand() && Commands->HasExplicitOrder(1));
        TestTrue(What + TEXT(": the journey is dropped"), Is(C, 1, Held) && !Anchor()->GetMover()->HasMoveOrder()
            && !Anchor()->GetAttack()->GetPriorityTarget() && !Commands->GetOrder(1).Target.IsValid());
        for (int32 Tap = 0; Tap < 5; ++Tap)
        {
            C->MoveForward(1.f);
            Skirmish.Tick(12);
        }
        TestTrue(What + TEXT(": taps every 0.2 s keep it waiting"), Commands->IsControlledInHand());
        const FVector Post = At(C, 1);
        Drive(Skirmish, 60);
        TestFalse(What + TEXT(": on its feet"), Anchor()->bIsCrouched);
        Skirmish.Tick(24);
        TestTrue(What + TEXT(": not yet 0.4 s after the last input"), Commands->IsControlledInHand());
        Skirmish.Tick(12);
        TestFalse(What + TEXT(": taken up 0.6 s after it"), Commands->IsControlledInHand());
        TestTrue(What + TEXT(": the same stance"), Is(C, 1, Held));
        TestTrue(What + TEXT(": where it now is"), FVector::Dist2D(Commands->GetOrder(1).Goal, At(C, 1)) < 60.0
            && FVector::Dist2D(Commands->GetOrder(1).Goal, Post) > 100.0);
        const FVector New = At(C, 1);
        Skirmish.Tick(120);
        TestTrue(What + TEXT(": and never goes back"), FVector::Dist2D(At(C, 1), New) < 60.0);
    }

    for (const EGroupOrder Kind : { EGroupOrder::Attack, EGroupOrder::Defend })
    {
        TestTrue(TEXT("ordered"), Commands->Issue(1, Order(Kind, At(C, 1))));
        Commands->TakeControlledInHand();
        TestTrue(FString(GroupOrderName(Kind)) + TEXT(": X cancels it at once"), Commands->IsControlledInHand() && !Commands->HasExplicitOrder(1));
        Skirmish.Tick(60);
        TestTrue(TEXT("and it does not come back"), Commands->IsControlledInHand());
    }

    // Switching away while it waits leaves the order running from here.
    Commands->Issue(1, Order(EGroupOrder::Attack, At(C, 1)));
    Drive(Skirmish, 60);
    const FVector Here = At(C, 1);
    C->GetSelection()->SelectGroup(0);
    TestTrue(TEXT("kept"), Is(C, 1, EGroupOrder::Attack) && Commands->HasExplicitOrder(1));
    TestTrue(TEXT("from here"), FVector::Dist2D(Commands->GetOrder(1).Goal, Here) < 20.0);
    C->GetSelection()->SelectGroup(1);
    TestFalse(TEXT("and still running on return"), Commands->IsControlledInHand());

    // Jump and crouch are the player's only in hand.
    Commands->Issue(1, Order(EGroupOrder::Move, At(C, 1) + FVector(3000.0, 0.0, 0.0)));
    Skirmish.Tick(10);
    C->StartCrouch();
    C->StartJump();
    TestFalse(TEXT("no jump under an order"), static_cast<bool>(Anchor()->bPressedJump));
    Skirmish.Tick(5);
    TestFalse(TEXT("no crouch under an order"), static_cast<bool>(Anchor()->bIsCrouched));
    Commands->TakeControlledInHand();
    C->StartCrouch();
    Skirmish.Tick(5);
    TestTrue(TEXT("in hand it crouches"), static_cast<bool>(Anchor()->bIsCrouched));
    return true;
}

namespace
{
    // Looks at the floor ahead, so that the crosshair has somewhere to put an order; returns what it is on.
    FSkirmishAim LookAtFloor(FSkirmishTestWorld& Skirmish)
    {
        ASkirmishController* C = Skirmish.Controller;
        // Shallow enough to look past the controlled group, which the camera frames.
        C->SetControlRotation(FRotator(-20.f, 0.f, 0.f));
        Skirmish.Tick(60);
        C->SetControlRotation(FRotator(-20.f, 0.f, 0.f));
        // The camera only follows for a player. It keeps this view after, so that no drag follows it.
        C->Player = NewObject<ULocalPlayer>(GEngine);
        if (C->PlayerCameraManager) { C->PlayerCameraManager->UpdateCamera(0.1f); }
        C->Player = nullptr;
        FVector Start, Direction;
        return C->GetOrderInput()->GetAimRay(Start, Direction) ? C->GetOrderInput()->ResolveAim(Start, Direction) : FSkirmishAim();
    }
}

// T, E or V leaves an order waiting; a left click or the same key places it.
ORDER_TEST(FArmedOrderTest, "Orders.Command.ArmedOrderFlow")
bool FArmedOrderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    USkirmishOrderInputComponent& Input = *C->GetOrderInput();
    const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    const auto Click = [&Input]() { Input.SelectPressed(); Input.SelectReleased(); };
    const auto Recipients = [C]() { return C->GetSelection()->GetRecipients(); };

    const FSkirmishAim Floor = LookAtFloor(Skirmish);
    if (!TestTrue(TEXT("the crosshair is on the floor"), Floor.Kind == ESkirmishAim::Ground)) { return false; }

    // E, press, drag, release.
    Select(C, { 1 });
    FString Before = OrdersText(C);
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    TestTrue(TEXT("E arms"), Input.IsArmed() && Input.GetArmedVerb() == EOrderVerb::AttackMove);
    TestEqual(TEXT("and orders nothing"), OrdersText(C), Before);
    Input.SelectPressed();
    TestTrue(TEXT("the left button places"), Input.IsPlacing());
    Input.DragOrder(Floor.Point + FVector(0.f, 800.f, 0.f));
    Input.SelectReleased();
    TestTrue(TEXT("attack-move"), Is(C, 1, EGroupOrder::AttackMove));
    TestEqual(TEXT("facing as dragged"), Commands->GetOrder(1).Yaw.Get(-999.f), 90.f, 0.5f);
    TestFalse(TEXT("then disarmed"), Input.IsArmed());
    TestEqual(TEXT("and nobody selected"), Recipients().Num(), 0);

    // T, then T again held, dragged and released: the key places as the button does.
    LookAtFloor(Skirmish);
    Select(C, { 1 });
    Before = OrdersText(C);
    Input.ArmOrder(EKeys::T, EOrderVerb::Move);
    Input.ReleaseOrder(EKeys::T);
    TestTrue(TEXT("T waits"), Input.GetArmedVerb() == EOrderVerb::Move && !Input.IsGesturing());
    TestEqual(TEXT("and orders nothing"), OrdersText(C), Before);
    Input.ArmOrder(EKeys::T, EOrderVerb::Move);
    TestTrue(TEXT("T held places"), Input.IsPlacing());
    Input.DragOrder(Floor.Point + FVector(0.f, 800.f, 0.f));
    Input.ReleaseOrder(EKeys::T);
    TestTrue(TEXT("T T moves"), Is(C, 1, EGroupOrder::Move) && FVector::Dist2D(Commands->GetOrder(1).Goal, Floor.Point) < 500.0);
    TestEqual(TEXT("T: facing as dragged"), Commands->GetOrder(1).Yaw.Get(-999.f), 90.f, 0.5f);
    TestTrue(TEXT("T T disarms and clears"), !Input.IsArmed() && Recipients().Num() == 0);
    for (const bool bScout : { false, true })
    {
        LookAtFloor(Skirmish);
        Select(C, { 1 });
        const FKey Key = bScout ? EKeys::V : EKeys::E;
        const EOrderVerb Verb = bScout ? EOrderVerb::Scout : EOrderVerb::AttackMove;
        Input.ArmOrder(Key, Verb);
        Input.ReleaseOrder(Key);
        Input.ArmOrder(Key, Verb);
        Input.ReleaseOrder(Key);
        TestTrue(Key.ToString() + TEXT(" twice places it"), Is(C, 1, bScout ? EGroupOrder::Scout : EGroupOrder::AttackMove)
            && !Input.IsArmed() && Recipients().Num() == 0);
    }

    // Back off the crosshair and standing still, for what follows.
    MoveGroupTo(C->GetMatch()->GetCommands(), 1, FVector2D(-600.0, -600.0));
    C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Defend, At(C, 1)));

    // With nothing under the pointer (tactical view, and no mouse here) there is nowhere to put it: it goes on waiting.
    C->GetView()->TacticalPressed(5.0);
    Select(C, { 1 });
    Before = OrdersText(C);
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.ReleaseOrder(EKeys::E);
    TestTrue(TEXT("nowhere: still waiting"), Input.IsArmed() && !Input.IsGesturing() && Recipients().Num() == 1);
    TestEqual(TEXT("nowhere: no order"), OrdersText(C), Before);
    C->GetView()->TacticalReleased(6.0);

    // Cancelled while the key is held: its release gives nothing.
    for (const bool bEsc : { false, true })
    {
        LookAtFloor(Skirmish);
        Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
        if (!Input.IsGesturing()) { Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove); }
        TestTrue(TEXT("key held"), Input.IsPlacing());
        if (bEsc) { C->CancelPressed(); } else { Input.PressOrder(EKeys::RightMouseButton, EOrderVerb::Smart); }
        Input.ReleaseOrder(EKeys::E);
        TestTrue(TEXT("put away"), !Input.IsArmed() && !Input.IsGesturing());
        TestEqual(TEXT("and nothing given"), OrdersText(C), Before);
    }

    // Another key switches.
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.ArmOrder(EKeys::T, EOrderVerb::Move);
    TestTrue(TEXT("E then T"), Input.GetArmedVerb() == EOrderVerb::Move && !Input.IsGesturing());
    TestEqual(TEXT("switching orders nothing"), OrdersText(C), Before);

    // Right click and Esc disarm, and nothing else.
    Input.PressOrder(EKeys::RightMouseButton, EOrderVerb::Smart);
    TestTrue(TEXT("right click disarms"), !Input.IsArmed() && !Input.GetPressAim());
    Input.ReleaseOrder(EKeys::RightMouseButton);
    TestEqual(TEXT("no smart order"), OrdersText(C), Before);
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    C->CancelPressed();
    TestFalse(TEXT("Esc disarms"), Input.IsArmed());
    TestTrue(TEXT("Esc takes only that"), Recipients().Num() == 1 && !C->GetFlow()->IsMatchMenuOpen());
    for (const bool bEsc : { false, true })
    {
        LookAtFloor(Skirmish);
        Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
        Input.SelectPressed();
        if (bEsc) { C->CancelPressed(); } else { Input.PressOrder(EKeys::RightMouseButton, EOrderVerb::Smart); }
        Input.SelectReleased();
        TestTrue(TEXT("cancelled while held"), !Input.IsArmed() && !Input.IsGesturing());
        TestEqual(TEXT("no order from that"), OrdersText(C), Before);
    }

    // Tactical view keeps it, dropping only a held button.
    LookAtFloor(Skirmish);
    Input.ArmOrder(EKeys::V, EOrderVerb::Scout);
    Input.SelectPressed();
    C->GetView()->TacticalPressed(10.0);
    TestTrue(TEXT("Q keeps it armed"), Input.IsArmed() && !Input.IsGesturing());
    C->GetView()->TacticalReleased(11.0);
    Input.SelectReleased();
    TestTrue(TEXT("and out again"), Input.IsArmed());
    TestEqual(TEXT("Q orders nothing"), OrdersText(C), Before);
    LookAtFloor(Skirmish);
    Click();
    TestTrue(TEXT("V click scouts"), Is(C, 1, EGroupOrder::Scout) && !Input.IsArmed());

    // A number changes the recipients; twice takes control and disarms.
    Select(C, { 1 });
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    C->GetSelection()->TapNumber(2, false, 100.0);
    TestTrue(TEXT("still armed"), Input.IsArmed());
    TestTrue(TEXT("for group 2"), Recipients() == TArray<int32>({ 2 }));
    C->GetSelection()->TapNumber(2, false, 100.1);
    TestTrue(TEXT("control passes and disarms"), C->GetSelection()->GetActiveGroup() == 2 && !Input.IsArmed());
    C->GetSelection()->SelectGroup(0);

    // At a visible enemy, E attacks that one.
    const FSkirmishAim Spot = LookAtFloor(Skirmish);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot.Point));
    Select(C, { 1 });
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.SelectPressed();
    TestTrue(TEXT("on the enemy"), Input.GetPressAim() && Input.GetPressAim()->Kind == ESkirmishAim::Enemy);
    TestFalse(TEXT("not placed"), Input.IsPlacing());
    Input.SelectReleased();
    TestTrue(TEXT("attack target"), Is(C, 1, EGroupOrder::AttackTarget) && Commands->GetOrder(1).Target == Enemy);
    TestFalse(TEXT("disarmed"), Input.IsArmed());

    // Refused: stays armed for another try.
    Select(C, { 1 });
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.SelectPressed();
    Enemy->Destroy();
    Input.SelectReleased();
    TestTrue(TEXT("refused stays armed"), Input.IsArmed() && Recipients().Num() == 1);
    TestEqual(TEXT("and says why"), C->GetNotices()->GetNotice(), FString(TEXT("Target lost")));
    C->CancelPressed();

    // Recipients lost under a held button: the order is not the Controlled group's instead.
    LookAtFloor(Skirmish);
    Select(C, { 2 });
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.SelectPressed();
    for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(2)) { Member->Destroy(); }
    Skirmish.Tick(5);
    Input.SelectReleased();
    TestTrue(TEXT("the Commander is not sent"), Is(C, 0, EGroupOrder::Defend) && Commands->IsControlledInHand());
    TestFalse(TEXT("and the verb is put away"), Input.IsArmed());

    // The controlled group dying passes control, which disarms.
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.UpdateOrderPreview();
    TestTrue(TEXT("armed"), Input.IsArmed());
    C->GetSelection()->GetGroupAnchor(0)->Destroy();
    Skirmish.Tick(5);
    TestTrue(TEXT("disarmed with the new group"), C->GetSelection()->GetActiveGroup() == 1 && !Input.IsArmed());
    return true;
}

// A verb armed for recipients is put away with them: the next click is not the Controlled group's.
ORDER_TEST(FArmedLosesRecipientsTest, "Orders.Command.ArmedDisarmsWithoutRecipients")
bool FArmedLosesRecipientsTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    USkirmishOrderInputComponent& Input = *C->GetOrderInput();
    const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    const auto CommanderUntouched = [&]() { return Is(C, 0, EGroupOrder::Defend) && Commands->IsControlledInHand(); };

    const TPair<const TCHAR*, TFunction<void()>> Losses[] = {
        { TEXT("X"), [&]() { Input.StopSelected(); } },
        { TEXT("F"), [&]() { Input.FollowCommander(); } },
        { TEXT("H"), [&]() { Input.ToggleHoldFire(); } },
        { TEXT("C"), [&]() { Input.ChargeSelected(); } },
        { TEXT("wiped out"), [&]()
            {
                for (ASkirmishCharacter* Member : C->GetSelection()->GetGroupMembers(1)) { Member->Destroy(); }
                Skirmish.Tick(5);
            } },
    };
    for (const auto& Loss : Losses)
    {
        const FString What = Loss.Key;
        LookAtFloor(Skirmish);
        Select(C, { 1 });
        Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
        Loss.Value();
        Input.UpdateOrderPreview();   // the next frame
        TestTrue(What + TEXT(": disarmed"), !Input.IsArmed() && C->GetSelection()->GetRecipients().Num() == (What == TEXT("H") ? 1 : 0));
        Input.SelectPressed();
        Input.SelectReleased();
        TestTrue(What + TEXT(": the Commander is not sent"), CommanderUntouched());
    }

    // The same keys put away a verb waiting for the Controlled group, even when they then change nothing.
    Select(C, {});
    const TPair<const TCHAR*, TFunction<void()>> Keys[] = {
        { TEXT("X in hand"), [&]() { Input.StopSelected(); } },
        { TEXT("refused F"), [&]() { Input.FollowCommander(); } },
        { TEXT("H"), [&]() { Input.ToggleHoldFire(); Input.ToggleHoldFire(); } },
        { TEXT("C"), [&]() { Input.ChargeSelected(); Input.StopSelected(); } } };
    for (const auto& Key : Keys)
    {
        Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
        TestTrue(FString(Key.Key) + TEXT(": waiting"), Input.IsArmed());
        Key.Value();
        TestFalse(FString(Key.Key) + TEXT(": put away"), Input.IsArmed());
    }

    // Under a held key they are ignored.
    LookAtFloor(Skirmish);
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    const FString Before = OrdersText(C);
    for (const auto& Key : Keys) { Key.Value(); }
    TestTrue(TEXT("still held"), Input.IsPlacing() && Input.IsArmed());
    TestTrue(TEXT("nothing changed"), OrdersText(C) == Before && !Commands->IsHoldingFire(0) && Commands->IsControlledInHand());
    Input.ReleaseOrder(EKeys::E);
    TestTrue(TEXT("and its release gives the order"), Is(C, 0, EGroupOrder::AttackMove));
    C->GetOrderInput()->StopSelected();

    // A pad order ends a verb armed on the keys.
    LookAtFloor(Skirmish);
    Input.ArmOrder(EKeys::T, EOrderVerb::Move);
    Input.PressOrder(EKeys::Gamepad_RightTrigger, EOrderVerb::Smart);
    Input.ReleaseOrder(EKeys::Gamepad_RightTrigger);
    TestTrue(TEXT("the pad's order is given"), Is(C, 0, EGroupOrder::Move));
    TestFalse(TEXT("and the key's verb put away"), Input.IsArmed());
    return true;
}

// A Defend whose walk is given up guards where it stopped; a leashed post stays put.
ORDER_TEST(FDefendStopsShortTest, "Orders.Command.DefendStoppedShortGuardsThere")
bool FDefendStopsShortTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    const FVector Far = At(C, 1) + FVector(2000.0, 0.0, 0.0);
    TestTrue(TEXT("sent"), Commands->Issue(1, Order(EGroupOrder::Defend, Far)));
    const FVector Post = At(C, 2) + FVector(2000.0, 0.0, 0.0);
    Commands->Stand(2, Post, 0.f, At(C, 2), 300.f);
    Skirmish.Tick(5);
    for (const int32 Group : { 1, 2 }) { C->GetSelection()->GetGroupAnchor(Group)->GetMover()->ClearMoveOrder(); }   // as on giving up
    Skirmish.Tick(2);
    TestTrue(TEXT("it guards where it stands"), FVector::Dist2D(Commands->GetOrder(1).Goal, At(C, 1)) < 20.0);
    TestTrue(TEXT("a leashed post stays"), FVector::Dist2D(Commands->GetOrder(2).Goal, Post) < 1.0);
    return true;
}

// With nobody selected, orders in a match are the Controlled group's, the Commander included.
ORDER_TEST(FControlledFallbackTest, "Orders.Command.ControlledGroupFallback")
bool FControlledFallbackTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    USkirmishOrderInputComponent& Input = *C->GetOrderInput();
    const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    const auto Click = [&Input]() { Input.SelectPressed(); Input.SelectReleased(); };
    const auto RightClick = [&Input]() { Input.PressOrder(EKeys::RightMouseButton, EOrderVerb::Smart); Input.ReleaseOrder(EKeys::RightMouseButton); };
    TestTrue(TEXT("the controlled group"), Input.EffectiveRecipients() == TArray<int32>({ 0 }));

    // The preview and the prompt: for the Controlled group only while armed or held. A pointer needs a player.
    Input.StopSelected();
    LookAtFloor(Skirmish);
    C->Player = NewObject<ULocalPlayer>(GEngine);
    bool bValid = false;
    Input.UpdateOrderPreview();
    TestNull(TEXT("unarmed: no preview"), Input.GetPreview());
    TestTrue(TEXT("unarmed: no prompt"), Input.OrderPrompt(bValid).IsEmpty());
    Input.ArmOrder(EKeys::V, EOrderVerb::Scout);
    Input.UpdateOrderPreview();
    TestNotNull(TEXT("armed: preview"), Input.GetPreview());
    TestEqual(TEXT("armed: prompt"), Input.OrderPrompt(bValid), FString(TEXT("C scout here. V or click to place")));
    Input.ArmOrder(EKeys::E, EOrderVerb::AttackMove);
    Input.UpdateOrderPreview();
    TestEqual(TEXT("E prompt"), Input.OrderPrompt(bValid), FString(TEXT("Attack-move C here. E or click to place")));
    C->CancelPressed();
    Input.UpdateOrderPreview();
    TestNull(TEXT("disarmed: gone"), Input.GetPreview());
    Input.PressOrder(EKeys::RightMouseButton, EOrderVerb::Smart);
    Input.UpdateOrderPreview();
    TestNotNull(TEXT("right button held: preview"), Input.GetPreview());
    TestEqual(TEXT("held: prompt"), Input.OrderPrompt(bValid), FString(TEXT("Release to move; drag to face")));
    Input.ReleaseOrder(EKeys::RightMouseButton);
    C->Player = nullptr;
    Input.StopSelected();

    Input.ChargeSelected();
    TestTrue(TEXT("C charges"), Is(C, 0, EGroupOrder::Charge) && !Commands->IsControlledInHand() && Commands->HasExplicitOrder(0));
    TestTrue(TEXT("nobody else"), Is(C, 1, EGroupOrder::Defend));
    Input.StopSelected();
    TestTrue(TEXT("X: in hand"), Commands->IsControlledInHand() && !Commands->HasExplicitOrder(0));

    const FSkirmishAim Floor = LookAtFloor(Skirmish);
    Input.ArmOrder(EKeys::T, EOrderVerb::Move);
    Click();
    TestTrue(TEXT("T and click"), Is(C, 0, EGroupOrder::Move) && !Commands->IsControlledInHand());
    TestTrue(TEXT("there"), FVector::Dist2D(Commands->GetOrder(0).Goal, Floor.Point) < 100.0);

    Input.StopSelected();
    LookAtFloor(Skirmish);
    RightClick();
    TestTrue(TEXT("right click on ground moves"), Is(C, 0, EGroupOrder::Move) && !Commands->IsControlledInHand());

    Input.StopSelected();
    const FSkirmishAim Spot = LookAtFloor(Skirmish);
    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Spot.Point));
    RightClick();
    TestTrue(TEXT("on an enemy attacks it"), Is(C, 0, EGroupOrder::AttackTarget) && Commands->GetOrder(0).Target == Enemy);
    Enemy->Destroy();
    Input.StopSelected();

    TestTrue(TEXT("on a friendly follows it"), Input.OrderContext(Aimed(ESkirmishAim::Friendly, At(C, 1), 1)) && Follows(C, 0, 1));
    Skirmish.Tick(200);
    FString Before = OrdersText(C);
    Input.FollowCommander();
    TestEqual(TEXT("the Commander cannot F"), OrdersText(C), Before);
    TestEqual(TEXT("and is told"), C->GetNotices()->GetNotice(), FString(TEXT("The Commander cannot follow itself")));
    Input.StopSelected();

    C->GetSelection()->SelectGroup(1);
    Input.FollowCommander();
    TestTrue(TEXT("F on another follows the Commander"), Follows(C, 1, 0));
    C->GetSelection()->SelectGroup(0);

    // With recipients, only they.
    C->GetMatch()->GetCommands()->Issue(0, Order(EGroupOrder::Attack, At(C, 0)));
    const FVector Own = Commands->GetOrder(0).Goal;
    const auto OwnKept = [&]() { return Is(C, 0, EGroupOrder::Attack) && Commands->GetOrder(0).Goal == Own && !Commands->IsControlledInHand(); };
    Select(C, { 1 });
    Input.ChargeSelected();
    TestTrue(TEXT("C for the recipient"), Is(C, 1, EGroupOrder::Charge) && OwnKept());
    Select(C, { 1 });
    TestTrue(TEXT("right click for the recipient"), Input.OrderContext(OnGround(400.f, -300.f)) && Is(C, 1, EGroupOrder::Move) && OwnKept());
    Select(C, { 1 });
    Input.StopSelected();
    TestTrue(TEXT("X for the recipient"), Is(C, 1, EGroupOrder::Defend) && OwnKept());
    Select(C, { 1 });
    Input.FollowCommander();
    TestTrue(TEXT("F for the recipient"), Follows(C, 1, 0) && OwnKept());
    return true;
}

ORDER_TEST(FChargeOrderTest, "Orders.Command.Charge")
bool FChargeOrderTest::RunTest(const FString&)
{
    const auto Gap = [](const FVector& A, const AActor* B) { return FVector::Dist2D(A, B->GetActorLocation()); };
    // A melee Group goes from enemy to enemy at any distance and stays where it ends.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,S1")))) { return false; }
        Skirmish.bFight = false;
        ASkirmishController* C = Skirmish.Controller;
        UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
        const FVector Start = At(C, 1);
        ASkirmishCharacter* First = SpawnEnemy(Skirmish, FVector2D(Start.X + 2500.f, Start.Y + 600.f));
        ASkirmishCharacter* Second = SpawnEnemy(Skirmish, FVector2D(Start.X + 2500.f, Start.Y + 1800.f));
        TestTrue(TEXT("beyond its sight"), Gap(Start, First) > C->GetSelection()->GetGroupAnchor(1)->GetReach().SightCm);
        Commands->SetHoldFire(1, true);
        TestTrue(TEXT("charges"), Commands->Issue(1, Order(EGroupOrder::Charge)));
        TestFalse(TEXT("hold fire off"), Commands->IsHoldingFire(1));
        TestEqual(TEXT("named"), FString(GroupOrderName(EGroupOrder::Charge)), FString(TEXT("CHARGE")));

        const FSkirmishGroupView View = BuildHudState(*C).Groups[1];
        TestTrue(TEXT("no destination or route"), !View.Destination.IsSet() && View.Route.Num() == 0);
        TestEqual(TEXT("card says so"), ActivityText(View), FString(TEXT("Charge")));
        TestEqual(TEXT("attack icon"), FString(OrderIconName(View.Order)), FString(TEXT("T_Order_Attack")));

        Skirmish.Tick(90);
        TestTrue(TEXT("at the nearer"), Gap(At(C, 1), First) < Gap(Start, First) - 200.0);
        First->Destroy();
        const double WasFromSecond = Gap(At(C, 1), Second);
        Skirmish.Tick(60);
        TestTrue(TEXT("then the next"), Gap(At(C, 1), Second) < WasFromSecond - 100.0);
        Second->Destroy();
        Skirmish.Tick(30);
        const FVector Ended = At(C, 1);
        Skirmish.Tick(180);
        TestTrue(TEXT("stands with none seen"), FVector::Dist2D(At(C, 1), Ended) < 50.0 && FVector::Dist2D(Ended, Start) > 300.0);
        TestTrue(TEXT("still charging"), Is(C, 1, EGroupOrder::Charge));
        ASkirmishCharacter* Third = SpawnEnemy(Skirmish, FVector2D(Start));
        const double WasFromThird = Gap(At(C, 1), Third);
        Skirmish.Tick(60);
        TestTrue(TEXT("sets off again"), Gap(At(C, 1), Third) < WasFromThird - 100.0);

        // Holding fire stops it on the spot; free to fire, it goes on.
        Third->Destroy();
        ASkirmishCharacter* Far = SpawnEnemy(Skirmish, FVector2D(Start.X - 100.f, Start.Y + 2400.f));
        Skirmish.Tick(30);
        Commands->SetHoldFire(1, true);
        Skirmish.Tick(30);
        const FVector Held = At(C, 1);
        Skirmish.Tick(90);
        TestTrue(TEXT("holding, it stands"), FVector::Dist2D(At(C, 1), Held) < 30.0 && Is(C, 1, EGroupOrder::Charge));
        Commands->SetHoldFire(1, false);
        const double WasFromFar = Gap(At(C, 1), Far);
        Skirmish.Tick(60);
        TestTrue(TEXT("free, it goes on"), Gap(At(C, 1), Far) < WasFromFar - 100.0);

        // One that reaches it on the way becomes its target.
        ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(1);
        ASkirmishCharacter* Between = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(90.0, 0.0));
        Skirmish.Tick(2);
        TestTrue(TEXT("turns on the one in contact"), Anchor->GetAttack()->GetAttackTarget() == Between);
        Between->Destroy();
        Skirmish.Tick(2);
        TestTrue(TEXT("then goes on"), Anchor->GetAttack()->GetAttackTarget() == Far);

        // One given up as unreachable is still turned on once it reaches the Group, and left alone until then.
        ASkirmishCharacter* GivenUp = SpawnEnemy(Skirmish, FVector2D(At(C, 1)) + FVector2D(90.0, 0.0));
        GivenUp->SetGroupId(7);
        Far->SetGroupId(8);
        FGroupEngageQuery Query;
        Query.Order = EGroupOrder::Charge;
        const TArray<ASkirmishCharacter*> Members = Commands->GetRoster()->GetMembers(1);
        TestTrue(TEXT("given up, but in contact"), SkirmishFindGroupTarget(Members, Query, At(C, 1), 0.f, { 7 }).Target == GivenUp);
        GivenUp->Destroy();
        TestNull(TEXT("given up and away"), SkirmishFindGroupTarget(Members, Query, At(C, 1), 0.f, { 8 }).Target);
    }
    // Shooters stop in range.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1")))) { return false; }
        ASkirmishController* C = Skirmish.Controller;
        const FVector Start = At(C, 1);
        ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(Start.X + 2500.f, Start.Y + 1800.f));
        C->GetMatch()->GetCommands()->Issue(1, Order(EGroupOrder::Charge));
        const ASkirmishCharacter* Archer = C->GetSelection()->GetGroupAnchor(1);
        for (int32 i = 0; i < 900 && !WasAttacked(Skirmish, Enemy); ++i) { Run(Skirmish, 1); }
        TestTrue(TEXT("shoots"), WasAttacked(Skirmish, Enemy));
        TestTrue(TEXT("from range"), IsValid(Enemy) && Gap(At(C, 1), Enemy) > 300.0 && Gap(At(C, 1), Enemy) < Archer->GetReach().RangeCm + 100.0);
    }
    // The Controlled group, scouting out of a charge, and what still ends in Attack.
    {
        FSkirmishTestWorld Skirmish;
        if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,S1")))) { return false; }
        Skirmish.bFight = false;
        ASkirmishController* C = Skirmish.Controller;
        UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();

        TestTrue(TEXT("controlled charges"), Commands->Issue(0, Order(EGroupOrder::Charge)) && !Commands->IsControlledInHand());
        Commands->NotifyControlledMove(Skirmish.World->GetTimeSeconds());
        TestTrue(TEXT("movement cancels it"), Commands->IsControlledInHand() && !Is(C, 0, EGroupOrder::Charge));
        Skirmish.Tick(90);
        TestTrue(TEXT("for good"), Commands->IsControlledInHand() && !Is(C, 0, EGroupOrder::Charge));
        Commands->Issue(0, Order(EGroupOrder::Charge));
        C->GetSelection()->SelectGroup(1);
        TestTrue(TEXT("left, it charges on"), Is(C, 0, EGroupOrder::Charge));
        C->GetSelection()->SelectGroup(0);
        TestTrue(TEXT("back, still charging"), Is(C, 0, EGroupOrder::Charge) && !Commands->IsControlledInHand());

        // A direction already held when the order is given does not cancel it: only one pressed after does.
        const double Walking = Skirmish.World->GetTimeSeconds();
        Commands->NotifyControlledMove(Walking);
        Commands->Issue(0, Order(EGroupOrder::Charge));
        Commands->NotifyControlledMove(Walking + 0.05);
        Commands->NotifyControlledMove(Walking + 0.10);
        TestTrue(TEXT("held through the order"), Is(C, 0, EGroupOrder::Charge) && !Commands->IsControlledInHand());
        Commands->NotifyControlledMove(Walking + 0.5);
        TestTrue(TEXT("pressed again, it cancels"), Commands->IsControlledInHand() && !Is(C, 0, EGroupOrder::Charge));
        Commands->Issue(0, Order(EGroupOrder::Charge));

        const FGroupOrder Ahead = Order(EGroupOrder::Scout, At(C, 1) + FVector(2000.0, 0.0, 0.0));
        Commands->Issue(1, Order(EGroupOrder::Charge));
        Commands->Issue(1, Ahead);
        Skirmish.Tick(30);
        Commands->Issue(1, Ahead);
        Commands->GetRoster()->DamageGroup(1, 1);
        Skirmish.Tick(1);
        TestTrue(TEXT("contact ends the charge too"), Is(C, 1, EGroupOrder::Defend));
        TestTrue(TEXT("where it is"), FVector::Dist2D(Commands->GetOrder(1).Goal, At(C, 1)) < 100.0);

        Commands->Issue(1, Order(EGroupOrder::AttackMove, At(C, 1) + FVector(300.0, 0.0, 0.0)));
        for (int32 i = 0; i < 600 && Is(C, 1, EGroupOrder::AttackMove); ++i) { Skirmish.Tick(1); }
        TestTrue(TEXT("an attack-move still ends in Attack"), Is(C, 1, EGroupOrder::Attack));
    }
    return true;
}

ORDER_TEST(FChargeKeyTest, "Orders.Command.ChargeKey")
bool FChargeKeyTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    Skirmish.bFight = false;
    ASkirmishController* C = Skirmish.Controller;
    USkirmishOrderInputComponent& Input = *C->GetOrderInput();
    UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    const auto Recipients = [C]() { return C->GetSelection()->GetRecipients().Num(); };
    const auto Notice = [C]() { return C->GetNotices()->GetNotice(); };

    Commands->SetHoldFire(1, true);
    Select(C, { 1 });
    Input.ChargeSelected();
    TestTrue(TEXT("charges at once"), Is(C, 1, EGroupOrder::Charge) && !Commands->IsHoldingFire(1) && Recipients() == 0);
    TestEqual(TEXT("with nobody in sight it says so"), Notice(), FString(TEXT("1: no enemy in sight")));

    SpawnEnemy(Skirmish, FVector2D(3000.0, 0.0));
    Skirmish.Tick(200);
    Commands->SetHoldFire(2, true);
    Select(C, { 2 });
    Input.ChargeSelected();
    TestEqual(TEXT("with one seen it names the released"), Notice(), FString(TEXT("2: attacking, hold fire off")));
    Skirmish.Tick(200);
    Select(C, { 2 });
    Input.ChargeSelected();
    TestTrue(TEXT("and otherwise nothing"), Notice().IsEmpty());

    // 1, H, T: holding fire keeps the selection for the next order.
    Select(C, { 1 });
    Input.ToggleHoldFire();
    Input.ArmOrder(EKeys::T, EOrderVerb::Move);
    TestTrue(TEXT("H then T"), Recipients() == 1 && Input.IsArmed() && Commands->IsHoldingFire(1));
    return true;
}

ORDER_TEST(FChargeArrangedTest, "Orders.Command.ChargeArranging")
bool FChargeArrangedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("arranging"), OpenArranging(Skirmish, TEXT("C1,S1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ToggleCommandGroup(1);
    C->GetOrderInput()->ChargeSelected();
    TestTrue(TEXT("charging"), Is(C, 1, EGroupOrder::Charge));
    TestFalse(TEXT("nobody is told of no enemy while arranging"), C->GetNotices()->GetNotice().Contains(TEXT("no enemy")));
    // A charge has no spot of its own: the Group still takes its room where it stands.
    C->GetSelection()->SelectGroup(0);
    C->GetSelection()->ToggleCommandGroup(2);
    C->GetOrderInput()->OrderMoveTo(At(C, 1));
    TestTrue(TEXT("nobody is put on top of it"), FVector::Dist2D(C->GetMatch()->GetCommands()->GetOrder(2).Goal, At(C, 1)) > 100.0);
    return true;
}

#endif
