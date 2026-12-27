#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/SandboxHudState.h"
#include "SandboxHUD.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API ASandboxHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
    // The match HUD (/Game/UI/WBP_Hud), once it has been created.
    class USandboxHudWidget* GetHudWidget() const { return HudWidget; }

private:
    UPROPERTY()
    TObjectPtr<class USandboxHudWidget> HudWidget;
    bool bTriedHudWidget = false;
    void ShowHudWidget(const class ASandboxController& Controller);
    UPROPERTY(Transient)
    TObjectPtr<class USandboxLogWidget> LogWidget;
    bool bTriedLogWidget = false;
    void ShowLogWidget(const class ASandboxController& Controller);
    FSandboxHudState State;   // of this frame
    // The way of each group to where it is bound, along the ground. The plates at the end are widgets.
    // The edge of the area the Team may be arranged in, following the ground.
    void DrawStartArea();
    void DrawRoutes();
    void DrawCrosshair();
    void DrawMapSeed();
    void DrawHints();
    // Rings under recipients, a diamond under the controlled group, and follow lines.
    void DrawOrderMarks(const class ASandboxController& Controller);
    // What a right click would do, the last notice under it, and the box being dragged.
    void DrawOrderPrompt(const class ASandboxController& Controller);
    // Where the recipients would stand: outlines, facing and route, with a mark that does not rely on colour.
    void DrawWheel(const class ASandboxController& Controller);
    void DrawPlacement(const class ASandboxController& Controller);
};
