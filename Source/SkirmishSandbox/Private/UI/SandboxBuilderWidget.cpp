#include "UI/SandboxBuilderWidget.h"
#include "SandboxController.h"
#include "SandboxMenu.h"
#include "SkirmishTeam.h"
#include "UI/SandboxHudState.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

namespace
{
    FText BuilderText(const FString& Text) { return FText::FromString(Text); }

    bool WholeButton(const USandboxButtonWidget* Button) { return Button && Button->IsComplete(); }
    bool Usable(const USandboxButtonWidget* Button) { return Button->Button->GetIsEnabled(); }

    const TCHAR* Reason(ESkirmishAddResult Result)
    {
        switch (Result)
        {
        case ESkirmishAddResult::Ok: return TEXT("");
        case ESkirmishAddResult::SecondCommander: return TEXT("Only one Commander");
        case ESkirmishAddResult::NoFreeSlot: return TEXT("No free slot");
        case ESkirmishAddResult::OverBudget: return TEXT("Not enough points");
        default: return TEXT("Not available");
        }
    }
}

bool USandboxBuilderRowWidget::IsComplete() const
{
    return Portrait && NameText && ReasonText && DetailText && CountText && WholeButton(RemoveButton) && WholeButton(AddButton);
}

bool USandboxBuilderWidget::IsComplete() const
{
    for (const USandboxBuilderRowWidget* Row : Rows())
    {
        if (!Row || !Row->IsComplete()) { return false; }
    }
    return HeadingText && ArmyText && PointsText && PointsBar && SlotsText && HintText && EnemyText && WholeButton(BackButton) && WholeButton(StartButton)
        && WholeButton(PreviousEnemyButton) && WholeButton(NextEnemyButton);
}

TArray<USandboxBuilderRowWidget*, TInlineAllocator<SkirmishSelectionTypeCount>> USandboxBuilderWidget::Rows() const
{
    return { SmallRow, MediumRow, LargeRow, CommanderRow };
}

bool USandboxBuilderWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(BuilderText(TEXT("Build your team")));
    HintText->SetText(BuilderText(TEXT("1-4 add, Shift+1-4 remove, Backspace undo, Esc or B back")));
    BackButton->Setup(BuilderText(TEXT("Back")), ESandboxButtonKind::Normal);
    StartButton->Setup(BuilderText(TEXT("Start match")), ESandboxButtonKind::Primary);
    PreviousEnemyButton->Setup(BuilderText(TEXT("<")), ESandboxButtonKind::Normal);
    NextEnemyButton->Setup(BuilderText(TEXT(">")), ESandboxButtonKind::Normal);
    PreviousEnemyButton->OnPressed.BindUObject(this, &USandboxBuilderWidget::StepEnemyMix, -1);
    NextEnemyButton->OnPressed.BindUObject(this, &USandboxBuilderWidget::StepEnemyMix, 1);
    BackButton->OnPressed.BindUObject(this, &USandboxBuilderWidget::HandleBack);
    StartButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->BuilderStart(); }
    });
    const auto AllRows = Rows();
    for (int32 i = 0; i < AllRows.Num(); ++i)
    {
        const ESkirmishSelectionType Type = static_cast<ESkirmishSelectionType>(i);
        AllRows[i]->RemoveButton->Setup(BuilderText(TEXT("-")), ESandboxButtonKind::Normal);
        AllRows[i]->AddButton->Setup(BuilderText(TEXT("+")), ESandboxButtonKind::Normal);
        AllRows[i]->RemoveButton->OnPressed.BindWeakLambda(this, [this, Type]()
        {
            if (Controller.IsValid()) { Controller->BuilderRemove(Type); Refresh(); }
        });
        AllRows[i]->AddButton->OnPressed.BindWeakLambda(this, [this, Type]()
        {
            if (Controller.IsValid()) { Controller->BuilderAdd(Type); Refresh(); }
        });
    }
    return bFirst;
}

void USandboxBuilderWidget::SetController(ASandboxController* InController)
{
    Controller = InController;
    Refresh();
}

