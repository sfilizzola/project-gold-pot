#include "UI/SkirmishNetMenuWidgets.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IPAddress.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishNetwork.h"
#include "UI/SkirmishMenuStyle.h"

using namespace SkirmishMenu;

bool USkirmishHostWaitWidget::IsComplete() const
{
    return HeadingText && MessageText && AddressLabel && AddressText && HelpText && Whole(CancelButton);
}

bool USkirmishHostWaitWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(Words(TEXT("Host a match")));
    MessageText->SetText(Words(TEXT("Waiting for another player...")));
    AddressLabel->SetText(Words(TEXT("Your address")));
    HelpText->SetText(Words(TEXT("The other player picks Join and types it. Both computers must be on the same network.")));
    CancelButton->Setup(Words(TEXT("Cancel")), ESkirmishButtonKind::Normal);
    CancelButton->OnPressed.BindUObject(this, &USkirmishHostWaitWidget::HandleBack);
    return bFirst;
}

void USkirmishHostWaitWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    // The engine takes the next port when another game on this machine has the usual one.
    UNetDriver* Driver = GetWorld() ? GetWorld()->GetNetDriver() : nullptr;
    const TSharedPtr<const FInternetAddr> Bound = Driver ? Driver->GetLocalAddr() : nullptr;
    const int32 Port = Bound ? Bound->GetPort() : FURL::UrlConfig.DefaultPort;
    TArray<FString> Lines = SkirmishLocalAddresses();
    if (Port != FURL::UrlConfig.DefaultPort) { for (FString& Line : Lines) { Line += FString::Printf(TEXT(":%d"), Port); } }
    AddressText->SetText(FText::FromString(Lines.IsEmpty() ? FString(TEXT("No network found")) : FString::Join(Lines, TEXT("\n"))));
}

void USkirmishHostWaitWidget::Tell(const FString& Why)
{
    MessageText->SetText(FText::FromString(Why + TEXT(" Waiting for another player...")));
}

void USkirmishHostWaitWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->MenuBack(); }
}

bool USkirmishJoinWidget::IsComplete() const
{
    return HeadingText && AddressLabel && AddressBox && NoteText && Whole(BackButton) && Whole(JoinButton);
}

bool USkirmishJoinWidget::Initialize()
{
    const bool bFirst = Super::Initialize();
    if (!bFirst || !IsComplete()) { return bFirst; }
    HeadingText->SetText(Words(TEXT("Join a match")));
    AddressLabel->SetText(Words(TEXT("Host's address")));
    BackButton->Setup(Words(TEXT("Back")), ESkirmishButtonKind::Normal);
    JoinButton->Setup(Words(TEXT("Join")), ESkirmishButtonKind::Primary);
    BackButton->OnPressed.BindUObject(this, &USkirmishJoinWidget::HandleBack);
    JoinButton->OnPressed.BindUObject(this, &USkirmishJoinWidget::Join);
    AddressBox->OnTextCommitted.AddDynamic(this, &USkirmishJoinWidget::Typed);
    return bFirst;
}

void USkirmishJoinWidget::SetController(APlayerController* InController)
{
    Controller = InController;
    AddressBox->SetText(FText::FromString(SkirmishLastAddress()));
    Say(TEXT("The host's screen shows it."), false);
}

void USkirmishJoinWidget::Tell(const FString& Why) { Say(Why, true); }

void USkirmishJoinWidget::Say(const FString& Text, bool bError)
{
    NoteText->SetText(FText::FromString(Text));
    NoteText->SetColorAndOpacity(FSlateColor(bError ? SkirmishMenuStyle::Cream() : SkirmishMenuStyle::Muted()));
}

void USkirmishJoinWidget::Join()
{
    USkirmishFlowComponent* Flow = Controller.IsValid() ? Controller->FindComponentByClass<USkirmishFlowComponent>() : nullptr;
    if (!Flow || Flow->IsConnecting()) { return; }
    if (!Flow->JoinGame(AddressBox->GetText().ToString()))
    {
        Say(TEXT("Type the host's address, such as 192.168.1.20."), true);
        if (GetOwningLocalPlayer()) { AddressBox->SetKeyboardFocus(); }
        return;
    }
    Say(TEXT("Connecting..."), false);
    AddressBox->SetIsEnabled(false);
    JoinButton->Button->SetIsEnabled(false);
    BackButton->Focus();
}

void USkirmishJoinWidget::Typed(const FText& Text, ETextCommit::Type How)
{
    if (How == ETextCommit::OnEnter) { Join(); }
}

void USkirmishJoinWidget::HandleBack()
{
    if (Controller.IsValid()) { Controller->FindComponentByClass<USkirmishFlowComponent>()->MenuBack(); }
}

USkirmishButtonWidget* USkirmishJoinWidget::DefaultFocus() const
{
    return JoinButton->Button->GetIsEnabled() ? JoinButton : BackButton;
}
