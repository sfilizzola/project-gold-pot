#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Characters/SkirmishAttackComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Characters/SkirmishArmyBodies.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

// Two body radii of a Medium figure.

#include "TestSupport/SkirmishTestWorld.h"
#include "Game/SkirmishController.h"
#include "Characters/SkirmishCharacter.h"
#include "Map/SkirmishArena.h"
#include "Characters/SkirmishProjectile.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Match/SkirmishFieldComponent.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSkirmishBerserkerTest, "SkirmishSandbox.Characters.Team.DwarfSmallGroup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FSkirmishBerserkerTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(true);
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetBuilder()->SetArmy(ESkirmishArmy::Dwarves);
    C->GetBuilder()->EnterTeamBuilder();
    for (int32 i = 0; i < 2; ++i) { TestTrue(TEXT("add Berserkers"), C->GetBuilder()->BuilderAdd(TEXT("Berserkers"))); }
    USkirmishFieldComponent::Find(Skirmish.World)->SetNextSeed(5);
    if (!TestTrue(TEXT("start"), C->GetBuilder()->BuilderStart())) { return false; }
    C->GetArrange()->BeginMatch();
    Skirmish.Tick(30);
    TestEqual(TEXT("one command slot per selection"), C->GetSelection()->GetGroupCount(), 3);
    TestFalse(TEXT("commander unchanged"), C->GetSelection()->GetGroupAnchor(0)->IsA<ASkirmishBerserker>());
    for (int32 Group : {1, 2})
    {
        const auto Members = C->GetSelection()->GetGroupMembers(Group);
        if (!TestEqual(TEXT("three members"), Members.Num(), 3)) { return false; }
        for (const ASkirmishCharacter* Unit : Members)
        {
            const USkeletalMeshComponent* Body = Unit->GetMesh();
            TestTrue(TEXT("berserker mesh"), Body->GetSkeletalMeshAsset() && Body->GetSkeletalMeshAsset()->GetName() == TEXT("SK_Berserker"));
            TestTrue(TEXT("animation blueprint"), Body->GetAnimInstance() && Body->GetAnimInstance()->GetClass()->GetName() == TEXT("ABP_Berserker_C"));
            TestTrue(TEXT("native size"), Body->GetComponentScale().Equals(FVector::OneVector));
            TestEqual(TEXT("standing half height"), Unit->GetCapsuleComponent()->GetScaledCapsuleHalfHeight(), Unit->bIsCrouched ? 66.f : 75.f);
            TestEqual(TEXT("feet at capsule bottom"), Body->GetRelativeLocation().Z, -double(Unit->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()), 0.1);
        }
    }
    C->GetBuilder()->ReturnToTeamBuilder();
    C->GetBuilder()->SetArmy(ESkirmishArmy::OrcsAndGoblins);
    TestTrue(TEXT("orc Archers"), C->GetBuilder()->BuilderAdd(TEXT("Archers")));
    if (!TestTrue(TEXT("switch armies and restart"), C->GetBuilder()->BuilderStart())) { return false; }
    C->GetArrange()->BeginMatch();
    TestEqual(TEXT("three figures"), C->GetSelection()->GetGroupMembers(1).Num(), 3);
    TestFalse(TEXT("not Berserkers"), C->GetSelection()->GetGroupAnchor(1)->IsA<ASkirmishBerserker>());
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNearestFoeInViewTest, "SkirmishSandbox.Characters.NearestFoeInView",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FNearestFoeInViewTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("test world is ready"), Skirmish.IsReady())) { return false; }
    const auto Spawn = [&Skirmish](int32 Side, double X)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        ASkirmishCharacter* Body = Skirmish.World->SpawnActor<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), FTransform(FVector(X, 900.0, 98.0)), Params);
        if (Body) { Body->SetSide(Side); }
        return Body;
    };
    const ASkirmishCharacter* Me = Spawn(0, 0.0);
    ASkirmishCharacter* Near = Spawn(1, 400.0);
    ASkirmishCharacter* Far = Spawn(1, 1200.0);
    if (!TestTrue(TEXT("three figures"), Me && Near && Far)) { return false; }
    TestTrue(TEXT("the nearest"), Me->GetAttack()->NearestFoeInView(Me->GetActorLocation()) == Near);
    TestTrue(TEXT("measured from the point given"), Me->GetAttack()->NearestFoeInView(Far->GetActorLocation()) == Far);
    Near->SetSeen(false);
    TestTrue(TEXT("only one in view"), Me->GetAttack()->NearestFoeInView(Me->GetActorLocation()) == Far);
    return true;
}

#endif