void USandboxBuilderWidget::Refresh()
{
    if (!Controller.IsValid() || !IsComplete()) { return; }
    const FSkirmishRules Rules = Controller->GetTeamRules();
    const FSkirmishTeam& Team = Controller->GetTeam();
    const ESandboxArmy Army = Controller->GetArmy();

    static const TCHAR* Armies[] = { TEXT("Dwarves"), TEXT("Orcs & Goblins"), TEXT("Elves") };
    ArmyText->SetText(BuilderText(Armies[static_cast<int32>(Army)]));
    const int32 Spent = Team.SpentPoints(Rules);
    PointsText->SetText(BuilderText(FString::Printf(TEXT("Points %d / %d"), Spent, Rules.PointBudget)));
    PointsBar->SetPercent(Rules.PointBudget > 0 ? FMath::Clamp(float(Spent) / Rules.PointBudget, 0.f, 1.f) : 0.f);
    const int32 Characters = Team.TotalCharacters(Rules);
    SlotsText->SetText(BuilderText(FString::Printf(TEXT("Command slots %d / %d, %d character%s"),
        Team.OccupiedSlots(Rules), Rules.MaxCommandSlots, Characters, Characters == 1 ? TEXT("") : TEXT("s"))));

    static const TCHAR* Names[] = { TEXT("Small group"), TEXT("Medium group"), TEXT("Large unit"), TEXT("Commander") };
    static const TCHAR* Sizes[] = { TEXT("Small"), TEXT("Medium"), TEXT("Large") };
    const auto AllRows = Rows();
    for (int32 i = 0; i < AllRows.Num(); ++i)
    {
        USandboxBuilderRowWidget& Row = *AllRows[i];
        const ESkirmishSelectionType Type = static_cast<ESkirmishSelectionType>(i);
        const FSkirmishSelectionDefinition& Def = Rules.GetDefinition(Type);
        const FSkirmishCharacterStats& Stats = Def.Stats;
        const bool bBerserkers = Controller->UsesBerserkers(Type);
        Row.NameText->SetText(BuilderText(FString::Printf(TEXT("%s (%d)"), bBerserkers ? TEXT("Berserkers") : Names[i], i + 1)));
        Row.DetailText->SetText(BuilderText(FString::Printf(TEXT("%d points, %d x %s, HP %d, Ranged %d, Melee %d, Defense %d, %.1f m/s"),
            Def.Cost, Def.CharacterCount, Sizes[static_cast<int32>(Stats.Size)], Stats.HitPoints, Stats.RangedAttack,
            Stats.MeleeAttack, Stats.Defense, Stats.GetSpeedMetersPerSecond())));
        Row.CountText->SetText(BuilderText(FString::FromInt(Team.CountOf(Type))));
        const ESkirmishAddResult Add = Team.CheckAdd(Rules, Type);
        const bool bMissing = Type == ESkirmishSelectionType::Commander && Team.CommanderCount() == 0 && Add == ESkirmishAddResult::Ok;
        Row.ReasonText->SetText(BuilderText(bMissing ? TEXT("Needed to start") : Reason(Add)));
        Row.AddButton->Button->SetIsEnabled(Add == ESkirmishAddResult::Ok);
        Row.RemoveButton->Button->SetIsEnabled(Team.CountOf(Type) > 0);

        // The row types are in the order of the portraits.
        const FString Picture = PortraitTextureName(Army, static_cast<ESandboxPortrait>(i));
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
    // In the order of EEnemyMix.
    static const TCHAR* Mixes[] = { TEXT("Mixed"), TEXT("Stopped"), TEXT("Stopped, fighting"), TEXT("Moving"), TEXT("Moving, fighting") };
    EnemyText->SetText(BuilderText(Mixes[static_cast<int32>(Controller->GetEnemyMix())]));
    StartButton->Button->SetIsEnabled(Team.HasExactlyOneCommander());
    LinkButtons();
}

TArray<USandboxButtonWidget*, TInlineAllocator<12>> USandboxBuilderWidget::Grid() const
{
    TArray<USandboxButtonWidget*, TInlineAllocator<12>> Buttons;
    for (const USandboxBuilderRowWidget* Row : Rows()) { Buttons.Append({ Row->RemoveButton, Row->AddButton }); }
    Buttons.Append({ BackButton, PreviousEnemyButton, NextEnemyButton, StartButton });
    return Buttons;
}

USandboxButtonWidget* USandboxBuilderWidget::Neighbour(USandboxButtonWidget* From, EUINavigation Direction) const
{
    const auto Buttons = Grid();
    const int32 At = Buttons.IndexOfByKey(From);
    if (At == INDEX_NONE) { return From; }
    // The selection rows are pairs; the last line runs Back, the enemy arrows, Start match.
    constexpr int32 Bottom = SkirmishSelectionTypeCount;
    const int32 Line = FMath::Min(At / 2, Bottom), In = At - Line * 2;
    const auto Width = [](int32 Of) { return Of == Bottom ? 4 : 2; };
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
    // Left or right half. In the last line that is Back and < against > and Start match.
    const int32 Column = Line == Bottom ? In / 2 : In;
    for (int32 Next = Line + Step; Next >= 0 && Next <= Bottom; Next += Step)
    {
        // The same column when it can be pressed, else the other one of that line. Down to the last line lands on its ends.
        for (const int32 Try : { Column, 1 - Column })
        {
            USandboxButtonWidget* There = Buttons[Next * 2 + (Next == Bottom ? Try * 3 : Try)];
            if (Usable(There)) { return There; }
        }
    }
    return From;
}

void USandboxBuilderWidget::StepEnemyMix(int32 Step)
{
    if (!Controller.IsValid()) { return; }
    const int32 Count = static_cast<int32>(EEnemyMix::MovingFighting) + 1;
    Controller->BuilderSetEnemyMix(static_cast<EEnemyMix>((static_cast<int32>(Controller->GetEnemyMix()) + Step + Count) % Count));
    Refresh();
}

void USandboxBuilderWidget::LinkButtons()
{
    for (USandboxButtonWidget* Button : Grid())
    {
        for (const EUINavigation Direction : { EUINavigation::Up, EUINavigation::Down, EUINavigation::Left, EUINavigation::Right })
        {
            Button->Button->SetNavigationRuleExplicit(Direction, Neighbour(Button, Direction)->Button);
        }
    }
}

USandboxButtonWidget* USandboxBuilderWidget::FocusAfter(const USandboxButtonWidget* Lost) const
{
    const auto AllRows = Rows();
    // The other button of the same row first, then anything that can be removed.
    for (const USandboxBuilderRowWidget* Row : AllRows)
    {
        if (Lost == Row->AddButton && Usable(Row->RemoveButton)) { return Row->RemoveButton; }
        if (Lost == Row->RemoveButton && Usable(Row->AddButton)) { return Row->AddButton; }
    }
    for (const USandboxBuilderRowWidget* Row : AllRows)
    {
        if (Usable(Row->RemoveButton)) { return Row->RemoveButton; }
        if (Usable(Row->AddButton)) { return Row->AddButton; }
    }
    return BackButton;
}

void USandboxBuilderWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    if (!IsComplete()) { return; }
    // A focused button can be switched off by what it just did.
    for (const USandboxButtonWidget* Button : Grid())
    {
        if (!Usable(Button) && (Button->HasKeyboardFocus() || Button->HasFocusedDescendants()))
        {
            FocusAfter(Button)->Focus();
            break;
        }
    }
}

