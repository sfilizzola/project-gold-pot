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
};
