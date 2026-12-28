#include "UI/SkirmishBuilderWidget.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "GameFramework/PlayerController.h"
#include "Player/SkirmishMenu.h"
#include "Army/ArmyRulesSettings.h"
#include "UI/SkirmishHudState.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

namespace
{
    FText BuilderText(const FString& Text) { return FText::FromString(Text); }

    bool WholeButton(const USkirmishButtonWidget* Button) { return Button && Button->IsComplete(); }
    bool Usable(const USkirmishButtonWidget* Button) { return Button->Button->GetIsEnabled(); }

    const TCHAR* Reason(EArmyAddResult Result)
    {
        switch (Result)
        {
        case EArmyAddResult::Ok: return TEXT("");
        case EArmyAddResult::NoFreeSlot: return TEXT("No free Group");
        case EArmyAddResult::OverBudget: return TEXT("Not enough points");
        default: return TEXT("Not available");
        }
    }

    ESkirmishPortrait PortraitOf(EArmyRole Role)
    {
        switch (Role)
        {
        case EArmyRole::Guards: return ESkirmishPortrait::Small;
        case EArmyRole::Brute: return ESkirmishPortrait::Large;
        case EArmyRole::Commander: return ESkirmishPortrait::Commander;
        default: return ESkirmishPortrait::Medium;
        }
    }

    FString StatsLine(const FArmyUnitType& Unit)
    {
        const FArmyStats& S = Unit.Stats;
        return FString::Printf(TEXT("Health %d, Melee %d, Ranged %d, Range %d, Defense %d, Speed %d, Sight %d"),
            S.Health, S.Melee, S.Ranged, S.Range, S.Defense, S.Speed, S.Sight);
    }
}

bool USkirmishBuilderRowWidget::IsComplete() const
{
    return Portrait && NameText && ReasonText && DetailText && CountText && WholeButton(RemoveButton) && WholeButton(AddButton);
}

bool USkirmishBuilderWidget::IsComplete() const
{
    return HeadingText && ArmyText && PointsText && PointsBar && SlotsText && CommanderText && UnitList && HintText
        && WholeButton(BackButton) && WholeButton(StartButton);
}

bool USkirmishBuilderWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    RowClass = LoadClass<USkirmishBuilderRowWidget>(nullptr, TEXT("/Game/UI/WBP_BuilderRow.WBP_BuilderRow_C"));
    HeadingText->SetText(BuilderText(TEXT("Build your team")));
    HintText->SetText(BuilderText(TEXT("1-9 add, Shift+1-9 remove, Backspace undo, Esc or B back")));
    BackButton->Setup(BuilderText(TEXT("Back")), ESkirmishButtonKind::Normal);
    StartButton->Setup(BuilderText(TEXT("Start match")), ESkirmishButtonKind::Primary);
    BackButton->OnPressed.BindUObject(this, &USkirmishBuilderWidget::HandleBack);
    StartButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->BuilderStart(); }
    });
    return bFirst;
}

void USkirmishBuilderWidget::ListUnits(const FArmyList& List)
{
    UnitList->ClearChildren();
    UnitRows.Reset();
    for (const FArmyUnitType* Offer : List.Offered())
    {
        const FArmyUnitType& Unit = *Offer;
        USkirmishBuilderRowWidget* Row = CreateWidget<USkirmishBuilderRowWidget>(this, RowClass);
        if (!Row || !Row->IsComplete()) { continue; }
        const FName Id = Unit.Id;
        Row->RemoveButton->Setup(BuilderText(TEXT("-")), ESkirmishButtonKind::Normal);
        Row->AddButton->Setup(BuilderText(TEXT("+")), ESkirmishButtonKind::Normal);
        Row->RemoveButton->OnPressed.BindWeakLambda(this, [this, Id]()
        {
            if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->BuilderRemove(Id); Refresh(); }
        });
        Row->AddButton->OnPressed.BindWeakLambda(this, [this, Id]()
        {
            if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->BuilderAdd(Id); Refresh(); }
        });
        UnitList->AddChild(Row);
        UnitRows.Add(Row);
    }
}

void USkirmishBuilderWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    Refresh();
}

