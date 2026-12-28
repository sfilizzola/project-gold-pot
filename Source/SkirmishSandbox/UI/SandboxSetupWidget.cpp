#include "UI/SandboxSetupWidget.h"
#include "Army/ArmyRulesSettings.h"
#include "Player/SandboxController.h"
#include "Sandbox/SandboxUnitTest.h"
#include "Components/TextBlock.h"

namespace
{
    const TCHAR* ArmyName(ESandboxArmy Army)
    {
        return Army == ESandboxArmy::Elves ? TEXT("Elves") : Army == ESandboxArmy::OrcsAndGoblins ? TEXT("Orcs & Goblins") : TEXT("Dwarves");
    }
}

bool USandboxSetupWidget::IsComplete() const
{
    const USandboxButtonWidget* Buttons[] = { ArmyButton, UnitButton, FoeArmyButton, FoeUnitButton, FoesButton, MovesButton,
        AttacksButton, ControlButton, BackButton, StartButton };
    for (const USandboxButtonWidget* Button : Buttons) { if (!Button || !Button->IsComplete()) { return false; } }
    return HeadingText != nullptr;
}

bool USandboxSetupWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(FText::FromString(TEXT("Sandbox")));
    const TPair<USandboxButtonWidget*, ESandboxField> Fields[] = {
        { ArmyButton, ESandboxField::Army }, { UnitButton, ESandboxField::Unit },
        { FoeArmyButton, ESandboxField::FoeArmy }, { FoeUnitButton, ESandboxField::FoeUnit },
        { FoesButton, ESandboxField::Foes }, { MovesButton, ESandboxField::Moves },
        { AttacksButton, ESandboxField::Attacks }, { ControlButton, ESandboxField::Control } };
    for (const TPair<USandboxButtonWidget*, ESandboxField>& Field : Fields)
    {
        Field.Key->Setup(FText::GetEmpty(), ESandboxButtonKind::Normal);
        Field.Key->OnPressed.BindUObject(this, &USandboxSetupWidget::Cycle, Field.Value);
    }
    BackButton->Setup(FText::FromString(TEXT("Back")), ESandboxButtonKind::Normal);
    StartButton->Setup(FText::FromString(TEXT("Start")), ESandboxButtonKind::Primary);
    BackButton->OnPressed.BindUObject(this, &USandboxSetupWidget::HandleBack);
    StartButton->OnPressed.BindWeakLambda(this, [this]()
    {
        // A copy: starting the fight stores the picks over themselves.
        if (Controller.IsValid()) { Controller->StartSandboxTest(FSandboxTestSetup(Controller->GetSandboxSetup())); }
    });
    return bFirst;
}

void USandboxSetupWidget::SetController(ASandboxController* InController)
{
    Controller = InController;
    Refresh();
}

void USandboxSetupWidget::Cycle(ESandboxField Field)
{
    if (!Controller.IsValid()) { return; }
    FSandboxTestSetup Picks = Controller->GetSandboxSetup();
    CycleSandboxSetup(Picks, Field, 1, UArmyRulesSettings::GetRules());
    Controller->SetSandboxSetup(Picks);
    Refresh();
}

void USandboxSetupWidget::Refresh()
{
    if (!Controller.IsValid() || !IsComplete()) { return; }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const FSandboxTestSetup& Picks = Controller->GetSandboxSetup();
    const auto Show = [](USandboxButtonWidget& Button, const FString& Value) { Button.Label->SetText(FText::FromString(Value)); };
    const auto Unit = [&Rules](ESandboxArmy Army, FName Id)
    {
        const FArmyUnitType* Found = SandboxFindUnit(Rules, Army, Id);
        return Found ? Found->Name : Id.ToString();
    };
    const TCHAR* Moves[] = { TEXT("Random"), TEXT("No"), TEXT("Patrol"), TEXT("Advance") };
    const TCHAR* Attacks[] = { TEXT("Random"), TEXT("Yes"), TEXT("No") };
    Show(*ArmyButton, ArmyName(Picks.Army));
    Show(*UnitButton, Unit(Picks.Army, Picks.Unit));
    Show(*FoeArmyButton, Picks.FoeArmy.IsSet() ? ArmyName(Picks.FoeArmy.GetValue()) : TEXT("Random"));
    Show(*FoeUnitButton, Picks.FoeArmy.IsSet() && !Picks.FoeUnit.IsNone() ? Unit(Picks.FoeArmy.GetValue(), Picks.FoeUnit) : FString(TEXT("Any")));
    Show(*FoesButton, Picks.Foes > 0 ? FString::FromInt(Picks.Foes) : FString(TEXT("Random")));
    Show(*MovesButton, Moves[static_cast<int32>(Picks.Moves)]);
    Show(*AttacksButton, Attacks[static_cast<int32>(Picks.Attacks)]);
    Show(*ControlButton, Picks.bReleased ? TEXT("On its own") : TEXT("You"));
}

void USandboxSetupWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->MenuBack(); }
}

USandboxButtonWidget* USandboxSetupWidget::DefaultFocus() const
{
    return StartButton;
}
