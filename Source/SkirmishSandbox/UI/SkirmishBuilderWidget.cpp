#include "UI/SkirmishBuilderWidget.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Army/ArmyRules.h"
#include "Match/SkirmishVersusComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "GameFramework/PlayerController.h"
#include "Player/SkirmishMenu.h"
#include "Army/ArmyRulesSettings.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "UI/SkirmishBuilderDetails.h"
#include "UI/SkirmishHudState.h"
#include "UI/SkirmishHudWidgets.h"
#include "UI/SkirmishUnitArt.h"
#include "Misc/PackageName.h"
#include "Components/ProgressBar.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"

namespace
{
    const TCHAR* const BuilderKeys = TEXT("1-9 add, Shift+1-9 remove, Backspace undo, Esc or B back");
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
}

bool USkirmishBuilderRowWidget::IsComplete() const
{
    return WholeButton(NameButton) && ReasonText && CountText && WholeButton(RemoveButton) && WholeButton(AddButton);
}

bool USkirmishBuilderWidget::IsComplete() const
{
    return HeadingText && ArmyText && PointsText && PointsBar && SlotsText && WholeButton(CommanderButton) && UnitList
        && DetailPortrait && DetailRoleIcon && DetailNameText && DetailRoleText && DetailSummaryText && DetailValuesText && HintText
        && WholeButton(BackButton) && WholeButton(StartButton);
}

bool USkirmishBuilderWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    RowClass = LoadClass<USkirmishBuilderRowWidget>(nullptr, TEXT("/Game/UI/WBP_BuilderRow.WBP_BuilderRow_C"));
    HeadingText->SetText(BuilderText(TEXT("Build your team")));
    HintText->SetText(BuilderText(BuilderKeys));
    BackButton->Setup(BuilderText(TEXT("Back")), ESkirmishButtonKind::Normal);
    StartButton->Setup(BuilderText(TEXT("Start match")), ESkirmishButtonKind::Primary);
    CommanderButton->Setup(FText::GetEmpty(), ESkirmishButtonKind::Normal);
    CommanderButton->OnPressed.BindWeakLambda(this, [this]() { Select(CommanderId()); });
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
        Row->NameButton->Setup(FText::GetEmpty(), ESkirmishButtonKind::Normal);
        Row->NameButton->OnPressed.BindWeakLambda(this, [this, Id]() { Select(Id); });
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
    Selected = NAME_None;   // each visit starts at the first Unit
    Refresh();
    if (!Controller.IsValid() || !Controller->FindComponentByClass<USkirmishFlowComponent>()->IsTwoPlayer()) { return; }
    StartButton->Setup(BuilderText(TEXT("Ready")), ESkirmishButtonKind::Primary);
    ShowWaiting();
}

void USkirmishBuilderWidget::ShowWaiting()
{
    const USkirmishVersusComponent* Versus = Controller.IsValid() ? USkirmishVersusComponent::Find(Controller->GetWorld()) : nullptr;
    if (!Versus || Versus->GetPhase() != ESkirmishPhase::Choosing) { return; }
    const int32 Me = Controller->FindComponentByClass<USkirmishLinkComponent>()->GetSeat();
    HintText->SetText(BuilderText(Versus->HasSubmitted(Me) ? TEXT("Waiting for the other player. Changed your team? Press Ready again.")
        : Versus->HasSubmitted(1 - Me) ? TEXT("The other player is ready.") : BuilderKeys));
    StartButton->SetSelected(Versus->HasSubmitted(Me));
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
        Selected = NAME_None;
    }

    ArmyText->SetText(BuilderText(ArmyDisplayName(Army)));
    const int32 Allowance = Team.Allowance(Rules);
    PointsText->SetText(BuilderText(FString::Printf(TEXT("Points left %d of %d"), Team.Remaining(Rules), Allowance)));
    PointsBar->SetPercent(Allowance > 0 ? FMath::Clamp(float(Team.Spent(Rules)) / Allowance, 0.f, 1.f) : 0.f);
    SlotsText->SetText(BuilderText(FString::Printf(TEXT("Groups %d / %d"), Team.NumGroups(), Rules.MaxGroups)));
    const FArmyUnitType* Commander = Rules.FindCommander(Army);
    CommanderButton->Label->SetText(BuilderText(Commander ? Commander->Name + TEXT(" comes with the army") : FString()));

    const TArray<const FArmyUnitType*> Offered = List->Offered();
    for (int32 i = 0; i < UnitRows.Num() && i < Offered.Num(); ++i)
    {
        USkirmishBuilderRowWidget& Row = *UnitRows[i];
        const FArmyUnitType& Unit = *Offered[i];
        Row.NameButton->Label->SetText(BuilderText(i < 9 ? FString::Printf(TEXT("%s (%d)"), *Unit.Name, i + 1) : Unit.Name));
        int32 Count = 0;
        for (const FName& Id : Team.Units) { Count += Id == Unit.Id; }
        Row.CountText->SetText(BuilderText(FString::FromInt(Count)));
        const EArmyAddResult Add = Team.CheckAdd(Rules, Unit.Id);
        Row.ReasonText->SetText(BuilderText(Reason(Add)));
        Row.AddButton->Button->SetIsEnabled(Add == EArmyAddResult::Ok);
        Row.RemoveButton->Button->SetIsEnabled(Count > 0);
    }
    if (Selected.IsNone() && Offered.Num() > 0) { Selected = Offered[0]->Id; }
    MarkSelected();
    StartButton->Button->SetIsEnabled(Team.Validate(Rules));
    LinkButtons();
}