void USkirmishBuilderWidget::Refresh()
{
    if (!Controller.IsValid() || !IsComplete() || !RowClass) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const FArmyTeam& Team = Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->GetTeam();
    const ESkirmishArmy Army = Team.Army;
    const FArmyList* List = Rules.FindList(Army);
    if (!List) { return; }
    if (ListedArmy != Army)
    {
        ListUnits(*List);
        ListedArmy = Army;
    }

    static const TCHAR* Armies[] = { TEXT("Dwarves"), TEXT("Orcs & Goblins"), TEXT("Elves") };
    ArmyText->SetText(BuilderText(Armies[static_cast<int32>(Army)]));
    const int32 Allowance = Team.Allowance(Rules);
    PointsText->SetText(BuilderText(FString::Printf(TEXT("Points left %d of %d"), Team.Remaining(Rules), Allowance)));
    PointsBar->SetPercent(Allowance > 0 ? FMath::Clamp(float(Team.Spent(Rules)) / Allowance, 0.f, 1.f) : 0.f);
    SlotsText->SetText(BuilderText(FString::Printf(TEXT("Groups %d / %d"), Team.NumGroups(), Rules.MaxGroups)));
    const FArmyUnitType* Commander = Rules.FindCommander(Army);
    CommanderText->SetText(BuilderText(Commander
        ? FString::Printf(TEXT("%s comes with the army. %s"), *Commander->Name, *StatsLine(*Commander)) : FString()));

    const TArray<const FArmyUnitType*> Offered = List->Offered();
    for (int32 i = 0; i < UnitRows.Num() && i < Offered.Num(); ++i)
    {
        USkirmishBuilderRowWidget& Row = *UnitRows[i];
        const FArmyUnitType& Unit = *Offered[i];
        Row.NameText->SetText(BuilderText(i < 9 ? FString::Printf(TEXT("%s (%d)"), *Unit.Name, i + 1) : Unit.Name));
        Row.DetailText->SetText(BuilderText(FString::Printf(TEXT("%d points. %s"), Unit.Cost, *StatsLine(Unit))));
        int32 Count = 0;
        for (const FName& Id : Team.Units) { Count += Id == Unit.Id; }
        Row.CountText->SetText(BuilderText(FString::FromInt(Count)));
        const EArmyAddResult Add = Team.CheckAdd(Rules, Unit.Id);
        Row.ReasonText->SetText(BuilderText(Reason(Add)));
        Row.AddButton->Button->SetIsEnabled(Add == EArmyAddResult::Ok);
        Row.RemoveButton->Button->SetIsEnabled(Count > 0);

        const FString Picture = PortraitTextureName(Army, PortraitOf(Unit.Role));
        if (Row.ShownPortrait != Picture)
        {
            Row.ShownPortrait = Picture;
            const FString Path = FString::Printf(TEXT("/Game/UI/Portraits/%s.%s"), *Picture, *Picture);
            if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
            {
                Row.Portrait->SetBrushFromTexture(Texture);
            }
        }
    }
    StartButton->Button->SetIsEnabled(Team.Validate(Rules));
    LinkButtons();
}

TArray<USkirmishButtonWidget*> USkirmishBuilderWidget::Grid() const
{
    TArray<USkirmishButtonWidget*> Buttons;
    for (const USkirmishBuilderRowWidget* Row : UnitRows) { Buttons.Append({ Row->RemoveButton, Row->AddButton }); }
    Buttons.Append({ BackButton, StartButton });
    return Buttons;
}

