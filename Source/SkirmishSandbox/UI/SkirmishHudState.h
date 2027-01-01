#pragma once

#include "CoreMinimal.h"
#include "Orders/GroupOrders.h"
#include "Characters/SkirmishCharacter.h"
#include "Player/SkirmishMenu.h"
#include "Army/ArmyRules.h"
#include "Combat/SkirmishForecast.h"
#include "Player/SkirmishAlertComponent.h"

class APlayerController;
struct FMapPlan;
struct FScoutedGround;

// Everything the HUD widgets show, read from the game once a frame. No widgets here, so it can be tested.
enum class ESkirmishPortrait : uint8 { Small, Medium, Large, Commander };

// The buttons of the order bar, from left to right.
enum ESkirmishOrder : uint8 { Order_Move, Order_AttackMove, Order_Scout, Order_Charge, Order_Stop, Order_Follow, Order_HoldFire, Order_Count };
// Whom the order bar speaks of: the group you control, the selected ones, or an order waiting to be placed.
enum class ESkirmishOrderBarState : uint8 { Controlled, Selected, Waiting };

// What a Group is doing right now; the first that applies, from the bottom of the list up.
enum class ESkirmishActivity : uint8 { Order, Moving, UnderAttack, Shooting, Fighting };
// What helps or hurts it right now.
enum class ESkirmishEdge : uint8 { None, AttackedBehind, Flanked, AttackingBehind, Flanking, HighGround, InCover };

struct FSkirmishFlagView { int32 Number = 0; FLinearColor Color = FLinearColor::White; FVector At = FVector::ZeroVector; };

struct FSkirmishGroupView
{
    FString Name;
    FName Unit;
    EArmyRole Role = EArmyRole::Guards;
    ESkirmishActivity Activity = ESkirmishActivity::Order;
    ESkirmishEdge Edge = ESkirmishEdge::None;
    FString Against;            // the enemy it strikes, while that one is seen
    int32 Number = 0;           // the key that selects it, 0 for the Commander
    ESkirmishPortrait Portrait = ESkirmishPortrait::Medium;
    int32 Members = 0;
    int32 HitPoints = 0;
    int32 MaxHitPoints = 0;
    float HealthFraction = 0.f;
    EGroupOrder Order = EGroupOrder::Defend;
    bool bHoldFire = false;
    bool bUnderFire = false;    // hit in the last UnderFireSeconds
    bool bConcealed = false;    // every figure stands among trees
    bool bInHand = false;       // the Controlled group, moved by hand
    float DistanceM = 0.f;      // from the unit the player controls
    TOptional<FVector> Destination;   // of the current order, on the ground; unset when it goes nowhere
    float LineAlpha = 0.f;
    TOptional<FVector> Flag;
    TArray<FVector> Route;      // from its anchor to the destination, both included; empty without one or while it waits
    TOptional<FVector> Helping;   // the enemy a follower attacks along with the Commander
    bool bActive = false;
    bool bCommanded = false;
    int32 FollowNumber = 0;     // number of the group it was told to follow, 0 if none
    FLinearColor Color = FLinearColor::White;
    FVector Centre = FVector::ZeroVector;   // middle of the group
    float HeadZ = 0.f;                      // top of its tallest member

    // Where its bars stand.
    FVector OverHead() const { return FVector(Centre.X, Centre.Y, HeadZ + 40.f); }
};

struct FSkirmishOrderView
{
    bool bAvailable = false;
    bool bCurrent = false;
    bool bArmed = false;   // T, E or V waits to be placed
};

// Where a scout met the enemy, or where one was lost from view.
struct FSkirmishSightingView
{
    FVector At = FVector::ZeroVector;
    bool bEnemySeen = true;   // else At is where an enemy was last seen
    float Fade = 1.f;         // 1 when new, 0 when it goes
};

// An enemy Group the HUD stands bars over: one that is seen, or one the sandbox shows anyway.
struct FSkirmishEnemyView
{
    FVector At = FVector::ZeroVector;   // its anchor
    bool bHidden = false;               // none of its figures is seen
    int32 HitPoints = 0;
    int32 MaxHitPoints = 0;
    FString Name;               // empty while hidden
    FName Unit;
    EArmyRole Role = EArmyRole::Guards;
};

// A Group of yours with nobody left.
struct FSkirmishFallenView
{
    int32 Number = 0;
    FString Name;
    FName Unit;
    EArmyRole Role = EArmyRole::Guards;
    ESkirmishPortrait Portrait = ESkirmishPortrait::Medium;
};

// The fight that would follow if your Group went for the enemy under the pointer.
struct FSkirmishForecastView
{
    FString Mine, Theirs;
    FVector From = FVector::ZeroVector, To = FVector::ZeroVector;
    FSkirmishBlowContext MyBlow, TheirBlow;
    FSkirmishForecast Forecast;
};

