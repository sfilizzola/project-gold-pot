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
    // A Berserker's close blow uses Chop, not Throw, so the held axe stays visible.
    ASkirmishCharacter* Berserker = Teams[0]->GetRoster()->GetAnchor(1);
    ASkirmishCharacter* Enemy = Teams[1]->GetRoster()->GetAnchor(0);
    Berserker->Strikes(*Enemy, true, 0.f);
    for (int32 Tick = 0; Tick < 45; ++Tick)
    {
        Skirmish.Tick(1);
        TestFalse(TEXT("close blow never hides axe"), Berserker->GetMesh()->IsBoneHiddenByName(TEXT("axe_r")));
        TestFalse(TEXT("close blow throws nothing"), bool(TActorIterator<ASkirmishProjectile>(Skirmish.World)));
    }
    return true;
}

namespace
{
    bool SetupElfArchers(FSkirmishTestWorld& Skirmish, const TCHAR* ElfSpec, UGroupCommandComponent*& Elves, UGroupCommandComponent*& Orcs)
    {
        if (!Skirmish.IsReady()) { return false; }
        Skirmish.bFight = false;
        FArmyTeam ElfTeam, OrcTeam;
        const FArmyRules& Rules = UArmyRulesSettings::GetRules();
        if (!FArmyTeam::Parse(ElfSpec, Rules, ElfTeam)
            || !FArmyTeam::Parse(TEXT("Orcs:Archers"), Rules, OrcTeam)) { return false; }
        USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), ElfTeam, OrcTeam);
        Skirmish.Tick(5);
        Elves = Skirmish.Controller->GetMatch()->GetCommands();
        Orcs = Skirmish.Controller->GetMatch()->GetEnemyCommands();
        UGroupCommandComponent* Teams[] = { Elves, Orcs };
        for (int32 Side = 0; Side < 2; ++Side)
        {
            for (int32 Group = 1; Group < Teams[Side]->GetRoster()->GetGroupCount(); ++Group)
            {
                int32 Index = 0;
                for (ASkirmishCharacter* Member : Teams[Side]->GetRoster()->GetMembers(Group))
                {
                    Member->SetActorLocation(FVector(Side ? 300 : -300 - 150 * (Group - 1), 150 * (Index++ - 1), Member->GetActorLocation().Z));
                    Member->SetActorRotation(FRotator(0, Side ? 180 : 0, 0));
                    Member->GetCharacterMovement()->StopMovementImmediately();
                    Member->SetSeen(true);
                }
            }
        }
        return true;
    }
}

