#include "UI/SkirmishMatchScreens.h"
#include "Army/ArmyRules.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Match/SkirmishMatchComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishLinkComponent.h"

namespace
{
    FText Words(const TCHAR* Text) { return FText::FromString(Text); }

    bool Whole(const USkirmishButtonWidget* Button) { return Button && Button->IsComplete(); }
}

bool USkirmishArrangeWidget::IsComplete() const
{
    return EnemyText && Whole(StartButton) && Whole(BackButton);
}

bool USkirmishArrangeWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    StartButton->Setup(Words(TEXT("Start")), ESkirmishButtonKind::Primary);
    BackButton->Setup(Words(TEXT("Back")), ESkirmishButtonKind::Normal);
    StartButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishArrangeComponent>()->BeginMatch(); }
    });
    BackButton->OnPressed.BindWeakLambda(this, [this]() { HandleBack(); });
    return bFirst;
}

void USkirmishArrangeWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishArrangeComponent>()->LeaveArranging(); }
}

void USkirmishArrangeWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    if (!Controller.IsValid() || !EnemyText) { return; }
    const ESkirmishArmy Army = Controller->FindComponentByClass<USkirmishFlowComponent>()->GetEnemyArmy();
    EnemyText->SetText(FText::FromString(FString::Printf(TEXT("Enemy: %s"), ArmyDisplayName(Army))));
}

bool USkirmishResultWidget::IsComplete() const
{
    return HeadingText && NoteText && Whole(RematchButton) && Whole(NewMapButton) && Whole(MainMenuButton);
}

bool USkirmishResultWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    RematchButton->Setup(Words(TEXT("Rematch")), ESkirmishButtonKind::Primary);
    NewMapButton->Setup(Words(TEXT("New map")), ESkirmishButtonKind::Normal);
    MainMenuButton->Setup(Words(TEXT("Main menu")), ESkirmishButtonKind::Normal);
    RematchButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->Rematch(); }
    });
    NewMapButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->NewMap(); }
    });
    MainMenuButton->OnPressed.BindWeakLambda(this, [this]()
    {
        if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->EnterMainMenu(); }
    });
    return bFirst;
}

void USkirmishResultWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    if (!Controller.IsValid() || !HeadingText) { return; }
    const USkirmishMatchComponent& Match = *USkirmishMatchComponent::Find(Controller->GetWorld());
    const ESkirmishOutcome Outcome = SkirmishOutcomeFor(Match.GetOutcome(), Match.GetLocalSide());
    HeadingText->SetText(Words(Outcome == ESkirmishOutcome::FirstWins ? TEXT("Victory")
        : Outcome == ESkirmishOutcome::SecondWins ? TEXT("Defeat") : TEXT("Draw")));
    const bool bTwoPlayer = Controller->FindComponentByClass<USkirmishFlowComponent>()->IsTwoPlayer();
    // Alone a rematch has a new map anyway.
    NewMapButton->SetVisibility(bTwoPlayer ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    NoteText->SetVisibility(bTwoPlayer ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bTwoPlayer)
    {
        RematchButton->Setup(Words(TEXT("Swap ends")), ESkirmishButtonKind::Primary);
        ShowVotes();
    }
}

FString USkirmishResultWidget::VoteText(ESkirmishRematch Mine, ESkirmishRematch Theirs)
{
    if (Mine != ESkirmishRematch::None) { return TEXT("Waiting for the other player."); }
    return Theirs == ESkirmishRematch::Swap ? TEXT("The other player wants to swap ends.")
        : Theirs == ESkirmishRematch::NewMap ? TEXT("The other player wants a new map.") : TEXT("Play again?");
}

void USkirmishResultWidget::ShowVotes()
{
    const USkirmishVersusComponent* Versus = Controller.IsValid() ? USkirmishVersusComponent::Find(Controller->GetWorld()) : nullptr;
    if (!Versus || Versus->GetPhase() != ESkirmishPhase::Result) { return; }
    const int32 Me = Controller->FindComponentByClass<USkirmishLinkComponent>()->Player == 1 ? 1 : 0;
    const ESkirmishRematch Mine = Versus->GetVote(Me);
    NoteText->SetText(FText::FromString(VoteText(Mine, Versus->GetVote(1 - Me))));
    RematchButton->SetSelected(Mine == ESkirmishRematch::Swap);
    NewMapButton->SetSelected(Mine == ESkirmishRematch::NewMap);
}

void USkirmishResultWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    ShowVotes();
}

USkirmishButtonWidget* USkirmishResultWidget::DefaultFocus() const
{
    return RematchButton;
}
