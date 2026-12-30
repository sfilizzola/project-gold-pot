#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/SkirmishHudState.h"
#include "UI/SkirmishMenuStyle.h"
#include "SkirmishHudWidgets.generated.h"

class UBorder;
class UCanvasPanel;
class UImage;
class UProgressBar;
class UTextBlock;
class UTexture2D;
class UVerticalBox;

// Base classes of the WBP_* assets in /Game/UI. C++ fills in the data; layout, fonts and brushes are the designer's.
// A BindWidget member must exist in the widget blueprint under the same name.

// Art from /Game/UI/<Folder> on an image; a missing texture hides it.
SKIRMISHSANDBOX_API void SetOptionalTexture(class UImage& Image, const FString& Folder, const FString& Name);

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishBarsWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // An enemy bar is health only, in its own colour.
    void Show(float HealthFraction, bool bEnemy = false);

    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor HealthColor = FLinearColor(0.12f, 0.62f, 0.04f);
    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor EnemyHealthColor = FLinearColor(0.75f, 0.03f, 0.02f);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> HealthBar;
};

// A group on the roster, and the larger card of the controlled group.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishCardWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Show(const FSkirmishGroupView& Group, ESkirmishArmy Army);
    // A Group with nobody left keeps its place, grayed.
    void ShowFallen(const FSkirmishFallenView& Group, ESkirmishArmy Army);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Frame;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NumberText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> RoleIcon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> StateText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Portrait;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishBarsWidget> Bars;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> OrderIcon;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> DistanceText;
    // Beside the card, each only while it is so.
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> HoldFireChip;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> ConcealedChip;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> UnderFireChip;

    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor FrameColor = FLinearColor(0.012f, 0.01f, 0.008f, 0.85f);
    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor ActiveColor = FLinearColor(0.22f, 0.13f, 0.02f, 0.95f);
    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor CommandedColor = FLinearColor(0.02f, 0.09f, 0.22f, 0.95f);

private:
    void ShowFace(ESkirmishArmy Army, FName Unit, ESkirmishPortrait Fallback);
    void ShowRole(EArmyRole Role);

    FString ShownUnit;
    FString ShownIcon;
    FString ShownRole;
};

// One order button: its key, its name and an icon from /Game/UI/Icons when there is one.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishOrderWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Show(ESkirmishOrder Order, const FSkirmishOrderView& View, ESkirmishOrderBarState BarState, bool bGamepad = false);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Frame;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> KeyText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> NameText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Icon;

    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor FrameColor = FLinearColor(0.012f, 0.01f, 0.008f, 0.85f);
    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor CurrentColor = FLinearColor(0.45f, 0.26f, 0.03f, 0.95f);
    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor SelectedFrameColor = SkirmishMenuStyle::Raised();   // while Groups are selected
    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor ArmedColor = SkirmishMenuStyle::Gold();             // the order waiting

private:
    bool bSetUp = false;
};

// The bars over a group's or an enemy's head.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishOverheadWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // The plate in the side's colour, with the Role's icon.
    void ShowSide(bool bEnemy, EArmyRole Role);
    void ShowAlerts(bool bUnderFire, bool bHoldFire, bool bConcealed);
    // The tag and alerts alone, without plate and bars.
    void ShowBrief(bool bBrief);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TagText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishBarsWidget> Bars;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> HoldFireChip;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> ConcealedChip;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> UnderFireChip;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Plate;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> RoleIcon;

private:
    FString ShownRole;
};

// A small plate on the world: where a group is bound, where a group off the screen is, or where a scout met the enemy.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishMarkerWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    // The group's number and order. ArrowDegrees (clockwise from right) adds an arrow, for a group off the screen, and
    // with it whether the group is under fire.
    void ShowGroup(const FSkirmishGroupView& Group, TOptional<float> ArrowDegrees);
    void ShowSighting(const FSkirmishSightingView& Sighting);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> Frame;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Arrow;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LabelText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> Icon;

    UPROPERTY(EditAnywhere, Category = "HUD") FLinearColor FrameColor = FLinearColor(0.012f, 0.01f, 0.008f, 0.85f);

private:
    FString ShownIcon;
};

struct FSkirmishMinimapMarker
{
    FVector2D At;      // 0..1
    FLinearColor Color;
    float Size;
    bool bHollow = false;
    FString Label;     // a Group's number beside its dot
};

