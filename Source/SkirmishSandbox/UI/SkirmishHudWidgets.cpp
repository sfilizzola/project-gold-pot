#include "UI/SkirmishHudWidgets.h"
#include "Algo/Reverse.h"
#include "UI/SkirmishMenuStyle.h"
#include "UI/SkirmishUnitArt.h"
#include "UI/SkirmishIntelWidgets.h"
#include "GameFramework/PlayerController.h"
#include "Sight/ScoutedGround.h"
#include "Map/GeneratedMap.h"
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
#include "Engine/LocalPlayer.h"
#include "Misc/PackageName.h"
#include "SceneView.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

// Textures are optional: a missing one hides its image.
void SetOptionalTexture(UImage& Image, const FString& Folder, const FString& Name)
{
    const FString Path = FString::Printf(TEXT("/Game/UI/%s/%s.%s"), *Folder, *Name, *Name);
    UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (Texture) { Image.SetBrushFromTexture(Texture); }
    Image.SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
}

namespace
{
    // The minimap's picture: pixels across, and the least time between two of newly seen ground.
    constexpr int32 PictureSide = 200;
    constexpr double PictureSeconds = 0.2;

    // Over a figure's head, clear of its bar.
    constexpr float OverEnemyCm = 140.f;

    // The Commander has no number.
    FText NumberLabel(int32 Number) { return Number == 0 ? FText::FromString(TEXT("C")) : FText::AsNumber(Number); }


    void ShowIcon(UImage& Image, FString& Shown, const TCHAR* Name)
    {
        if (Shown == Name) { return; }
        Shown = Name;
        SetOptionalTexture(Image, TEXT("Icons"), Name);
    }

    ESlateVisibility ShownIf(bool bShow) { return bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed; }

    // World points as the player's screen shows them, in the units widgets are laid out in.
    struct FScreen
    {
        FVector2D Size = FVector2D::ZeroVector;

        explicit FScreen(const APlayerController& Player)
        {
            const ULocalPlayer* Local = Player.GetLocalPlayer();
            FSceneViewProjectionData Data;
            if (!Local || !Local->ViewportClient || !Local->GetProjectionData(Local->ViewportClient->Viewport, Data)) { return; }
            ToClip = Data.ComputeViewProjectionMatrix();
            Rect = Data.GetConstrainedViewRect();
            Scale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(&Player), 0.01f);
            Size = FVector2D(Rect.Size()) / Scale;
        }

        // Everything below the key hints, which the canvas draws at a fixed size in pixels: no mark covers them.
        FBox2D BelowHints() const
        {
            constexpr double HintPixels = 96.0, Far = 1.0e6;
            return FBox2D(FVector2D(-Far, Offset().Y + HintPixels / Scale), FVector2D(Far, Far));
        }
        bool IsValid() const { return Size.X > 0.0 && Size.Y > 0.0; }
        FVector2D Offset() const { return FVector2D(Rect.Min) / Scale; }
        // Where At is; behind the camera (bOutBehind) mirrored through the middle.
        FVector2D Project(const FVector& At, bool& bOutBehind) const
        {
            const FVector4 Clip = ToClip.TransformFVector4(FVector4(At, 1.0));
            bOutBehind = Clip.W <= 0.0;
            const double W = FMath::Abs(Clip.W) < 1.0 ? (bOutBehind ? -1.0 : 1.0) : Clip.W;
            return FVector2D(0.5 + 0.5 * Clip.X / W, 0.5 - 0.5 * Clip.Y / W) * Size;
        }

