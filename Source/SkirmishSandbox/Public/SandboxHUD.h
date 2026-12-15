#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SandboxHUD.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API ASandboxHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;

private:
    void DrawSquadStrip(const class ASandboxController& Controller);
    void DrawOverheadLabels(const ASandboxController& Controller);
    void DrawMoveMarkers(const ASandboxController& Controller);
    void DrawCrosshair();
    void DrawHints();
};
