#include "SkirmishGenShared.h"

namespace
{
    using namespace SkirmishGen;

    void Bar(UWidgetBlueprint& Blueprint, UVerticalBox& Box, const TCHAR* Name, const TCHAR* SizeName, const FLinearColor& Color, float Height)
    {
        UProgressBar* Progress = Make<UProgressBar>(Blueprint, Name);
        Progress->SetPercent(1.f);
        Progress->SetFillColorAndOpacity(Color);
        Box.AddChildToVerticalBox(Sized(Blueprint, SizeName, 0.f, Height, Progress))->SetPadding(FMargin(0.f, 1.f));
    }

    // Words on a plate of their own colour. The code shows it only while it is true.
    UBorder* AlertChip(UWidgetBlueprint& Blueprint, const TCHAR* Name, const TCHAR* TextName, const TCHAR* Label, const FLinearColor& Color, const FLinearColor& Ink)
    {
        UBorder* Border = Panel(Blueprint, Name, Color, 0.f);
        Border->SetPadding(FMargin(8.f, 2.f));
        UTextBlock* Words = Text(Blueprint, TextName, Label, 14);
        Words->SetColorAndOpacity(FSlateColor(Ink));
        Words->SetShadowColorAndOpacity(FLinearColor::Transparent);
        Border->AddChild(Words);
        return Border;
    }

    UBorder* UnderFireChip(UWidgetBlueprint& B) { return AlertChip(B, TEXT("UnderFireChip"), TEXT("UnderFireText"), TEXT("Under fire"), Menu::Danger(), Menu::Cream()); }

    UBorder* HoldFireChip(UWidgetBlueprint& B) { return AlertChip(B, TEXT("HoldFireChip"), TEXT("HoldFireText"), TEXT("Hold fire"), Menu::Gold(), Menu::Well()); }

    UBorder* ConcealedChip(UWidgetBlueprint& B) { return AlertChip(B, TEXT("ConcealedChip"), TEXT("ConcealedText"), TEXT("Concealed"), Menu::Bronze(), Menu::Cream()); }
}