struct SKIRMISHSANDBOX_API FSkirmishHudState
{
    static constexpr float UnderFireSeconds = 3.f;
    static constexpr float SightingSeconds = 5.f;

    static constexpr float LineSeconds = 3.f;
    static constexpr float LineFadeSeconds = 0.5f;
    TArray<FSkirmishFlagView> Flags;
    TArray<FSkirmishGroupView> Groups;
    FSkirmishOrderView Orders[Order_Count];
    ESkirmishOrderBarState OrderBarState = ESkirmishOrderBarState::Controlled;
    FString OrderBarTitle;       // the line above the buttons
    bool bOrdersShown = false;   // an order would reach somebody: the recipients, else the Controlled group
    bool bSandbox = false;       // the sandbox test course, which keeps its combat log where the enemy list goes
    TArray<FSkirmishFallenView> Fallen;
    TArray<FSkirmishAlertEntry> Alerts;
    TOptional<FSkirmishForecastView> Forecast;
    TArray<FSkirmishSightingView> Sightings;   // of the last SightingSeconds
    TArray<FVector> SeenEnemies;               // every enemy figure in view, for the minimap
    TArray<FSkirmishEnemyView> Enemies;
    float MapSizeCm = 4000.f;                  // the flat arena is 40 m across
    bool bMapTurned = false;                   // side 1 reads the minimap turned half a circle, its start at the bottom
    // The ground your Team has seen, for the minimap; null when none is to be shaded. Good only for this frame.
    const FScoutedGround* Scouted = nullptr;
    bool bGamepad = false;   // which keys the buttons name
    ESkirmishArmy Army = ESkirmishArmy::Dwarves;   // the player's
    ESkirmishArmy EnemyArmy = ESkirmishArmy::Dwarves;   // may be the same
};

// Art names in /Game/UI. The emblem's symbol follows the army, its colour the side: blue yours, red the enemy's.
SKIRMISHSANDBOX_API ESkirmishPortrait PortraitOf(EArmyRole Role);
SKIRMISHSANDBOX_API FString EmblemTextureName(ESkirmishArmy Army, bool bEnemy);
SKIRMISHSANDBOX_API FString PortraitTextureName(ESkirmishArmy Army, ESkirmishPortrait Portrait);
// The icon of an order in /Game/UI/Icons.
SKIRMISHSANDBOX_API const TCHAR* OrderIconName(EGroupOrder Order);
SKIRMISHSANDBOX_API FSkirmishHudState BuildHudState(const APlayerController& Controller);
// "Fighting Warriors · Flanked", else the order.
SKIRMISHSANDBOX_API FString ActivityText(const FSkirmishGroupView& Group);
// What helps or hurts it, with the dot that joins it to the line; empty for nothing.
SKIRMISHSANDBOX_API FString EdgeText(ESkirmishEdge Edge);
// Unset without a living enemy your side sees. Your side: the first selected Group, else the controlled one.
SKIRMISHSANDBOX_API TOptional<FSkirmishForecastView> BuildForecast(const APlayerController& Controller, const ASkirmishCharacter* Enemy);
// 0..1 across the minimap, +X (the enemy end) up and +Y right, for a square map centred on the origin.
SKIRMISHSANDBOX_API FVector2D WorldToMinimap(const FVector2D& World, float SizeCm, bool bTurned = false);
// Where to mark something the screen does not show: false if Screen is on it, else Out is on the rectangle Margin inside
// its edge, on the line from the middle. Behind the camera a projection comes out mirrored through the middle; that is
// undone here.
SKIRMISHSANDBOX_API bool EdgePoint(const FVector2D& Screen, bool bBehind, const FVector2D& Size, float Margin, FVector2D& Out);
// The middle of a Size box near Wanted that touches none of Taken, trying one Step after another; with Within also the
// other way, and never outside it. Wanted itself if there is no room.
SKIRMISHSANDBOX_API FVector2D PlaceClear(TConstArrayView<FBox2D> Taken, const FVector2D& Wanted, const FVector2D& Size, const FVector2D& Step, const FBox2D* Within = nullptr);
// Side x Side picture of the plan's ground, water, slow patches and blockers, row by row from the top.
SKIRMISHSANDBOX_API TArray<FColor> MinimapPixels(const FMapPlan& Plan, int32 Side);
// That picture with a light gray over the ground nobody has seen.
SKIRMISHSANDBOX_API TArray<FColor> GrayUnseen(const TArray<FColor>& Pixels, int32 Side, const FScoutedGround& Ground);

SKIRMISHSANDBOX_API bool NeedsDestinationPlate(const FSkirmishGroupView& Group);   // only an attack on one enemy
