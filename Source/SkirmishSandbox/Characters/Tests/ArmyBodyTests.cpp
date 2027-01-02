#include "Characters/SkirmishArmyBodies.h"
#include "Match/SkirmishFieldComponent.h"
#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSkirmishArmyBodiesTest, "Characters.Field.ArmiesUseTheirModels")
bool FSkirmishArmyBodiesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FArmyTeam Dwarves, Orcs;
    if (!TestTrue(TEXT("dwarves parse"), FArmyTeam::Parse(TEXT("Dwarves:Warriors,Berserkers,Riders,Guards,Brute"), Rules, Dwarves))) { return false; }
    if (!TestTrue(TEXT("orcs parse"), FArmyTeam::Parse(TEXT("Orcs:Warriors,Archers,Brute,Riders,Guards"), Rules, Orcs))) { return false; }
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), Dwarves, Orcs);
    Skirmish.Tick(5);

    const TCHAR* Ours[] = { TEXT("Commander"), TEXT("Warrior"), TEXT("Berserker"), TEXT("Boar_Rider"), TEXT("Gate_Warden"), TEXT("Forge_Golem") };
    const TCHAR* Theirs[] = { TEXT("Worg_Commander"), TEXT("Battle_Orc"), TEXT("Goblin_Spearman"), TEXT("Troll"), TEXT("Goblin_Wolf_Rider"), TEXT("Tuskwall_Orc") };
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const UGroupCommandComponent* Commands = Side == 0 ? C->GetMatch()->GetCommands() : C->GetMatch()->GetEnemyCommands();
        if (!TestEqual(TEXT("six Groups"), Commands->GetRoster()->GetGroupCount(), 6)) { return false; }
        for (int32 Group = 0; Group < 6; ++Group)
        {
            const FString Model = Side == 0 ? Ours[Group] : Theirs[Group];
            const ASkirmishCharacter* Figure = Commands->GetRoster()->GetAnchor(Group);
            const USkeletalMeshComponent* Body = Figure->GetMesh();
            const FString Mesh = Body->GetSkeletalMeshAsset() ? Body->GetSkeletalMeshAsset()->GetName() : FString();
            TestEqual(TEXT("mesh"), Mesh, TEXT("SK_") + Model);
            const UAnimInstance* Anim = Body->GetAnimInstance();
            TestEqual(Model + TEXT(" animation blueprint"), Anim ? Anim->GetClass()->GetName() : FString(), TEXT("ABP_") + Model + TEXT("_C"));
            TestTrue(Model + TEXT(" native size"), Body->GetComponentScale().Equals(FVector::OneVector));
            TestEqual(Model + TEXT(" feet at capsule bottom"), Body->GetRelativeLocation().Z,
                -double(Figure->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), 0.1);
        }
    }
    return true;
}

ORDER_TEST(FSkirmishElfBodiesTest, "Characters.Field.ElvesUseTheirModels")
bool FSkirmishElfBodiesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FArmyTeam Elves, Orcs;
    if (!TestTrue(TEXT("elves parse"), FArmyTeam::Parse(TEXT("Elves:Warriors,Archers,Marksmen,Pathfinders,Brute"), Rules, Elves))) { return false; }
    if (!TestTrue(TEXT("orcs parse"), FArmyTeam::Parse(TEXT("Orcs:Warriors"), Rules, Orcs))) { return false; }
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), Elves, Orcs);
    Skirmish.Tick(5);

    const TCHAR* Models[] = { TEXT("High_Archer"), TEXT("Woodland_Swordsman_01"), TEXT("Ranger_02"), TEXT("Ranger_02"), TEXT("Ranger_02"), TEXT("Ent") };
    const UGroupCommandComponent* Commands = C->GetMatch()->GetCommands();
    if (!TestEqual(TEXT("six Groups"), Commands->GetRoster()->GetGroupCount(), 6)) { return false; }
    for (int32 i = 0; i < 6; ++i)
    {
        const FString Model = Models[i];
        const ASkirmishCharacter* Figure = Commands->GetRoster()->GetAnchor(i);
        const USkeletalMeshComponent* Body = Figure->GetMesh();
        const FString Mesh = Body->GetSkeletalMeshAsset() ? Body->GetSkeletalMeshAsset()->GetName() : FString();
        TestEqual(Model + TEXT(" mesh"), Mesh, TEXT("SK_") + Model);
        const UAnimInstance* Anim = Body->GetAnimInstance();
        TestEqual(Model + TEXT(" animation blueprint"), Anim ? Anim->GetClass()->GetName() : FString(), TEXT("ABP_") + Model + TEXT("_C"));
        TestTrue(Model + TEXT(" native size"), Body->GetComponentScale().Equals(FVector::OneVector));
        TestEqual(Model + TEXT(" feet at capsule bottom"), Body->GetRelativeLocation().Z,
            -double(Figure->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), 0.1);
    }
    return true;
}

ORDER_TEST(FSkirmishUndeadBodiesTest, "Characters.Field.UndeadModelLoads")
bool FSkirmishUndeadBodiesTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("ready"), Skirmish.IsReady())) { return false; }
    const ASkirmishSkeletonArcher* Figure = Skirmish.World->SpawnActor<ASkirmishSkeletonArcher>(FVector(0, 0, 500), FRotator::ZeroRotator);
    if (!TestNotNull(TEXT("spawned"), Figure)) { return false; }
    Skirmish.Tick(5);
    const USkeletalMeshComponent* Body = Figure->GetMesh();
    TestNotNull(TEXT("mesh"), Body->GetSkeletalMeshAsset());
    const UAnimInstance* Anim = Body->GetAnimInstance();
    TestEqual(TEXT("animation blueprint"), Anim ? Anim->GetClass()->GetName() : FString(), TEXT("ABP_Skeleton_Archer_03_C"));
    return true;
}

#endif