    private:
        FMatrix ToClip = FMatrix::Identity;
        FIntRect Rect;
        float Scale = 1.f;
    };

    // Puts a widget on its canvas with its middle at At, or if something is there already, one Step after another away.
    void PlaceMark(UUserWidget& Widget, const FVector2D& At, const FVector2D& Step, TArray<FBox2D>& Taken, const FBox2D* Within)
    {
        const FVector2D Size = Widget.GetDesiredSize();
        const FVector2D Middle = PlaceClear(Taken, At, Size, Step, Within);
        Taken.Emplace(Middle - Size * 0.5, Middle + Size * 0.5);
        CastChecked<UCanvasPanelSlot>(Widget.Slot)->SetPosition(Middle);
    }

    // The Used-th widget of a pool that grows on the canvas, shown; nullptr without a class.
    template <class T>
    T* NextFrom(TArray<TObjectPtr<T>>& Pool, int32& Used, const TSubclassOf<T>& Class, UUserWidget& Owner, UCanvasPanel& Layer)
    {
        if (!Pool.IsValidIndex(Used))
        {
            T* Widget = Class ? CreateWidget<T>(&Owner, Class) : nullptr;
            if (!Widget) { return nullptr; }
            UCanvasPanelSlot* CanvasSlot = Layer.AddChildToCanvas(Widget);
            CanvasSlot->SetAutoSize(true);
            CanvasSlot->SetAlignment(FVector2D(0.5, 0.5));
            Pool.Add(Widget);
        }
        T* Widget = Pool[Used++];
        Widget->SetVisibility(ESlateVisibility::HitTestInvisible);
        return Widget;
    }

    template <class T>
    void HideRest(const TArray<TObjectPtr<T>>& Pool, int32 Used)
    {
        for (int32 i = Used; i < Pool.Num(); ++i) { Pool[i]->SetVisibility(ESlateVisibility::Collapsed); }
    }
}

void USkirmishBarsWidget::Show(float HealthFraction, bool bEnemy)
{
    HealthBar->SetFillColorAndOpacity(bEnemy ? EnemyHealthColor : HealthColor);
    HealthBar->SetPercent(HealthFraction);
}

void USkirmishCardWidget::Show(const FSkirmishGroupView& Group, ESkirmishArmy Army)
{
    Frame->SetBrushColor(Group.bActive ? ActiveColor : Group.bCommanded ? CommandedColor : FrameColor);
    NumberText->SetText(NumberLabel(Group.Number));
    NumberText->SetColorAndOpacity(FSlateColor(Group.Color));
    NameText->SetText(FText::FromString(Group.Name));
    StateText->SetText(FText::FromString(ActivityText(Group)));
    ShowRole(Group.Role);
    Portrait->SetColorAndOpacity(FLinearColor::White);
    Bars->SetVisibility(ESlateVisibility::HitTestInvisible);
    SetRenderOpacity(1.f);
    // In hand it carries out no order.
    ShowIcon(*OrderIcon, ShownIcon, OrderIconName(Group.Order));
    if (Group.bInHand) { OrderIcon->SetVisibility(ESlateVisibility::Collapsed); ShownIcon.Reset(); }
    DistanceText->SetText(FText::FromString(FString::Printf(TEXT("%.0f m"), Group.DistanceM)));
    DistanceText->SetVisibility(ShownIf(!Group.bActive));
    HoldFireChip->SetVisibility(ShownIf(Group.bHoldFire));
    ConcealedChip->SetVisibility(ShownIf(Group.bConcealed));
    UnderFireChip->SetVisibility(ShownIf(Group.bUnderFire));
    Bars->Show(Group.HealthFraction);
    ShowFace(Army, Group.Unit, Group.Portrait);
}

void USkirmishCardWidget::ShowFallen(const FSkirmishFallenView& Group, ESkirmishArmy Army)
{
    Frame->SetBrushColor(FrameColor);
    NumberText->SetText(NumberLabel(Group.Number));
    NumberText->SetColorAndOpacity(FSlateColor(SkirmishMenuStyle::Muted()));
    NameText->SetText(FText::FromString(Group.Name));
    StateText->SetText(FText::FromString(TEXT("Lost")));
    ShowRole(Group.Role);
    ShowFace(Army, Group.Unit, Group.Portrait);
    Portrait->SetColorAndOpacity(FLinearColor(0.25f, 0.25f, 0.25f));
    OrderIcon->SetVisibility(ESlateVisibility::Collapsed);
    ShownIcon.Reset();
    for (UWidget* Gone : TArray<UWidget*>{ DistanceText, HoldFireChip, ConcealedChip, UnderFireChip, Bars })
    {
        Gone->SetVisibility(ESlateVisibility::Collapsed);
    }
    SetRenderOpacity(0.6f);
}

void USkirmishCardWidget::ShowRole(EArmyRole Role)
{
    const FString Name = RoleIconName(Role);
    if (ShownRole == Name) { return; }
    ShownRole = Name;
    SetOptionalTexture(*RoleIcon, TEXT("Icons"), Name);
}

