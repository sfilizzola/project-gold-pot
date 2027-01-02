#include "Characters/SkirmishArmyBodies.h"

namespace
{
    const TCHAR* const DwarfFolder = TEXT("Dwarves");
    const TCHAR* const OrcFolder = TEXT("Orcs_and_Goblins");
    const TCHAR* const ElfFolder = TEXT("Elves");
    // Big bodies are as wide as the placeholder Brute, which the map's paths already take.
    constexpr float Infantry = 42.f;
    constexpr float Heavy = 50.f;
    constexpr float Huge = 63.f;
}

// Model, half height, radius, run clip speed, melee clip, shooting clip.
ASkirmishDwarfCommander::ASkirmishDwarfCommander() { Dress(DwarfFolder, TEXT("Commander"), 75.f, Infantry, 150.f, TEXT("Chop"), TEXT("Chop")); }
ASkirmishDwarfWarrior::ASkirmishDwarfWarrior() { Dress(DwarfFolder, TEXT("Warrior"), 75.f, Infantry, 150.f, TEXT("Chop"), TEXT("Chop")); }
ASkirmishGateWarden::ASkirmishGateWarden() { Dress(DwarfFolder, TEXT("Gate_Warden"), 75.f, Infantry, 150.f, TEXT("Chop"), TEXT("Chop")); }
ASkirmishBerserker::ASkirmishBerserker()
{
    Dress(DwarfFolder, TEXT("Berserker"), 75.f, Infantry, 150.f, TEXT("Chop"), TEXT("Throw"));
    GetThrow()->Equip(TEXT("/Game/Weapons/Projectiles/SM_ThrowingAxe.SM_ThrowingAxe"), TEXT("axe_r"), 15, 30, true);
}
ASkirmishBoarRider::ASkirmishBoarRider() { Dress(DwarfFolder, TEXT("Boar_Rider"), 110.f, Huge, 189.f, TEXT("Chop"), TEXT("Chop")); }
ASkirmishForgeGolem::ASkirmishForgeGolem() { Dress(DwarfFolder, TEXT("Forge_Golem"), 155.f, Huge, 202.f, TEXT("Smash"), TEXT("Smash")); }
ASkirmishWorgCommander::ASkirmishWorgCommander() { Dress(OrcFolder, TEXT("Worg_Commander"), 140.f, Huge, 266.f, TEXT("Strike"), TEXT("Strike")); }
ASkirmishBattleOrc::ASkirmishBattleOrc() { Dress(OrcFolder, TEXT("Battle_Orc"), 101.f, Heavy, 189.f, TEXT("Chop"), TEXT("Chop")); }
ASkirmishTuskwallOrc::ASkirmishTuskwallOrc() { Dress(OrcFolder, TEXT("Tuskwall_Orc"), 96.f, Infantry, 189.f, TEXT("Chop"), TEXT("Chop")); }
ASkirmishGoblinSpearman::ASkirmishGoblinSpearman()
{
    Dress(OrcFolder, TEXT("Goblin_Spearman"), 63.f, Infantry, 129.f, TEXT("Thrust"), TEXT("Throw"));
    GetThrow()->Equip(TEXT("/Game/Weapons/Projectiles/SM_ThrowingSpear.SM_ThrowingSpear"), TEXT("spear_r"), 25, 41, false);
}
ASkirmishGoblinWolfRider::ASkirmishGoblinWolfRider() { Dress(OrcFolder, TEXT("Goblin_Wolf_Rider"), 108.f, Huge, 194.f, TEXT("Strike"), TEXT("Strike")); }
ASkirmishTroll::ASkirmishTroll() { Dress(OrcFolder, TEXT("Troll"), 160.f, Huge, 202.f, TEXT("Smash"), TEXT("Smash")); }
ASkirmishWoodlandSwordsman::ASkirmishWoodlandSwordsman() { Dress(ElfFolder, TEXT("Woodland_Swordsman_01"), 90.f, Infantry, 309.f, TEXT("Attack"), TEXT("Attack")); }
ASkirmishElfRanger::ASkirmishElfRanger()
{
    Dress(ElfFolder, TEXT("Ranger_02"), 87.f, Infantry, 300.f, TEXT("Shoot"), TEXT("Shoot"));
    GetThrow()->Equip(TEXT("/Game/Weapons/Projectiles/SM_ElfArrow.SM_ElfArrow"), TEXT("arrow"), 57, 76, false, TEXT("hand_l"));
}
ASkirmishHighArcher::ASkirmishHighArcher()
{
    Dress(ElfFolder, TEXT("High_Archer"), 96.f, Infantry, 319.8f, TEXT("Shoot"), TEXT("Shoot"));
    GetThrow()->Equip(TEXT("/Game/Weapons/Projectiles/SM_ElfArrow.SM_ElfArrow"), TEXT("arrow"), 57, 76, false, TEXT("hand_l"));
}
ASkirmishEnt::ASkirmishEnt() { Dress(ElfFolder, TEXT("Ent"), 200.f, Huge, 277.5f, TEXT("Smash"), TEXT("Smash")); }

ASkirmishSkeletonArcher::ASkirmishSkeletonArcher()
{
    Dress(TEXT("Undead"), TEXT("Skeleton_Archer_03"), 88.f, Infantry, 293.f, TEXT("Shoot"), TEXT("Shoot"));
    GetThrow()->Equip(TEXT("/Game/Weapons/Projectiles/SM_SkeletonArrow.SM_SkeletonArrow"), TEXT("arrow"), 57, 76, false, TEXT("hand_l"));
}

const ASkirmishCharacter* SkirmishBodyFor(ESkirmishArmy Army, EArmyRole Role)
{
    if (Army == ESkirmishArmy::Dwarves)
    {
        switch (Role)
        {
        case EArmyRole::Commander: return GetDefault<ASkirmishDwarfCommander>();
        case EArmyRole::Warriors: return GetDefault<ASkirmishDwarfWarrior>();
        case EArmyRole::Guards: return GetDefault<ASkirmishGateWarden>();
        case EArmyRole::Archers: return GetDefault<ASkirmishBerserker>();
        case EArmyRole::Riders: return GetDefault<ASkirmishBoarRider>();
        case EArmyRole::Brute: return GetDefault<ASkirmishForgeGolem>();
        default: break;
        }
    }
    else if (Army == ESkirmishArmy::OrcsAndGoblins)
    {
        switch (Role)
        {
        case EArmyRole::Commander: return GetDefault<ASkirmishWorgCommander>();
        case EArmyRole::Warriors: return GetDefault<ASkirmishBattleOrc>();
        case EArmyRole::Guards: return GetDefault<ASkirmishTuskwallOrc>();
        case EArmyRole::Archers: return GetDefault<ASkirmishGoblinSpearman>();
        case EArmyRole::Riders: return GetDefault<ASkirmishGoblinWolfRider>();
        case EArmyRole::Brute: return GetDefault<ASkirmishTroll>();
        default: break;
        }
    }
    else if (Army == ESkirmishArmy::Elves)
    {
        switch (Role)
        {
        case EArmyRole::Commander: return GetDefault<ASkirmishHighArcher>();
        case EArmyRole::Warriors: return GetDefault<ASkirmishWoodlandSwordsman>();
        case EArmyRole::Archers: return GetDefault<ASkirmishElfRanger>();
        case EArmyRole::Brute: return GetDefault<ASkirmishEnt>();
        default: break;
        }
    }
    return GetDefault<ASkirmishCharacter>();
}