FName USkirmishBuilderWidget::CommanderId() const
{
    const FArmyUnitType* Commander = ListedArmy ? UArmyRulesSettings::GetRules().FindCommander(*ListedArmy) : nullptr;
    return Commander ? Commander->Id : NAME_None;
}

void USkirmishBuilderWidget::Select(FName Unit)
{
    const FArmyList* List = ListedArmy ? UArmyRulesSettings::GetRules().FindList(*ListedArmy) : nullptr;
    if (!List) { return; }
    const bool bKnown = Unit == CommanderId()
        || List->Offered().ContainsByPredicate([Unit](const FArmyUnitType* Offer) { return Offer->Id == Unit; });
    if (!bKnown) { return; }
    Selected = Unit;
    MarkSelected();
}

void USkirmishBuilderWidget::MarkSelected()
{
    const FArmyList* List = ListedArmy ? UArmyRulesSettings::GetRules().FindList(*ListedArmy) : nullptr;
    if (!List) { return; }
    const TArray<const FArmyUnitType*> Offered = List->Offered();
    for (int32 i = 0; i < UnitRows.Num() && i < Offered.Num(); ++i)
    {
        UnitRows[i]->NameButton->SetSelected(Offered[i]->Id == Selected);
    }
    CommanderButton->SetSelected(Selected == CommanderId());
    ShowDetail();
}

void USkirmishBuilderWidget::ShowDetail()
{
    if (!ListedArmy) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const bool bCommander = Selected == CommanderId();
    const FArmyUnitType* Unit = bCommander ? Rules.FindCommander(*ListedArmy) : Rules.FindUnit(*ListedArmy, Selected);
    if (!Unit) { return; }
    const FSkirmishUnitFacts Facts = UnitFacts(*Unit, *ListedArmy, Rules);

    DetailNameText->SetText(BuilderText(Facts.Name));
    DetailRoleText->SetText(BuilderText(RoleDisplayName(Facts.Role)));
    DetailSummaryText->SetText(BuilderText(Facts.Summary));
    SetOptionalTexture(*DetailRoleIcon, TEXT("Icons"), RoleIconName(Facts.Role));
    const FString Own = UnitPortraitName(*ListedArmy, Facts.Id);
    const bool bOwn = FPackageName::DoesPackageExist(TEXT("/Game/UI/Portraits/") + Own);
    SetOptionalTexture(*DetailPortrait, bOwn ? TEXT("Portraits") : TEXT("Emblems"), bOwn ? Own : EmblemTextureName(*ListedArmy, false));

    const auto Number = [](double Value) { return FText::AsNumber(Value, &FNumberFormattingOptions::DefaultNoGrouping()); };
    TArray<FText> Lines;
    Lines.Add(bCommander ? NSLOCTEXT("Builder", "Free", "Comes with the army")
        : FText::Format(NSLOCTEXT("Builder", "Cost", "{0} points"), Number(Facts.Cost)));
    Lines.Add(FText::Format(NSLOCTEXT("Builder", "Health", "{0} HP shared"), Number(Facts.Health)));
    Lines.Add(FText::Format(NSLOCTEXT("Builder", "Defense", "{0}% defense"), Number(Facts.DefensePercent)));
    Lines.Add(FText::Format(NSLOCTEXT("Builder", "Melee", "{0} melee"), Number(Facts.Melee)));
    Lines.Add(Facts.Shot > 0 ? FText::Format(NSLOCTEXT("Builder", "Shot", "{0} ranged at {1} m"), Number(Facts.Shot), Number(Facts.RangeM))
        : NSLOCTEXT("Builder", "NoShot", "No ranged attack"));
    Lines.Add(FText::Format(NSLOCTEXT("Builder", "Speed", "{0} m/s"), Number(Facts.SpeedMs)));
    Lines.Add(FText::Format(NSLOCTEXT("Builder", "Sight", "{0} m sight"), Number(Facts.SightM)));
    const FText Rate = FText::Format(NSLOCTEXT("Builder", "Rate", "{0} s a blow"), Number(Facts.BlowSeconds));
    // Two to a line so the panel fits 720p.
    const auto Pair = [](const FText& A, const FText& B) { return FText::Format(INVTEXT("{0}  \u00B7  {1}"), A, B); };
    DetailValuesText->SetText(FText::Join(FText::FromString(TEXT("\n")), TArray<FText>{
        Pair(Lines[0], Lines[1]), Pair(Lines[2], Rate), Pair(Lines[3], Lines[4]), Pair(Lines[5], Lines[6]) }));
}

