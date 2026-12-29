#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Sandbox/SandboxUnitTest.h"
#include "SandboxTestComponent.generated.h"

class USandboxPostsComponent;
class USkirmishFlowComponent;
class USkirmishNoticeComponent;
class USkirmishOrderInputComponent;
class USkirmishSelectionComponent;
class USkirmishViewComponent;

// Whose view and weapon range circles are drawn.
enum class ESandboxCircles : uint8 { None, Mine, Enemies, All };

// How far one figure sees and strikes, from its middle to the edge of the body it would reach.
struct FSandboxCircle
{
    FVector2D At = FVector2D::ZeroVector;
    double ViewCm = 0.0;
    double WeaponCm = 0.0;
    int32 Side = 0;
    int32 Group = 0;
};

// Whether a point on circle Index lies inside another figure's circle of the same Group and kind.
SKIRMISHSANDBOX_API bool SandboxCircleCovered(const TArray<FSandboxCircle>& Circles, int32 Index, bool bView, const FVector2D& Point);

// The unit sandbox: one unit against picked foes, held until Enter. It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USandboxTestComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Rolls a fight from the picks and fields it, held.
    void StartSandboxTest(const FSandboxTestSetup& Setup);
    // The screen where the sandbox fight is picked.
    void EnterSandboxSetup();
    // The same fight again, held, with the unit where it stood when the last one began.
    void RestartSandboxTest();
    // Ends the hold: Enter.
    void BeginSandboxFight();
    // Forgets the sandbox fight; the picks are kept.
    void EndSandboxTest();
    bool IsSandboxTest() const { return SandboxFight.IsSet(); }
    // Leaves the unit to act on its own, or takes it back.
    void ToggleSandboxControl();
    // G: draws Hidden enemies faded. Off when a fight starts or restarts.
    void ToggleShowHidden();
    bool IsShowingHidden() const { return bShowHidden; }
    // U, I, O and P. A new fight starts with yours; a restart keeps the choice.
    void ShowCircles(ESandboxCircles Which);
    ESandboxCircles GetCircles() const { return Circles; }
    // One for each living figure of the chosen sides, Hidden ones too. Empty outside a sandbox fight.
    TArray<FSandboxCircle> CirclesToDraw() const;
    bool IsSandboxHeld() const;
    // A side is gone: a sandbox fight has no result screen, it says how to go again, once.
    void OnMatchOver(ESkirmishOutcome Result);
    void NoteBlow(const struct FSkirmishBlowReport& Report);
    // The last lines of the sandbox combat log, and the time since Enter; it stops when a side is gone.
    const TArray<FString>& GetCombatLog() const { return CombatLog; }
    float GetFightSeconds() const;
    const FSandboxTestSetup& GetSandboxSetup() const { return SandboxSetup; }
    void SetSandboxSetup(const FSandboxTestSetup& Setup) { SandboxSetup = Setup; }

private:
    APlayerController& PC() const;
    USandboxPostsComponent& Posts() const;
    USkirmishFlowComponent& Flow() const;
    USkirmishMatchComponent& Match() const;
    USkirmishNoticeComponent& Notices() const;
    USkirmishOrderInputComponent& OrderInput() const;
    USkirmishSelectionComponent& Selection() const;
    USkirmishViewComponent& View() const;

    void KeepSandboxPlaces();
    void ResetCombatLog();
    void SetShowHidden(bool bShow);
    void FieldSandboxTest();
    void SpawnSandboxFight();

    FSandboxTestSetup SandboxSetup;
    // Where each of your figures stood, so that R puts them back as you placed them.
    TArray<FTransform> SandboxPlaces;
    TOptional<FSandboxTestFight> SandboxFight;
    TOptional<FVector2D> SandboxSpot;   // where the unit stood when the fight last began
    TArray<FString> CombatLog;
    TOptional<double> FightStart, FightEnd;
    bool bShowHidden = false;
    ESandboxCircles Circles = ESandboxCircles::Mine;
    bool bSandboxOver = false;          // and the player was told
};
