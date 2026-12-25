#include "UI/SandboxHudWidgets.h"
#include "GeneratedMap.h"
#include "SandboxEnemy.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

namespace
{
    // Textures are optional: a missing one hides its image.
    void SetOptionalTexture(UImage& Image, const FString& Folder, const FString& Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/UI/%s/%s.%s"), *Folder, *Name, *Name);
        UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (Texture) { Image.SetBrushFromTexture(Texture); }
        Image.SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }

    // The Commander has no number.
    FText NumberLabel(int32 Number) { return Number == 0 ? FText::FromString(TEXT("C")) : FText::AsNumber(Number); }

    FString GroupTag(const FSandboxGroupView& Group)
    {
        if (Group.bActive) { return TEXT("YOU"); }
        FString Tag = GroupOrderName(Group.Order);
        if (Group.FollowNumber > 0) { Tag += FString::Printf(TEXT(" %d"), Group.FollowNumber); }
        // Brackets as well as the card colour, so recipients read without colour.
        return Group.bCommanded ? FString::Printf(TEXT("> %s <"), *Tag) : Tag;
    }
}

void USandboxBarsWidget::Show(float HealthFraction, float DefenseFraction, bool bEnemy)
{
    HealthBar->SetFillColorAndOpacity(bEnemy ? EnemyHealthColor : HealthColor);
    HealthBar->SetPercent(HealthFraction);
    DefenseBar->SetPercent(DefenseFraction);
    DefenseBar->SetVisibility(bEnemy ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void USandboxCardWidget::Show(const FSandboxGroupView& Group, ESandboxArmy Army)
{
    Frame->SetBrushColor(Group.bActive ? ActiveColor : Group.bCommanded ? CommandedColor : FrameColor);
    NumberText->SetText(NumberLabel(Group.Number));
    NumberText->SetColorAndOpacity(FSlateColor(Group.Color));
    LabelText->SetText(FText::FromString(FString::Printf(TEXT("%s x%d"), *GroupTag(Group), Group.Members)));
    if (HealthText) { HealthText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Group.HitPoints, Group.MaxHitPoints))); }
    Bars->Show(Group.HealthFraction, Group.DefenseFraction);
    const FString Face = PortraitTextureName(Army, Group.Portrait);
    if (ShownPortrait != Face)
    {
        ShownPortrait = Face;
        SetOptionalTexture(*Portrait, TEXT("Portraits"), Face);
    }
}

void USandboxOrderWidget::Show(ESandboxOrder Order, const FSandboxOrderView& View, bool bGamepad)
{
    // Idle is no order and has no key.
    if (Order == Order_Idle)
    {
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }
    static const TCHAR* Keys[Order_Count] = { TEXT(""), TEXT("C / X"), TEXT("E"), TEXT("F"), TEXT("Right click") };
    static const TCHAR* Buttons[Order_Count] = { TEXT(""), TEXT("D-left"), TEXT("D-up"), TEXT("Y"), TEXT("X") };
    KeyText->SetText(FText::FromString(bGamepad ? Buttons[Order] : Keys[Order]));
    if (!bSetUp)
    {
        bSetUp = true;
        static const TCHAR* Names[Order_Count] = { TEXT("Idle"), TEXT("Defend"), TEXT("Attack"), TEXT("Follow"), TEXT("Move") };
        NameText->SetText(FText::FromString(Names[Order]));
        SetOptionalTexture(*Icon, TEXT("Icons"), FString::Printf(TEXT("T_Order_%s"), Names[Order]));
    }
    Frame->SetBrushColor(View.bCurrent ? CurrentColor : FrameColor);
    SetRenderOpacity(View.bAvailable ? 1.f : 0.4f);
}

void USandboxOverheadWidget::ShowSide(bool bEnemy, ESandboxArmy Army)
{
    const FString Name = EmblemTextureName(Army, bEnemy);
    if (!Emblem || ShownEmblem == Name) { return; }
    ShownEmblem = Name;
    SetOptionalTexture(*Emblem, TEXT("Emblems"), Name);
}

void USandboxMinimapWidget::Refresh(const FSandboxHudState& State)
{
    Markers.Reset();
    UWorld* World = GetWorld();
    if (!World) { return; }
    const AGeneratedMap* Map = AGeneratedMap::Find(World);
    // The flat arena is 40 m across.
    const float SizeCm = Map ? Map->GetPlan().SizeCm : 4000.f;
    UpdatePicture(Map);
    for (TActorIterator<ASandboxEnemy> It(World); It; ++It)
    {
        Markers.Add({ WorldToMinimap(FVector2D(It->GetActorLocation()), SizeCm), FLinearColor(0.9f, 0.05f, 0.03f), 8.f });
    }
    for (const FSandboxGroupView& Group : State.Groups)
    {
        const FVector2D At = WorldToMinimap(FVector2D(Group.Centre), SizeCm);
        if (Group.bActive) { Markers.Add({ At, FLinearColor::White, 13.f }); }
        Markers.Add({ At, FLinearColor(0.05f, 0.3f, 1.f), 9.f });
    }
}

void USandboxMinimapWidget::ShowMapOnly()
{
    Markers.Reset();
    UpdatePicture(AGeneratedMap::Find(GetWorld()));
}

