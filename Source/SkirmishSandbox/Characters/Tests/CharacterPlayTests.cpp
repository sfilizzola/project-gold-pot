#include "Characters/SandboxArmyBodies.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SandboxTestWorld.h"
#include "Player/SandboxController.h"
#include "Characters/SandboxDummy.h"
#include "Map/SandboxArena.h"
#include "Characters/SandboxProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Match/SandboxGameMode.h"
#include "Movement/SkirmishFormation.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSandboxBerserkerTest, "SkirmishSandbox.Characters.Team.DwarfSmallGroup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSandboxBerserkerTest::RunTest(const FString&)
{
    FSandboxTestWorld Sandbox(true);
    if (!TestTrue(TEXT("test world is ready"), Sandbox.IsReady())) { return false; }
    ASandboxController* C = Sandbox.Controller;
    C->SetArmy(ESandboxArmy::Dwarves);
    C->EnterTeamBuilder();
    for (int32 i = 0; i < 2; ++i) { TestTrue(TEXT("add Berserkers"), C->BuilderAdd(TEXT("Berserkers"))); }
    Sandbox.GameMode->SetNextSeed(5);
    if (!TestTrue(TEXT("start"), C->BuilderStart())) { return false; }
    C->BeginMatch();
    Sandbox.Tick(30);
    TestEqual(TEXT("one command slot per selection"), C->GetGroupCount(), 3);
    TestFalse(TEXT("commander unchanged"), C->GetGroupAnchor(0)->IsA<ASandboxBerserker>());
    for (int32 Group : {1, 2})
    {
        const auto Members = C->GetGroupMembers(Group);
        if (!TestEqual(TEXT("three members"), Members.Num(), 3)) { return false; }
        for (const ASandboxDummy* Unit : Members)
        {
            const USkeletalMeshComponent* Body = Unit->GetMesh();
            TestTrue(TEXT("berserker mesh"), Body->GetSkeletalMeshAsset() && Body->GetSkeletalMeshAsset()->GetName() == TEXT("SK_Berserker"));
            TestTrue(TEXT("animation blueprint"), Body->GetAnimInstance() && Body->GetAnimInstance()->GetClass()->GetName() == TEXT("ABP_Berserker_C"));
            TestTrue(TEXT("native size"), Body->GetComponentScale().Equals(FVector::OneVector));
            TestEqual(TEXT("standing half height"), Unit->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Unit->bIsCrouched ? 66.f : 75.f);
            TestEqual(TEXT("feet at capsule bottom"), Body->GetRelativeLocation().Z, -double(Unit->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), 0.1);
        }
    }
    C->ReturnToTeamBuilder();
    C->SetArmy(ESandboxArmy::OrcsAndGoblins);
    TestTrue(TEXT("orc Archers"), C->BuilderAdd(TEXT("Archers")));
    if (!TestTrue(TEXT("switch armies and restart"), C->BuilderStart())) { return false; }
    C->BeginMatch();
    TestEqual(TEXT("three figures"), C->GetGroupMembers(1).Num(), 3);
    TestFalse(TEXT("not Berserkers"), C->GetGroupAnchor(1)->IsA<ASandboxBerserker>());
    return true;
}

#endif
