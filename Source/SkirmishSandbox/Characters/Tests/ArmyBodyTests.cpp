#include "TestSupport/SandboxOrderTestHelpers.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"

#if WITH_DEV_AUTOMATION_TESTS

ORDER_TEST(FSandboxArmyBodiesTest, "Characters.Field.ArmiesUseTheirModels")
bool FSandboxArmyBodiesTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox;
    if (!TestTrue(TEXT("ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FArmyTeam Dwarves, Orcs;
    if (!TestTrue(TEXT("dwarves parse"), FArmyTeam::Parse(TEXT("Dwarves:Warriors,Berserkers,Riders,Guards"), Rules, Dwarves))) { return false; }
    if (!TestTrue(TEXT("orcs parse"), FArmyTeam::Parse(TEXT("Orcs:Warriors,Archers,Brute,Riders"), Rules, Orcs))) { return false; }
    Sandbox.GameMode->SpawnTeams(C, Dwarves, Orcs);
    Sandbox.Tick(5);

    // Empty for a squad that still has no model of its own.
    const TCHAR* Ours[] = { TEXT("Commander"), TEXT("Warrior"), TEXT("Berserker"), TEXT("Boar_Rider"), TEXT("") };
    const TCHAR* Theirs[] = { TEXT("Worg_Commander"), TEXT("Battle_Orc"), TEXT("Goblin_Spearman"), TEXT("Troll"), TEXT("") };
    for (int32 Side = 0; Side < 2; ++Side)
    {
        const UGroupCommandComponent* Commands = Side == 0 ? C->GetCommands() : C->GetEnemyCommands();
        if (!TestEqual(TEXT("five Groups"), Commands->GetGroupCount(), 5)) { return false; }
        for (int32 Group = 0; Group < 5; ++Group)
        {
            const FString Model = Side == 0 ? Ours[Group] : Theirs[Group];
            const ASandboxDummy* Figure = Commands->GetAnchor(Group);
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
