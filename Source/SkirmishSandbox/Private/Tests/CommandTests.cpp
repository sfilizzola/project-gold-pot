#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SandboxOrderTestHelpers.h"
#include "SandboxProjectile.h"
#include "SkirmishFormation.h"
#include "GameFramework/ProjectileMovementComponent.h"

namespace
{
    // Ticks the world and flies the shots, which bare test worlds do not do.
    void Run(FSandboxTestWorld& Sandbox, int32 Frames)
    {
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            Sandbox.Tick(1);
            TArray<ASandboxProjectile*> Shots;
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { Shots.Add(*It); }
            for (ASandboxProjectile* Shot : Shots)
            {
                Shot->FindComponentByClass<UProjectileMovementComponent>()->TickComponent(1.f / 60.f, LEVELTICK_All, nullptr);
            }
        }
    }

    void Defend(ASandboxController* C, int32 Group)
    {
        C->ClickRecipient(INDEX_NONE, false);
        C->ToggleCommandGroup(Group);
        C->SetStanceDefend();
    }
}

ORDER_TEST(FDefendShootsTest, "Command.DefendShoots")
bool FDefendShootsTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1,L1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;

    Defend(C, 1);
    TestTrue(TEXT("Defend fires from the spot"), C->GetGroupAnchor(1)->GetFireRule() == EFireRule::FromSpot);
    // Behind the group, so that turning to shoot swings the formation round.
    ASandboxEnemy* Behind = SpawnEnemy(Sandbox, FVector2D(At(C, 1).X - 600.f, At(C, 1).Y));
    TMap<ASandboxDummy*, FVector> Stood;
    for (ASandboxDummy* Member : C->GetGroupMembers(1)) { Stood.Add(Member, Member->GetActorLocation()); }
    Run(Sandbox, 120);
    TestTrue(TEXT("ranged defenders shoot"), Behind->GetHitPoints() < Behind->GetMaxHitPoints());
    for (const TPair<ASandboxDummy*, FVector>& Member : Stood)
    {
        TestTrue(TEXT("and do not move"), FVector::Dist2D(Member.Key->GetActorLocation(), Member.Value) < 20.0);
    }
    Behind->Destroy();

    Defend(C, 2);
    Sandbox.Tick(30);
    ASandboxDummy* Brute = C->GetGroupAnchor(2);
    const FVector Spot = Brute->GetActorLocation();
    const float Yaw = Brute->GetActorRotation().Yaw;
    // The block's surface 200 cm from the spot.
    ASandboxEnemy* Near = SpawnEnemy(Sandbox, FVector2D(Spot.X, Spot.Y + 200.f + 0.5f * ASandboxEnemy::BlockSizeCm));
    double Farthest = 0.0;
    for (int32 i = 0; i < 18; ++i)
    {
        Sandbox.Tick(10);
        Farthest = FMath::Max(Farthest, FVector::Dist2D(Brute->GetActorLocation(), Spot));
    }
    TestTrue(TEXT("the melee defender steps out"), Farthest > 50.0);
    TestTrue(TEXT("and hits"), Near->GetHitPoints() < Near->GetMaxHitPoints());
    TestFalse(TEXT("on its feet"), Brute->bIsCrouched);
    Near->Destroy();
    Sandbox.Tick(180);
    TestTrue(TEXT("then walks back"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 50.0);
    TestTrue(TEXT("faces the way it did"), FMath::Abs(FMath::FindDeltaAngleDegrees(Brute->GetActorRotation().Yaw, Yaw)) < 5.f);
    TestTrue(TEXT("and crouches again"), Brute->bIsCrouched);

    const FVector Settled = Brute->GetActorLocation();
    ASandboxEnemy* Far = SpawnEnemy(Sandbox, FVector2D(Settled.X + 600.f, Settled.Y));
    Sandbox.Tick(120);
    TestTrue(TEXT("a far enemy does not draw it out"), FVector::Dist2D(Brute->GetActorLocation(), Settled) < 20.0);
    TestEqual(TEXT("and is not hit by it"), Far->GetHitPoints(), Far->GetMaxHitPoints());
    return true;
}

ORDER_TEST(FDefendFormsUpTest, "Command.DefendFormsUp")
bool FDefendFormsUpTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,M1")))) { return false; }
    ASandboxController* C = Sandbox.Controller;
    Defend(C, 1);
    const FVector Goal(400.f, -600.f, At(C, 1).Z);
    const float Yaw = 90.f;
    // Behind the ordered facing and in range all the way, so that turning to shoot would swing the formation.
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Goal.X, Goal.Y - 600.f));
    if (!TestEqual(TEXT("ordered"), C->OrderMoveTo(Goal, Yaw), 1)) { return false; }
    Run(Sandbox, 360);
    TestTrue(TEXT("shooting"), Enemy->GetHitPoints() < Enemy->GetMaxHitPoints());
    const TArray<ASandboxDummy*> Members = C->GetGroupMembers(1);
    const TArray<FVector2D> Offsets = SkirmishFormationOffsets(Members.Num(), SkirmishSpacingCm * Members[0]->GetBodyScale());
    for (int32 i = 1; i < Members.Num(); ++i)
    {
        const FVector Spot = At(C, 1) + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(Offsets[i].X, Offsets[i].Y, 0.f));
        const double Off = FVector::Dist2D(Members[i]->GetActorLocation(), Spot);
        TestTrue(FString::Printf(TEXT("follower %d holds its ordered spot (%.0f cm off)"), i, Off), Off < 40.0);
    }
    return true;
}

ORDER_TEST(FSeekEngageTest, "Command.SeekEngageDistance")
bool FSeekEngageTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("team"), SpawnSpread(Sandbox, TEXT("C1,L1")))) { return false; }
    ASandboxDummy* Brute = Sandbox.Controller->GetGroupAnchor(1);
    const FVector Spot = Brute->GetActorLocation();
    Brute->SetFireRule(EFireRule::Seek, 500.f);
    ASandboxEnemy* Enemy = SpawnEnemy(Sandbox, FVector2D(Spot.X + 700.f, Spot.Y));
    Sandbox.Tick(60);
    TestTrue(TEXT("an enemy beyond the engage distance is left alone"), FVector::Dist2D(Brute->GetActorLocation(), Spot) < 20.0);
    Enemy->SetActorLocation(FVector(Spot.X + 450.f, Spot.Y, Enemy->GetActorLocation().Z));
    Sandbox.Tick(60);
    TestTrue(TEXT("one within it is taken on"), FVector::Dist2D(Brute->GetActorLocation(), Spot) > 100.0);
    return true;
}

#endif
