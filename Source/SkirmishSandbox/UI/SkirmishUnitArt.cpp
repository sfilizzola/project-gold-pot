#include "UI/SkirmishUnitArt.h"

const TCHAR* RoleIconName(EArmyRole Role)
{
    static const TCHAR* const Names[ArmyRoleCount] = { TEXT("T_Role_Guards"), TEXT("T_Role_Warriors"), TEXT("T_Role_Archers"),
        TEXT("T_Role_Riders"), TEXT("T_Role_Brute"), TEXT("T_Role_Commander") };
    return Names[static_cast<int32>(Role)];
}

const TCHAR* RoleDisplayName(EArmyRole Role)
{
    return RoleIconName(Role) + 7;   // past "T_Role_"
}

FString UnitPortraitName(ESkirmishArmy Army, FName Unit)
{
    return FString::Printf(TEXT("T_Portrait_Unit_%s_%s"), LexToString(Army), *Unit.ToString());
}
