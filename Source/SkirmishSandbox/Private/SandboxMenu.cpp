#include "SandboxMenu.h"
#include "SandboxController.h"
#include "SandboxGameMode.h"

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
    CurrentStep = ESandboxStep::NewGame;
    LeaveMatch();
    SetInputMode(FInputModeUIOnly());
}

void ASandboxController::ContinueToBuilder()
{
    if (CurrentStep == ESandboxStep::NewGame) { EnterTeamBuilder(); }
}

void ASandboxController::MenuBack()
{
    if (CurrentStep == ESandboxStep::NewGame) { EnterMainMenu(); }
    else if (CurrentStep == ESandboxStep::Builder) { EnterNewGame(); }
}
