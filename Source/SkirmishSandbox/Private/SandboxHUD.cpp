#include "SandboxHUD.h"
#include "SandboxController.h"
#include "Engine/Engine.h"

void ASandboxHUD::DrawHUD()
{
    Super::DrawHUD();
    const ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayerController());
    if (!Controller || !GEngine) { return; }
    DrawText(FString::Printf(TEXT("Sandbox | Active dummy %d / 4"), Controller->GetActiveSlot() + 1),
        FLinearColor::White, 24.f, 24.f, GEngine->GetLargeFont());
    DrawText(TEXT("WASD: move    Mouse: look    1-4: switch    Tab: next"),
        FLinearColor::White, 24.f, 60.f, GEngine->GetSmallFont(), 1.2f);
}