// The Unit's own face, or the one its weight shares.
void USkirmishCardWidget::ShowFace(ESkirmishArmy Army, FName Unit, ESkirmishPortrait Fallback)
{
    // Asked every frame, so the disk is looked at only when the card changes hands.
    const FString Own = UnitPortraitName(Army, Unit);
    if (ShownUnit == Own) { return; }
    ShownUnit = Own;
    const bool bOwn = FPackageName::DoesPackageExist(TEXT("/Game/UI/Portraits/") + Own);
    const FString Face = bOwn ? Own : PortraitTextureName(Army, Fallback);
    SetOptionalTexture(*Portrait, TEXT("Portraits"), Face);
}

void USkirmishOrderWidget::Show(ESkirmishOrder Order, const FSkirmishOrderView& View, ESkirmishOrderBarState BarState, bool bGamepad)
{
    static const TCHAR* Keys[] = { TEXT("T"), TEXT("E"), TEXT("V"), TEXT("C"), TEXT("X"), TEXT("F"), TEXT("H") };
    // A dash where the pad has no button yet.
    static const TCHAR* Buttons[] = { TEXT("-"), TEXT("D-up"), TEXT("-"), TEXT("-"), TEXT("D-left"), TEXT("Y"), TEXT("-") };
    static_assert(UE_ARRAY_COUNT(Keys) == Order_Count && UE_ARRAY_COUNT(Buttons) == Order_Count);
    KeyText->SetText(FText::FromString(bGamepad ? Buttons[Order] : Keys[Order]));
    if (!bSetUp)
    {
        bSetUp = true;
        static const TCHAR* Names[] = { TEXT("Move"), TEXT("Attack-move"), TEXT("Scout"), TEXT("Charge"), TEXT("Stop"), TEXT("Follow"), TEXT("Hold fire") };
        // Charge has no art of its own yet: it shares the attack icon, as on a unit card.
        static const TCHAR* Icons[] = { TEXT("Move"), TEXT("Attack"), TEXT("Scout"), TEXT("Attack"), TEXT("Stop"), TEXT("Follow"), TEXT("HoldFire") };
        static_assert(UE_ARRAY_COUNT(Names) == Order_Count && UE_ARRAY_COUNT(Icons) == Order_Count);
        NameText->SetText(FText::FromString(Names[Order]));
        SetOptionalTexture(*Icon, TEXT("Icons"), FString(TEXT("T_Order_")) + Icons[Order]);
    }
    const bool bWaiting = BarState == ESkirmishOrderBarState::Waiting;
    const bool bSelected = BarState == ESkirmishOrderBarState::Selected;
    Frame->SetBrushColor(bWaiting ? (View.bArmed ? ArmedColor : FrameColor)
        : View.bCurrent ? CurrentColor : bSelected ? SelectedFrameColor : FrameColor);
    SetRenderOpacity(bWaiting ? (View.bArmed ? 1.f : 0.35f)
        : bSelected ? (View.bAvailable ? 1.f : 0.55f) : (View.bAvailable ? 0.85f : 0.45f));
}

void USkirmishOverheadWidget::ShowSide(bool bEnemy, EArmyRole Role)
{
    Plate->SetBrushColor(bEnemy ? SkirmishMenuStyle::Danger() : SkirmishMenuStyle::Enamel());
    const FString Name = RoleIconName(Role);
    if (ShownRole == Name) { return; }
    ShownRole = Name;
    SetOptionalTexture(*RoleIcon, TEXT("Icons"), Name);
}

void USkirmishOverheadWidget::ShowAlerts(bool bUnderFire, bool bHoldFire, bool bConcealed)
{
    ConcealedChip->SetVisibility(ShownIf(bConcealed));
    UnderFireChip->SetVisibility(ShownIf(bUnderFire));
    HoldFireChip->SetVisibility(ShownIf(bHoldFire));
}

void USkirmishOverheadWidget::ShowBrief(bool bBrief)
{
    Bars->SetVisibility(ShownIf(!bBrief));
    Plate->SetVisibility(ShownIf(!bBrief));
}