// The generated map from above with a dot per group and per enemy.
UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishMinimapWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Refresh(const FSkirmishHudState& State);
    // The plan's picture alone, for choosing a map before a match.
    void ShowMapOnly(bool bTurned = false);
    const TArray<FSkirmishMinimapMarker>& GetMarkers() const { return Markers; }
    // The groups' ways to where they are bound, 0..1.
    const TArray<TArray<FVector2D>>& GetRoutes() const { return Routes; }
    // The pixels of the map now shown, gray included.
    const TArray<FColor>& GetPicture() const { return Picture; }

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UImage> MapImage;

protected:
    virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const override;

private:
    TArray<FSkirmishMinimapMarker> Markers;
    TArray<TArray<FVector2D>> Routes;
    UPROPERTY(Transient) TObjectPtr<UTexture2D> MapTexture;
    int32 MapSeed = 0;
    int32 MapAttempt = -1;
    // The map without gray, and what is shown.
    TArray<FColor> PlainPicture;
    TArray<FColor> Picture;
    // What the gray was last drawn from.
    bool bShaded = false;
    bool bPictureTurned = false;
    uint32 ShadedMatch = 0;
    uint32 ShadedRevision = 0;
    double ShadedAt = 0.0;
    // Scouted is null for the plain map.
    void UpdatePicture(const class AGeneratedMap* Map, const FScoutedGround* Scouted, bool bTurned);
    void SendPicture();
};

UCLASS(Abstract)
class SKIRMISHSANDBOX_API USkirmishHudWidget : public UUserWidget
{
    GENERATED_BODY()

public:
    void Refresh(const FSkirmishHudState& State, APlayerController& Player);

    UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> Roster;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishOrderWidget> ChargeOrder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> OrderTitleBar;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> OrderTitleText;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishOrderWidget> AttackOrder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishOrderWidget> FollowOrder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishOrderWidget> MoveOrder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishOrderWidget> ScoutOrder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishOrderWidget> StopOrder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishOrderWidget> HoldFireOrder;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> Alerts;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UWidget> OrderBar;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<class USkirmishEnemyListWidget> EnemyList;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<class USkirmishForecastWidget> Forecast;
    UPROPERTY(EditAnywhere, Category = "HUD") TSubclassOf<class USkirmishAlertLineWidget> AlertClass;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<USkirmishMinimapWidget> Minimap;
    UPROPERTY(meta = (BindWidget)) TObjectPtr<UCanvasPanel> OverheadLayer;

    UPROPERTY(EditAnywhere, Category = "HUD") TSubclassOf<USkirmishCardWidget> CardClass;
    UPROPERTY(EditAnywhere, Category = "HUD") TSubclassOf<USkirmishOverheadWidget> OverheadClass;
    UPROPERTY(EditAnywhere, Category = "HUD") TSubclassOf<USkirmishMarkerWidget> MarkerClass;
    // Groups further than this from the unit you control get a tag without bars; their cards have the rest.
    UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0)) float GroupBarRangeM = 40.f;
    // Arrows to groups off the screen keep this far from its edges, clear of the cards, hints and order bar.
    UPROPERTY(EditAnywhere, Category = "HUD") FMargin ArrowInset = FMargin(420.f, 190.f, 340.f, 240.f);
    // Enemy blocks further than this from the camera get no overhead bar.
    UPROPERTY(EditAnywhere, Category = "HUD", meta = (ClampMin = 0)) float EnemyBarRangeCm = 6000.f;

private:
    UPROPERTY(Transient) TArray<TObjectPtr<USkirmishCardWidget>> Cards;
    UPROPERTY(Transient) TArray<TObjectPtr<class USkirmishAlertLineWidget>> AlertLines;
    UPROPERTY(Transient) TArray<TObjectPtr<USkirmishOverheadWidget>> Overheads;
    UPROPERTY(Transient) TArray<TObjectPtr<USkirmishMarkerWidget>> Markers;
    // What each frame has put on the overhead layer so far, which later marks keep clear of.
    TArray<FBox2D> Taken;
    void RefreshOverheads(const FSkirmishHudState& State, APlayerController& Player);
    // Destinations and sightings, then arrows to groups off the screen. Used counts the markers taken this frame.
    void RefreshPlaces(const FSkirmishHudState& State, APlayerController& Player, int32& Used);
    void RefreshArrows(const FSkirmishHudState& State, APlayerController& Player, int32& Used);
};
