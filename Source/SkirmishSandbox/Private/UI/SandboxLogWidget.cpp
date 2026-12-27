#include "UI/SandboxLogWidget.h"
#include "Components/TextBlock.h"

void USandboxLogWidget::Show(float FightSeconds, const TArray<FString>& Lines)
{
    TimeText->SetText(FText::FromString(FString::Printf(TEXT("Fight  %ds"), FMath::FloorToInt32(FightSeconds))));
    LinesText->SetText(FText::FromString(FString::Join(Lines, TEXT("\n"))));
}
