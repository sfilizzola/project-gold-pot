#include "Sandbox/SandboxCombatLog.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "Engine/World.h"

FString SandboxBlowLine(float Seconds, const FString& Attacker, const FString& Target, const FSkirmishBlowReport& Report)
{
    const FSkirmishBlowContext& Context = Report.Context;
    FString How = Context.bContact ? TEXT("melee") : TEXT("shot");
    if (Context.Side == ESkirmishSide::Side) { How += TEXT(", side"); }
    if (Context.Side == ESkirmishSide::Behind) { How += TEXT(", rear"); }
    if (Context.bHigherGround) { How += TEXT(", higher ground"); }
    if (Context.bTargetInTrees && !Context.bContact) { How += TEXT(", trees"); }
    return FString::Printf(TEXT("%ds  %s \u2192 %s  %d  %s"), FMath::FloorToInt32(Seconds), *Attacker, *Target, Report.Damage, *How);
}

namespace
{
    constexpr int32 LogLines = 12;
}

void USandboxTestComponent::NoteBlow(const FSkirmishBlowReport& Report)
{
    if (!IsSandboxTest()) { return; }
    // Mine by its type; a foe with its army, and a number when there are several.
    const auto Name = [this](int32 Side, int32 Group) -> FString
    {
        const USkirmishRosterComponent* Of = Match().GetSideCommands(Side)->GetRoster();
        const FArmyUnitType* Unit = Of->GetUnit(Group);
        FString Out = Unit ? Unit->Name : FString(TEXT("?"));
        if (Side == 0) { return Out; }
        if (!Unit || Unit->Role != EArmyRole::Commander)
        {
            const TCHAR* Prefix = SandboxFight->FoeArmy == ESkirmishArmy::Dwarves ? TEXT("Dwarf ")
                : (SandboxFight->FoeArmy == ESkirmishArmy::Elves ? TEXT("Elf ") : TEXT("Orc "));
            Out = FString(Prefix) + Out;
        }
        if (Of->GetGroupCount() > 1) { Out += FString::Printf(TEXT(" %d"), Group + 1); }
        return Out;
    };
    CombatLog.Add(SandboxBlowLine(GetFightSeconds(), Name(Report.AttackerSide, Report.AttackerGroup),
        Name(1 - Report.AttackerSide, Report.TargetGroup), Report));
    if (CombatLog.Num() > LogLines) { CombatLog.RemoveAt(0, CombatLog.Num() - LogLines); }
}

float USandboxTestComponent::GetFightSeconds() const
{
    if (!FightStart.IsSet() || !GetWorld()) { return 0.f; }
    return static_cast<float>(FightEnd.Get(GetWorld()->GetTimeSeconds()) - FightStart.GetValue());
}

void USandboxTestComponent::ResetCombatLog()
{
    CombatLog.Reset();
    FightStart.Reset();
    FightEnd.Reset();
}
