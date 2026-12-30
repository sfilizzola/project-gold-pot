#include "UI/SkirmishOrderFlag.h"
#include "UI/SkirmishHudState.h"

FSkirmishShape BuildOrderFlag(int32 Number, const FLinearColor& Color)
{
    FSkirmishShape Shape;
    const auto Quad = [&Shape](double Right, double Bottom, double Width, double Height, FLinearColor Ink, double X = 0.)
    {
        const int32 K = Shape.Vertices.Num();
        Shape.Vertices.Append({FVector(X,-Right,Bottom), FVector(X,-Right-Width,Bottom),
            FVector(X,-Right-Width,Bottom+Height), FVector(X,-Right,Bottom+Height)});
        Shape.Triangles.Append({K,K+1,K+2,K,K+2,K+3});
        for (int32 I = 0; I < 4; ++I) { Shape.Colors.Add(Ink); }
    };
    Quad(-3, 0, 6, 250, FLinearColor(0.25f,0.16f,0.08f));
    Quad(3, 180, 110, 70, Color);
    // Clockwise from the top, then the middle bar. A lone zero denotes the Commander.
    constexpr int32 Masks[] = {63,6,91,79,102,109,125,7,127,111};
    const FString Digits = FString::FromInt(Number);
    double Left = 58. - (Digits.Len()-1)*19. - 15.;
    for (int32 I = 0; I < Digits.Len(); ++I, Left += 38.)
    {
        const int32 Mask = Number <= 0 ? 57 : Masks[Digits[I] - '0'];
        const FLinearColor Cream(1.f,0.91f,0.68f);
        if (Mask & 1)  { Quad(Left,232,30,8,Cream,1); }
        if (Mask & 2)  { Quad(Left+22,215,8,25,Cream,1); }
        if (Mask & 4)  { Quad(Left+22,190,8,25,Cream,1); }
        if (Mask & 8)  { Quad(Left,190,30,8,Cream,1); }
        if (Mask & 16) { Quad(Left,190,8,25,Cream,1); }
        if (Mask & 32) { Quad(Left,215,8,25,Cream,1); }
        if (Mask & 64) { Quad(Left,211,30,8,Cream,1); }
    }
    return Shape;
}

void USkirmishOrderFlag::Plant(const FSkirmishFlagView& Flag, const FVector& Eye, const FRotator& Look)
{
    if (!GetMaterial(0)) { return; }
    if (Flag.Number != LastNumber || Flag.Color != LastColor)
    {
        BuildOrderFlag(Flag.Number, Flag.Color).Draw(*this, 0);
        LastNumber = Flag.Number;
        LastColor = Flag.Color;
    }
    const FQuat Facing = FRotationMatrix::MakeFromXZ(-Look.Vector(), Look.RotateVector(FVector::UpVector)).ToQuat();
    const double Scale = FMath::Max(1., FVector::Dist(Eye, Flag.At) / 2000.);
    SetWorldTransform(FTransform(Facing, Flag.At, FVector(Scale)));
}