void USkirmishMarkerWidget::ShowGroup(const FSkirmishGroupView& Group, TOptional<float> ArrowDegrees)
{
    const bool bAlarm = ArrowDegrees.IsSet() && Group.bUnderFire;
    Frame->SetBrushColor(bAlarm ? SkirmishMenuStyle::Danger() : FrameColor);
    LabelText->SetText(FText::FromString(NumberLabel(Group.Number).ToString() + (bAlarm ? TEXT(" !") : TEXT(""))));
    LabelText->SetColorAndOpacity(FSlateColor(bAlarm ? SkirmishMenuStyle::Cream() : Group.Color));
    ShowIcon(*Icon, ShownIcon, OrderIconName(Group.Order));
    Arrow->SetVisibility(ShownIf(ArrowDegrees.IsSet()));
    Arrow->SetRenderTransformAngle(ArrowDegrees.Get(0.f));
    SetRenderOpacity(1.f);
}

void USkirmishMarkerWidget::ShowSighting(const FSkirmishSightingView& Sighting)
{
    Frame->SetBrushColor(Sighting.bEnemySeen ? SkirmishMenuStyle::Danger() : FrameColor);
    LabelText->SetText(FText::FromString(Sighting.bEnemySeen ? TEXT("! Enemy") : TEXT("?")));
    LabelText->SetColorAndOpacity(FSlateColor(SkirmishMenuStyle::Cream()));
    Icon->SetVisibility(ESlateVisibility::Collapsed);
    ShownIcon.Reset();
    Arrow->SetVisibility(ESlateVisibility::Collapsed);
    // Readable for most of its time, then gone quickly.
    SetRenderOpacity(FMath::Clamp(Sighting.Fade * 2.f, 0.f, 1.f));
}

void USkirmishMinimapWidget::Refresh(const FSkirmishHudState& State)
{
    Markers.Reset();
    Routes.Reset();
    UWorld* World = GetWorld();
    if (!World) { return; }
    const AGeneratedMap* Map = AGeneratedMap::Find(World);
    const float SizeCm = State.MapSizeCm;
    UpdatePicture(Map, State.Scouted, State.bMapTurned);
    for (const FVector& Seen : State.SeenEnemies)
    {
        Markers.Add({ WorldToMinimap(FVector2D(Seen), SizeCm, State.bMapTurned), FLinearColor(0.9f, 0.05f, 0.03f), 8.f });
    }
    for (const FSkirmishSightingView& Sighting : State.Sightings)
    {
        // Round the enemy's own dot; pale where it was only last seen.
        const float Alpha = FMath::Clamp(Sighting.Fade * 2.f, 0.f, 1.f);
        Markers.Add({ WorldToMinimap(FVector2D(Sighting.At), SizeCm, State.bMapTurned),
            Sighting.bEnemySeen ? FLinearColor(1.f, 0.75f, 0.05f, Alpha) : FLinearColor(1.f, 0.9f, 0.7f, Alpha), 20.f, true });
    }
    for (const FSkirmishGroupView& Group : State.Groups)
    {
        if (!Group.Destination.IsSet()) { continue; }
        TArray<FVector2D>& Route = Routes.AddDefaulted_GetRef();
        for (const FVector& Point : Group.Route) { Route.Add(WorldToMinimap(FVector2D(Point), SizeCm, State.bMapTurned)); }
        Markers.Add({ WorldToMinimap(FVector2D(*Group.Destination), SizeCm, State.bMapTurned), FLinearColor(0.35f, 0.7f, 1.f), 11.f, true });
    }
    for (const FSkirmishGroupView& Group : State.Groups)
    {
        const FVector2D At = WorldToMinimap(FVector2D(Group.Centre), SizeCm, State.bMapTurned);
        if (Group.bActive) { Markers.Add({ At, FLinearColor::White, 13.f }); }
        Markers.Add({ At, FLinearColor(0.05f, 0.3f, 1.f), 9.f, false, Group.Number == 0 ? FString(TEXT("C")) : FString::FromInt(Group.Number) });
    }
}

void USkirmishMinimapWidget::ShowMapOnly(bool bTurned)
{
    Markers.Reset();
    Routes.Reset();
    UpdatePicture(AGeneratedMap::Find(GetWorld()), nullptr, bTurned);
}