ORDER_TEST(FSkirmishElfArrowTest, "Combat.Field.ElvesShootArrows")
bool FSkirmishElfArrowTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    UGroupCommandComponent* Elves = nullptr;
    UGroupCommandComponent* Orcs = nullptr;
    if (!TestTrue(TEXT("setup"), SetupElfArchers(Skirmish, TEXT("Elves:Archers"), Elves, Orcs))) { return false; }
    const auto Members = Elves->GetRoster()->GetMembers(1);
    ASkirmishCharacter* Target = Orcs->GetRoster()->GetAnchor(0);
    for (ASkirmishCharacter* Member : Members) { Member->Strikes(*Target, false, 2500.f); }
    Skirmish.Tick(40);
    TestFalse(TEXT("no arrow before release"), bool(TActorIterator<ASkirmishProjectile>(Skirmish.World)));
    int32 Frame = 40;
    for (; Frame < 47; )
    {
        ++Frame;
        Skirmish.Tick(1);
        if (TActorIterator<ASkirmishProjectile> Shot{Skirmish.World}; Shot) { break; }
    }
    TSet<AActor*> Owners;
    for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It)
    {
        ASkirmishCharacter* Owner = Cast<ASkirmishCharacter>(It->GetOwner());
        if (!TestTrue(TEXT("arrow belongs to an archer"), Members.Contains(Owner))) { return false; }
        TestFalse(TEXT("one arrow per figure"), Owners.Contains(Owner));
        Owners.Add(Owner);
        const auto* Visual = It->FindComponentByClass<UStaticMeshComponent>();
        TestEqual(TEXT("arrow mesh"), Visual && Visual->GetStaticMesh() ? Visual->GetStaticMesh()->GetName() : FString(), FString(TEXT("SM_ElfArrow")));
        TestTrue(TEXT("leaves bow hand"), FVector::Dist(It->GetActorLocation(),
            Owner->GetMesh()->GetSocketLocation(TEXT("hand_l"))) < 0.1f);
        TestFalse(TEXT("arrow does not tick"), It->IsActorTickEnabled());
        TestTrue(TEXT("held arrow hidden"), Owner->GetMesh()->IsBoneHiddenByName(TEXT("arrow")));
    }
    TestEqual(TEXT("one arrow per archer"), Owners.Num(), Members.Num());
    Skirmish.Tick(65 - Frame);
    for (ASkirmishCharacter* Member : Members)
    {
        TestFalse(TEXT("arrow shows again"), Member->GetMesh()->IsBoneHiddenByName(TEXT("arrow")));
    }
    for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It) { It->Destroy(); }

    // The Elf Commander shoots faster under the shipped times (0.85 s between blows).
    GetMutableDefault<UArmyRulesSettings>()->Rules.Combat.SecondsBetweenBlows = FArmyCombatRules().SecondsBetweenBlows;
    Refit(Skirmish);
    ASkirmishCharacter* Commander = Elves->GetRoster()->GetAnchor(0);
    TestEqual(TEXT("commander blow steps"), Commander->GetReach().BlowSteps, 17);
    Commander->SetActorLocation(FVector(-300, 0, Commander->GetActorLocation().Z));
    Commander->SetActorRotation(FRotator::ZeroRotator);
    Commander->GetCharacterMovement()->StopMovementImmediately();
    Commander->SetSeen(true);
    Commander->Strikes(*Target, false, 2500.f);
    Skirmish.Tick(34);
    TestFalse(TEXT("commander no arrow before release"), bool(TActorIterator<ASkirmishProjectile>(Skirmish.World)));
    int32 CmdFrame = 34;
    for (; CmdFrame < 40; )
    {
        ++CmdFrame;
        Skirmish.Tick(1);
        if (TActorIterator<ASkirmishProjectile> Shot{Skirmish.World}; Shot) { break; }
    }
    int32 CmdShots = 0;
    for (TActorIterator<ASkirmishProjectile> It(Skirmish.World); It; ++It)
    {
        ++CmdShots;
        TestEqual(TEXT("commander owns arrow"), It->GetOwner(), static_cast<AActor*>(Commander));
        const auto* Visual = It->FindComponentByClass<UStaticMeshComponent>();
        TestEqual(TEXT("commander arrow mesh"), Visual && Visual->GetStaticMesh() ? Visual->GetStaticMesh()->GetName() : FString(), FString(TEXT("SM_ElfArrow")));
        TestTrue(TEXT("commander leaves bow hand"), FVector::Dist(It->GetActorLocation(),
            Commander->GetMesh()->GetSocketLocation(TEXT("hand_l"))) < 0.1f);
        TestFalse(TEXT("commander arrow does not tick"), It->IsActorTickEnabled());
        TestTrue(TEXT("commander held arrow hidden"), Commander->GetMesh()->IsBoneHiddenByName(TEXT("arrow")));
    }
    TestEqual(TEXT("commander shoots one arrow"), CmdShots, 1);
    Skirmish.Tick(56 - CmdFrame);
    TestFalse(TEXT("commander arrow shows again"), Commander->GetMesh()->IsBoneHiddenByName(TEXT("arrow")));
    return true;
}

ORDER_TEST(FSkirmishElfCloseTest, "Combat.Field.ElvesUpClose")
bool FSkirmishElfCloseTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    UGroupCommandComponent* Elves = nullptr;
    UGroupCommandComponent* Orcs = nullptr;
    if (!TestTrue(TEXT("setup"), SetupElfArchers(Skirmish, TEXT("Elves:Archers"), Elves, Orcs))) { return false; }
    const auto Members = Elves->GetRoster()->GetMembers(1);
    ASkirmishCharacter* Target = Orcs->GetRoster()->GetAnchor(0);
    for (ASkirmishCharacter* Member : Members) { Member->Strikes(*Target, true, 0.f); }
    for (int32 Tick = 1; Tick <= 65; ++Tick)
    {
        Skirmish.Tick(1);
        TestFalse(TEXT("close blow sends no arrow"), bool(TActorIterator<ASkirmishProjectile>(Skirmish.World)));
        if (Tick == 50)
        {
            for (ASkirmishCharacter* Member : Members)
            {
                TestTrue(TEXT("held arrow hidden mid-swing"), Member->GetMesh()->IsBoneHiddenByName(TEXT("arrow")));
            }
        }
    }
    for (ASkirmishCharacter* Member : Members)
    {
        TestFalse(TEXT("held arrow back after swing"), Member->GetMesh()->IsBoneHiddenByName(TEXT("arrow")));
    }
    return true;
}

