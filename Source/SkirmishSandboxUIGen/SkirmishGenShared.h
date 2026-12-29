#pragma once

// What the three widget generators share.
#include "UI/SkirmishBuilderWidget.h"
#include "UI/SkirmishHudWidgets.h"
#include "UI/SkirmishIntelWidgets.h"
#include "UI/SandboxLogWidget.h"
#include "UI/SkirmishMenuStyle.h"
#include "UI/SkirmishMatchScreens.h"
#include "UI/SkirmishMenuWidgets.h"
#include "UI/SkirmishNetMenuWidgets.h"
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
#include "Components/EditableTextBox.h"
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

class UFont;

namespace SkirmishGen
{
    inline const FLinearColor Dark(0.012f, 0.01f, 0.008f, 0.85f);

    inline const FLinearColor Bronze(0.29f, 0.17f, 0.05f, 1.f);

    inline const FLinearColor Light(0.9f, 0.82f, 0.62f, 1.f);

    template <class T>
    T* Make(UWidgetBlueprint& Blueprint, const TCHAR* Name, UClass* Class = T::StaticClass())
    {
        T* Widget = Blueprint.WidgetTree->ConstructWidget<T>(Class, FName(Name));
        Blueprint.OnVariableAdded(Widget->GetFName());
        return Widget;
    }

    namespace Menu = SkirmishMenuStyle;

    UTexture2D* Art(const TCHAR* Folder, const TCHAR* Name);

    // A runtime font made from an imported face; created once. Null without the face: the engine font stays.
    UFont* FontFrom(const TCHAR* Name, const TCHAR* FaceName, const TCHAR* Typeface, FString& Report);

    // Display headings and actions.
    UFont* SerifFont(FString& Report);

    // Messages and values.
    UFont* BodyFont(FString& Report);

    UTextBlock* Text(UWidgetBlueprint& Blueprint, const TCHAR* Name, const TCHAR* Sample, int32 Size);

    UBorder* Panel(UWidgetBlueprint& Blueprint, const TCHAR* Name, const FLinearColor& Color, float Padding);

    // The outer panel: the bronze 9-slice frame when imported, else a flat bronze border.
    UBorder* FramedPanel(UWidgetBlueprint& Blueprint, const TCHAR* Name = TEXT("Edge"));

    USizeBox* Sized(UWidgetBlueprint& Blueprint, const TCHAR* Name, float Width, float Height, UWidget* Child);

    UWidgetBlueprint* Load(const FString& Name);

    bool Save(UWidgetBlueprint& Blueprint);

    // Returns the existing blueprint untouched, or creates one, lets Fill build its tree, compiles and saves it.
    UWidgetBlueprint* FindOrCreate(const TCHAR* Name, UClass* Parent, TFunctionRef<void(UWidgetBlueprint&)> Fill, FString& Report);

    UTextBlock* MenuText(UWidgetBlueprint& Blueprint, const TCHAR* Name, const TCHAR* Sample, float ReferencePixels,
        const FLinearColor& Color, bool bBody = false);

    // A plain coloured rectangle.
    UImage* Block(UWidgetBlueprint& Blueprint, const TCHAR* Name, const FLinearColor& Color, float Width, float Height);

    void Stack(UVerticalBox& Box, UWidget* Child, float Below, EHorizontalAlignment Align = HAlign_Fill);

    // The rule under a heading, with its diamond.
    UOverlay* Rule(UWidgetBlueprint& Blueprint, const TCHAR* Name);

    // The outer panel of a screen or popup: the frame, 32 px to the content.
    // Prefix tells the panels of a screen with several apart.
    UBorder* MenuPanel(UWidgetBlueprint& Blueprint, const FString& Prefix = FString());

    bool HudAssets(FString& Report);
    bool MenuAssets(FString& Report);
    bool BuilderAssets(UClass* ButtonClass, FString& Report);
}
