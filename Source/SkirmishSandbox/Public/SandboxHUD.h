#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SkirmishRules.h"
#include "SandboxHUD.generated.h"

UCLASS()
class SKIRMISHSANDBOX_API ASandboxHUD : public AHUD
{
    GENERATED_BODY()

public:
    virtual void DrawHUD() override;
    // The match HUD (/Game/UI/WBP_Hud), once it has been created.
    class USandboxHudWidget* GetHudWidget() const { return HudWidget; }

    // A click at Position (viewport pixels) while the team builder is open. Returns true if it hit a button.
    bool HandleBuilderClick(class ASandboxController& Controller, const FVector2D& Position);

private:
    enum class EBuilderAction : uint8 { Add, Remove, Start, Back };
    struct FBuilderButton
    {
        FVector2D Position;
        FVector2D Size;
        EBuilderAction Action;
        ESkirmishSelectionType BuilderType;
    };
    // Rebuilt every frame by DrawTeamBuilder; HandleBuilderClick tests against it.
    TArray<FBuilderButton> BuilderButtons;
    UPROPERTY()
    TObjectPtr<class USandboxHudWidget> HudWidget;
    bool bTriedHudWidget = false;
    void ShowHudWidget(const class ASandboxController& Controller);
    void DrawTeamBuilder(const ASandboxController& Controller);
    void DrawButton(const FVector2D& Position, const FVector2D& Size, const FString& Label, bool bEnabled, EBuilderAction Action, ESkirmishSelectionType BuilderType);
    void DrawMoveMarkers(const class ASandboxController& Controller);
    void DrawCrosshair();
    void DrawMapSeed();
    void DrawHints();
    // Rings under recipients, a diamond under the controlled group, follow lines and priority targets.
    void DrawOrderMarks(const class ASandboxController& Controller);
    // What a right click would do, any refusal, and the box being dragged.
    void DrawOrderPrompt(const class ASandboxController& Controller);
    // Where the recipients would stand: outlines, facing and route, with a mark that does not rely on colour.
    void DrawWheel(const class ASandboxController& Controller);
    void DrawPlacement(const class ASandboxController& Controller);
};