ORDER_TEST(FSkirmishShotCutShortTest, "Combat.Field.ShotCutShort")
bool FSkirmishShotCutShortTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    UGroupCommandComponent* Elves = nullptr;
    UGroupCommandComponent* Orcs = nullptr;
    if (!TestTrue(TEXT("setup"), SetupElfArchers(Skirmish, TEXT("Elves:Archers,Archers"), Elves, Orcs))) { return false; }
    const auto First = Elves->GetRoster()->GetMembers(1);
    const auto Second = Elves->GetRoster()->GetMembers(2);
    ASkirmishCharacter* Target = Orcs->GetRoster()->GetAnchor(0);
    for (ASkirmishCharacter* Member : First) { Member->Strikes(*Target, false, 2500.f); }
    for (ASkirmishCharacter* Member : Second) { Member->Strikes(*Target, false, 2500.f); }
    Skirmish.Tick(20);
    Elves->GetRoster()->DamageGroup(1, Elves->GetRoster()->GetHealth(1));
    for (ASkirmishCharacter* Member : Second) { Member->Strikes(*Target, true, 0.f); }
    for (int32 Tick = 1; Tick <= 65; ++Tick)
    {
        Skirmish.Tick(1);
        TestFalse(TEXT("interrupted shots send no arrow"), bool(TActorIterator<ASkirmishProjectile>(Skirmish.World)));
    }
    for (ASkirmishCharacter* Member : Second)
    {
        TestFalse(TEXT("arrow shows again after close blow"), Member->GetMesh()->IsBoneHiddenByName(TEXT("arrow")));
    }
    return true;
}

ORDER_TEST(FSkirmishArrowHandTest, "Combat.Field.ArrowStaysInHand")
bool FSkirmishArrowHandTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    Skirmish.bFight = false;
    FArmyTeam ElfTeam, OrcTeam;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    if (!FArmyTeam::Parse(TEXT("Elves:Archers,Archers"), Rules, ElfTeam)
        || !FArmyTeam::Parse(TEXT("Orcs:Archers"), Rules, OrcTeam)) { return false; }
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*Skirmish.Controller->GetMatch(), ElfTeam, OrcTeam);
    Skirmish.Tick(5);
    UGroupCommandComponent* Commands = Skirmish.Controller->GetMatch()->GetCommands();
    ASkirmishCharacter* IdleFigure = Commands->GetRoster()->GetAnchor(1);
    ASkirmishCharacter* GuardFigure = Commands->GetRoster()->GetAnchor(2);
    Commands->Issue(1, FGroupOrder{ EGroupOrder::Defend, IdleFigure->GetActorLocation() });
    Commands->Issue(2, FGroupOrder{ EGroupOrder::Defend, GuardFigure->GetActorLocation() });
    Skirmish.Tick(30);
    IdleFigure->SetPosture(ESkirmishPosture::Ready);
    GuardFigure->SetPosture(ESkirmishPosture::Guard);
    Skirmish.Tick(20);
    TestEqual(TEXT("idle gait"), static_cast<int32>(IdleFigure->GetGait()), static_cast<int32>(ESkirmishGait::Idle));
    TestEqual(TEXT("guard gait"), static_cast<int32>(GuardFigure->GetGait()), static_cast<int32>(ESkirmishGait::Guard));
    ASkirmishCharacter* Target = Skirmish.Controller->GetMatch()->GetEnemyCommands()->GetRoster()->GetAnchor(0);
    IdleFigure->Strikes(*Target, false, 2500.f);
    GuardFigure->Strikes(*Target, false, 2500.f);
    Skirmish.Tick(40);
    const double IdleDist = FVector::Dist(
        IdleFigure->GetMesh()->GetSocketLocation(TEXT("arrow")),
        IdleFigure->GetMesh()->GetSocketLocation(TEXT("hand_r")));
    const double GuardDist = FVector::Dist(
        GuardFigure->GetMesh()->GetSocketLocation(TEXT("arrow")),
        GuardFigure->GetMesh()->GetSocketLocation(TEXT("hand_r")));
    TestTrue(TEXT("arrow follows upper body in both gaits"), FMath::Abs(IdleDist - GuardDist) < 1.0);
    return true;
}

#endif
