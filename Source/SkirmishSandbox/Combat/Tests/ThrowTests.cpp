#include "TestSupport/SandboxOrderTestHelpers.h"
#include "Characters/SandboxProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSandboxThrowTest, "Combat.Field.EachFigureThrows")
bool FSandboxThrowTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("ready"), Sandbox.IsReady())) { return false; }
    Sandbox.bFight = false;
    FArmyTeam Dwarves, Orcs;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    if (!FArmyTeam::Parse(TEXT("Dwarves:Berserkers"), Rules, Dwarves)
        || !FArmyTeam::Parse(TEXT("Orcs:Archers"), Rules, Orcs)) { return false; }
    Sandbox.GameMode->SpawnTeams(Sandbox.Controller, Dwarves, Orcs);
    Sandbox.Tick(5);
    UGroupCommandComponent* Teams[] = {Sandbox.Controller->GetCommands(), Sandbox.Controller->GetEnemyCommands()};
    // Let the real battle pick targets and issue a simultaneous volley.
    for (int32 Side = 0; Side < 2; ++Side)
    {
        int32 Index = 0;
        for (ASandboxDummy* Member : Teams[Side]->GetMembers(1))
        {
            Member->SetActorLocation(FVector(Side ? 300 : -300, 150 * (Index++ - 1), Member->GetActorLocation().Z));
            Member->SetActorRotation(FRotator(0, Side ? 180 : 0, 0));
            Member->GetCharacterMovement()->StopMovementImmediately();
            Member->SetSeen(true);
        }
    }
    Sandbox.Controller->GetBattle()->Resolve();
    const int32 Health[] = {Teams[0]->GetHealth(1), Teams[1]->GetHealth(1)};
    Sandbox.Tick(34);
    TSet<AActor*> Volley;
    for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It)
    {
        Volley.Add(It->GetOwner());
        It->Destroy();
    }
    TestEqual(TEXT("both squads throw once per member"), Volley.Num(), 6);
    Sandbox.Tick(31);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        TestTrue(TEXT("battle dealt damage"), Health[Side] < Teams[Side]->GetMaxHealth(1));
        TestEqual(TEXT("release adds no damage"), Teams[Side]->GetHealth(1), Health[Side]);
        const bool bAxe = Side == 0;
        const FName Bone = bAxe ? TEXT("axe_r") : TEXT("spear_r");
        const FString Name = bAxe ? TEXT("SM_ThrowingAxe") : TEXT("SM_ThrowingSpear");
        ASandboxDummy* Target = Teams[1-Side]->GetAnchor(0);
        for (int32 Count = 3; Count >= 1; --Count)
        {
            const auto Members = Teams[Side]->GetMembers(1);
            if (!TestEqual(Name + TEXT(" standing"), Members.Num(), Count)) { return false; }
            for (ASandboxDummy* Member : Members) { Member->Strikes(*Target, false, 2500.f); }
            Sandbox.Tick(26);
            TestFalse(Name + TEXT(" no early release"), bool(TActorIterator<ASandboxProjectile>(Sandbox.World)));
            for (int32 Frame = 27; Frame <= 32; ++Frame)
            {
                Sandbox.Tick(1);
                if (TActorIterator<ASandboxProjectile> Shot{Sandbox.World}; Shot) { break; }
            }
            TSet<AActor*> Owners;
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It)
            {
                ASandboxDummy* Owner = Cast<ASandboxDummy>(It->GetOwner());
                if (!TestTrue(TEXT("shot belongs to a standing thrower"), Members.Contains(Owner))) { return false; }
                TestFalse(TEXT("only one shot per figure"), Owners.Contains(Owner));
                Owners.Add(Owner);
                TestTrue(TEXT("held weapon hidden"), Owner->GetMesh()->IsBoneHiddenByName(Bone));
                const auto* Visual = It->FindComponentByClass<UStaticMeshComponent>();
                TestEqual(TEXT("weapon mesh"), Visual->GetStaticMesh()->GetName(), Name);
                TestTrue(TEXT("native size"), Visual->GetComponentScale().Equals(FVector::OneVector));
                TestTrue(TEXT("from throwing hand"), FVector::Dist(It->GetActorLocation(),
                    Owner->GetMesh()->GetSocketLocation(TEXT("hand_r"))) < 0.1f);
                const FVector Velocity = It->FindComponentByClass<UProjectileMovementComponent>()->Velocity;
                TestTrue(TEXT("flies forward"), Velocity.GetSafeNormal().Equals(It->GetActorForwardVector(), .001));
                TestEqual(TEXT("only axes tick"), It->IsActorTickEnabled(), bAxe);
                if (It->IsActorTickEnabled()) { It->Tick(1.f / 60.f); }
                TestEqual(TEXT("only axes turn"), !Velocity.GetSafeNormal().Equals(It->GetActorForwardVector(), .001), bAxe);
            }
            TestEqual(Name + TEXT(" shots"), Owners.Num(), Count);
            Sandbox.Tick(35);
            for (ASandboxDummy* Member : Members)
            {
                TestFalse(TEXT("rearmed"), Member->GetMesh()->IsBoneHiddenByName(Bone));
            }
            for (TActorIterator<ASandboxProjectile> It(Sandbox.World); It; ++It) { It->Destroy(); }
            if (Count > 1) { Teams[Side]->DamageGroup(1, FMath::DivideAndRoundUp(Teams[Side]->GetHealth(1), Count)); }
        }
    }
    return true;
}

#endif
