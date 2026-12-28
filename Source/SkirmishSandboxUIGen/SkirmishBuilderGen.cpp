#include "SkirmishGenShared.h"

namespace SkirmishGen
{
    bool BuilderAssets(UClass* ButtonClass, FString& Report)
    {
        UWidgetBlueprint* Row = FindOrCreate(TEXT("WBP_BuilderRow"), USkirmishBuilderRowWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            // A raised strip: portrait, name and stats, then - count +.
            UBorder* Back = Panel(B, TEXT("Back"), Menu::Well(), Menu::Px(4.f));
            B.WidgetTree->RootWidget = Back;
            UHorizontalBox* Line = Make<UHorizontalBox>(B, TEXT("Line"));
            Back->AddChild(Line);
            const auto Add = [Line](UWidget* Widget, float Left, bool bFill = false)
            {
                UHorizontalBoxSlot* LineSlot = Line->AddChildToHorizontalBox(Widget);
                LineSlot->SetPadding(FMargin(Left, 0.f, 0.f, 0.f));
                LineSlot->SetVerticalAlignment(VAlign_Center);
                if (bFill) { LineSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill)); }
            };
            UBorder* Matte = Panel(B, TEXT("PortraitEdge"), Menu::Bronze(), Menu::Px(2.f));
            Matte->AddChild(Make<UImage>(B, TEXT("Portrait")));
            Add(Sized(B, TEXT("PortraitSize"), Menu::Px(64.f), Menu::Px(64.f), Matte), 0.f);
            UVerticalBox* About = Make<UVerticalBox>(B, TEXT("About"));
            UHorizontalBox* Title = Make<UHorizontalBox>(B, TEXT("Title"));
            Title->AddChildToHorizontalBox(MenuText(B, TEXT("NameText"), TEXT("Small group (1)"), 22.f, Menu::Cream()));
            UHorizontalBoxSlot* ReasonSlot = Title->AddChildToHorizontalBox(MenuText(B, TEXT("ReasonText"), TEXT(""), 18.f, Menu::Muted(), true));
            ReasonSlot->SetPadding(FMargin(Menu::Px(16.f), 0.f, 0.f, 0.f));
            ReasonSlot->SetVerticalAlignment(VAlign_Center);
            Stack(*About, Title, 0.f);
            Stack(*About, MenuText(B, TEXT("DetailText"), TEXT("Stats"), 18.f, Menu::Muted(), true), 0.f);
            Add(About, Menu::Px(16.f), true);
            Add(Sized(B, TEXT("RemoveSize"), Menu::Px(72.f), 0.f, Make<USkirmishButtonWidget>(B, TEXT("RemoveButton"), ButtonClass)), Menu::Px(8.f));
            UTextBlock* Count = MenuText(B, TEXT("CountText"), TEXT("0"), 26.f, Menu::Cream());
            Count->SetJustification(ETextJustify::Center);
            Add(Sized(B, TEXT("CountSize"), Menu::Px(40.f), 0.f, Count), Menu::Px(4.f));
            Add(Sized(B, TEXT("AddSize"), Menu::Px(72.f), 0.f, Make<USkirmishButtonWidget>(B, TEXT("AddButton"), ButtonClass)), Menu::Px(4.f));
        }, Report);
        if (!Row) { return false; }
        return FindOrCreate(TEXT("WBP_Builder"), USkirmishBuilderWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            UBorder* Edge = MenuPanel(B);
            UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Sized(B, TEXT("PanelSize"), Menu::Px(1000.f), 0.f, Edge));
            PanelSlot->SetAnchors(FAnchors(0.5f, 0.5f));
            PanelSlot->SetAlignment(FVector2D(0.5, 0.5));
            PanelSlot->SetAutoSize(true);
            UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
            // Two texts at the ends of one line.
            const auto Ends = [&B, Column](const TCHAR* Name, UWidget* Left, UWidget* Right, float Below)
            {
                UHorizontalBox* Line = Make<UHorizontalBox>(B, Name);
                UHorizontalBoxSlot* LeftSlot = Line->AddChildToHorizontalBox(Left);
                LeftSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                LeftSlot->SetVerticalAlignment(VAlign_Bottom);
                Line->AddChildToHorizontalBox(Right)->SetVerticalAlignment(VAlign_Bottom);
                Stack(*Column, Line, Below);
            };
            Ends(TEXT("Head"), MenuText(B, TEXT("HeadingText"), TEXT("Build your team"), 36.f, Menu::Cream()),
                MenuText(B, TEXT("ArmyText"), TEXT("Dwarves"), 22.f, Menu::Gold()), Menu::Px(4.f));
            Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(4.f));
            Ends(TEXT("Budget"), MenuText(B, TEXT("PointsText"), TEXT("Points 0 / 1200"), 22.f, Menu::Cream()),
                MenuText(B, TEXT("SlotsText"), TEXT("Groups 0 / 8"), 18.f, Menu::Muted(), true), Menu::Px(4.f));
            UProgressBar* Points = Make<UProgressBar>(B, TEXT("PointsBar"));
            FProgressBarStyle BarStyle = Points->GetWidgetStyle();
            BarStyle.BackgroundImage.TintColor = FSlateColor(Menu::Well());
            Points->SetWidgetStyle(BarStyle);
            Points->SetFillColorAndOpacity(Menu::Gold());
            Stack(*Column, Sized(B, TEXT("PointsBarSize"), 0.f, Menu::Px(8.f), Points), Menu::Px(8.f));
            Stack(*Column, MenuText(B, TEXT("CommanderText"), TEXT("Commander"), 18.f, Menu::Gold(), true), Menu::Px(6.f));
            // The rows are made at run time, one per Unit type of the chosen army.
            Stack(*Column, Sized(B, TEXT("UnitListSize"), 0.f, Menu::Px(430.f), Make<UScrollBox>(B, TEXT("UnitList"))), Menu::Px(6.f));
            UTextBlock* Hint = MenuText(B, TEXT("HintText"), TEXT("Hint"), 18.f, Menu::Muted(), true);
            Hint->SetJustification(ETextJustify::Center);
            Stack(*Column, Hint, Menu::Px(8.f));
            UHorizontalBox* Actions = Make<UHorizontalBox>(B, TEXT("Actions"));
            Actions->AddChildToHorizontalBox(Sized(B, TEXT("BackSize"), Menu::Px(220.f), 0.f,
                Make<USkirmishButtonWidget>(B, TEXT("BackButton"), ButtonClass)));
            Actions->AddChildToHorizontalBox(Make<USpacer>(B, TEXT("Between")))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            Actions->AddChildToHorizontalBox(Sized(B, TEXT("StartSize"), Menu::Px(260.f), 0.f,
                Make<USkirmishButtonWidget>(B, TEXT("StartButton"), ButtonClass)));
            Stack(*Column, Actions, 0.f);
        }, Report) != nullptr;
    }
}