USkirmishButtonWidget* USkirmishBuilderWidget::Neighbour(USkirmishButtonWidget* From, EUINavigation Direction) const
{
    const auto Buttons = Grid();
    const int32 At = Buttons.IndexOfByKey(From);
    if (At == INDEX_NONE) { return From; }
    // The Unit rows are pairs; the last line runs Back, Start match.
    const int32 Bottom = UnitRows.Num();
    const int32 Line = FMath::Min(At / 2, Bottom), In = At - Line * 2;
    const auto Width = [](int32) { return 2; };
    if (Direction == EUINavigation::Left || Direction == EUINavigation::Right)
    {
        const int32 Step = Direction == EUINavigation::Left ? -1 : 1;
        for (int32 Next = In + Step; Next >= 0 && Next < Width(Line); Next += Step)
        {
            if (Usable(Buttons[Line * 2 + Next])) { return Buttons[Line * 2 + Next]; }
        }
        return From;
    }
    if (Direction != EUINavigation::Up && Direction != EUINavigation::Down) { return From; }
    const int32 Step = Direction == EUINavigation::Up ? -1 : 1;
    const int32 Column = In;
    for (int32 Next = Line + Step; Next >= 0 && Next <= Bottom; Next += Step)
    {
        // The same column when it can be pressed, else the other one of that line.
        for (const int32 Try : { Column, 1 - Column })
        {
            USkirmishButtonWidget* There = Buttons[Next * 2 + Try];
            if (Usable(There)) { return There; }
        }
    }
    return From;
}

void USkirmishBuilderWidget::LinkButtons()
{
    for (USkirmishButtonWidget* Button : Grid())
    {
        for (const EUINavigation Direction : { EUINavigation::Up, EUINavigation::Down, EUINavigation::Left, EUINavigation::Right })
        {
            Button->Button->SetNavigationRuleExplicit(Direction, Neighbour(Button, Direction)->Button);
        }
    }
}

USkirmishButtonWidget* USkirmishBuilderWidget::FocusAfter(const USkirmishButtonWidget* Lost) const
{
    // The other button of the same row first, then anything that can be removed.
    for (const USkirmishBuilderRowWidget* Row : UnitRows)
    {
        if (Lost == Row->AddButton && Usable(Row->RemoveButton)) { return Row->RemoveButton; }
        if (Lost == Row->RemoveButton && Usable(Row->AddButton)) { return Row->AddButton; }
    }
    for (const USkirmishBuilderRowWidget* Row : UnitRows)
    {
        if (Usable(Row->RemoveButton)) { return Row->RemoveButton; }
        if (Usable(Row->AddButton)) { return Row->AddButton; }
    }
    return BackButton;
}

void USkirmishBuilderWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (!IsComplete()) { return; }
    // A focused button can be switched off by what it just did.
    for (const USkirmishButtonWidget* Button : Grid())
    {
        if (!Usable(Button) && (Button->HasKeyboardFocus() || Button->HasFocusedDescendants()))
        {
            FocusAfter(Button)->Focus();
            break;
        }
    }
    // A row that takes focus is brought into the list's view.
    for (USkirmishBuilderRowWidget* Row : UnitRows)
    {
        if (Row->HasFocusedDescendants()) { UnitList->ScrollWidgetIntoView(Row, false); }
    }
}

bool USkirmishBuilderWidget::HandleKey(const FKey& Key, bool bShift)
{
    if (!Controller.IsValid()) { return false; }
    if (Key == EKeys::Gamepad_Special_Right)
    {
        Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->BuilderStart();
        return true;
    }
    const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
    const FArmyList* List = UArmyRulesSettings::GetRules().FindList(Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->GetTeam().Army);
    const TArray<const FArmyUnitType*> Offered = List ? List->Offered() : TArray<const FArmyUnitType*>();
    for (int32 i = 0; i < UE_ARRAY_COUNT(Numbers) && i < Offered.Num(); ++i)
    {
        if (Key != Numbers[i]) { continue; }
        if (bShift) { Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->BuilderRemove(Offered[i]->Id); }
        else { Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->BuilderAdd(Offered[i]->Id); }
        Refresh();
        return true;
    }
    if (Key == EKeys::BackSpace)
    {
        Controller->FindComponentByClass<USkirmishTeamBuilderComponent>()->BuilderRemoveLast();
        Refresh();
        return true;
    }
    return false;
}

FReply USkirmishBuilderWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    // One press, one change; a held Esc must not go on to leave the next screen too.
    if (Event.IsRepeat()) { return FReply::Handled(); }
    if (HandleKey(Event.GetKey(), Event.IsShiftDown())) { return FReply::Handled(); }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void USkirmishBuilderWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->MenuBack(); }
}

USkirmishButtonWidget* USkirmishBuilderWidget::DefaultFocus() const
{
    if (!IsComplete()) { return nullptr; }
    return Usable(StartButton) ? StartButton.Get() : BackButton.Get();
}