bool USandboxBuilderWidget::HandleKey(const FKey& Key, bool bShift)
{
    if (!Controller.IsValid()) { return false; }
    if (Key == EKeys::Gamepad_Special_Right)
    {
        Controller->BuilderStart();
        return true;
    }
    const FKey Numbers[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four };
    for (int32 i = 0; i < SkirmishSelectionTypeCount; ++i)
    {
        if (Key != Numbers[i]) { continue; }
        const ESkirmishSelectionType Type = static_cast<ESkirmishSelectionType>(i);
        if (bShift) { Controller->BuilderRemove(Type); }
        else { Controller->BuilderAdd(Type); }
        Refresh();
        return true;
    }
    if (Key == EKeys::BackSpace)
    {
        Controller->BuilderRemoveLast();
        Refresh();
        return true;
    }
    return false;
}

FReply USandboxBuilderWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
    // One press, one change; a held Esc must not go on to leave the next screen too.
    if (Event.IsRepeat()) { return FReply::Handled(); }
    if (HandleKey(Event.GetKey(), Event.IsShiftDown())) { return FReply::Handled(); }
    return Super::NativeOnKeyDown(Geometry, Event);
}

void USandboxBuilderWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->MenuBack(); }
}

USandboxButtonWidget* USandboxBuilderWidget::DefaultFocus() const
{
    if (!IsComplete()) { return nullptr; }
    return Usable(StartButton) ? StartButton.Get() : BackButton.Get();
}
