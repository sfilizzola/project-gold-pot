#include "Characters/SandboxArmyBodies.h"

namespace
{
    const TCHAR* const DwarfFolder = TEXT("Dwarves");
    const TCHAR* const OrcFolder = TEXT("Orcs_and_Goblins");
    // Big bodies are as wide as the placeholder Brute, which the map's paths already take.
    constexpr float Infantry = 42.f;
    constexpr float Heavy = 50.f;
    constexpr float Huge = 63.f;
}

// Model, half height, radius, run clip speed, melee clip, shooting clip.
ASandboxDwarfCommander::ASandboxDwarfCommander() { Dress(DwarfFolder, TEXT("Commander"), 75.f, Infantry, 150.f, TEXT("Chop"), TEXT("Chop")); }
ASandboxDwarfWarrior::ASandboxDwarfWarrior() { Dress(DwarfFolder, TEXT("Warrior"), 75.f, Infantry, 150.f, TEXT("Chop"), TEXT("Chop")); }
ASandboxBerserker::ASandboxBerserker()
{
    Dress(DwarfFolder, TEXT("Berserker"), 75.f, Infantry, 150.f, TEXT("Chop"), TEXT("Throw"));
    EquipThrow(TEXT("/Game/Weapons/Projectiles/SM_ThrowingAxe.SM_ThrowingAxe"), TEXT("axe_r"), 15, 30, true);
}
ASandboxBoarRider::ASandboxBoarRider() { Dress(DwarfFolder, TEXT("Boar_Rider"), 110.f, Huge, 189.f, TEXT("Chop"), TEXT("Chop")); }
ASandboxWorgCommander::ASandboxWorgCommander() { Dress(OrcFolder, TEXT("Worg_Commander"), 140.f, Huge, 266.f, TEXT("Strike"), TEXT("Strike")); }
ASandboxBattleOrc::ASandboxBattleOrc() { Dress(OrcFolder, TEXT("Battle_Orc"), 101.f, Heavy, 189.f, TEXT("Chop"), TEXT("Chop")); }
ASandboxGoblinSpearman::ASandboxGoblinSpearman()
{
    Dress(OrcFolder, TEXT("Goblin_Spearman"), 63.f, Infantry, 129.f, TEXT("Thrust"), TEXT("Throw"));
    EquipThrow(TEXT("/Game/Weapons/Projectiles/SM_ThrowingSpear.SM_ThrowingSpear"), TEXT("spear_r"), 25, 41, false);
}
ASandboxTroll::ASandboxTroll() { Dress(OrcFolder, TEXT("Troll"), 160.f, Huge, 202.f, TEXT("Smash"), TEXT("Smash")); }

const ASandboxDummy* SandboxBodyFor(ESandboxArmy Army, EArmyRole Role)
{
    if (Army == ESandboxArmy::Dwarves)
    {
        switch (Role)
        {
        case EArmyRole::Commander: return GetDefault<ASandboxDwarfCommander>();
        case EArmyRole::Warriors: return GetDefault<ASandboxDwarfWarrior>();
        case EArmyRole::Archers: return GetDefault<ASandboxBerserker>();
        case EArmyRole::Riders: return GetDefault<ASandboxBoarRider>();
        default: break;
        }
    }
    else if (Army == ESandboxArmy::OrcsAndGoblins)
    {
        switch (Role)
        {
        case EArmyRole::Commander: return GetDefault<ASandboxWorgCommander>();
        case EArmyRole::Warriors: return GetDefault<ASandboxBattleOrc>();
        case EArmyRole::Archers: return GetDefault<ASandboxGoblinSpearman>();
        case EArmyRole::Brute: return GetDefault<ASandboxTroll>();
        default: break;
        }
    }
    return GetDefault<ASandboxDummy>();
}