void USkirmishMinimapWidget::UpdatePicture(const AGeneratedMap* Map, const FScoutedGround* Scouted, bool bTurned)
{
    if (!Map) { return; }
    const bool bNewMap = Map->GetPlan().Seed != MapSeed || Map->GetPlan().Attempt != MapAttempt || !MapTexture;
    const bool bShade = Scouted != nullptr;
    const double Now = GetWorld()->GetTimeSeconds();
    // A new match goes gray at once; newly seen ground can wait a moment, since the whole picture is made again.
    const bool bNewGray = bShade && (Scouted->GetMatch() != ShadedMatch
        || (Scouted->GetRevision() != ShadedRevision && Now - ShadedAt >= PictureSeconds));
    if (!bNewMap && bShade == bShaded && !bNewGray && bTurned == bPictureTurned) { return; }
    bPictureTurned = bTurned;
    if (bNewMap)
    {
        MapSeed = Map->GetPlan().Seed;
        MapAttempt = Map->GetPlan().Attempt;
        PlainPicture = MinimapPixels(Map->GetPlan(), PictureSide);
    }
    bShaded = bShade;
    if (bShade)
    {
        ShadedMatch = Scouted->GetMatch();
        ShadedRevision = Scouted->GetRevision();
        ShadedAt = Now;
    }
    Picture = bShade ? GrayUnseen(PlainPicture, PictureSide, *Scouted) : PlainPicture;
    if (bTurned) { Algo::Reverse(Picture); }
    SendPicture();
}

void USkirmishMinimapWidget::SendPicture()
{
    if (!MapTexture)
    {
        MapTexture = UTexture2D::CreateTransient(PictureSide, PictureSide, PF_B8G8R8A8);
        if (!MapTexture) { return; }
        FTexture2DMipMap& Mip = MapTexture->GetPlatformData()->Mips[0];
        FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Picture.GetData(), Picture.Num() * sizeof(FColor));
        Mip.BulkData.Unlock();
        MapTexture->UpdateResource();
        MapImage->SetBrushFromTexture(MapTexture);
        return;
    }
    if (!MapTexture->GetResource()) { return; }
    // The render thread reads these later, so it gets copies of its own and frees them.
    uint8* Data = static_cast<uint8*>(FMemory::Malloc(Picture.Num() * sizeof(FColor)));
    FMemory::Memcpy(Data, Picture.GetData(), Picture.Num() * sizeof(FColor));
    FUpdateTextureRegion2D* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, PictureSide, PictureSide);
    MapTexture->UpdateTextureRegions(0, 1, Region, PictureSide * sizeof(FColor), sizeof(FColor), Data,
        [](uint8* SentData, const FUpdateTextureRegion2D* SentRegion)
        {
            FMemory::Free(SentData);
            delete SentRegion;
        });
}

int32 USkirmishMinimapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
    FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
    Layer = Super::NativePaint(Args, Geometry, Culling, Elements, Layer, Style, bParentEnabled);
    if (!MapImage) { return Layer; }
    // The dots sit on the map image, whatever frame the designer puts round it.
    const FGeometry& Map = MapImage->GetPaintSpaceGeometry();
    const FVector2D MapSize = Map.GetLocalSize();
    const FVector2D Origin = Geometry.AbsoluteToLocal(Map.GetAbsolutePosition());
    const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush");
    for (const TArray<FVector2D>& Route : Routes)
    {
        TArray<FVector2f> Points;
        for (const FVector2D& Point : Route) { Points.Emplace(Origin + Point * MapSize); }
        FSlateDrawElement::MakeLines(Elements, ++Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, FLinearColor(0.35f, 0.7f, 1.f), true, 2.f);
    }
    for (const FSkirmishMinimapMarker& Marker : Markers)
    {
        const FVector2D Size(Marker.Size, Marker.Size);
        if (Marker.bHollow)
        {
            const FVector2f Low(Origin + Marker.At * MapSize - Size * 0.5), High(Origin + Marker.At * MapSize + Size * 0.5);
            FSlateDrawElement::MakeLines(Elements, ++Layer, Geometry.ToPaintGeometry(),
                TArray<FVector2f>{ Low, FVector2f(High.X, Low.Y), High, FVector2f(Low.X, High.Y), Low }, ESlateDrawEffect::None, Marker.Color, true, 3.f);
            continue;
        }
        const FVector2D At = Origin + Marker.At * MapSize - Size * 0.5;
        FSlateDrawElement::MakeBox(Elements, ++Layer, Geometry.ToPaintGeometry(FVector2f(Size), FSlateLayoutTransform(FVector2f(At))),
            Brush, ESlateDrawEffect::None, Marker.Color);
        if (Marker.Label.IsEmpty()) { continue; }
        // Dark under light, so that it reads on any ground.
        const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 9);
        const FVector2D Beside = At + FVector2D(Marker.Size + 1.0, -3.0);
        ++Layer;
        for (const float Shift : { 1.f, 0.f })
        {
            FSlateDrawElement::MakeText(Elements, Layer + (Shift > 0.f ? 0 : 1),
                Geometry.ToPaintGeometry(FVector2f(24.f, 14.f), FSlateLayoutTransform(FVector2f(Beside) + FVector2f(Shift, Shift))),
                Marker.Label, Font, ESlateDrawEffect::None, Shift > 0.f ? FLinearColor::Black : FLinearColor::White);
        }
        ++Layer;
    }
    return Layer;
}

