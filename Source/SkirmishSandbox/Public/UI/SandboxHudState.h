#pragma once

#include "CoreMinimal.h"
#include "SandboxDummy.h"
#include "SandboxMenu.h"

class ASandboxController;
struct FMapPlan;

// Everything the HUD widgets show, read from the game once a frame. No widgets here, so it can be tested.
enum class ESandboxPortrait : uint8 { Small, Medium, Large, Commander };

// Idle is no longer an order: its button stays dim until the order bar is redone.
enum ESandboxOrder : uint8 { Order_Idle, Order_Defend, Order_Attack, Order_Follow, Order_Move, Order_Count };

struct FSandboxGroupView
{
    int32 Number = 0;           // the key that selects it, 0 for the Commander
    ESandboxPortrait Portrait = ESandboxPortrait::Medium;
    int32 Members = 0;
    int32 HitPoints = 0;
    int32 MaxHitPoints = 0;
    int32 Defense = 0;
    float HealthFraction = 0.f;
    float DefenseFraction = 0.f;   // against the highest defense any selection has
    EGroupOrder Order = EGroupOrder::Defend;
    bool bActive = false;
    bool bCommanded = false;
    int32 FollowNumber = 0;     // number of the group it was told to follow, 0 if none
    FLinearColor Color = FLinearColor::White;
    FVector Centre = FVector::ZeroVector;   // middle of the group
    float HeadZ = 0.f;                      // top of its tallest member
};

struct FSandboxOrderView
{
    bool bAvailable = false;
    bool bCurrent = false;
};

struct SKIRMISHSANDBOX_API FSandboxHudState
{
    TArray<FSandboxGroupView> Groups;
    FSandboxOrderView Orders[Order_Count];
    bool bGamepad = false;   // which keys the buttons name
    ESandboxArmy Army = ESandboxArmy::Dwarves;   // the player's; the enemy is the other one
};

// Art names in /Game/UI. The emblem's symbol follows the army, its colour the side: blue yours, red the enemy's.
SKIRMISHSANDBOX_API FString EmblemTextureName(ESandboxArmy PlayerArmy, bool bEnemy);
SKIRMISHSANDBOX_API FString PortraitTextureName(ESandboxArmy PlayerArmy, ESandboxPortrait Portrait);
SKIRMISHSANDBOX_API FSandboxHudState BuildHudState(const ASandboxController& Controller);
// 0..1 across the minimap, +X (the enemy end) up and +Y right, for a square map centred on the origin.
SKIRMISHSANDBOX_API FVector2D WorldToMinimap(const FVector2D& World, float SizeCm);
// Side x Side picture of the plan's ground, water, slow patches and blockers, row by row from the top.
SKIRMISHSANDBOX_API TArray<FColor> MinimapPixels(const FMapPlan& Plan, int32 Side);
