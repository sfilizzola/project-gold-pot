#include "SandboxController.h"
#include "ArmyRulesSettings.h"
#include "ArmySightComponent.h"
#include "SandboxGameMode.h"

// The rest of ASandboxController: the unit sandbox.

void ASandboxController::StartSandboxTest(const FSandboxTestSetup& Setup)
{
    SandboxSetup = Setup;
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    SandboxSpot.Reset();
    SandboxFight = RollSandboxTest(Setup, UArmyRulesSettings::GetRules(), Stream);
    FieldSandboxTest();
}

void ASandboxController::RestartSandboxTest()
{
    // R is also a key outside the sandbox and behind its menu.
    if (IsSandboxTest() && IsPlaying()) { FieldSandboxTest(); }
}

void ASandboxController::FieldSandboxTest()
{
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (!Mode || !SandboxFight.IsSet()) { return; }
    CurrentStep = ESandboxStep::Match;
    Outcome = EArmyOutcome::Ongoing;
    bMatchMenu = false;
    ShowScreen();
    ResetIgnoreLookInput();
    ResetViewMode();
    bSandboxOver = false;
    Sight->bNoQuietReveal = true;
    Mode->SpawnSandboxTest(this, SandboxFight.GetValue(), SandboxSpot);
    bSandboxHeld = true;
    Commands->Hold();
    EnemyCommands->Hold();
    SetCursorMode(false);
    if (APawn* Mine = GetPawn()) { SetViewTarget(Mine); }
    Notify(TEXT("Place your unit, then Enter to start"));
}

void ASandboxController::BeginSandboxFight()
{
    if (!bSandboxHeld || !IsPlaying()) { return; }
    bSandboxHeld = false;
    if (const ASandboxDummy* Anchor = Commands->GetAnchor(0)) { SandboxSpot = FVector2D(Anchor->GetActorLocation()); }
    Commands->Release();
    EnemyCommands->Release();
    Notify(TEXT("Fight"));
}

void ASandboxController::EndSandboxTest()
{
    SandboxFight.Reset();
    SandboxSpot.Reset();
    bSandboxHeld = false;
    bSandboxOver = false;
    if (Sight) { Sight->bNoQuietReveal = false; }
}
