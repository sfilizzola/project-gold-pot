#pragma once

#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"

// Aiming and choosing recipients, for the tests of orders to recipients.
namespace
{
    inline FSkirmishAim AimAt(const ASkirmishController* C, const FVector& Target)
    {
        const FVector Eye = Target + FVector(-300.f, 0.f, 900.f);
        return C->GetOrderInput()->ResolveAim(Eye, (Target - Eye).GetSafeNormal());
    }

    inline FSkirmishAim Aim(ESkirmishAim Kind, const FVector& Point = FVector::ZeroVector, int32 Group = INDEX_NONE, ASkirmishCharacter* Enemy = nullptr)
    {
        FSkirmishAim Out;
        Out.Kind = Kind; Out.Point = Point; Out.Group = Group; Out.Enemy = Enemy;
        return Out;
    }

    inline EGroupOrder OrderOf(const ASkirmishController* C, int32 Group) { return C->GetMatch()->GetCommands()->GetOrder(Group).Kind; }

    inline void Choose(ASkirmishController* C, std::initializer_list<int32> Groups)
    {
        C->GetSelection()->ClickRecipient(INDEX_NONE, false);
        for (const int32 Group : Groups) { C->GetSelection()->ToggleCommandGroup(Group); }
    }
}

#endif
