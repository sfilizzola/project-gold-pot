#include "UI/SandboxHudState.h"
#include "MapPlan.h"
#include "SandboxController.h"
#include "SkirmishTeamSettings.h"
#include "Components/CapsuleComponent.h"

FString EmblemTextureName(ESandboxArmy PlayerArmy, bool bEnemy)
{
    // Until there is a second player the enemy is the army you did not take: orcs, or dwarves against orcs.
    if (bEnemy) { return PlayerArmy == ESandboxArmy::OrcsAndGoblins ? TEXT("T_Emblem_Dwarves_Red") : TEXT("T_Emblem_Orcs"); }
    static const TCHAR* Yours[] = { TEXT("T_Emblem_Dwarves"), TEXT("T_Emblem_Orcs_Blue"), TEXT("T_Emblem_Elves") };
    return Yours[static_cast<int32>(PlayerArmy)];
}

FString PortraitTextureName(ESandboxArmy PlayerArmy, ESandboxPortrait Portrait)
{
    static const TCHAR* Armies[] = { TEXT(""), TEXT("Orc_"), TEXT("Elf_") };
    static const TCHAR* Names[] = { TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("Commander") };
    return FString::Printf(TEXT("T_Portrait_%s%s"), Armies[static_cast<int32>(PlayerArmy)], Names[static_cast<int32>(Portrait)]);
}

FSandboxHudState BuildHudState(const ASandboxController& Controller)
{
    FSandboxHudState State;
    State.Army = Controller.GetArmy();
    const FSkirmishRules& Rules = USkirmishTeamSettings::GetRules();
    int32 TopDefense = 1;
    for (int32 i = 0; i < SkirmishSelectionTypeCount; ++i)
    {
        TopDefense = FMath::Max(TopDefense, Rules.GetDefinition(static_cast<ESkirmishSelectionType>(i)).Stats.Defense);
    }

    bool bAnyTarget = false, bAllSame = true, bMoving = false, bOtherSelected = false;
    EDummyStance Shared = EDummyStance::Idle;
    for (int32 Group = 0; Group < Controller.GetGroupCount(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = Controller.GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        const ASandboxDummy* Anchor = Members[0];
        FSandboxGroupView& View = State.Groups.AddDefaulted_GetRef();
        View.Number = Group + 1;
        View.Portrait = Anchor->IsCommander() ? ESandboxPortrait::Commander
            : Anchor->GetSize() == ESkirmishSize::Small ? ESandboxPortrait::Small
            : Anchor->GetSize() == ESkirmishSize::Large ? ESandboxPortrait::Large : ESandboxPortrait::Medium;
        View.Members = Members.Num();
        for (const ASandboxDummy* Member : Members)
        {
            View.HitPoints += Member->GetHitPoints();
            View.Centre += Member->GetActorLocation();
            View.HeadZ = FMath::Max(View.HeadZ,
                Member->GetActorLocation().Z + Member->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        }
        View.Centre /= Members.Num();
        View.MaxHitPoints = Controller.GetGroupMaxHitPoints(Group);
        View.HealthFraction = View.MaxHitPoints > 0 ? FMath::Clamp(float(View.HitPoints) / View.MaxHitPoints, 0.f, 1.f) : 0.f;
        View.Defense = Anchor->GetStats().Defense;
        View.DefenseFraction = FMath::Clamp(float(View.Defense) / TopDefense, 0.f, 1.f);
        View.Stance = Anchor->GetStance();
        View.bActive = Group == Controller.GetActiveGroup();
        View.bCommanded = !View.bActive && Controller.IsInCommandGroup(Group);
        View.FollowNumber = View.Stance == EDummyStance::Follow ? Controller.GetFollowLeader(Group) + 1 : 0;
        View.bEngaging = Anchor->GetPriorityTarget() != nullptr;
        View.Color = ASandboxDummy::SlotColor(Anchor->GetSlot());

        if (!Controller.IsCommandTarget(Group)) { continue; }
        bOtherSelected |= !View.bActive;
        bAllSame &= !bAnyTarget || Shared == View.Stance;
        Shared = View.Stance;
        bAnyTarget = true;
        for (const ASandboxDummy* Member : Members) { bMoving |= Member->HasMoveOrder(); }
    }

    // Stances reach the command targets; follow and move orders need a group other than the controlled one.
    for (int32 Order = Order_Idle; Order <= Order_Attack; ++Order) { State.Orders[Order].bAvailable = bAnyTarget; }
    State.Orders[Order_Follow].bAvailable = State.Orders[Order_Move].bAvailable = bOtherSelected;
    if (bAnyTarget && bAllSame)
    {
        const ESandboxOrder Current = Shared == EDummyStance::Defend ? Order_Defend
            : Shared == EDummyStance::Attack ? Order_Attack
            : Shared == EDummyStance::Follow ? Order_Follow : Order_Idle;
        State.Orders[Current].bCurrent = !bMoving;
    }
    State.Orders[Order_Move].bCurrent = bMoving;
    State.bGamepad = Controller.IsUsingGamepad();
    return State;
}

FVector2D WorldToMinimap(const FVector2D& World, float SizeCm)
{
    if (SizeCm <= 0.f) { return FVector2D(0.5, 0.5); }
    return FVector2D(FMath::Clamp(0.5 + World.Y / SizeCm, 0.0, 1.0), FMath::Clamp(0.5 - World.X / SizeCm, 0.0, 1.0));
}

TArray<FColor> MinimapPixels(const FMapPlan& Plan, int32 Side)
{
    TArray<FColor> Pixels;
    Pixels.Init(FColor(78, 96, 52), Side * Side);
    for (int32 Row = 0; Row < Side; ++Row)
    {
        for (int32 Column = 0; Column < Side; ++Column)
        {
            // The inverse of WorldToMinimap, at the middle of the pixel.
            const FVector2D At((0.5 - (Row + 0.5) / Side) * Plan.SizeCm, ((Column + 0.5) / Side - 0.5) * Plan.SizeCm);
            const uint8 Flags = Plan.FlagsAt(At);
            FColor& Pixel = Pixels[Row * Side + Column];
            if (Flags & Cell_Blocked) { Pixel = FColor(52, 54, 50); }
            else if (Flags & Cell_Water) { Pixel = FColor(58, 112, 140); }
            else if (Flags & Cell_Road) { Pixel = FColor(150, 122, 82); }
            else if (Flags & Cell_Slow) { Pixel = FColor(96, 84, 56); }
            // Higher ground is lighter.
            const float Light = FMath::Clamp(1.f + Plan.HeightAt(At) / 2000.f, 0.75f, 1.35f);
            Pixel = FColor(FMath::Min(255.f, Pixel.R * Light), FMath::Min(255.f, Pixel.G * Light), FMath::Min(255.f, Pixel.B * Light));
        }
    }
    return Pixels;
}
