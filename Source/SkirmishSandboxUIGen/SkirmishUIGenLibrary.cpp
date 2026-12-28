#include "SkirmishUIGenLibrary.h"
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishHudWidgets.h"
#include "UI/SandboxLogWidget.h"
#include "UI/SkirmishMenuStyle.h"
#include "UI/SkirmishMenuWidgets.h"
#include "UI/SandboxSetupWidget.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/ScrollBox.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Font.h"
#include "Engine/FontFace.h"
#include "Engine/Texture2D.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "WidgetBlueprint.h"

namespace
{
    const FLinearColor Dark(0.012f, 0.01f, 0.008f, 0.85f);
    const FLinearColor Bronze(0.29f, 0.17f, 0.05f, 1.f);
    const FLinearColor Light(0.9f, 0.82f, 0.62f, 1.f);

    template <class T>
    T* Make(UWidgetBlueprint& Blueprint, const TCHAR* Name, UClass* Class = T::StaticClass())
    {
        T* Widget = Blueprint.WidgetTree->ConstructWidget<T>(Class, FName(Name));
        Blueprint.OnVariableAdded(Widget->GetFName());
        return Widget;
    }

    UTexture2D* Art(const TCHAR* Folder, const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/UI/%s/%s.%s"), Folder, Name, Name);
        return LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    // A runtime font made from an imported face; created once. Null without the face: the engine font stays.
    UFont* FontFrom(const TCHAR* Name, const TCHAR* FaceName, const TCHAR* Typeface, FString& Report)
    {
        const FString Path = FString::Printf(TEXT("/Game/UI/Fonts/%s.%s"), Name, Name);
        if (UFont* Existing = LoadObject<UFont>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { return Existing; }
        const FString FacePath = FString::Printf(TEXT("/Game/UI/Fonts/%s.%s"), FaceName, FaceName);
        UFontFace* Face = LoadObject<UFontFace>(nullptr, *FacePath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Face) { return nullptr; }
        UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Game/UI/Fonts/%s"), Name));
        UFont* Font = NewObject<UFont>(Package, Name, RF_Public | RF_Standalone);
        Font->FontCacheType = EFontCacheType::Runtime;
        FTypefaceEntry& Entry = Font->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.AddDefaulted_GetRef();
        Entry.Name = Typeface;
        Entry.Font = FFontData(Face);
        FAssetRegistryModule::AssetCreated(Font);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        const bool bSaved = UPackage::SavePackage(Package, Font, *File, Args);
        Report += FString::Printf(TEXT("%s %s\n"), bSaved ? TEXT("created") : TEXT("FAILED to save"), Name);
        return Font;
    }

    // Display headings and actions.
    UFont* SerifFont(FString& Report) { return FontFrom(TEXT("F_AlegreyaSC"), TEXT("AlegreyaSC-Bold"), TEXT("Bold"), Report); }
    // Messages and values.
    UFont* BodyFont(FString& Report) { return FontFrom(TEXT("F_Alegreya"), TEXT("Alegreya-Variable"), TEXT("Regular"), Report); }

    UTextBlock* Text(UWidgetBlueprint& Blueprint, const TCHAR* Name, const TCHAR* Sample, int32 Size)
    {
        UTextBlock* Block = Make<UTextBlock>(Blueprint, Name);
        Block->SetText(FText::FromString(Sample));
        FSlateFontInfo Font = Block->GetFont();
        Font.Size = Size;
        FString Unused;
        if (UFont* Serif = SerifFont(Unused))
        {
            Font.FontObject = Serif;
            Font.TypefaceFontName = TEXT("Bold");
        }
        Block->SetFont(Font);
        Block->SetColorAndOpacity(FSlateColor(Light));
        Block->SetShadowOffset(FVector2D(1.0, 1.0));
        Block->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.9f));
        return Block;
    }