bool SkirmishGen::HudAssets(FString& Report)
{
    SerifFont(Report);
    UWidgetBlueprint* Bars = FindOrCreate(TEXT("WBP_UnitBars"), USkirmishBarsWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Back = Panel(B, TEXT("Back"), Dark, 2.f);
        B.WidgetTree->RootWidget = Back;
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        Back->AddChild(Box);
        Bar(B, *Box, TEXT("HealthBar"), TEXT("HealthSize"), FLinearColor(0.12f, 0.62f, 0.04f), 10.f);
    }, Report);
    if (!Bars) { return false; }
    UClass* BarsClass = Bars->GeneratedClass;

    // The roster creates one per Group.
    UWidgetBlueprint* Card = FindOrCreate(TEXT("WBP_UnitCard"), USkirmishCardWidget::StaticClass(), [BarsClass](UWidgetBlueprint& B)
    {
        UBorder* Edge = FramedPanel(B);
        // The alerts hang on its right side, outside the frame, so that they stand out and nothing else moves.
        UHorizontalBox* Outer = Make<UHorizontalBox>(B, TEXT("Outer"));
        B.WidgetTree->RootWidget = Outer;
        Outer->AddChildToHorizontalBox(Sized(B, TEXT("CardSize"), 300.f, 76.f, Edge));
        UVerticalBox* Alerts = Make<UVerticalBox>(B, TEXT("Alerts"));
        UHorizontalBoxSlot* AlertSlot = Outer->AddChildToHorizontalBox(Alerts);
        AlertSlot->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
        AlertSlot->SetVerticalAlignment(VAlign_Center);
        Alerts->AddChildToVerticalBox(UnderFireChip(B))->SetPadding(FMargin(0.f, 2.f));
        Alerts->AddChildToVerticalBox(HoldFireChip(B))->SetPadding(FMargin(0.f, 2.f));
        Alerts->AddChildToVerticalBox(ConcealedChip(B))->SetPadding(FMargin(0.f, 2.f));
        UBorder* Frame = Panel(B, TEXT("Frame"), Dark, 4.f);
        Edge->AddChild(Frame);
        UHorizontalBox* Row = Make<UHorizontalBox>(B, TEXT("Row"));
        Frame->AddChild(Row);
        UImage* Portrait = Make<UImage>(B, TEXT("Portrait"));
        Row->AddChildToHorizontalBox(Sized(B, TEXT("PortraitSize"), 60.f, 60.f, Portrait))->SetVerticalAlignment(VAlign_Center);
        UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
        UHorizontalBoxSlot* ColumnSlot = Row->AddChildToHorizontalBox(Column);
        ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ColumnSlot->SetPadding(FMargin(8.f, 0.f, 2.f, 0.f));
        ColumnSlot->SetVerticalAlignment(VAlign_Center);
        UHorizontalBox* Title = Make<UHorizontalBox>(B, TEXT("Title"));
        Column->AddChildToVerticalBox(Title);
        Title->AddChildToHorizontalBox(Text(B, TEXT("NumberText"), TEXT("1"), 16))->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
        const auto Icon = [&B, Title](const TCHAR* Name, const TCHAR* SizeName)
        {
            UHorizontalBoxSlot* IconSlot = Title->AddChildToHorizontalBox(Sized(B, SizeName, 22.f, 22.f, Make<UImage>(B, Name)));
            IconSlot->SetVerticalAlignment(VAlign_Center);
            IconSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
        };
        Icon(TEXT("RoleIcon"), TEXT("RoleIconSize"));
        UHorizontalBoxSlot* NameSlot = Title->AddChildToHorizontalBox(Text(B, TEXT("NameText"), TEXT("Warriors"), 15));
        NameSlot->SetVerticalAlignment(VAlign_Center);
        NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Icon(TEXT("OrderIcon"), TEXT("OrderIconSize"));
        Column->AddChildToVerticalBox(Make<USkirmishBarsWidget>(B, TEXT("Bars"), BarsClass));
        UHorizontalBox* Foot = Make<UHorizontalBox>(B, TEXT("Foot"));
        Column->AddChildToVerticalBox(Foot);
        UTextBlock* State = Text(B, TEXT("StateText"), TEXT("Fighting Brute \u00B7 Flanked"), 11);
        // A long line ends in dots rather than widening the card.
        State->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        State->SetClipping(EWidgetClipping::ClipToBounds);
        UHorizontalBoxSlot* StateSlot = Foot->AddChildToHorizontalBox(State);
        StateSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Foot->AddChildToHorizontalBox(Text(B, TEXT("DistanceText"), TEXT("34 m"), 11))->SetPadding(FMargin(4.f, 0.f, 0.f, 0.f));
    }, Report);

    UWidgetBlueprint* Order = FindOrCreate(TEXT("WBP_OrderButton"), USkirmishOrderWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Edge = FramedPanel(B);
        B.WidgetTree->RootWidget = Sized(B, TEXT("ButtonSize"), 120.f, 158.f, Edge);
        UBorder* Frame = Panel(B, TEXT("Frame"), Dark, 4.f);
        Edge->AddChild(Frame);
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        Frame->AddChild(Box);
        UImage* Icon = Make<UImage>(B, TEXT("Icon"));
        Box->AddChildToVerticalBox(Sized(B, TEXT("IconSize"), 80.f, 80.f, Icon))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Text(B, TEXT("KeyText"), TEXT("T"), 16))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Text(B, TEXT("NameText"), TEXT("Move"), 14))->SetHorizontalAlignment(HAlign_Center);
    }, Report);

    UWidgetBlueprint* Overhead = FindOrCreate(TEXT("WBP_Overhead"), USkirmishOverheadWidget::StaticClass(), [BarsClass](UWidgetBlueprint& B)
    {
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        B.WidgetTree->RootWidget = Box;
        UBorder* Plate = Panel(B, TEXT("Plate"), Menu::Enamel(), 3.f);
        Plate->AddChild(Sized(B, TEXT("RoleIconSize"), 24.f, 24.f, Make<UImage>(B, TEXT("RoleIcon"))));
        Box->AddChildToVerticalBox(Plate)->SetHorizontalAlignment(HAlign_Center);
        // Straight on the scenery, so outlined.
        UTextBlock* Tag = Text(B, TEXT("TagText"), TEXT("2 ATTACK"), 14);
        FSlateFontInfo Font = Tag->GetFont();
        Font.OutlineSettings = FFontOutlineSettings(2, FLinearColor(0.f, 0.f, 0.f, 0.85f));
        Tag->SetFont(Font);
        Box->AddChildToVerticalBox(Tag)->SetHorizontalAlignment(HAlign_Center);
        UHorizontalBox* Alerts = Make<UHorizontalBox>(B, TEXT("Alerts"));
        Alerts->AddChildToHorizontalBox(UnderFireChip(B))->SetPadding(FMargin(2.f, 0.f));
        Alerts->AddChildToHorizontalBox(HoldFireChip(B))->SetPadding(FMargin(2.f, 0.f));
        Alerts->AddChildToHorizontalBox(ConcealedChip(B))->SetPadding(FMargin(2.f, 0.f));
        Box->AddChildToVerticalBox(Alerts)->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Sized(B, TEXT("BarsSize"), 110.f, 0.f, Make<USkirmishBarsWidget>(B, TEXT("Bars"), BarsClass)));
    }, Report);

    UWidgetBlueprint* Marker = FindOrCreate(TEXT("WBP_Marker"), USkirmishMarkerWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Edge = Panel(B, TEXT("Edge"), Menu::Bronze(), 2.f);
        B.WidgetTree->RootWidget = Edge;
        UBorder* Frame = Panel(B, TEXT("Frame"), Dark, 0.f);
        Frame->SetPadding(FMargin(6.f, 2.f));
        Edge->AddChild(Frame);
        UHorizontalBox* Row = Make<UHorizontalBox>(B, TEXT("Row"));
        Frame->AddChild(Row);
        const auto Add = [Row](UWidget* Widget, float Left)
        {
            UHorizontalBoxSlot* RowSlot = Row->AddChildToHorizontalBox(Widget);
            RowSlot->SetVerticalAlignment(VAlign_Center);
            RowSlot->SetPadding(FMargin(Left, 0.f, 0.f, 0.f));
        };
        UImage* Arrow = Make<UImage>(B, TEXT("Arrow"));
        if (UTexture2D* Texture = Art(TEXT("Icons"), TEXT("T_Icon_EdgeArrow"))) { Arrow->SetBrushFromTexture(Texture); }
        Arrow->SetDesiredSizeOverride(FVector2D(30.0, 30.0));
        Add(Arrow, 0.f);
        Add(Text(B, TEXT("LabelText"), TEXT("1"), 18), 4.f);
        UImage* Icon = Make<UImage>(B, TEXT("Icon"));
        Icon->SetDesiredSizeOverride(FVector2D(30.0, 30.0));
        Add(Icon, 5.f);
    }, Report);

    UWidgetBlueprint* Minimap = FindOrCreate(TEXT("WBP_Minimap"), USkirmishMinimapWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UOverlay* Stack = Make<UOverlay>(B, TEXT("Stack"));
        B.WidgetTree->RootWidget = Sized(B, TEXT("MapSize"), 300.f, 300.f, Stack);
        UImage* Image = Make<UImage>(B, TEXT("MapImage"));
        UOverlaySlot* MapSlot = Stack->AddChildToOverlay(Image);
        MapSlot->SetPadding(FMargin(6.f));   // inside the frame's bronze edge
        MapSlot->SetHorizontalAlignment(HAlign_Fill);
        MapSlot->SetVerticalAlignment(VAlign_Fill);
        if (UTexture2D* Texture = Art(TEXT("Frames"), TEXT("T_Frame_Minimap")))
        {
            UImage* Over = Make<UImage>(B, TEXT("FrameImage"));
            Over->SetBrushFromTexture(Texture);
            UOverlaySlot* OverSlot = Stack->AddChildToOverlay(Over);
            OverSlot->SetHorizontalAlignment(HAlign_Fill);
            OverSlot->SetVerticalAlignment(VAlign_Fill);
        }
    }, Report);
    UWidgetBlueprint* AlertLine = FindOrCreate(TEXT("WBP_AlertLine"), USkirmishAlertLineWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Frame = Panel(B, TEXT("Frame"), Menu::Danger(), 0.f);
        Frame->SetPadding(FMargin(14.f, 4.f));
        B.WidgetTree->RootWidget = Frame;
        Frame->AddChild(Text(B, TEXT("LineText"), TEXT("2 Berserkers: under attack    Z: look"), 14));
    }, Report);

    UWidgetBlueprint* EnemyRow = FindOrCreate(TEXT("WBP_EnemyRow"), USkirmishEnemyRowWidget::StaticClass(), [BarsClass](UWidgetBlueprint& B)
    {
        UBorder* Frame = Panel(B, TEXT("Frame"), Dark, 4.f);
        B.WidgetTree->RootWidget = Sized(B, TEXT("RowSize"), 240.f, 0.f, Frame);
        UHorizontalBox* Row = Make<UHorizontalBox>(B, TEXT("Row"));
        Frame->AddChild(Row);
        UBorder* Plate = Panel(B, TEXT("Plate"), Menu::Danger(), 3.f);
        Plate->AddChild(Sized(B, TEXT("RoleIconSize"), 22.f, 22.f, Make<UImage>(B, TEXT("RoleIcon"))));
        Row->AddChildToHorizontalBox(Plate)->SetVerticalAlignment(VAlign_Center);
        UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
        UHorizontalBoxSlot* ColumnSlot = Row->AddChildToHorizontalBox(Column);
        ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ColumnSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
        Column->AddChildToVerticalBox(Text(B, TEXT("NameText"), TEXT("Brute"), 14));
        Column->AddChildToVerticalBox(Make<USkirmishBarsWidget>(B, TEXT("Bars"), BarsClass));
    }, Report);
    if (!AlertLine || !EnemyRow) { return false; }

    UClass* RowClass = EnemyRow->GeneratedClass;
    UWidgetBlueprint* EnemyList = FindOrCreate(TEXT("WBP_EnemyList"), USkirmishEnemyListWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        B.WidgetTree->RootWidget = Box;
        Stack(*Box, Text(B, TEXT("HeadingText"), TEXT("Enemy seen"), 16), 4.f, HAlign_Right);
        Box->AddChildToVerticalBox(Make<UVerticalBox>(B, TEXT("Rows")));
    }, Report);

    UWidgetBlueprint* Forecast = FindOrCreate(TEXT("WBP_Forecast"), USkirmishForecastWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Edge = FramedPanel(B);
        B.WidgetTree->RootWidget = Sized(B, TEXT("Width"), 300.f, 0.f, Edge);
        UBorder* Frame = Panel(B, TEXT("Frame"), Dark, 8.f);
        Edge->AddChild(Frame);
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        Frame->AddChild(Box);
        UTextBlock* Title = Text(B, TEXT("TitleText"), TEXT("2 Berserkers \u2192 Brute"), 13);
        Title->SetAutoWrapText(true);
        Stack(*Box, Title, 2.f, HAlign_Center);
        Stack(*Box, Text(B, TEXT("VerdictText"), TEXT("You barely win"), 22), 2.f, HAlign_Center);
        Stack(*Box, Text(B, TEXT("ReasonsText"), TEXT("Attacking from behind"), 13), 2.f, HAlign_Center);
        Stack(*Box, Text(B, TEXT("NoteText"), TEXT("One on one"), 11), 0.f, HAlign_Center);
    }, Report);
    if (!Card || !Order || !Overhead || !Marker || !Minimap || !EnemyList || !Forecast) { return false; }

    UClass* CardClass = Card->GeneratedClass;
    UClass* OrderClass = Order->GeneratedClass;
    UClass* MinimapClass = Minimap->GeneratedClass;
    const bool bNewHud = Load(TEXT("WBP_Hud")) == nullptr;
    UClass* AlertClass = AlertLine->GeneratedClass;
    UClass* ListClass = EnemyList->GeneratedClass;
    UClass* ForecastClass = Forecast->GeneratedClass;
    UWidgetBlueprint* Hud = FindOrCreate(TEXT("WBP_Hud"), USkirmishHudWidget::StaticClass(), [OrderClass, MinimapClass, ListClass, ForecastClass, RowClass](UWidgetBlueprint& B)
    {
        UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
        B.WidgetTree->RootWidget = Root;
        // Fills the screen, under everything else.
        UCanvasPanelSlot* Layer = Root->AddChildToCanvas(Make<UCanvasPanel>(B, TEXT("OverheadLayer")));
        Layer->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
        Layer->SetOffsets(FMargin(0.f));

        const auto Pin = [Root](UWidget* Widget, FVector2D Anchor, FVector2D Position)
        {
            UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Widget);
            CanvasSlot->SetAnchors(FAnchors(Anchor.X, Anchor.Y));
            CanvasSlot->SetAlignment(Anchor);
            CanvasSlot->SetPosition(Position);
            CanvasSlot->SetAutoSize(true);
        };
        Pin(Make<UVerticalBox>(B, TEXT("Roster")), FVector2D(0, 0), FVector2D(24, 24));
        // The order bar: who the order is for, over the buttons in the order of the keys table.
        UVerticalBox* Bar = Make<UVerticalBox>(B, TEXT("OrderBar"));
        UBorder* TitleBar = Panel(B, TEXT("OrderTitleBar"), Menu::Bronze(), 2.f);
        UBorder* TitleBack = Panel(B, TEXT("OrderTitleBack"), Menu::Iron(), 0.f);
        TitleBack->SetPadding(FMargin(10.f, 4.f));
        TitleBar->AddChild(TitleBack);
        UTextBlock* Title = Text(B, TEXT("OrderTitleText"), TEXT("ORDERS FOR: ALL GROUPS"), 14);
        // A long line ends in dots rather than widening the bar.
        Title->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
        Title->SetClipping(EWidgetClipping::ClipToBounds);
        TitleBack->AddChild(Title);
        Stack(*Bar, TitleBar, 6.f);
        UHorizontalBox* Orders = Make<UHorizontalBox>(B, TEXT("OrderButtons"));
        for (const TCHAR* Name : { TEXT("MoveOrder"), TEXT("AttackOrder"), TEXT("ScoutOrder"), TEXT("ChargeOrder"),
            TEXT("StopOrder"), TEXT("FollowOrder"), TEXT("HoldFireOrder") })
        {
            Orders->AddChildToHorizontalBox(Make<USkirmishOrderWidget>(B, Name, OrderClass))->SetPadding(FMargin(5.f, 0.f));
        }
        Stack(*Bar, Orders, 0.f, HAlign_Right);
        // Bottom right, clear of the Commander in the middle and whole on a narrow screen; above the "K keys" label.
        Pin(Bar, FVector2D(1, 1), FVector2D(-24, -40));
        Pin(Make<USkirmishMinimapWidget>(B, TEXT("Minimap"), MinimapClass), FVector2D(0, 1), FVector2D(24, -24));
        // Under the key guide, the list under the map seed, the forecast clear of the sandbox log.
        Pin(Make<UVerticalBox>(B, TEXT("Alerts")), FVector2D(0.5, 0), FVector2D(0, 156));
        USkirmishEnemyListWidget* List = Make<USkirmishEnemyListWidget>(B, TEXT("EnemyList"), ListClass);
        List->RowClass = RowClass;
        Pin(List, FVector2D(1, 0), FVector2D(-24, 64));
        Pin(Make<USkirmishForecastWidget>(B, TEXT("Forecast"), ForecastClass), FVector2D(1, 0), FVector2D(-24, 510));
    }, Report);
    if (Hud && bNewHud)
    {
        USkirmishHudWidget* Defaults = CastChecked<USkirmishHudWidget>(Hud->GeneratedClass->GetDefaultObject());
        Defaults->CardClass = CardClass;
        Defaults->OverheadClass = Overhead->GeneratedClass;
        Defaults->MarkerClass = Marker->GeneratedClass;
        Defaults->AlertClass = AlertClass;
        Report += Save(*Hud) ? TEXT("set WBP_Hud classes\n") : TEXT("FAILED to save WBP_Hud classes\n");
    }
    // The sandbox combat log, right of the screen above the minimap.
    FindOrCreate(TEXT("WBP_CombatLog"), USandboxLogWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
        B.WidgetTree->RootWidget = Root;
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        Stack(*Box, Text(B, TEXT("TimeText"), TEXT("Fight  0s"), 14), 4.f, HAlign_Left);
        Stack(*Box, Text(B, TEXT("LinesText"), TEXT("12s  Berserkers \u2192 Orc Warriors  18  shot, side"), 11), 0.f, HAlign_Left);
        UBorder* Back = Panel(B, TEXT("Back"), FLinearColor(0.f, 0.f, 0.f, 0.55f), 8.f);
        Back->AddChild(Box);
        UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(Sized(B, TEXT("Width"), 400.f, 0.f, Back));
        CanvasSlot->SetAnchors(FAnchors(1.f, 0.f));
        CanvasSlot->SetAlignment(FVector2D(1.f, 0.f));
        CanvasSlot->SetPosition(FVector2D(-24.f, 100.f));
        CanvasSlot->SetAutoSize(true);
    }, Report);
    return true;
}
