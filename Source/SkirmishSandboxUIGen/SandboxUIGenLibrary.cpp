#include "SandboxUIGenLibrary.h"
#include "UI/SandboxHudWidgets.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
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

    // The serif font made from the imported face; created once. Null without the face: the engine font stays.
    UFont* SerifFont(FString& Report)
    {
        const TCHAR* Path = TEXT("/Game/UI/Fonts/F_AlegreyaSC.F_AlegreyaSC");
        if (UFont* Existing = LoadObject<UFont>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) { return Existing; }
        UFontFace* Face = LoadObject<UFontFace>(nullptr, TEXT("/Game/UI/Fonts/AlegreyaSC-Bold.AlegreyaSC-Bold"), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Face) { return nullptr; }
        UPackage* Package = CreatePackage(TEXT("/Game/UI/Fonts/F_AlegreyaSC"));
        UFont* Font = NewObject<UFont>(Package, TEXT("F_AlegreyaSC"), RF_Public | RF_Standalone);
        Font->FontCacheType = EFontCacheType::Runtime;
        FTypefaceEntry& Entry = Font->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.AddDefaulted_GetRef();
        Entry.Name = TEXT("Bold");
        Entry.Font = FFontData(Face);
        FAssetRegistryModule::AssetCreated(Font);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        Report += UPackage::SavePackage(Package, Font, *File, Args) ? TEXT("created F_AlegreyaSC\n") : TEXT("FAILED to save F_AlegreyaSC\n");
        return Font;
    }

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
    UBorder* FramedPanel(UWidgetBlueprint& Blueprint)
    {
        UBorder* Edge = Panel(Blueprint, TEXT("Edge"), Bronze, 5.f);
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
}

FString USandboxUIGenLibrary::BuildHudWidgets()
{
    FString Report;
    SerifFont(Report);
    UWidgetBlueprint* Bars = FindOrCreate(TEXT("WBP_UnitBars"), USandboxBarsWidget::StaticClass(), [](UWidgetBlueprint& B)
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
    UWidgetBlueprint* Card = FindOrCreate(TEXT("WBP_UnitCard"), USandboxCardWidget::StaticClass(), [BarsClass](UWidgetBlueprint& B)
    {
        UBorder* Edge = FramedPanel(B);
        B.WidgetTree->RootWidget = Sized(B, TEXT("CardSize"), 260.f, 100.f, Edge);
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
        Title->AddChildToHorizontalBox(Text(B, TEXT("LabelText"), TEXT("IDLE x4"), 13))->SetVerticalAlignment(VAlign_Center);
        Column->AddChildToVerticalBox(Make<USandboxBarsWidget>(B, TEXT("Bars"), BarsClass));
        Column->AddChildToVerticalBox(Text(B, TEXT("HealthText"), TEXT("48 / 48"), 11));
    }, Report);

    UWidgetBlueprint* Order = FindOrCreate(TEXT("WBP_OrderButton"), USandboxOrderWidget::StaticClass(), [](UWidgetBlueprint& B)
    {
        UBorder* Edge = FramedPanel(B);
        B.WidgetTree->RootWidget = Sized(B, TEXT("ButtonSize"), 98.f, 158.f, Edge);
        UBorder* Frame = Panel(B, TEXT("Frame"), Dark, 4.f);
        Edge->AddChild(Frame);
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        Frame->AddChild(Box);
        UImage* Icon = Make<UImage>(B, TEXT("Icon"));
        Box->AddChildToVerticalBox(Sized(B, TEXT("IconSize"), 80.f, 80.f, Icon))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Text(B, TEXT("KeyText"), TEXT("Z"), 16))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Text(B, TEXT("NameText"), TEXT("Idle"), 14))->SetHorizontalAlignment(HAlign_Center);
    }, Report);

    UWidgetBlueprint* Overhead = FindOrCreate(TEXT("WBP_Overhead"), USandboxOverheadWidget::StaticClass(), [BarsClass](UWidgetBlueprint& B)
    {
        UVerticalBox* Box = Make<UVerticalBox>(B, TEXT("Box"));
        B.WidgetTree->RootWidget = Box;
        UImage* Emblem = Make<UImage>(B, TEXT("Emblem"));
        Box->AddChildToVerticalBox(Sized(B, TEXT("EmblemSize"), 36.f, 36.f, Emblem))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Text(B, TEXT("TagText"), TEXT("2 ATTACK"), 13))->SetHorizontalAlignment(HAlign_Center);
        Box->AddChildToVerticalBox(Sized(B, TEXT("BarsSize"), 110.f, 0.f, Make<USandboxBarsWidget>(B, TEXT("Bars"), BarsClass)));
    }, Report);

    UWidgetBlueprint* Minimap = FindOrCreate(TEXT("WBP_Minimap"), USandboxMinimapWidget::StaticClass(), [](UWidgetBlueprint& B)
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
    if (!Card || !Order || !Overhead || !Minimap) { return Report; }

    UClass* CardClass = Card->GeneratedClass;
    UClass* OrderClass = Order->GeneratedClass;
    UClass* MinimapClass = Minimap->GeneratedClass;
    const bool bNewHud = Load(TEXT("WBP_Hud")) == nullptr;
    UWidgetBlueprint* Hud = FindOrCreate(TEXT("WBP_Hud"), USandboxHudWidget::StaticClass(), [CardClass, OrderClass, MinimapClass](UWidgetBlueprint& B)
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
        USandboxCardWidget* Active = Make<USandboxCardWidget>(B, TEXT("ActiveCard"), CardClass);
        // Larger than the roster cards, growing from its bottom-left corner.
        Active->SetRenderTransformPivot(FVector2D(0.0, 1.0));
        Active->SetRenderScale(FVector2D(1.4, 1.4));
        Pin(Active, FVector2D(0, 1), FVector2D(24, -24));
        UHorizontalBox* Orders = Make<UHorizontalBox>(B, TEXT("Orders"));
        for (const TCHAR* Name : { TEXT("IdleOrder"), TEXT("DefendOrder"), TEXT("AttackOrder"), TEXT("FollowOrder"), TEXT("MoveOrder") })
        {
            Orders->AddChildToHorizontalBox(Make<USandboxOrderWidget>(B, Name, OrderClass))->SetPadding(FMargin(5.f, 0.f));
        }
        Pin(Orders, FVector2D(0.5, 1), FVector2D(0, -24));
        Pin(Make<USandboxMinimapWidget>(B, TEXT("Minimap"), MinimapClass), FVector2D(1, 1), FVector2D(-24, -24));
    }, Report);
    if (Hud && bNewHud)
    {
        USandboxHudWidget* Defaults = CastChecked<USandboxHudWidget>(Hud->GeneratedClass->GetDefaultObject());
        Defaults->CardClass = CardClass;
        Defaults->OverheadClass = Overhead->GeneratedClass;
        Report += Save(*Hud) ? TEXT("set WBP_Hud classes\n") : TEXT("FAILED to save WBP_Hud classes\n");
    }
    return Report;
}