    UBorder* Panel(UWidgetBlueprint& Blueprint, const TCHAR* Name, const FLinearColor& Color, float Padding)
    {
        UBorder* Border = Make<UBorder>(Blueprint, Name);
        Border->SetBrushColor(Color);
        Border->SetPadding(FMargin(Padding));
        return Border;
    }

    // The outer panel: the bronze 9-slice frame when imported, else a flat bronze border.
    UBorder* FramedPanel(UWidgetBlueprint& Blueprint, const TCHAR* Name = TEXT("Edge"))
    {
        UBorder* Edge = Panel(Blueprint, Name, Bronze, 5.f);
        if (UTexture2D* Texture = Art(TEXT("Frames"), TEXT("T_Frame_Panel")))
        {
            FSlateBrush Brush;
            Brush.SetResourceObject(Texture);
            Brush.DrawAs = ESlateBrushDrawType::Box;
            Brush.Margin = FMargin(40.f / 256.f);   // the corner pieces
            Brush.ImageSize = FVector2D(96.0, 96.0);
            Edge->SetBrush(Brush);
            Edge->SetBrushColor(FLinearColor::White);
        }
        return Edge;
    }

    USizeBox* Sized(UWidgetBlueprint& Blueprint, const TCHAR* Name, float Width, float Height, UWidget* Child)
    {
        USizeBox* Box = Make<USizeBox>(Blueprint, Name);
        if (Width > 0.f) { Box->SetWidthOverride(Width); }
        if (Height > 0.f) { Box->SetHeightOverride(Height); }
        Box->AddChild(Child);
        return Box;
    }

    UWidgetBlueprint* Load(const FString& Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/UI/%s.%s"), *Name, *Name);
        return LoadObject<UWidgetBlueprint>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    bool Save(UWidgetBlueprint& Blueprint)
    {
        UPackage* Package = Blueprint.GetPackage();
        Package->MarkPackageDirty();
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, &Blueprint, *File, Args);
    }

