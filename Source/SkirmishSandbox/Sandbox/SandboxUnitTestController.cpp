#include "Combat/SkirmishBattleComponent.h"
#include "Player/SkirmishController.h"
#include "Army/ArmyRulesSettings.h"
#include "Sight/SkirmishSightComponent.h"
#include "Match/SkirmishGameMode.h"
#include "Sandbox/SandboxPostsComponent.h"

// The rest of ASkirmishController: the unit sandbox.

void ASkirmishController::StartSandboxTest(const FSandboxTestSetup& Setup)
{
    SandboxSetup = Setup;
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    SandboxSpot.Reset();
    SandboxPlaces.Reset();
    bSandboxReleased = Setup.bReleased;
    SandboxFight = RollSandboxTest(Setup, UArmyRulesSettings::GetRules(), Stream);
    FieldSandboxTest();
}

void ASkirmishController::EnterSandboxSetup()
{
    CurrentStep = ESkirmishStep::SandboxSetup;
    LeaveMatch();
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASkirmishController::RestartSandboxTest()
{
    // R is also a key outside the sandbox and behind its menu.
    if (!IsSandboxTest() || !IsPlaying()) { return; }
    if (Match->bHeld) { KeepSandboxPlaces(); }
    FieldSandboxTest();
}

void ASkirmishController::KeepSandboxPlaces()
{
    SandboxPlaces.Reset();
    for (const ASkirmishCharacter* Member : Commands->GetRoster()->GetMembers(0)) { SandboxPlaces.Add(Member->GetActorTransform()); }
    if (const ASkirmishCharacter* Anchor = Commands->GetRoster()->GetAnchor(0)) { SandboxSpot = FVector2D(Anchor->GetActorLocation()); }
}

void ASkirmishController::FieldSandboxTest()
{
    ASkirmishGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASkirmishGameMode>() : nullptr;
    if (!Mode || !SandboxFight.IsSet()) { return; }
    CurrentStep = ESkirmishStep::Match;
    Match->SetOutcome(ESkirmishOutcome::Ongoing);
    bMatchMenu = false;
    ShowScreen();
    ResetIgnoreLookInput();
    ResetViewMode();
    bSandboxOver = false;
    Sight->bNoQuietReveal = true;
    Mode->SpawnSandboxTest(this, SandboxFight.GetValue(), SandboxSpot);
    // Each foe takes its post, and strikes or not, as picked.
    const ASkirmishCharacter* Me = Commands->GetRoster()->GetAnchor(0);
    for (int32 Group = 0; Me && Group < EnemyRoster->GetGroupCount() && Group < SandboxFight->Foes.Num(); ++Group)
    {
        const ASkirmishCharacter* Anchor = EnemyRoster->GetAnchor(Group);
        if (!Anchor) { continue; }
        EnemyCommands->SetPassive(Group, !SandboxFight->Foes[Group].bAttacks);
        Posts->SetPost(Group, Anchor->GetActorLocation(), SandboxFight->Foes[Group].Move, Me->GetActorLocation());
    }
    bCourseShown = true;
    // Spawned in formation around the spot; a wall there would take a figure into it, so each goes back to its own.
    const TArray<ASkirmishCharacter*> Figures = Commands->GetRoster()->GetMembers(0);
    for (int32 i = 0; i < Figures.Num() && i < SandboxPlaces.Num(); ++i)
    {
        Figures[i]->SetActorLocationAndRotation(SandboxPlaces[i].GetLocation(), SandboxPlaces[i].GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
    }
    ResetCombatLog();
    Battle->OnBlow.RemoveAll(this);
    Battle->OnBlow.AddUObject(this, &ASkirmishController::NoteBlow);
    Match->bHeld = true;
    Commands->Hold();
    EnemyCommands->Hold();
    SetCursorMode(false);
    if (APawn* Mine = GetPawn()) { SetViewTarget(Mine); }
    if (IsControlReleased()) { EnterTacticalView(); }   // for the cursor
    SetShowHidden(false);
    Notify(TEXT("Place your unit, then Enter to start"));
}

void ASkirmishController::BeginSandboxFight()
{
    if (!Match->bHeld || !IsPlaying()) { return; }
    Match->bHeld = false;
    KeepSandboxPlaces();
    // An advancing Group walks to where you start from, the same on every run of this fight.
    const ASkirmishCharacter* Me = Commands->GetRoster()->GetAnchor(0);
    for (int32 Group = 0; Me && SandboxFight.IsSet() && Group < SandboxFight->Foes.Num(); ++Group)
    {
        const ASkirmishCharacter* Foe = EnemyCommands->GetRoster()->GetAnchor(Group);
        if (Foe && SandboxFight->Foes[Group].Move == ESandboxMove::Advance)
        {
            Posts->SetPost(Group, Foe->GetActorLocation(), ESandboxMove::Advance, Me->GetActorLocation());
        }
    }
    Commands->Release();
    EnemyCommands->Release();
    SetShowHidden(false);
    FightStart = GetWorld()->GetTimeSeconds();
    Notify(TEXT("Fight"));
}

void ASkirmishController::ToggleSandboxControl()
{
    ASkirmishCharacter* Anchor = Cast<ASkirmishCharacter>(GetPawn());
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

void ASkirmishController::ToggleShowHidden()
{
    if (!IsSandboxTest() || !IsPlaying()) { return; }
    SetShowHidden(!bShowHidden);
    Notify(bShowHidden ? TEXT("Hidden enemies shown") : TEXT("Hidden enemies not shown"));
}

void ASkirmishController::SetShowHidden(bool bShow)
{
    bShowHidden = bShow;
    for (int32 Group = 0; EnemyCommands && Group < EnemyCommands->GetRoster()->GetGroupCount(); ++Group)
    {
        for (ASkirmishCharacter* Member : EnemyCommands->GetRoster()->GetMembers(Group)) { Member->SetGhost(bShow); }
    }
}

void ASkirmishController::EndSandboxTest()
{
    bShowHidden = false;
    ResetCombatLog();
    if (Battle) { Battle->OnBlow.RemoveAll(this); }
    SandboxFight.Reset();
    SandboxSpot.Reset();
    SandboxPlaces.Reset();
    Match->bHeld = false;
    bSandboxOver = false;
    if (Sight) { Sight->bNoQuietReveal = false; }
}
