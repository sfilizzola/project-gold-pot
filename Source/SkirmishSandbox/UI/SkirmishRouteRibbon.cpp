#include "UI/SkirmishRouteRibbon.h"
#include "UI/SkirmishHudState.h"
#include "Map/GeneratedMap.h"

void FSkirmishShape::Draw(UProceduralMeshComponent& Mesh, int32 Section) const
{
    Mesh.CreateMeshSection_LinearColor(Section, Vertices, Triangles, {}, {}, Colors, {}, false);
}

FSkirmishShape BuildRouteStrip(TConstArrayView<FVector> Route,
    TFunctionRef<double(const FVector2D&)> HeightAt, const FLinearColor& Color, float Alpha)
{
    FSkirmishShape Shape;
    if (Alpha <= 0.f || Route.Num() < 2) { return Shape; }
    TArray<FVector2D> Points;
    const auto Add = [&Points](FVector2D P)
    {
        if (Points.IsEmpty() || !Points.Last().Equals(P, 0.01)) { Points.Add(P); }
    };
    const auto Leg = [&Points, &Add](FVector2D End)
    {
        const FVector2D Start = Points.Last();
        const int32 Steps = FMath::Max(1, FMath::CeilToInt32((End - Start).Size() / 100.));
        for (int32 I = 1; I <= Steps; ++I) { Add(FMath::Lerp(Start, End, double(I) / Steps)); }
    };
    Add(FVector2D(Route[0]));
    for (int32 I = 1; I + 1 < Route.Num(); ++I)
    {
        const FVector2D P(Route[I]);
        const auto Trim = [P](FVector2D D) { return P + D.GetSafeNormal() * FMath::Min(200., D.Size() * 0.5); };
        const FVector2D A = Trim(FVector2D(Route[I-1]) - P), B = Trim(FVector2D(Route[I+1]) - P);
        Leg(A);
        for (int32 J = 1; J <= 8; ++J)
        {
            const double T = J / 8.;
            Add(FMath::Lerp(FMath::Lerp(A, P, T), FMath::Lerp(P, B, T), T));
        }
    }
    Leg(FVector2D(Route.Last()));
    if (Points.Num() < 2) { return Shape; }

    double Distance = 0.;
    for (int32 I = 0; I < Points.Num(); ++I)
    {
        const FVector2D P = Points[I];
        if (I) { Distance += (P - Points[I-1]).Size(); }
        const FVector2D Along = (Points[FMath::Min(I+1, Points.Num()-1)] - Points[FMath::Max(0, I-1)]).GetSafeNormal();
        for (double Offset : {-30., -18., 18., 30.})
        {
            const FVector2D At = P + FVector2D(-Along.Y, Along.X) * Offset;
            Shape.Vertices.Emplace(At, HeightAt(At) + 6.);
            FLinearColor Tint = Color;
            Tint.A = FMath::Abs(Offset) > 18. ? 0.f : 0.75f * Alpha * float(FMath::Min(1., Distance / 200.));
            Shape.Colors.Add(Tint);
        }
        if (!I) { continue; }
        for (int32 K = 4*I; K < 4*I+3; ++K)
        {
            Shape.Triangles.Append({K-4, K, K+1, K-4, K+1, K-3});
        }
    }
    return Shape;
}

void USkirmishRouteRibbon::Show(TConstArrayView<FSkirmishGroupView> Groups, const AGeneratedMap* Map)
{
    ClearAllMeshSections();
    UMaterialInterface* Paint = GetMaterial(0);
    if (!Paint) { return; }
    const auto Height = [Map](const FVector2D& P) { return Map ? Map->GroundPoint(P).Z : 0.; };
    int32 Section = 0;
    for (const FSkirmishGroupView& Group : Groups)
    {
        if (Group.LineAlpha <= 0.f || Group.Route.Num() < 2) { continue; }
        TArray<FVector> Route = Group.Route;
        if (Group.Flag) { Route.Last() = *Group.Flag; }
        const FSkirmishShape Shape = BuildRouteStrip(Route, Height, Group.Color, Group.LineAlpha);
        if (Shape.Vertices.IsEmpty()) { continue; }
        SetMaterial(Section, Paint);
        Shape.Draw(*this, Section++);
    }
}