TArray<TArray<USkirmishButtonWidget*>> USkirmishBuilderWidget::Lines() const
{
    TArray<TArray<USkirmishButtonWidget*>> Out;
    Out.Add({ CommanderButton });
    for (const USkirmishBuilderRowWidget* Row : UnitRows) { Out.Add({ Row->NameButton, Row->RemoveButton, Row->AddButton }); }
    Out.Add({ BackButton, StartButton });
    return Out;
}

USkirmishButtonWidget* USkirmishBuilderWidget::Neighbour(USkirmishButtonWidget* From, EUINavigation Direction) const
{
    const auto All = Lines();
    int32 Line = 0, In = INDEX_NONE;
    for (; Line < All.Num(); ++Line)
    {
        In = All[Line].IndexOfByKey(From);
        if (In != INDEX_NONE) { break; }
    }
    if (In == INDEX_NONE) { return From; }
    if (Direction == EUINavigation::Left || Direction == EUINavigation::Right)
    {
        const int32 Step = Direction == EUINavigation::Left ? -1 : 1;
        for (int32 Next = In + Step; All[Line].IsValidIndex(Next); Next += Step)
        {
            if (Usable(All[Line][Next])) { return All[Line][Next]; }
        }
        return From;
    }
    if (Direction != EUINavigation::Up && Direction != EUINavigation::Down) { return From; }
    const int32 Next = Line + (Direction == EUINavigation::Up ? -1 : 1);
    if (!All.IsValidIndex(Next)) { return From; }
    // Columns are name, -, +; Back stands under the names and Start match under the +.
    const int32 Column = Line == All.Num() - 1 ? In * 2 : In;
    const int32 There = Next == All.Num() - 1 ? (Column > 0 ? 1 : 0) : FMath::Min(Column, All[Next].Num() - 1);
    // A line's first button is never switched off.
    return Usable(All[Next][There]) ? All[Next][There] : All[Next][0];
}

void USkirmishBuilderWidget::LinkButtons()
{
    for (const TArray<USkirmishButtonWidget*>& Line : Lines())
    {
        for (USkirmishButtonWidget* Button : Line)
        {
            for (const EUINavigation Direction : { EUINavigation::Up, EUINavigation::Down, EUINavigation::Left, EUINavigation::Right })
            {
                Button->Button->SetNavigationRuleExplicit(Direction, Neighbour(Button, Direction)->Button);
            }
        }
    }
}

USkirmishButtonWidget* USkirmishBuilderWidget::FocusAfter(const USkirmishButtonWidget* Lost) const
{
    // Stay on the same row: its other button, else its name.
    for (const USkirmishBuilderRowWidget* Row : UnitRows)
    {
        if (Lost == Row->AddButton) { return Usable(Row->RemoveButton) ? Row->RemoveButton : Row->NameButton; }
        if (Lost == Row->RemoveButton) { return Usable(Row->AddButton) ? Row->AddButton : Row->NameButton; }
    }
    return BackButton;
}

void USkirmishBuilderWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (!IsComplete()) { return; }
    ShowWaiting();
    // A focused button can be switched off by what it just did.
    for (const TArray<USkirmishButtonWidget*>& Line : Lines())
    {
        for (const USkirmishButtonWidget* Button : Line)
        {
            if (!Usable(Button) && (Button->HasKeyboardFocus() || Button->HasFocusedDescendants())) { FocusAfter(Button)->Focus(); }
        }
    }
    // Where focus arrives is what is looked at, and a row is brought into the list's view.
    UUserWidget* Focused = CommanderButton->HasFocusedDescendants() ? CommanderButton.Get() : nullptr;
    FName Unit = Focused ? CommanderId() : NAME_None;
    const FArmyList* List = ListedArmy ? UArmyRulesSettings::GetRules().FindList(*ListedArmy) : nullptr;
    const TArray<const FArmyUnitType*> Offered = List ? List->Offered() : TArray<const FArmyUnitType*>();
    for (int32 i = 0; i < UnitRows.Num() && i < Offered.Num(); ++i)
    {
        if (!UnitRows[i]->HasFocusedDescendants()) { continue; }
        Focused = UnitRows[i];
        Unit = Offered[i]->Id;
    }
    // Only on arrival: every frame would pull the list back from the wheel.
    if (Focused && FocusedRow != Focused)
    {
        if (Focused != CommanderButton) { UnitList->ScrollWidgetIntoView(Focused, false); }
        Select(Unit);
    }
    FocusedRow = Focused;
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
