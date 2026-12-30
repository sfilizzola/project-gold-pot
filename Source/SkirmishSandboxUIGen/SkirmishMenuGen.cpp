#include "SkirmishGenShared.h"

namespace SkirmishGen
{
namespace
{
    bool NewGameAsset(UClass* ButtonClass, FString& Report)
    {
        const FString MapPath = TEXT("/Game/UI/WBP_Minimap.WBP_Minimap_C");
        UClass* MapClass = LoadClass<USkirmishMinimapWidget>(nullptr, *MapPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!MapClass) { Report += TEXT("FAILED: WBP_Minimap is missing\n"); return false; }
        return FindOrCreate(TEXT("WBP_NewGame"), USkirmishNewGameWidget::StaticClass(), [ButtonClass, MapClass](UWidgetBlueprint& B)
        {
            UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            UBorder* Edge = MenuPanel(B);
            UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Sized(B, TEXT("PanelSize"), Menu::Px(780.f), 0.f, Edge));
            PanelSlot->SetAnchors(FAnchors(0.08f, 0.5f));
            PanelSlot->SetAlignment(FVector2D(0.0, 0.5));
            PanelSlot->SetAutoSize(true);
            UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
            const auto Fill = [](UHorizontalBox& Row, UWidget* Child, float Gap)
            {
                UHorizontalBoxSlot* RowSlot = Row.AddChildToHorizontalBox(Child);
                RowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                RowSlot->SetVerticalAlignment(VAlign_Center);
                RowSlot->SetPadding(FMargin(Gap, 0.f));
            };
            Stack(*Column, MenuText(B, TEXT("HeadingText"), TEXT("New game"), 36.f, Menu::Cream()), Menu::Px(4.f));
            Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(8.f));
            Stack(*Column, MenuText(B, TEXT("ArmyText"), TEXT("Army"), 22.f, Menu::Cream()), Menu::Px(4.f));
            UHorizontalBox* Armies = Make<UHorizontalBox>(B, TEXT("Armies"));
            for (const TCHAR* Name : { TEXT("DwarfButton"), TEXT("OrcButton"), TEXT("ElfButton") })
            {
                Fill(*Armies, Make<USkirmishButtonWidget>(B, Name, ButtonClass), Menu::Px(2.f));
            }
            Stack(*Column, Armies, Menu::Px(16.f));
            // The map on the left; its seed and the button for another on the right.
            UHorizontalBox* MapRow = Make<UHorizontalBox>(B, TEXT("MapRow"));
            USizeBox* MapSize = Sized(B, TEXT("MapSize"), Menu::Px(264.f), Menu::Px(264.f),
                Make<USkirmishMinimapWidget>(B, TEXT("Minimap"), MapClass));
            MapRow->AddChildToHorizontalBox(MapSize)->SetPadding(FMargin(0.f, 0.f, Menu::Px(24.f), 0.f));
            UVerticalBox* Side = Make<UVerticalBox>(B, TEXT("Side"));
            Stack(*Side, MenuText(B, TEXT("SeedText"), TEXT("Map seed 0"), 22.f, Menu::Cream()), Menu::Px(8.f));
            Stack(*Side, Sized(B, TEXT("RegenerateSize"), Menu::Px(92.f), 0.f,
                Make<USkirmishButtonWidget>(B, TEXT("RegenerateButton"), ButtonClass)), Menu::Px(8.f), HAlign_Left);
            UTextBlock* Reason = MenuText(B, TEXT("ReasonText"), TEXT("Reason"), 18.f, Menu::Muted(), true);
            Reason->SetAutoWrapText(true);
            Stack(*Side, Reason, 0.f);
            Fill(*MapRow, Side, 0.f);
            Stack(*Column, MapRow, Menu::Px(16.f));
            UHorizontalBox* Actions = Make<UHorizontalBox>(B, TEXT("Actions"));
            for (const TCHAR* Name : { TEXT("BackButton"), TEXT("ContinueButton") })
            {
                Fill(*Actions, Make<USkirmishButtonWidget>(B, Name, ButtonClass), Menu::Px(5.f));
            }
            Stack(*Column, Actions, 0.f);
        }, Report) != nullptr;
    }

    bool MatchMenuAsset(UClass* ButtonClass, UClass* PopupClass, FString& Report)
    {
        return FindOrCreate(TEXT("WBP_MatchMenu"), USkirmishMatchMenuWidget::StaticClass(), [ButtonClass, PopupClass](UWidgetBlueprint& B)
        {
            UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            const auto Cover = [Root](UWidget* Widget)
            {
                UCanvasPanelSlot* Full = Root->AddChildToCanvas(Widget);
                Full->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
                Full->SetOffsets(FMargin(0.f));
            };
            // Lighter than a popup's: the match goes on behind it.
            Cover(Block(B, TEXT("Dim"), FLinearColor(0.f, 0.f, 0.f, 0.35f), 8.f, 8.f));
            const auto Centre = [&B, Root](const TCHAR* Name, float Width, UBorder* Edge)
            {
                UCanvasPanelSlot* Middle = Root->AddChildToCanvas(Sized(B, Name, Menu::Px(Width), 0.f, Edge));
                Middle->SetAnchors(FAnchors(0.5f, 0.5f));
                Middle->SetAlignment(FVector2D(0.5, 0.5));
                Middle->SetAutoSize(true);
            };
            UBorder* Edge = MenuPanel(B);
            Centre(TEXT("MenuPanel"), 400.f, Edge);
            UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
            Stack(*Column, MenuText(B, TEXT("HeadingText"), TEXT("Menu"), 36.f, Menu::Cream()), Menu::Px(4.f), HAlign_Center);
            Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(8.f));
            Stack(*Column, MenuText(B, TEXT("NoteText"), TEXT("Note"), 20.f, Menu::Muted(), true), Menu::Px(12.f), HAlign_Center);
            for (const TCHAR* Name : { TEXT("ResumeButton"), TEXT("ControlsButton"), TEXT("GiveUpButton"), TEXT("BuilderButton"), TEXT("ExitButton") })
            {
                Stack(*Column, Make<USkirmishButtonWidget>(B, Name, ButtonClass), Menu::Px(4.f));
            }

            UBorder* SheetEdge = MenuPanel(B, TEXT("Sheet"));
            Centre(TEXT("ControlsPanel"), 960.f, SheetEdge);
            UVerticalBox* Sheet = Make<UVerticalBox>(B, TEXT("SheetColumn"));
            CastChecked<UBorder>(SheetEdge->GetChildAt(0))->AddChild(Sheet);
            Stack(*Sheet, MenuText(B, TEXT("ControlsHeadingText"), TEXT("Controls"), 36.f, Menu::Cream()), Menu::Px(4.f));
            Stack(*Sheet, Rule(B, TEXT("SheetDivider")), Menu::Px(12.f));
            UHorizontalBox* Lists = Make<UHorizontalBox>(B, TEXT("Lists"));
            const auto List = [&B, Lists](const TCHAR* Keys, const TCHAR* KeysSize, const TCHAR* Actions)
            {
                // The same face and size for both, or the lines would drift apart.
                Lists->AddChildToHorizontalBox(Sized(B, KeysSize, Menu::Px(128.f), 0.f, MenuText(B, Keys, TEXT("Key"), 20.f, Menu::Gold(), true)));
                UHorizontalBoxSlot* ActionSlot = Lists->AddChildToHorizontalBox(MenuText(B, Actions, TEXT("Action"), 20.f, Menu::Cream(), true));
                ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            };
            List(TEXT("LeftKeysText"), TEXT("LeftKeysSize"), TEXT("LeftActionsText"));
            List(TEXT("RightKeysText"), TEXT("RightKeysSize"), TEXT("RightActionsText"));
            Stack(*Sheet, Lists, Menu::Px(12.f));
            Stack(*Sheet, MenuText(B, TEXT("ControlsNoteText"), TEXT("Note"), 18.f, Menu::Muted(), true), Menu::Px(12.f));
            Stack(*Sheet, Sized(B, TEXT("ControlsBackSize"), Menu::Px(220.f), 0.f,
                Make<USkirmishButtonWidget>(B, TEXT("ControlsBackButton"), ButtonClass)), 0.f, HAlign_Left);

            Cover(Make<USkirmishPopupWidget>(B, TEXT("Popup"), PopupClass));
        }, Report) != nullptr;
    }

    bool ResultAsset(UClass* ButtonClass, FString& Report)
    {
        return FindOrCreate(TEXT("WBP_Result"), USkirmishResultWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            UCanvasPanelSlot* Full = Root->AddChildToCanvas(Block(B, TEXT("Dim"), FLinearColor(0.f, 0.f, 0.f, 0.55f), 8.f, 8.f));
            Full->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            Full->SetOffsets(FMargin(0.f));
            UBorder* Edge = MenuPanel(B);
            UCanvasPanelSlot* Middle = Root->AddChildToCanvas(Sized(B, TEXT("ResultPanel"), Menu::Px(400.f), 0.f, Edge));
            Middle->SetAnchors(FAnchors(0.5f, 0.5f));
            Middle->SetAlignment(FVector2D(0.5, 0.5));
            Middle->SetAutoSize(true);
            UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
            Stack(*Column, MenuText(B, TEXT("HeadingText"), TEXT("Victory"), 56.f, Menu::Cream()), Menu::Px(8.f), HAlign_Center);
            Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(12.f));
            Stack(*Column, MenuText(B, TEXT("NoteText"), TEXT("Play again?"), 20.f, Menu::Muted(), true), Menu::Px(12.f), HAlign_Center);
            for (const TCHAR* Name : { TEXT("RematchButton"), TEXT("NewMapButton"), TEXT("MainMenuButton") })
            {
                Stack(*Column, Make<USkirmishButtonWidget>(B, Name, ButtonClass), Menu::Px(4.f));
            }
        }, Report) != nullptr;
    }

    bool ArrangeAsset(UClass* ButtonClass, FString& Report)
    {
        return FindOrCreate(TEXT("WBP_Arrange"), USkirmishArrangeWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            // One low panel at the top, so that the whole start area shows below it. The rest of the screen is the
            // ground, and passes clicks on to it.
            UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            UBorder* Edge = MenuPanel(B);
            UCanvasPanelSlot* Top = Root->AddChildToCanvas(Sized(B, TEXT("ArrangePanel"), Menu::Px(760.f), 0.f, Edge));
            Top->SetAnchors(FAnchors(0.5f, 0.f));
            Top->SetAlignment(FVector2D(0.5, 0.0));
            Top->SetPosition(FVector2D(0.0, Menu::Px(8.f)));
            Top->SetAutoSize(true);
            UHorizontalBox* Line = Make<UHorizontalBox>(B, TEXT("Line"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Line);
            UVerticalBox* Words = Make<UVerticalBox>(B, TEXT("Words"));
            Stack(*Words, MenuText(B, TEXT("EnemyText"), TEXT("Enemy"), 26.f, Menu::Cream()), 0.f, HAlign_Left);
            Stack(*Words, MenuText(B, TEXT("HintText"), TEXT("Drag to move, right-drag to turn"), 16.f, Menu::Muted()), 0.f, HAlign_Left);
            Stack(*Words, MenuText(B, TEXT("NoteText"), TEXT("Starts in 1:30."), 18.f, Menu::Gold(), true), 0.f, HAlign_Left);
            UHorizontalBoxSlot* Said = Line->AddChildToHorizontalBox(Words);
            Said->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            Said->SetVerticalAlignment(VAlign_Center);
            for (const TCHAR* Name : { TEXT("BackButton"), TEXT("StartButton") })
            {
                const FName SizeName(*(FString(Name) + TEXT("Size")));
                UHorizontalBoxSlot* Action = Line->AddChildToHorizontalBox(
                    Sized(B, *SizeName.ToString(), Menu::Px(160.f), 0.f, Make<USkirmishButtonWidget>(B, Name, ButtonClass)));
                Action->SetPadding(FMargin(Menu::Px(8.f), 0.f, 0.f, 0.f));
                Action->SetVerticalAlignment(VAlign_Center);
            }
        }, Report) != nullptr;
    }

    // Where the main menu stands, for the screens that follow it.
    UVerticalBox* NetPanel(UWidgetBlueprint& B)
    {
        UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
        B.WidgetTree->RootWidget = Root;
        UBorder* Edge = MenuPanel(B);
        UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Sized(B, TEXT("PanelSize"), Menu::Px(480.f), 0.f, Edge));
        PanelSlot->SetAnchors(FAnchors(0.08f, 0.5f));
        PanelSlot->SetAlignment(FVector2D(0.0, 0.5));
        PanelSlot->SetAutoSize(true);
        UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
        CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
        Stack(*Column, MenuText(B, TEXT("HeadingText"), TEXT("Heading"), 36.f, Menu::Cream()), Menu::Px(4.f));
        Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(12.f));
        return Column;
    }

    bool HostWaitAsset(UClass* ButtonClass, FString& Report)
    {
        return FindOrCreate(TEXT("WBP_HostWait"), USkirmishHostWaitWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            UVerticalBox* Column = NetPanel(B);
            const auto Wrapped = [&B](const TCHAR* Name, float Size)
            {
                UTextBlock* Block = MenuText(B, Name, TEXT("Text"), Size, Menu::Muted(), true);
                Block->SetAutoWrapText(true);
                return Block;
            };
            Stack(*Column, Wrapped(TEXT("MessageText"), 20.f), Menu::Px(16.f));
            Stack(*Column, MenuText(B, TEXT("AddressLabel"), TEXT("Your address"), 22.f, Menu::Cream()), Menu::Px(4.f));
            Stack(*Column, MenuText(B, TEXT("AddressText"), TEXT("192.168.1.20"), 26.f, Menu::Gold(), true), Menu::Px(8.f));
            Stack(*Column, Wrapped(TEXT("HelpText"), 18.f), Menu::Px(16.f));
            Stack(*Column, Make<USkirmishButtonWidget>(B, TEXT("InviteButton"), ButtonClass), Menu::Px(12.f));
            Stack(*Column, Make<USkirmishButtonWidget>(B, TEXT("CancelButton"), ButtonClass), 0.f);
        }, Report) != nullptr;
    }

    bool JoinAsset(UClass* ButtonClass, FString& Report)
    {
        return FindOrCreate(TEXT("WBP_Join"), USkirmishJoinWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            UVerticalBox* Column = NetPanel(B);
            Stack(*Column, MenuText(B, TEXT("AddressLabel"), TEXT("Host's address"), 22.f, Menu::Cream()), Menu::Px(4.f));
            UTextBlock* Note = MenuText(B, TEXT("NoteText"), TEXT("Note"), 18.f, Menu::Muted(), true);
            Note->SetAutoWrapText(true);
            // An inset well with a bronze edge, gold while it is typed in.
            const auto Well = [](const FLinearColor& Edge) { return FSlateRoundedBoxBrush(Menu::Well(), 0.f, Edge, Menu::Px(2.f)); };
            UEditableTextBox* Box = Make<UEditableTextBox>(B, TEXT("AddressBox"));
            FEditableTextBoxStyle Style = Box->GetWidgetStyle();
            FSlateFontInfo Font = Note->GetFont();
            Font.Size = Menu::Font(20.f);
            Style.SetFont(Font);
            Style.SetBackgroundImageNormal(Well(Menu::Bronze()));
            Style.SetBackgroundImageHovered(Well(Menu::Gold()));
            Style.SetBackgroundImageFocused(Well(Menu::Gold()));
            Style.SetBackgroundImageReadOnly(Well(Menu::Bronze()));
            Style.SetBackgroundColor(FLinearColor::White);
            Style.SetForegroundColor(Menu::Cream());
            Style.SetFocusedForegroundColor(Menu::Cream());
            Style.SetPadding(FMargin(Menu::Px(16.f), Menu::Px(14.f)));
            Box->SetWidgetStyle(Style);
            Stack(*Column, Sized(B, TEXT("AddressSize"), 0.f, Menu::Px(56.f), Box), Menu::Px(4.f));
            Stack(*Column, Note, Menu::Px(16.f));
            UHorizontalBox* Actions = Make<UHorizontalBox>(B, TEXT("Actions"));
            for (const TCHAR* Name : { TEXT("BackButton"), TEXT("JoinButton") })
            {
                Actions->AddChildToHorizontalBox(Make<USkirmishButtonWidget>(B, Name, ButtonClass))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            }
            Stack(*Column, Actions, 0.f);
        }, Report) != nullptr;
    }

    // The unit sandbox picks: a label per row, then the buttons that cycle its values.
    bool SandboxSetupAsset(UClass* ButtonClass, FString& Report)
    {
        return FindOrCreate(TEXT("WBP_Sandbox"), USandboxSetupWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            UBorder* Edge = MenuPanel(B);
            UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Sized(B, TEXT("PanelSize"), Menu::Px(780.f), 0.f, Edge));
            PanelSlot->SetAnchors(FAnchors(0.08f, 0.5f));
            PanelSlot->SetAlignment(FVector2D(0.0, 0.5));
            PanelSlot->SetAutoSize(true);
            UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
            const auto Fill = [](UHorizontalBox& Row, UWidget* Child, float Gap)
            {
                UHorizontalBoxSlot* RowSlot = Row.AddChildToHorizontalBox(Child);
                RowSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                RowSlot->SetVerticalAlignment(VAlign_Center);
                RowSlot->SetPadding(FMargin(Gap, 0.f));
            };
            Stack(*Column, MenuText(B, TEXT("HeadingText"), TEXT("Sandbox"), 36.f, Menu::Cream()), Menu::Px(4.f));
            Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(8.f));
            const auto Line = [&](const TCHAR* Label, const TCHAR* Text, std::initializer_list<const TCHAR*> Buttons)
            {
                UHorizontalBox* Row = Make<UHorizontalBox>(B, *FString::Printf(TEXT("%sRow"), Label));
                Row->AddChildToHorizontalBox(Sized(B, *FString::Printf(TEXT("%sSize"), Label), Menu::Px(180.f), 0.f,
                    MenuText(B, Label, Text, 22.f, Menu::Cream())))->SetVerticalAlignment(VAlign_Center);
                for (const TCHAR* Name : Buttons) { Fill(*Row, Make<USkirmishButtonWidget>(B, Name, ButtonClass), Menu::Px(2.f)); }
                Stack(*Column, Row, Menu::Px(4.f));
            };
            Line(TEXT("MineLabel"), TEXT("Your unit"), { TEXT("ArmyButton"), TEXT("UnitButton") });
            Line(TEXT("FoeLabel"), TEXT("Enemy"), { TEXT("FoeArmyButton"), TEXT("FoeUnitButton") });
            Line(TEXT("FoesLabel"), TEXT("Squads"), { TEXT("FoesButton") });
            Line(TEXT("MovesLabel"), TEXT("Moves"), { TEXT("MovesButton") });
            Line(TEXT("AttacksLabel"), TEXT("Attacks"), { TEXT("AttacksButton") });
            Line(TEXT("ControlLabel"), TEXT("Control"), { TEXT("ControlButton") });
            UHorizontalBox* Actions = Make<UHorizontalBox>(B, TEXT("Actions"));
            for (const TCHAR* Name : { TEXT("BackButton"), TEXT("StartButton") })
            {
                Fill(*Actions, Make<USkirmishButtonWidget>(B, Name, ButtonClass), Menu::Px(5.f));
            }
            Stack(*Column, Actions, 0.f);
        }, Report) != nullptr;
    }
}

    bool MenuAssets(FString& Report)
    {
        BodyFont(Report);
        UWidgetBlueprint* Button = FindOrCreate(TEXT("WBP_MenuButton"), USkirmishButtonWidget::StaticClass(), [](UWidgetBlueprint& B)
        {
            UOverlay* Root = Make<UOverlay>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            // The focus ring: 3 px of gold with 3 px of clear space, outside the button.
            UImage* Ring = Make<UImage>(B, TEXT("FocusRing"));
            Ring->SetBrush(FSlateRoundedBoxBrush(FLinearColor::Transparent, 0.f, Menu::Gold(), Menu::Px(3.f)));
            UOverlaySlot* RingSlot = Root->AddChildToOverlay(Ring);
            RingSlot->SetHorizontalAlignment(HAlign_Fill);
            RingSlot->SetVerticalAlignment(VAlign_Fill);
            UButton* Press = Make<UButton>(B, TEXT("Button"));
            USizeBox* Least = Make<USizeBox>(B, TEXT("Least"));
            Least->SetMinDesiredHeight(Menu::Px(56.f));
            Least->AddChild(Press);
            UOverlaySlot* PressSlot = Root->AddChildToOverlay(Least);
            PressSlot->SetPadding(FMargin(Menu::Px(6.f)));
            PressSlot->SetHorizontalAlignment(HAlign_Fill);
            UHorizontalBox* Row = Make<UHorizontalBox>(B, TEXT("Row"));
            UButtonSlot* RowSlot = Cast<UButtonSlot>(Press->AddChild(Row));
            RowSlot->SetHorizontalAlignment(HAlign_Center);
            RowSlot->SetVerticalAlignment(VAlign_Center);
            RowSlot->SetPadding(FMargin(Menu::Px(16.f), Menu::Px(8.f)));
            UImage* Mark = Block(B, TEXT("Mark"), Menu::Gold(), Menu::Px(9.f), Menu::Px(9.f));
            Mark->SetRenderTransformAngle(45.f);
            UHorizontalBoxSlot* MarkSlot = Row->AddChildToHorizontalBox(Mark);
            MarkSlot->SetVerticalAlignment(VAlign_Center);
            MarkSlot->SetPadding(FMargin(0.f, 0.f, Menu::Px(10.f), 0.f));
            Row->AddChildToHorizontalBox(MenuText(B, TEXT("Label"), TEXT("Action"), 26.f, Menu::Cream()));
            Row->AddChildToHorizontalBox(Make<UImage>(B, TEXT("Icon")))->SetVerticalAlignment(VAlign_Center);
        }, Report);
        if (!Button) { return false; }
        UClass* ButtonClass = Button->GeneratedClass;

        UWidgetBlueprint* Popup = FindOrCreate(TEXT("WBP_MenuPopup"), USkirmishPopupWidget::StaticClass(), [ButtonClass](UWidgetBlueprint& B)
        {
            UOverlay* Root = Make<UOverlay>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            UImage* Dim = Block(B, TEXT("Dim"), FLinearColor(0.f, 0.f, 0.f, 0.67f), 8.f, 8.f);
            UOverlaySlot* DimSlot = Root->AddChildToOverlay(Dim);
            DimSlot->SetHorizontalAlignment(HAlign_Fill);
            DimSlot->SetVerticalAlignment(VAlign_Fill);
            UBorder* Edge = MenuPanel(B);
            UOverlaySlot* EdgeSlot = Root->AddChildToOverlay(Sized(B, TEXT("PopupSize"), Menu::Px(544.f), 0.f, Edge));
            EdgeSlot->SetHorizontalAlignment(HAlign_Center);
            EdgeSlot->SetVerticalAlignment(VAlign_Center);
            UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
            Stack(*Column, MenuText(B, TEXT("Heading"), TEXT("Heading"), 36.f, Menu::Cream()), Menu::Px(8.f));
            Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(16.f));
            UTextBlock* Message = MenuText(B, TEXT("Message"), TEXT("Message"), 20.f, Menu::Muted(), true);
            Message->SetAutoWrapText(true);
            Stack(*Column, Message, Menu::Px(24.f));
            UHorizontalBox* Actions = Make<UHorizontalBox>(B, TEXT("Actions"));
            for (const TCHAR* Name : { TEXT("CancelButton"), TEXT("ConfirmButton") })
            {
                UHorizontalBoxSlot* ActionSlot = Actions->AddChildToHorizontalBox(Make<USkirmishButtonWidget>(B, Name, ButtonClass));
                ActionSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
                ActionSlot->SetPadding(FMargin(Menu::Px(5.f), 0.f));
            }
            Stack(*Column, Actions, 0.f);
        }, Report);
        if (!Popup) { return false; }
        UClass* PopupClass = Popup->GeneratedClass;

        UWidgetBlueprint* Main = FindOrCreate(TEXT("WBP_MainMenu"), USkirmishMainMenuWidget::StaticClass(), [ButtonClass, PopupClass](UWidgetBlueprint& B)
        {
            UCanvasPanel* Root = Make<UCanvasPanel>(B, TEXT("Root"));
            B.WidgetTree->RootWidget = Root;
            UBorder* Edge = MenuPanel(B);
            UCanvasPanelSlot* PanelSlot = Root->AddChildToCanvas(Sized(B, TEXT("PanelSize"), Menu::Px(384.f), 0.f, Edge));
            // Centred vertically, 8% from the left.
            PanelSlot->SetAnchors(FAnchors(0.08f, 0.5f));
            PanelSlot->SetAlignment(FVector2D(0.0, 0.5));
            PanelSlot->SetAutoSize(true);
            UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
            CastChecked<UBorder>(Edge->GetChildAt(0))->AddChild(Column);
            UHorizontalBox* Pennants = Make<UHorizontalBox>(B, TEXT("Pennants"));
            const auto Pennant = [&](const TCHAR* Name, const TCHAR* Texture)
            {
                UImage* Image = Make<UImage>(B, Name);
                if (UTexture2D* Loaded = Art(TEXT("Emblems"), Texture)) { Image->SetBrushFromTexture(Loaded); }
                USizeBox* Box = Sized(B, *FString::Printf(TEXT("%sSize"), Name), Menu::Px(72.f), Menu::Px(72.f), Image);
                Pennants->AddChildToHorizontalBox(Box)->SetPadding(FMargin(Menu::Px(4.f), 0.f));
            };
            Pennant(TEXT("DwarfEmblem"), TEXT("T_Emblem_Dwarves"));
            Pennant(TEXT("OrcEmblem"), TEXT("T_Emblem_Orcs"));
            Stack(*Column, Pennants, Menu::Px(8.f), HAlign_Center);
            UTextBlock* Title = MenuText(B, TEXT("TitleText"), Menu::GameTitle, 64.f, Menu::Cream());
            Title->SetAutoWrapText(true);
            Title->SetLineHeightPercentage(0.85f);
            Title->SetJustification(ETextJustify::Center);
            Stack(*Column, Title, Menu::Px(8.f));
            Stack(*Column, Rule(B, TEXT("Divider")), Menu::Px(12.f));
            UVerticalBox* Actions = Make<UVerticalBox>(B, TEXT("Actions"));
            Stack(*Actions, Make<USkirmishButtonWidget>(B, TEXT("RejoinButton"), ButtonClass), Menu::Px(4.f));
            Stack(*Actions, Make<USkirmishButtonWidget>(B, TEXT("NewGameButton"), ButtonClass), Menu::Px(4.f));
            // Side by side: one more full row would not fit a 720-line screen when Rejoin is shown.
            UHorizontalBox* Pair = Make<UHorizontalBox>(B, TEXT("TwoPlayer"));
            for (const TCHAR* Each : { TEXT("HostButton"), TEXT("JoinButton") })
            {
                Pair->AddChildToHorizontalBox(Make<USkirmishButtonWidget>(B, Each, ButtonClass))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            }
            Stack(*Actions, Pair, Menu::Px(4.f));
            Stack(*Actions, Make<USkirmishButtonWidget>(B, TEXT("SandboxButton"), ButtonClass), Menu::Px(4.f));
            UHorizontalBox* Bottom = Make<UHorizontalBox>(B, TEXT("BottomRow"));
            for (const TCHAR* Each : { TEXT("SettingsButton"), TEXT("ExitButton") })
            {
                Bottom->AddChildToHorizontalBox(Make<USkirmishButtonWidget>(B, Each, ButtonClass))->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
            }
            Stack(*Actions, Bottom, Menu::Px(4.f));
            Stack(*Column, Actions, 0.f);
            UCanvasPanelSlot* PopupSlot = Root->AddChildToCanvas(Make<USkirmishPopupWidget>(B, TEXT("Popup"), PopupClass));
            PopupSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            PopupSlot->SetOffsets(FMargin(0.f));
        }, Report);
        return Main != nullptr && NewGameAsset(ButtonClass, Report) && BuilderAssets(ButtonClass, Report)
            && MatchMenuAsset(ButtonClass, PopupClass, Report) && ResultAsset(ButtonClass, Report)
            && ArrangeAsset(ButtonClass, Report) && HostWaitAsset(ButtonClass, Report) && JoinAsset(ButtonClass, Report) && SandboxSetupAsset(ButtonClass, Report);
    }
}
