#include "SkirmishUIGenLibrary.h"
#include "SkirmishGenShared.h"

FString USkirmishUIGenLibrary::BuildHudWidgets()
{
    FString Report;
    if (SkirmishGen::HudAssets(Report)) { SkirmishGen::MenuAssets(Report); }
    return Report;
}
