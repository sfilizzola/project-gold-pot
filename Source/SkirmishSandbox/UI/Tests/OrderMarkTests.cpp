#include "UI/SkirmishOrderFlag.h"
#include "Materials/Material.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "TestSupport/SkirmishOrderTestHelpers.h"

ORDER_TEST(FOrderMaterialsTest, "UI.OrderMarks.Materials")
bool FOrderMaterialsTest::RunTest(const FString&)
{
    for (bool bFlag : {false, true})
    {
        const TCHAR* Path = bFlag ? TEXT("/Game/UI/Materials/M_OrderFlag.M_OrderFlag") : TEXT("/Game/UI/Materials/M_OrderLine.M_OrderLine");
        UMaterial* Material = LoadObject<UMaterial>(nullptr, Path);
        if (!TestNotNull(Path, Material)) { return false; }
        TestTrue(TEXT("translucent"), Material->GetBlendMode() == BLEND_Translucent);
        TestTrue(TEXT("depth disabled for flags only"), bool(Material->bDisableDepthTest) == bFlag);
    }
    return true;
}

ORDER_TEST(FOrderLineTest, "UI.OrderMarks.Line")
bool FOrderLineTest::RunTest(const FString&)
{
    const auto Height = [](const FVector2D& P) { return 0.1 * P.X; };
    const TArray<FVector> Route = { FVector(0, 0, 96), FVector(1000, 0, 0), FVector(1000, 1000, 0) };
    const FSkirmishShape Line = BuildRouteStrip(Route, Height, FLinearColor::Red, 1.f);
    if (!TestTrue(TEXT("built"), Line.Vertices.Num() > 8 && Line.Colors.Num() == Line.Vertices.Num())) { return false; }
    double Corner = TNumericLimits<double>::Max(), Start = Corner, End = Corner;
    float Strongest = 0.f;
    for (int32 i = 0; i < Line.Vertices.Num(); ++i)
    {
        const FVector& V = Line.Vertices[i];
        TestEqual(TEXT("on the ground"), V.Z, Height(FVector2D(V)) + 6.0, 0.1);
        Corner = FMath::Min(Corner, FVector::Dist2D(V, Route[1]));
        Start = FMath::Min(Start, FVector::Dist2D(V, Route[0]));
        End = FMath::Min(End, FVector::Dist2D(V, Route[2]));
        Strongest = FMath::Max(Strongest, Line.Colors[i].A);
    }
    TestTrue(TEXT("the corner is rounded"), Corner > 20.0);
    TestTrue(TEXT("from the group to the goal"), Start < 40.0 && End < 40.0);
    TestEqual(TEXT("see-through"), Strongest, 0.75f, 0.01f);
    TestEqual(TEXT("fades in"), Line.Colors[1].A, 0.f);
    TestEqual(TEXT("faded away"), BuildRouteStrip(Route, Height, FLinearColor::Red, 0.f).Vertices.Num(), 0);
    TestEqual(TEXT("no way, no line"), BuildRouteStrip(MakeArrayView(Route.GetData(), 1), Height, FLinearColor::Red, 1.f).Vertices.Num(), 0);
    return true;
}

ORDER_TEST(FOrderFlagTest, "UI.OrderMarks.Flag")
bool FOrderFlagTest::RunTest(const FString&)
{
    const FSkirmishShape One = BuildOrderFlag(1, FLinearColor::Blue);
    TestEqual(TEXT("8 has five strokes more than 1"), BuildOrderFlag(8, FLinearColor::Blue).Vertices.Num() - One.Vertices.Num(), 20);
    TestEqual(TEXT("C two more"), BuildOrderFlag(0, FLinearColor::Blue).Vertices.Num() - One.Vertices.Num(), 8);
    TestTrue(TEXT("in the group's colour"), One.Colors.Contains(FLinearColor::Blue));
    const FBox Box(One.Vertices);
    TestTrue(TEXT("stands on the ground, over heads"), FMath::IsNearlyZero(Box.Min.Z) && Box.Max.Z >= 250.0);
    for (const int32 Index : One.Triangles) { TestTrue(TEXT("index in range"), One.Vertices.IsValidIndex(Index)); }
    return true;
}
#endif
