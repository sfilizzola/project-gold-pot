#include "SandboxMenu.h"
#include "SandboxController.h"
#include "SandboxGameMode.h"
#include "GeneratedMap.h"

// The rest of ASandboxController: the steps before a match.

void ASandboxController::LeaveMatch()
{
    CurrentMouseCursor = EMouseCursor::Default;   // a tick on the controller may have hidden it
    ForgetCursor();
    if (ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr)
    {
        Mode->ClearDummies();
        Mode->EnsureBackdrop();
        Mode->FocusBuilderCamera(this);
    }
    Squad.Reset();
    GroupIds.Reset();
    FollowLeaders.Reset();
    bWheel = false;
    bOrdering = false;
    bSelecting = false;
    bHasPreview = false;
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    CommandMask = 0;
    bRecentering = false;
    ResetViewMode();
    UnPossess();
    // The engine counts these calls; screens follow one another, so start from none.
    ResetIgnoreLookInput();
    SetIgnoreLookInput(true);
    bShowMouseCursor = true;
}

void ASandboxController::EnterMainMenu()
{
    CurrentStep = ESandboxStep::MainMenu;
    LeaveMatch();
    SetInputMode(FInputModeUIOnly());
}

void ASandboxController::EnterNewGame()
{
    // From the main menu the map is new; coming back from the builder keeps the one shown.
    const bool bFresh = CurrentStep == ESandboxStep::MainMenu;
    CurrentStep = ESandboxStep::NewGame;
    LeaveMatch();
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (bFresh && Mode) { Mode->NewPreviewMap(); }
    SetInputMode(FInputModeUIOnly());
}

void ASandboxController::ContinueToBuilder()
{
    if (CurrentStep != ESandboxStep::NewGame) { return; }
    ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    if (Mode && GetPreviewSeed() != 0) { Mode->SetNextSeed(GetPreviewSeed()); }
    EnterTeamBuilder();
}

void ASandboxController::RegenerateMap()
{
    if (CurrentStep != ESandboxStep::NewGame || !CanRegenerate()) { return; }
    GetWorld()->GetAuthGameMode<ASandboxGameMode>()->NewPreviewMap();
}

bool ASandboxController::CanRegenerate() const
{
    const ASandboxGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ASandboxGameMode>() : nullptr;
    return Mode && !Mode->HasFixedSeed() && GetPreviewSeed() != 0;
}

int32 ASandboxController::GetPreviewSeed() const
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    return Map && Map->GetPlan().SizeCm > 0.f ? Map->GetPlan().Seed : 0;
}

void ASandboxController::MenuBack()
{
    if (CurrentStep == ESandboxStep::NewGame) { EnterMainMenu(); }
    else if (CurrentStep == ESandboxStep::Builder) { EnterNewGame(); }
}