void USkirmishHudWidget::Refresh(const FSkirmishHudState& State, APlayerController& Player)
{
    const int32 CardCount = State.Groups.Num() + State.Fallen.Num();
    while (Cards.Num() < CardCount && CardClass)
    {
        USkirmishCardWidget* Card = CreateWidget<USkirmishCardWidget>(this, CardClass);
        if (!Card) { break; }
        Cards.Add(Card);
        Roster->AddChildToVerticalBox(Card)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
    }
    // In number order, the fallen where they stood: a number never changes hands in a match.
    TArray<TTuple<int32, const FSkirmishGroupView*, const FSkirmishFallenView*>> Rows;
    for (const FSkirmishGroupView& Group : State.Groups) { Rows.Emplace(Group.Number, &Group, nullptr); }
    for (const FSkirmishFallenView& Group : State.Fallen) { Rows.Emplace(Group.Number, nullptr, &Group); }
    Rows.StableSort([](const auto& A, const auto& B) { return A.template Get<0>() < B.template Get<0>(); });
    for (int32 i = 0; i < Cards.Num(); ++i)
    {
        Cards[i]->SetVisibility(i < Rows.Num() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (i >= Rows.Num()) { continue; }
        if (Rows[i].Get<1>()) { Cards[i]->Show(*Rows[i].Get<1>(), State.Army); }
        else { Cards[i]->ShowFallen(*Rows[i].Get<2>(), State.Army); }
    }
    USkirmishOrderWidget* Orders[Order_Count] = { MoveOrder, AttackOrder, ScoutOrder, ChargeOrder, StopOrder, FollowOrder, HoldFireOrder };
    for (int32 Order = 0; Order < Order_Count; ++Order)
    {
        Orders[Order]->Show(static_cast<ESkirmishOrder>(Order), State.Orders[Order], State.OrderBarState, State.bGamepad);
        Orders[Order]->SetVisibility(ShownIf(State.bOrdersShown || Order == Order_HoldFire));
    }
    const bool bOwn = State.OrderBarState == ESkirmishOrderBarState::Controlled;
    OrderTitleText->SetText(FText::FromString(State.OrderBarTitle));
    OrderTitleText->SetColorAndOpacity(FSlateColor(bOwn ? SkirmishMenuStyle::Muted()
        : State.OrderBarState == ESkirmishOrderBarState::Selected ? SkirmishMenuStyle::Cream() : SkirmishMenuStyle::Gold()));
    OrderTitleBar->SetBrushColor(bOwn ? SkirmishMenuStyle::Bronze() : SkirmishMenuStyle::Gold());
    OrderTitleBar->SetVisibility(ShownIf(State.bOrdersShown));
    // With nobody to order, only a lit Hold fire is worth the room.
    OrderBar->SetVisibility(ShownIf(State.bOrdersShown || State.Orders[Order_HoldFire].bCurrent));
    Minimap->Refresh(State);
    while (AlertLines.Num() < State.Alerts.Num() && AlertClass)
    {
        USkirmishAlertLineWidget* Line = CreateWidget<USkirmishAlertLineWidget>(this, AlertClass);
        if (!Line) { break; }
        AlertLines.Add(Line);
        UVerticalBoxSlot* LineSlot = Alerts->AddChildToVerticalBox(Line);
        LineSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
        LineSlot->SetHorizontalAlignment(HAlign_Center);
    }
    for (int32 i = 0; i < AlertLines.Num(); ++i)
    {
        AlertLines[i]->SetVisibility(i < State.Alerts.Num() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        if (i < State.Alerts.Num()) { AlertLines[i]->Show(State.Alerts[i], i == 0); }
    }
    EnemyList->Refresh(State);
    Forecast->Show(State.Forecast);
    Taken.Reset();
    // Places first: a plate that had to give way would name the wrong one.
    int32 Used = 0;
    RefreshPlaces(State, Player, Used);
    RefreshOverheads(State, Player);
    RefreshArrows(State, Player, Used);
    HideRest(Markers, Used);
}

void USkirmishHudWidget::RefreshOverheads(const FSkirmishHudState& State, APlayerController& Player)
{
    int32 Used = 0;
    const FScreen Screen(Player);
    const FVector2D Up(0.0, -16.0);
    const FBox2D Below = Screen.BelowHints();
    // Fills a widget and stands it on the point. Nothing for a point off the screen: a group there gets an arrow.
    const auto Place = [this, &Screen, &Used, &Below, &Up](const FVector& Above, TFunctionRef<void(USkirmishOverheadWidget&)> Fill)
    {
        bool bBehind = false;
        FVector2D Off;
        const FVector2D On = Screen.Project(Above, bBehind);
        if (!Screen.IsValid() || EdgePoint(On, bBehind, Screen.Size, 0.f, Off)) { return; }
        USkirmishOverheadWidget* Widget = NextFrom(Overheads, Used, OverheadClass, *this, *OverheadLayer);
        if (!Widget) { return; }
        Fill(*Widget);
        PlaceMark(*Widget, Screen.Offset() + On - FVector2D(0.0, Widget->GetDesiredSize().Y * 0.5), Up, Taken, &Below);
    };
    for (const FSkirmishGroupView& Group : State.Groups)
    {
        Place(Group.OverHead(), [this, &Group, &State](USkirmishOverheadWidget& Widget)
        {
            Widget.TagText->SetText(NumberLabel(Group.Number));
            Widget.ShowAlerts(Group.bUnderFire, Group.bHoldFire, Group.bConcealed);
            Widget.Bars->Show(Group.HealthFraction);
            Widget.ShowSide(false, Group.Role);
            Widget.ShowBrief(Group.DistanceM > GroupBarRangeM);
        });
    }
    FVector Eye;
    FRotator Look;
    Player.GetPlayerViewPoint(Eye, Look);
    for (const FSkirmishEnemyView& Enemy : State.Enemies)
    {
        const FVector Above = Enemy.At + FVector(0.f, 0.f, OverEnemyCm);
        // Far bars would pile into one unreadable strip.
        if (FVector::Dist(Eye, Above) > EnemyBarRangeCm) { continue; }
        if (Enemy.bHidden)
        {
            Place(Above, [](USkirmishOverheadWidget& Widget)
            {
                Widget.TagText->SetText(FText::FromString(TEXT("Hidden")));
                Widget.ShowAlerts(false, false, false);
                Widget.ShowBrief(true);
            });
            continue;
        }
        Place(Above, [&Enemy](USkirmishOverheadWidget& Widget)
        {
            Widget.TagText->SetText(FText::FromString(Enemy.Name));
            Widget.ShowAlerts(false, false, false);
            Widget.Bars->Show(float(Enemy.HitPoints) / FMath::Max(Enemy.MaxHitPoints, 1), true);
            Widget.ShowSide(true, Enemy.Role);
            Widget.ShowBrief(false);
        });
    }
    HideRest(Overheads, Used);
}

void USkirmishHudWidget::RefreshPlaces(const FSkirmishHudState& State, APlayerController& Player, int32& Used)
{
    const FScreen Screen(Player);
    // Fills a plate and stands it on the point, if that is on the screen.
    const FBox2D Below = Screen.BelowHints();
    const auto Stand = [this, &Screen, &Used, &Below](const FVector& At, TFunctionRef<void(USkirmishMarkerWidget&)> Fill)
    {
        bool bBehind = false;
        FVector2D Off;
        const FVector2D On = Screen.Project(At, bBehind);
        if (!Screen.IsValid() || EdgePoint(On, bBehind, Screen.Size, 0.f, Off)) { return; }
        USkirmishMarkerWidget* Widget = NextFrom(Markers, Used, MarkerClass, *this, *OverheadLayer);
        if (!Widget) { return; }
        Fill(*Widget);
        PlaceMark(*Widget, Screen.Offset() + On - FVector2D(0.0, Widget->GetDesiredSize().Y * 0.5), FVector2D(0.0, -8.0), Taken, &Below);
    };
    for (const FSkirmishSightingView& Sighting : State.Sightings)
    {
        Stand(Sighting.At, [&Sighting](USkirmishMarkerWidget& Widget) { Widget.ShowSighting(Sighting); });
    }
    for (const FSkirmishGroupView& Group : State.Groups)
    {
        if (Group.Helping.IsSet())
        {
            // The same plate as an order to attack it.
            FSkirmishGroupView Attacks = Group;
            Attacks.Order = EGroupOrder::AttackTarget;
            Stand(*Group.Helping + FVector(0.f, 0.f, OverEnemyCm), [&Attacks](USkirmishMarkerWidget& Widget) { Widget.ShowGroup(Attacks, TOptional<float>()); });
        }
        if (!Group.Destination.IsSet()) { continue; }
        // Else just off the ground, where the route ends.
        const float Lift = Group.Order == EGroupOrder::AttackTarget ? OverEnemyCm : 20.f;
        Stand(*Group.Destination + FVector(0.f, 0.f, Lift), [&Group](USkirmishMarkerWidget& Widget) { Widget.ShowGroup(Group, TOptional<float>()); });
    }
}

void USkirmishHudWidget::RefreshArrows(const FSkirmishHudState& State, APlayerController& Player, int32& Used)
{
    const FScreen Screen(Player);
    // The minimap is in the way of these alone: a plate that stands for a place stays there, even under it.
    const FGeometry& Layer = OverheadLayer->GetCachedGeometry();
    const FGeometry& Map = Minimap->GetCachedGeometry();
    Taken.Emplace(Layer.AbsoluteToLocal(Map.GetAbsolutePosition()), Layer.AbsoluteToLocal(Map.GetAbsolutePositionAtCoordinates(FVector2f(1.f, 1.f))));
    const FBox2D Inner(FVector2D(ArrowInset.Left, ArrowInset.Top), Screen.Size - FVector2D(ArrowInset.Right, ArrowInset.Bottom));
    for (const FSkirmishGroupView& Group : State.Groups)
    {
        bool bBehind = false;
        FVector2D At;
        const FVector2D On = Screen.Project(Group.OverHead(), bBehind);
        if (Group.bActive || !Screen.IsValid() || Inner.Min.X >= Inner.Max.X || Inner.Min.Y >= Inner.Max.Y
            || !EdgePoint(On, bBehind, Screen.Size, 0.f, At)) { continue; }
        USkirmishMarkerWidget* Widget = NextFrom(Markers, Used, MarkerClass, *this, *OverheadLayer);
        if (!Widget) { break; }
        // Off the screen, so off the smaller rectangle inside it too. That has another middle to mirror through.
        const FVector2D InInner = bBehind ? Inner.GetSize() - (Screen.Size - On - Inner.Min) : On - Inner.Min;
        EdgePoint(InInner, bBehind, Inner.GetSize(), 0.f, At);
        At += Inner.Min;
        const FVector2D Way = At - Inner.GetCenter();
        Widget->ShowGroup(Group, static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X))));
        // Aside along the edge it is on.
        const bool bSide = FMath::Min(At.X - Inner.Min.X, Inner.Max.X - At.X) < FMath::Min(At.Y - Inner.Min.Y, Inner.Max.Y - At.Y);
        const FBox2D Room = Inner.ExpandBy(Widget->GetDesiredSize() * 0.5 + 1.0).ShiftBy(Screen.Offset());
        PlaceMark(*Widget, Screen.Offset() + At, bSide ? FVector2D(0.0, 8.0) : FVector2D(8.0, 0.0), Taken, &Room);
    }
}
