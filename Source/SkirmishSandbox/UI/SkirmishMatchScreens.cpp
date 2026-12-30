#include "UI/SkirmishMatchScreens.h"
#include "Army/ArmyRules.h"
#include "Components/TextBlock.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "Match/SkirmishMatchComponent.h"
#include "Match/SkirmishVersusComponent.h"
#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishLinkComponent.h"

using namespace SkirmishMenu;

bool USkirmishArrangeWidget::IsComplete() const
{
    return EnemyText && NoteText && Whole(StartButton) && Whole(BackButton);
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
    const bool bTwoPlayer = Controller->FindComponentByClass<USkirmishFlowComponent>()->IsTwoPlayer();
    NoteText->SetVisibility(bTwoPlayer ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (!bTwoPlayer) { return; }
    StartButton->Setup(Words(TEXT("Ready")), ESkirmishButtonKind::Primary);
    BackButton->Setup(Words(TEXT("Menu")), ESkirmishButtonKind::Normal);
    ShowNote();
}

FString USkirmishArrangeWidget::NoteFor(float SecondsLeft, bool bMeReady, bool bOtherReady)
{
    // A hair less: the end is kept in a float, and 90.001 is not 91.
    const int32 Left = FMath::Max(0, FMath::CeilToInt32(SecondsLeft - 0.01f));
    return FString::Printf(TEXT("Starts in %d:%02d.%s"), Left / 60, Left % 60, bMeReady ? TEXT(" Waiting for the other player.")
        : bOtherReady ? TEXT(" The other player is ready.") : TEXT(""));
}

void USkirmishArrangeWidget::ShowNote()
{
    const USkirmishVersusComponent* Versus = Controller.IsValid() ? USkirmishVersusComponent::Find(Controller->GetWorld()) : nullptr;
    if (!Versus || Versus->GetPhase() != ESkirmishPhase::Arranging) { return; }
    if (Versus->IsAway())
    {
        const int32 Left = FMath::Max(0, FMath::CeilToInt(Versus->GetAwayUntil() - Controller->GetWorld()->GetRealTimeSeconds()));
        NoteText->SetText(FText::FromString(FString::Printf(TEXT("Connection lost — waiting for the other player... (%d s)"), Left)));
        StartButton->Button->SetIsEnabled(false);
        return;
    }
    StartButton->Button->SetIsEnabled(true);
    const int32 Me = Controller->FindComponentByClass<USkirmishLinkComponent>()->GetSeat();
    const double Now = Controller->GetWorld()->GetGameState()->GetServerWorldTimeSeconds();
    NoteText->SetText(FText::FromString(NoteFor(static_cast<float>(Versus->GetArrangeEndsAt() - Now), Versus->IsReady(Me), Versus->IsReady(1 - Me))));
    StartButton->SetSelected(Versus->IsReady(Me));
}

void USkirmishArrangeWidget::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
    Super::NativeTick(Geometry, DeltaTime);
    ShowNote();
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
    const int32 Me = Controller->FindComponentByClass<USkirmishLinkComponent>()->GetSeat();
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
