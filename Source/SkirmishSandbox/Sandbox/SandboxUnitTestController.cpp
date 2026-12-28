#include "Combat/ArmyBattleComponent.h"
#include "Player/SandboxController.h"
#include "Army/ArmyRulesSettings.h"
#include "Sight/ArmySightComponent.h"
#include "Match/SandboxGameMode.h"

// The rest of ASandboxController: the unit sandbox.

void ASandboxController::StartSandboxTest(const FSandboxTestSetup& Setup)
{
    SandboxSetup = Setup;
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    SandboxSpot.Reset();
    SandboxPlaces.Reset();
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
    if (!IsSandboxTest() || !IsPlaying()) { return; }
    if (bSandboxHeld) { KeepSandboxPlaces(); }
    FieldSandboxTest();
}

void ASandboxController::KeepSandboxPlaces()
{
    SandboxPlaces.Reset();
    for (const ASandboxDummy* Member : Commands->GetMembers(0)) { SandboxPlaces.Add(Member->GetActorTransform()); }
    if (const ASandboxDummy* Anchor = Commands->GetAnchor(0)) { SandboxSpot = FVector2D(Anchor->GetActorLocation()); }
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
    // Spawned in formation around the spot; a wall there would take a figure into it, so each goes back to its own.
    const TArray<ASandboxDummy*> Figures = Commands->GetMembers(0);
    for (int32 i = 0; i < Figures.Num() && i < SandboxPlaces.Num(); ++i)
    {
        Figures[i]->SetActorLocationAndRotation(SandboxPlaces[i].GetLocation(), SandboxPlaces[i].GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
    }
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
    KeepSandboxPlaces();
    // An advancing Group walks to where you start from, the same on every run of this fight.
    const ASandboxDummy* Me = Commands->GetAnchor(0);
    for (int32 Group = 0; Me && SandboxFight.IsSet() && Group < SandboxFight->Foes.Num(); ++Group)
    {
        const ASandboxDummy* Foe = EnemyCommands->GetAnchor(Group);
        if (Foe && SandboxFight->Foes[Group].Move == ESandboxMove::Advance)
        {
            EnemyCommands->SetPost(Group, Foe->GetActorLocation(), ESandboxMove::Advance, Me->GetActorLocation());
        }
    }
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
    SandboxPlaces.Reset();
    bSandboxHeld = false;
    bSandboxOver = false;
    if (Sight) { Sight->bNoQuietReveal = false; }
}
