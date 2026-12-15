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
    DrawText(FString::Printf(TEXT("WASD: move    Mouse: look    1-4: switch    Tab: next    F: follow %s"), Controller->IsFollowing() ? TEXT("ON") : TEXT("OFF")),
        FLinearColor::White, 24.f, 60.f, GEngine->GetSmallFont(), 1.2f);
}