    // Returns the existing blueprint untouched, or creates one, lets Fill build its tree, compiles and saves it.
    UWidgetBlueprint* FindOrCreate(const TCHAR* Name, UClass* Parent, TFunctionRef<void(UWidgetBlueprint&)> Fill, FString& Report)
    {
        if (UWidgetBlueprint* Existing = Load(Name))
        {
            Report += FString::Printf(TEXT("kept %s\n"), Name);
            return Existing;
        }
        UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Game/UI/%s"), Name));
        UWidgetBlueprint* Blueprint = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(Parent, Package, Name,
            BPTYPE_Normal, UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
        if (!Blueprint) { Report += FString::Printf(TEXT("FAILED to create %s\n"), Name); return nullptr; }
        Fill(*Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        FAssetRegistryModule::AssetCreated(Blueprint);
        const bool bSaved = Blueprint->Status != BS_Error && Save(*Blueprint);
        Report += FString::Printf(TEXT("%s %s\n"), bSaved ? TEXT("created") : TEXT("FAILED to save"), Name);
        return Blueprint;
    }

    void Bar(UWidgetBlueprint& Blueprint, UVerticalBox& Box, const TCHAR* Name, const TCHAR* SizeName, const FLinearColor& Color, float Height)
    {
        UProgressBar* Progress = Make<UProgressBar>(Blueprint, Name);
        Progress->SetPercent(1.f);
        Progress->SetFillColorAndOpacity(Color);
        Box.AddChildToVerticalBox(Sized(Blueprint, SizeName, 0.f, Height, Progress))->SetPadding(FMargin(0.f, 1.f));
    }

    namespace Menu = SkirmishMenuStyle;

    UTextBlock* MenuText(UWidgetBlueprint& Blueprint, const TCHAR* Name, const TCHAR* Sample, float ReferencePixels,
        const FLinearColor& Color, bool bBody = false)
    {
        UTextBlock* Block = Make<UTextBlock>(Blueprint, Name);
        Block->SetText(FText::FromString(Sample));
        FSlateFontInfo Font = Block->GetFont();
        Font.Size = Menu::Font(ReferencePixels);
        FString Unused;
        if (UFont* Face = bBody ? BodyFont(Unused) : SerifFont(Unused))
        {
            Font.FontObject = Face;
            Font.TypefaceFontName = bBody ? TEXT("Regular") : TEXT("Bold");
        }
        Block->SetFont(Font);
        Block->SetColorAndOpacity(FSlateColor(Color));
        return Block;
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

    // A plain coloured rectangle.
    UImage* Block(UWidgetBlueprint& Blueprint, const TCHAR* Name, const FLinearColor& Color, float Width, float Height)
    {
        UImage* Image = Make<UImage>(Blueprint, Name);
        FSlateBrush Brush;
        Brush.TintColor = FSlateColor(Color);
        Brush.ImageSize = FVector2D(Width, Height);
        Image->SetBrush(Brush);
        return Image;
    }

    void Stack(UVerticalBox& Box, UWidget* Child, float Below, EHorizontalAlignment Align = HAlign_Fill)
    {
        UVerticalBoxSlot* BoxSlot = Box.AddChildToVerticalBox(Child);
        BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Below));
        BoxSlot->SetHorizontalAlignment(Align);
    }

    // The rule under a heading, with its diamond.
    UOverlay* Rule(UWidgetBlueprint& Blueprint, const TCHAR* Name)
    {
        UOverlay* Overlay = Make<UOverlay>(Blueprint, Name);
        UImage* Line = Block(Blueprint, *FString::Printf(TEXT("%sLine"), Name), Menu::Bronze(), 8.f, Menu::Px(2.f));
        UOverlaySlot* LineSlot = Overlay->AddChildToOverlay(Line);
        LineSlot->SetHorizontalAlignment(HAlign_Fill);
        LineSlot->SetVerticalAlignment(VAlign_Center);
        UImage* Diamond = Block(Blueprint, *FString::Printf(TEXT("%sDiamond"), Name), Menu::Gold(), Menu::Px(9.f), Menu::Px(9.f));
        Diamond->SetRenderTransformAngle(45.f);
        UOverlaySlot* DiamondSlot = Overlay->AddChildToOverlay(Diamond);
        DiamondSlot->SetHorizontalAlignment(HAlign_Center);
        DiamondSlot->SetVerticalAlignment(VAlign_Center);
        return Overlay;
    }

    // The outer panel of a screen or popup: the frame, 32 px to the content.
    // Prefix tells the panels of a screen with several apart.
    UBorder* MenuPanel(UWidgetBlueprint& Blueprint, const FString& Prefix = FString())
    {
        UBorder* Edge = FramedPanel(Blueprint, *(Prefix + TEXT("Edge")));
        Edge->SetPadding(FMargin(Menu::Px(16.f)));
        FSlateBrush Brush = Edge->Background;
        if (Brush.GetResourceObject())
        {
            Brush.ImageSize = FVector2D(Menu::Px(16.f) * 256.f / 40.f);   // 16 px corners
            Edge->SetBrush(Brush);
        }
        UBorder* Inner = Panel(Blueprint, *(Prefix + TEXT("Frame")), Menu::Iron(), Menu::Px(16.f));
        Edge->AddChild(Inner);
        return Edge;
    }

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
            for (const TCHAR* Name : { TEXT("RematchButton"), TEXT("MainMenuButton") })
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
            for (const TCHAR* Name : { TEXT("NewGameButton"), TEXT("SandboxButton"), TEXT("SettingsButton"), TEXT("ExitButton") })
            {
                Stack(*Actions, Make<USkirmishButtonWidget>(B, Name, ButtonClass), Menu::Px(4.f));
            }
            Stack(*Column, Actions, 0.f);
            UCanvasPanelSlot* PopupSlot = Root->AddChildToCanvas(Make<USkirmishPopupWidget>(B, TEXT("Popup"), PopupClass));
            PopupSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
            PopupSlot->SetOffsets(FMargin(0.f));
        }, Report);
        return Main != nullptr && NewGameAsset(ButtonClass, Report) && BuilderAssets(ButtonClass, Report)
            && MatchMenuAsset(ButtonClass, PopupClass, Report) && ResultAsset(ButtonClass, Report)
            && ArrangeAsset(ButtonClass, Report) && SandboxSetupAsset(ButtonClass, Report);
    }
}

