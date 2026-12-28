#include "SkirmishGenShared.h"

namespace SkirmishGen
{
    UTexture2D* Art(const TCHAR* Folder, const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/UI/%s/%s.%s"), Folder, Name, Name);
        return LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    UFont* FontFrom(const TCHAR* Name, const TCHAR* FaceName, const TCHAR* Typeface, FString& Report)
    {
        const FString Path = FString::Printf(TEXT("/Game/UI/Fonts/%s.%s"), Name, Name);
        if (UFont* Existing = LoadObject<UFont>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
    { return Existing; }
        const FString FacePath = FString::Printf(TEXT("/Game/UI/Fonts/%s.%s"), FaceName, FaceName);
        UFontFace* Face = LoadObject<UFontFace>(nullptr, *FacePath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Face)
    { return nullptr; }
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

    UFont* SerifFont(FString& Report)
    { return FontFrom(TEXT("F_AlegreyaSC"), TEXT("AlegreyaSC-Bold"), TEXT("Bold"), Report); }

    UFont* BodyFont(FString& Report)
    { return FontFrom(TEXT("F_Alegreya"), TEXT("Alegreya-Variable"), TEXT("Regular"), Report); }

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

    UBorder* FramedPanel(UWidgetBlueprint& Blueprint, const TCHAR* Name)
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
        if (Width > 0.f)
    { Box->SetWidthOverride(Width); }
        if (Height > 0.f)
    { Box->SetHeightOverride(Height); }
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
        if (!Blueprint)
    { Report += FString::Printf(TEXT("FAILED to create %s\n"), Name); return nullptr; }
        Fill(*Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        FAssetRegistryModule::AssetCreated(Blueprint);
        const bool bSaved = Blueprint->Status != BS_Error && Save(*Blueprint);
        Report += FString::Printf(TEXT("%s %s\n"), bSaved ? TEXT("created") : TEXT("FAILED to save"), Name);
        return Blueprint;
    }

    UTextBlock* MenuText(UWidgetBlueprint& Blueprint, const TCHAR* Name, const TCHAR* Sample, float ReferencePixels,
        const FLinearColor& Color, bool bBody)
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

    UImage* Block(UWidgetBlueprint& Blueprint, const TCHAR* Name, const FLinearColor& Color, float Width, float Height)
    {
        UImage* Image = Make<UImage>(Blueprint, Name);
        FSlateBrush Brush;
        Brush.TintColor = FSlateColor(Color);
        Brush.ImageSize = FVector2D(Width, Height);
        Image->SetBrush(Brush);
        return Image;
    }

    void Stack(UVerticalBox& Box, UWidget* Child, float Below, EHorizontalAlignment Align)
    {
        UVerticalBoxSlot* BoxSlot = Box.AddChildToVerticalBox(Child);
        BoxSlot->SetPadding(FMargin(0.f, 0.f, 0.f, Below));
        BoxSlot->SetHorizontalAlignment(Align);
    }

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

    UBorder* MenuPanel(UWidgetBlueprint& Blueprint, const FString& Prefix)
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
}
