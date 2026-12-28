#include "UI/SkirmishIntelWidgets.h"
#include "UI/SkirmishHudWidgets.h"
#include "UI/SkirmishMenuStyle.h"
#include "UI/SkirmishUnitArt.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
    // The reasons one blow gives, said from your side of it.
    void AddReasons(TArray<FString>& Out, const FSkirmishBlowContext& Blow, const TCHAR* Behind, const TCHAR* Flank, const TCHAR* High)
    {
        if (!Blow.bContact && !Blow.bInRange) { return; }
        if (Blow.Side == ESkirmishSide::Behind) { Out.Add(Behind); }
        if (Blow.Side == ESkirmishSide::Side) { Out.Add(Flank); }
        if (Blow.bHigherGround) { Out.Add(High); }
    }
}

void USkirmishAlertLineWidget::Show(const FSkirmishAlertEntry& Alert, bool bLatest)
{
    const bool bGood = Alert.Kind == ESkirmishAlert::EnemyDestroyed || Alert.Kind == ESkirmishAlert::Sighted;
    Frame->SetBrushColor(bGood ? SkirmishMenuStyle::Enamel() : SkirmishMenuStyle::Danger());
    LineText->SetText(FText::FromString(bLatest ? Alert.Text + TEXT("    Z: look") : Alert.Text));
}

void USkirmishEnemyRowWidget::Show(const FSkirmishEnemyView& Enemy)
{
    NameText->SetText(FText::FromString(Enemy.Name));
    Bars->Show(float(Enemy.HitPoints) / FMath::Max(Enemy.MaxHitPoints, 1), true);
    const FString Icon = RoleIconName(Enemy.Role);
    if (ShownRole == Icon) { return; }
    ShownRole = Icon;
    SetOptionalTexture(*RoleIcon, TEXT("Icons"), Icon);
}

void USkirmishEnemyListWidget::Refresh(const FSkirmishHudState& State)
{
    int32 Used = 0;
    for (const FSkirmishEnemyView& Enemy : State.Enemies)
    {
        if (State.bSandbox || Enemy.bHidden) { continue; }
        if (!Pool.IsValidIndex(Used))
        {
            USkirmishEnemyRowWidget* Row = RowClass ? CreateWidget<USkirmishEnemyRowWidget>(this, RowClass) : nullptr;
            if (!Row) { break; }
            Rows->AddChildToVerticalBox(Row)->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
            Pool.Add(Row);
        }
        Pool[Used]->SetVisibility(ESlateVisibility::HitTestInvisible);
        Pool[Used++]->Show(Enemy);
    }
    for (int32 i = Used; i < Pool.Num(); ++i) { Pool[i]->SetVisibility(ESlateVisibility::Collapsed); }
    SetVisibility(Used > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void USkirmishForecastWidget::Show(const TOptional<FSkirmishForecastView>& Forecast)
{
    SetVisibility(Forecast ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (!Forecast) { return; }
    TitleText->SetText(FText::FromString(Forecast->Mine + TEXT(" \u2192 ") + Forecast->Theirs));

    const FSkirmishForecast& Fight = Forecast->Forecast;
    const TCHAR* Verdict = TEXT("Cannot hurt it");
    FLinearColor Colour = SkirmishMenuStyle::Muted();
    if (Fight.Result == ESkirmishForecast::Win)
    {
        Verdict = Fight.bBarely ? TEXT("You barely win") : TEXT("You win");
        Colour = SkirmishMenuStyle::Gold();
    }
    else if (Fight.Result == ESkirmishForecast::Lose)
    {
        Verdict = Fight.bBarely ? TEXT("You barely lose") : TEXT("You lose");
        Colour = FLinearColor(0.9f, 0.12f, 0.08f);
    }
    else if (Fight.Result == ESkirmishForecast::BothFall) { Verdict = TEXT("Both fall"); }
    VerdictText->SetText(FText::FromString(Verdict));
    VerdictText->SetColorAndOpacity(FSlateColor(Colour));

    TArray<FString> Reasons;
    const FSkirmishBlowContext& Mine = Forecast->MyBlow;
    const FSkirmishBlowContext& Theirs = Forecast->TheirBlow;
    AddReasons(Reasons, Mine, TEXT("Attacking from behind"), TEXT("Attacking from the side"), TEXT("You have high ground"));
    AddReasons(Reasons, Theirs, TEXT("Attacked from behind"), TEXT("Attacked from the side"), TEXT("They have high ground"));
    // Trees shelter only against a shot.
    if (Mine.bInRange && Mine.bTargetInTrees) { Reasons.Add(TEXT("They are in cover")); }
    if (Theirs.bInRange && Theirs.bTargetInTrees) { Reasons.Add(TEXT("You are in cover")); }
    ReasonsText->SetText(FText::FromString(FString::Join(Reasons, TEXT("\n"))));
    ReasonsText->SetVisibility(Reasons.Num() > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    NoteText->SetText(FText::FromString(TEXT("One on one")));
}
