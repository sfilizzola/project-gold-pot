#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "SkirmishViewer.generated.h"

UINTERFACE()
class USkirmishViewer : public UInterface
{
    GENERATED_BODY()
};

// Someone watching the match: a figure asks it which side it plays before it is sent to that machine.
class ISkirmishViewer
{
    GENERATED_BODY()

public:
    virtual int32 GetViewSide() const = 0;
};
