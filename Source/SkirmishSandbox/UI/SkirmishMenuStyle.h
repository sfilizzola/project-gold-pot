#pragma once

#include "CoreMinimal.h"

// The roles of docs/menu-style.md, shared by the menu widgets and the generator of their assets.
namespace SkirmishMenuStyle
{
    inline const TCHAR* GameTitle = TEXT("Fantasy Battles");   // provisional

    // The guide measures a 1280x720 browser page; Unreal's DPI curve draws 720 lines at two thirds, so design units are 1.5x.
    constexpr float Ref = 1.5f;
    constexpr float Px(float ReferencePixels) { return ReferencePixels * Ref; }
    // A Slate font size is in points at 96 DPI: three quarters of the pixel size.
    constexpr float Font(float ReferencePixels) { return ReferencePixels * Ref * 0.75f; }

    inline FLinearColor Iron() { return FLinearColor(FColor(0x1D, 0x1A, 0x17)); }
    inline FLinearColor Well() { return FLinearColor(FColor(0x11, 0x0F, 0x0D)); }
    inline FLinearColor Raised() { return FLinearColor(FColor(0x34, 0x2A, 0x21)); }
    inline FLinearColor Bronze() { return FLinearColor(FColor(0x92, 0x66, 0x3B)); }
    inline FLinearColor Gold() { return FLinearColor(FColor(0xE7, 0xAE, 0x50)); }
    inline FLinearColor Cream() { return FLinearColor(FColor(0xFF, 0xF1, 0xCB)); }
    inline FLinearColor Muted() { return FLinearColor(FColor(0xCB, 0xB9, 0x97)); }
    inline FLinearColor Enamel() { return FLinearColor(FColor(0x17, 0x45, 0x74)); }
    inline FLinearColor Danger() { return FLinearColor(FColor(0x92, 0x2C, 0x26)); }
}
