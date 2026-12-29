#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "UI/SkirmishHudState.h"
#include "SkirmishHUD.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API ASkirmishHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
    // The match HUD (/Game/UI/WBP_Hud), once it has been created.
    class USkirmishHudWidget* GetHudWidget() const { return HudWidget; }
    // The key guide and map seed: open at first; once closed it stays closed until the game quits.
    void ToggleKeys();
    bool IsShowingKeys() const;

private:
    UPROPERTY()
    TObjectPtr<class USkirmishHudWidget> HudWidget;
    bool bTriedHudWidget = false;
    void ShowHudWidget(const class APlayerController& Controller);
    UPROPERTY(Transient)
    TObjectPtr<class USandboxLogWidget> LogWidget;
    bool bTriedLogWidget = false;
    void ShowLogWidget(const class APlayerController& Controller);
    FSkirmishHudState State;   // of this frame
    // The way of each group to where it is bound, along the ground. The plates at the end are widgets.
    // The edge of the area the Team may be arranged in, following the ground.
    void DrawStartArea();
    void DrawRoutes();
    // A dashed line between the two Groups the forecast is about.
    void DrawForecastLine();
    void DrawCrosshair();
    void DrawMapSeed();
    void DrawHints();
    // Unit sandbox: how far each figure sees (cyan) and strikes (orange), one outline a Group; the enemy's dashed.
    void DrawSandboxCircles(const class APlayerController& Controller);
    // Rings under recipients, a diamond under the controlled group, and follow lines.
    void DrawOrderMarks(const class APlayerController& Controller);
    // What a right click would do, the last notice under it, and the box being dragged.
    void DrawOrderPrompt(const class APlayerController& Controller);
    // Where the recipients would stand: outlines, facing and route, with a mark that does not rely on colour.
    void DrawWheel(const class APlayerController& Controller);
    void DrawPlacement(const class APlayerController& Controller);
};
