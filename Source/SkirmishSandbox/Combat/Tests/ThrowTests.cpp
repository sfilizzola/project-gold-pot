#include "Match/SkirmishFieldComponent.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Characters/SkirmishProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSkirmishThrowTest, "Combat.Field.EachFigureThrows")
bool FSkirmishThrowTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    Skirmish.bFight = false;
    FArmyTeam Dwarves, Orcs;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    if (!FArmyTeam::Parse(TEXT("Dwarves:Berserkers"), Rules, Dwarves)
        || !FArmyTeam::Parse(TEXT("Orcs:Archers"), Rules, Orcs)) { return false; }
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), Dwarves, Orcs);
    Skirmish.Tick(5);
    UGroupCommandComponent* Teams[] = {Skirmish.Controller->GetMatch()->GetCommands(), Skirmish.Controller->GetMatch()->GetEnemyCommands()};
    // Let the real battle pick targets and issue a simultaneous volley.
    for (int32 Side = 0; Side < 2; ++Side)
    {
        int32 Index = 0;
        for (ASkirmishCharacter* Member : Teams[Side]->GetRoster()->GetMembers(1))
        {
            Member->SetActorLocation(FVector(Side ? 300 : -300, 150 * (Index++ - 1), Member->GetActorLocation().Z));
            Member->SetActorRotation(FRotator(0, Side ? 180 : 0, 0));
            Member->GetCharacterMovement()->StopMovementImmediately();
            Member->SetSeen(true);
        }
    }
    Skirmish.Controller->GetMatch()->GetBattle()->Resolve();
    const int32 Health[] = {Teams[0]->GetRoster()->GetHealth(1), Teams[1]->GetRoster()->GetHealth(1)};
    Skirmish.Tick(34);
    TSet<AActor*> Volley;
    for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It)
    {
        Volley.Add(It->GetOwner());
        It->Destroy();
    }
    TestEqual(TEXT("both squads throw once per member"), Volley.Num(), 6);
    Skirmish.Tick(31);
    for (int32 Side = 0; Side < 2; ++Side)
    {
        TestTrue(TEXT("battle dealt damage"), Health[Side] < Teams[Side]->GetRoster()->GetMaxHealth(1));
        TestEqual(TEXT("release adds no damage"), Teams[Side]->GetRoster()->GetHealth(1), Health[Side]);
        const bool bAxe = Side == 0;
        const FName Bone = bAxe ? TEXT("axe_r") : TEXT("spear_r");
        const FString Name = bAxe ? TEXT("SM_ThrowingAxe") : TEXT("SM_ThrowingSpear");
        ASkirmishCharacter* Target = Teams[1-Side]->GetRoster()->GetAnchor(0);
        for (int32 Count = 3; Count >= 1; --Count)
        {
            const auto Members = Teams[Side]->GetRoster()->GetMembers(1);
            if (!TestEqual(Name + TEXT(" standing"), Members.Num(), Count)) { return false; }
            for (ASkirmishCharacter* Member : Members) { Member->Strikes(*Target, false, 2500.f); }
            Skirmish.Tick(26);
            TestFalse(Name + TEXT(" no early release"), bool(TActorIterator<ASkirmishProjectile>(Skirmish.World)));
            for (int32 Frame = 27; Frame <= 32; ++Frame)
            {
                Skirmish.Tick(1);
                if (TActorIterator<ASkirmishProjectile> Shot{Skirmish.World}; Shot) { break; }
            }
            TSet<AActor*> Owners;
            for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It)
            {
                ASkirmishCharacter* Owner = Cast<ASkirmishCharacter>(It->GetOwner());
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
            Skirmish.Tick(35);
            for (ASkirmishCharacter* Member : Members)
            {
                TestFalse(TEXT("rearmed"), Member->GetMesh()->IsBoneHiddenByName(Bone));
            }
            for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It) { It->Destroy(); }
            if (Count > 1) { Teams[Side]->GetRoster()->DamageGroup(1, FMath::DivideAndRoundUp(Teams[Side]->GetRoster()->GetHealth(1), Count)); }
        }
    }
    return true;
}

#endif
