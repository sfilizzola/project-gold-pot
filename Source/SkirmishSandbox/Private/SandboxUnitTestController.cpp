#include "ArmyBattleComponent.h"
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
    bSandboxReleased = Setup.bReleased;
    SandboxFight = RollSandboxTest(Setup, UArmyRulesSettings::GetRules(), Stream);
    FieldSandboxTest();
}

void ASandboxController::EnterSandboxSetup()
{
    CurrentStep = ESandboxStep::SandboxSetup;
    LeaveMatch();
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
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
    bCourseShown = true;
    ResetCombatLog();
    Battle->OnBlow.RemoveAll(this);
    Battle->OnBlow.AddUObject(this, &ASandboxController::NoteBlow);
    bSandboxHeld = true;
    Commands->Hold();
    EnemyCommands->Hold();
    SetCursorMode(false);
    if (APawn* Mine = GetPawn()) { SetViewTarget(Mine); }
    if (IsControlReleased()) { EnterTacticalView(); }   // for the cursor
    SetShowHidden(false);
    Notify(TEXT("Place your unit, then Enter to start"));
}

void ASandboxController::BeginSandboxFight()
{
    if (!bSandboxHeld || !IsPlaying()) { return; }
    bSandboxHeld = false;
    if (const ASandboxDummy* Anchor = Commands->GetAnchor(0)) { SandboxSpot = FVector2D(Anchor->GetActorLocation()); }
    Commands->Release();
    EnemyCommands->Release();
    SetShowHidden(false);
    FightStart = GetWorld()->GetTimeSeconds();
    Notify(TEXT("Fight"));
}

void ASandboxController::ToggleSandboxControl()
{
    ASandboxDummy* Anchor = Cast<ASandboxDummy>(GetPawn());
    if (!IsSandboxTest() || !IsPlaying() || !Anchor) { return; }
    bSandboxReleased = !bSandboxReleased;
    Anchor->SetReleased(bSandboxReleased);
    CommandMask = 0;
    bOrdering = false;
    bSelecting = false;
    bHasPreview = false;
    StopCrouch();
    StopJump();
    Commands->SetControlled(HandGroup());
    if (bSandboxReleased)
    {
        EnterTacticalView();   // for the cursor
        Notify(TEXT("Your unit is on its own \u2014 Tab to take it back"));
    }
    else
    {
        ExitTacticalView();
        Notify(TEXT("You control the unit"));
    }
}

void ASandboxController::ToggleShowHidden()
{
    if (!IsSandboxTest() || !IsPlaying()) { return; }
    SetShowHidden(!bShowHidden);
    Notify(bShowHidden ? TEXT("Hidden enemies shown") : TEXT("Hidden enemies not shown"));
}

void ASandboxController::SetShowHidden(bool bShow)
{
    bShowHidden = bShow;
    for (int32 Group = 0; EnemyCommands && Group < EnemyCommands->GetGroupCount(); ++Group)
    {
        for (ASandboxDummy* Member : EnemyCommands->GetMembers(Group)) { Member->SetGhost(bShow); }
    }
}

void ASandboxController::EndSandboxTest()
{
    bShowHidden = false;
    ResetCombatLog();
    if (Battle) { Battle->OnBlow.RemoveAll(this); }
    SandboxFight.Reset();
    SandboxSpot.Reset();
    bSandboxHeld = false;
    bSandboxOver = false;
    if (Sight) { Sight->bNoQuietReveal = false; }
}
