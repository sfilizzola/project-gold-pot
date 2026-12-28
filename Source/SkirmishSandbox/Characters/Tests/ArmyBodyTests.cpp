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
    if (!TestTrue(TEXT("dwarves parse"), FArmyTeam::Parse(TEXT("Dwarves:Warriors,Berserkers,Riders,Guards"), Rules, Dwarves))) { return false; }
    if (!TestTrue(TEXT("orcs parse"), FArmyTeam::Parse(TEXT("Orcs:Warriors,Archers,Brute,Riders"), Rules, Orcs))) { return false; }
    USkirmishFieldComponent::Find(Skirmish.World)->SpawnTeams(*C->GetMatch(), Dwarves, Orcs);
    Skirmish.Tick(5);

    // Empty for a squad that still has no model of its own.
    const TCHAR* Ours[] = { TEXT("Commander"), TEXT("Warrior"), TEXT("Berserker"), TEXT("Boar_Rider"), TEXT("") };
    const TCHAR* Theirs[] = { TEXT("Worg_Commander"), TEXT("Battle_Orc"), TEXT("Goblin_Spearman"), TEXT("Troll"), TEXT("") };
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const UGroupCommandComponent* Commands = Side == 0 ? C->GetMatch()->GetCommands() : C->GetMatch()->GetEnemyCommands();
        if (!TestEqual(TEXT("five Groups"), Commands->GetRoster()->GetGroupCount(), 5)) { return false; }
        for (int32 Group = 0; Group < 5; ++Group)
        {
            const FString Model = Side == 0 ? Ours[Group] : Theirs[Group];
            const ASkirmishCharacter* Figure = Commands->GetRoster()->GetAnchor(Group);
            const USkeletalMeshComponent* Body = Figure->GetMesh();
            const FString Mesh = Body->GetSkeletalMeshAsset() ? Body->GetSkeletalMeshAsset()->GetName() : FString();
            if (Model.IsEmpty())
            {
                TestEqual(TEXT("placeholder"), Mesh, FString(TEXT("SK_Warrior")));
                continue;
            }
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

#endif