void USandboxMinimapWidget::UpdatePicture(const AGeneratedMap* Map)
{
    if (Map && (Map->GetPlan().Seed != MapSeed || Map->GetPlan().Attempt != MapAttempt || !MapTexture))
    {
        MapSeed = Map->GetPlan().Seed;
        MapAttempt = Map->GetPlan().Attempt;
        constexpr int32 Side = 200;
        const TArray<FColor> Pixels = MinimapPixels(Map->GetPlan(), Side);
        MapTexture = UTexture2D::CreateTransient(Side, Side, PF_B8G8R8A8);
        if (MapTexture)
        {
            FTexture2DMipMap& Mip = MapTexture->GetPlatformData()->Mips[0];
            FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels.GetData(), Pixels.Num() * sizeof(FColor));
            Mip.BulkData.Unlock();
            MapTexture->UpdateResource();
            MapImage->SetBrushFromTexture(MapTexture);
        }
    }
}

int32 USandboxMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
    FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, Culling, Elements, Layer, Style, bParentEnabled);
    if (!MapImage) { return Layer; }
    // The dots sit on the map image, whatever frame the designer puts round it.
    const FGeometry& Map = MapImage->GetPaintSpaceGeometry();
    const FVector2D MapSize = Map.GetLocalSize();
    const FVector2D Origin = Geometry.AbsoluteToLocal(Map.GetAbsolutePosition());
    const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
    for (const FSandboxMinimapMarker& Marker : Markers)
    {
        const FVector2D Size(Marker.Size, Marker.Size);
        const FVector2D At = Origin + Marker.At * MapSize - Size * 0.5;
        FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(At))),
            Brush, ESlateDrawEffect::None, Marker.Color);
    }
    return Layer;
}

void USandboxHudWidget::Refresh(const FSandboxHudState& State, APlayerController& Player)
{
    while (Cards.Num() < State.Groups.Num() && CardClass)
    {
        USandboxCardWidget* Card = CreateWidget<USandboxCardWidget>(this, CardClass);
        if (!Card) { break; }
        Cards.Add(Card);
        Roster->AddChildToVerticalBox(Card)->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
    }
    ActiveCard->SetVisibility(ESlateVisibility::Collapsed);
    for (int32 i = 0; i < Cards.Num(); ++i)
    {
        Cards[i]->SetVisibility(i < State.Groups.Num() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (i < State.Groups.Num()) { Cards[i]->Show(State.Groups[i], State.Army); }
    }
    for (const FSandboxGroupView& Group : State.Groups)
    {
        if (!Group.bActive) { continue; }
        ActiveCard->SetVisibility(ESlateVisibility::HitTestInvisible);
        ActiveCard->Show(Group, State.Army);
    }
    USandboxOrderWidget* Orders[Order_Count] = { IdleOrder, DefendOrder, AttackOrder, FollowOrder, MoveOrder };
    for (int32 Order = 0; Order < Order_Count; ++Order)
    {
        Orders[Order]->Show(static_cast<ESandboxOrder>(Order), State.Orders[Order], State.bGamepad);
    }
    Minimap->Refresh(State);
    RefreshOverheads(State, Player);
}

void USandboxHudWidget::RefreshOverheads(const FSandboxHudState& State, APlayerController& Player)
{
    int32 Used = 0;
    const auto Place = [this, &Player, &Used](const FVector& Above) -> USandboxOverheadWidget*
    {
        FVector2D Screen;
        // False for a point behind the camera: no bar.
        if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(&Player, Above, Screen, false)) { return nullptr; }
        if (!Overheads.IsValidIndex(Used))
        {
            USandboxOverheadWidget* Widget = OverheadClass ? CreateWidget<USandboxOverheadWidget>(this, OverheadClass) : nullptr;
            if (!Widget) { return nullptr; }
            UCanvasPanelSlot* CanvasSlot = OverheadLayer->AddChildToCanvas(Widget);
            CanvasSlot->SetAutoSize(true);
            CanvasSlot->SetAlignment(FVector2D(0.5, 1.0));
            Overheads.Add(Widget);
        }
        USandboxOverheadWidget* Widget = Overheads[Used++];
        Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
        CastChecked<UCanvasPanelSlot>(Widget->Slot)->SetPosition(Screen);
        return Widget;
    };
    for (const FSandboxGroupView& Group : State.Groups)
    {
        if (USandboxOverheadWidget* Widget = Place(FVector(Group.Centre.X, Group.Centre.Y, Group.HeadZ + 40.f)))
        {
            Widget->TagText->SetText(FText::FromString(FString::Printf(TEXT("%s %s"), *NumberLabel(Group.Number).ToString(), *GroupTag(Group))));
            Widget->Bars->Show(Group.HealthFraction, Group.DefenseFraction);
            Widget->ShowSide(false, State.Army);
        }
    }
    FVector Eye;
    FRotator Look;
    Player.GetPlayerViewPoint(Eye, Look);
    for (TActorIterator<ASandboxEnemy> It(GetWorld()); It; ++It)
    {
        const FVector Above = It->GetActorLocation() + FVector(0, 0, ASandboxEnemy::BlockSizeCm * 0.5f + 40.f);
        // Far bars would pile into one unreadable strip.
        if (FVector::Dist(Eye, Above) > EnemyBarRangeCm) { continue; }
        if (USandboxOverheadWidget* Widget = Place(Above))
        {
            Widget->TagText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), It->GetHitPoints(), It->GetMaxHitPoints())));
            Widget->Bars->Show(float(It->GetHitPoints()) / FMath::Max(It->GetMaxHitPoints(), 1), 0.f, true);
            Widget->ShowSide(true, State.Army);
        }
    }
    for (int32 i = Used; i < Overheads.Num(); ++i) { Overheads[i]->SetVisibility(ESlateVisibility::Collapsed); }
}