FString USkirmishUIGenLibrary::BuildHudWidgets()
{
    FString Report;
    SerifFont(Report);
    UWidgetBlueprint* Bars = FindOrCreate(TEXT("WBP_UnitBars"), USkirmishBarsWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Back = Panel(B, TEXT("Back"), Dark, 2.f);
        B.WidgetTree->RootWidget = Back;
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        Back->AddChild(Box);
        Bar(B, *Box, TEXT("HealthBar"), TEXT("HealthSize"), FLinearColor(0.12f, 0.62f, 0.04f), 10.f);
        Bar(B, *Box, TEXT("DefenseBar"), TEXT("DefenseSize"), FLinearColor(0.03f, 0.27f, 0.8f), 7.f);
    }, Report);
    if (!Bars) { return Report; }
    UClass* BarsClass = Bars->GeneratedClass;

    // Both cards are WBP_UnitCard: the roster creates it, the active one is a scaled instance in WBP_Hud.
    UWidgetBlueprint* Card = FindOrCreate(TEXT("WBP_UnitCard"), USkirmishCardWidget::StaticClass(), [BarsClass](UWidgetBlueprint& B)
    {
        UBorder* Edge = FramedPanel(B);
        // The alerts hang on its right side, outside the frame, so that they stand out and nothing else moves.
        UHorizontalBox* Outer = Make<UHorizontalBox>(B, TEXT("Outer"));
        B.WidgetTree->RootWidget = Outer;
        Outer->AddChildToHorizontalBox(Sized(B, TEXT("CardSize"), 300.f, 100.f, Edge));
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
        Row->AddChildToHorizontalBox(Sized(B, TEXT("PortraitSize"), 80.f, 80.f, Portrait))->SetVerticalAlignment(VAlign_Center);
        UVerticalBox* Column = Make<UVerticalBox>(B, TEXT("Column"));
        UHorizontalBoxSlot* ColumnSlot = Row->AddChildToHorizontalBox(Column);
        ColumnSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        ColumnSlot->SetPadding(FMargin(8.f, 0.f, 2.f, 0.f));
        ColumnSlot->SetVerticalAlignment(VAlign_Center);
        UHorizontalBox* Title = Make<UHorizontalBox>(B, TEXT("Title"));
        Column->AddChildToVerticalBox(Title);
        Title->AddChildToHorizontalBox(Text(B, TEXT("NumberText"), TEXT("1"), 17))->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
        UHorizontalBoxSlot* IconSlot = Title->AddChildToHorizontalBox(Sized(B, TEXT("OrderIconSize"), 26.f, 26.f, Make<UImage>(B, TEXT("OrderIcon"))));
        IconSlot->SetVerticalAlignment(VAlign_Center);
        IconSlot->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
        UHorizontalBoxSlot* LabelSlot = Title->AddChildToHorizontalBox(Text(B, TEXT("LabelText"), TEXT("DEFEND"), 13));
        LabelSlot->SetVerticalAlignment(VAlign_Center);
        LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Title->AddChildToHorizontalBox(Text(B, TEXT("CountText"), TEXT("x4"), 13))->SetVerticalAlignment(VAlign_Center);
        Column->AddChildToVerticalBox(Make<USkirmishBarsWidget>(B, TEXT("Bars"), BarsClass));
        UHorizontalBox* Foot = Make<UHorizontalBox>(B, TEXT("Foot"));
        Column->AddChildToVerticalBox(Foot);
        UHorizontalBoxSlot* HealthSlot = Foot->AddChildToHorizontalBox(Text(B, TEXT("HealthText"), TEXT("48 / 48"), 13));
        HealthSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
        Foot->AddChildToHorizontalBox(Text(B, TEXT("DistanceText"), TEXT("34 m"), 13));
    }, Report);

    UWidgetBlueprint* Order = FindOrCreate(TEXT("WBP_OrderButton"), USkirmishOrderWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Edge = FramedPanel(B);
        B.WidgetTree->RootWidget = Sized(B, TEXT("ButtonSize"), 98.f, 158.f, Edge);
        UBorder* Frame = Panel(B, TEXT("Frame"), Dark, 4.f);
        Edge->AddChild(Frame);
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        Frame->AddChild(Box);
        UImage* Icon = Make<UImage>(B, TEXT("Icon"));
        Box->AddChildToVerticalBox(Sized(B, TEXT("IconSize"), 80.f, 80.f, Icon))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Text(B, TEXT("KeyText"), TEXT("C"), 16))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Text(B, TEXT("NameText"), TEXT("Defend"), 14))->SetHorizontalAlignment(HAlign_Center);
    }, Report);

    UWidgetBlueprint* Overhead = FindOrCreate(TEXT("WBP_Overhead"), USkirmishOverheadWidget::StaticClass(), [BarsClass](UWidgetBlueprint& B)
    {
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        B.WidgetTree->RootWidget = Box;
        UImage* Emblem = Make<UImage>(B, TEXT("Emblem"));
        Box->AddChildToVerticalBox(Sized(B, TEXT("EmblemSize"), 36.f, 36.f, Emblem))->SetHorizontalAlignment(HAlign_Center);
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
    if (!Card || !Order || !Overhead || !Marker || !Minimap) { return Report; }

    UClass* CardClass = Card->GeneratedClass;
    UClass* OrderClass = Order->GeneratedClass;
    UClass* MinimapClass = Minimap->GeneratedClass;
    const bool bNewHud = Load(TEXT("WBP_Hud")) == nullptr;
    UWidgetBlueprint* Hud = FindOrCreate(TEXT("WBP_Hud"), USkirmishHudWidget::StaticClass(), [CardClass, OrderClass, MinimapClass](UWidgetBlueprint& B)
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
        USkirmishCardWidget* Active = Make<USkirmishCardWidget>(B, TEXT("ActiveCard"), CardClass);
        // Larger than the roster cards, growing from its bottom-left corner.
        Active->SetRenderTransformPivot(FVector2D(0.0, 1.0));
        Active->SetRenderScale(FVector2D(1.25, 1.25));
        Pin(Active, FVector2D(0, 1), FVector2D(24, -24));
        UHorizontalBox* Orders = Make<UHorizontalBox>(B, TEXT("Orders"));
        for (const TCHAR* Name : { TEXT("DefendOrder"), TEXT("AttackOrder"), TEXT("ScoutOrder"), TEXT("FollowOrder"),
            TEXT("MoveOrder"), TEXT("StopOrder"), TEXT("HoldFireOrder") })
        {
            Orders->AddChildToHorizontalBox(Make<USkirmishOrderWidget>(B, Name, OrderClass))->SetPadding(FMargin(5.f, 0.f));
        }
        Pin(Orders, FVector2D(0.5, 1), FVector2D(0, -24));
        Pin(Make<USkirmishMinimapWidget>(B, TEXT("Minimap"), MinimapClass), FVector2D(1, 1), FVector2D(-24, -24));
    }, Report);
    if (Hud && bNewHud)
    {
        USkirmishHudWidget* Defaults = CastChecked<USkirmishHudWidget>(Hud->GeneratedClass->GetDefaultObject());
        Defaults->CardClass = CardClass;
        Defaults->OverheadClass = Overhead->GeneratedClass;
        Defaults->MarkerClass = Marker->GeneratedClass;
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
    MenuAssets(Report);
    return Report;
}
