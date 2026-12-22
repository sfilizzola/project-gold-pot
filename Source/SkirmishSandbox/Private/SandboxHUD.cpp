#include "SandboxHUD.h"
#include "SandboxCamera.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
#include "UI/SandboxHudWidgets.h"
#include "UI/SandboxHudState.h"
#include "Blueprint/UserWidget.h"
#include "GeneratedMap.h"
#include "SkirmishTeamSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

void ASandboxHUD::DrawHUD()
{
    Super::DrawHUD();
    const ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayerController());
    if (!Controller || !GEngine || !Canvas) { return; }
    ShowHudWidget(*Controller);
    if (Controller->IsInTeamBuilder()) { DrawTeamBuilder(*Controller); return; }
    BuilderButtons.Reset();
    DrawMoveMarkers(*Controller);
    DrawCrosshair();
    DrawHints();
    DrawMapSeed();
}

// Top right: the seed of the generated map, so a map can be asked for again with -SandboxSeed=.
void ASandboxHUD::DrawMapSeed()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return; }
    const FString Label = FString::Printf(TEXT("Map seed %d"), Map->GetPlan().Seed);
    float W = 0.f, H = 0.f;
    GetTextSize(Label, W, H, GEngine->GetMediumFont());
    DrawText(Label, FLinearColor::White, Canvas->SizeX - W - 24.f, 20.f, GEngine->GetMediumFont());
}

// The roster, orders, minimap and overhead bars are UMG; the canvas keeps the builder, flags, crosshair and hint.
void ASandboxHUD::ShowHudWidget(const ASandboxController& Controller)
{
    APlayerController* Player = GetOwningPlayerController();
    if (!HudWidget && !bTriedHudWidget && Player && Player->GetLocalPlayer())
    {
        bTriedHudWidget = true;
        if (UClass* Class = LoadClass<USandboxHudWidget>(nullptr, TEXT("/Game/UI/WBP_Hud.WBP_Hud_C")))
        {
            HudWidget = CreateWidget<USandboxHudWidget>(Player, Class);
        }
        if (HudWidget) { HudWidget->AddToViewport(); }
        else { UE_LOG(LogTemp, Warning, TEXT("SANDBOX_HUD /Game/UI/WBP_Hud is missing: run scripts/ue py scripts/create_hud_assets.py")); }
    }
    if (!HudWidget) { return; }
    const bool bShow = !Controller.IsInTeamBuilder();
    HudWidget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bShow && Player) { HudWidget->Refresh(BuildHudState(Controller), *Player); }
}

// A flag in the dummy's colour where it is heading, joined to the dummy by a thin line.
void ASandboxHUD::DrawMoveMarkers(const ASandboxController& Controller)
{
    for (const ASandboxDummy* Dummy : Controller.GetSquad())
    {
        if (!IsValid(Dummy) || !Dummy->HasMoveOrder()) { continue; }
        const FVector From = Project(Dummy->GetActorLocation());
        const FVector To = Project(Dummy->GetMoveGoal());
        if (To.Z <= 0.f) { continue; }   // behind the camera
        const FLinearColor Color = ASandboxDummy::SlotColor(Dummy->GetSlot());
        if (From.Z > 0.f) { DrawLine(From.X, From.Y, To.X, To.Y, FLinearColor(Color.R, Color.G, Color.B, 0.6f), 2.f); }
        DrawRect(Color, To.X - 7.f, To.Y - 7.f, 14.f, 14.f);
        DrawText(FString::Printf(TEXT("%d"), Dummy->GetSlot() + 1), FLinearColor::White, To.X - 4.f, To.Y - 28.f, GEngine->GetSmallFont());
    }
}

void ASandboxHUD::DrawCrosshair()
{
    const float X = Canvas->SizeX * 0.5f, Y = Canvas->SizeY * 0.5f;
    const FLinearColor Color(1.f, 1.f, 1.f, 0.7f);
    DrawLine(X - 8.f, Y, X + 8.f, Y, Color, 1.f);
    DrawLine(X, Y - 8.f, X, Y + 8.f, Color, 1.f);
}

void ASandboxHUD::DrawHints()
{
    const FString Hint = FString::Printf(TEXT("1-8 group   Tab / Shift+Tab cycle   %s tactical view   Wheel zoom   Middle click recentre   Shift+1-8 command   B new team"),
        USandboxCameraSettings::GetRules().bTacticalViewToggle ? TEXT("Q") : TEXT("Hold Q"));
    float W = 0.f, H = 0.f;
    GetTextSize(Hint, W, H, GEngine->GetSmallFont());
    DrawText(Hint, FLinearColor(1.f, 1.f, 1.f, 0.7f), (Canvas->SizeX - W) * 0.5f, 8.f, GEngine->GetSmallFont());
}

void ASandboxHUD::DrawButton(const FVector2D& Position, const FVector2D& Size, const FString& Label, bool bEnabled, EBuilderAction Action, ESkirmishSelectionType BuilderType)
{
    const FLinearColor Fill = bEnabled ? FLinearColor(.18f, .32f, .55f, 1.f) : FLinearColor(.15f, .15f, .15f, 1.f);
    DrawRect(Fill, Position.X, Position.Y, Size.X, Size.Y);
    float W = 0.f, H = 0.f;
    GetTextSize(Label, W, H, GEngine->GetMediumFont(), 1.2f);
    DrawText(Label, bEnabled ? FLinearColor::White : FLinearColor(1.f, 1.f, 1.f, 0.3f),
        Position.X + (Size.X - W) * 0.5f, Position.Y + (Size.Y - H) * 0.5f, GEngine->GetMediumFont(), 1.2f);
    if (bEnabled) { BuilderButtons.Add({ Position, Size, Action, BuilderType }); }
}

// The pre-match screen: a points budget, one row per size with - and + buttons, and a Start button.
void ASandboxHUD::DrawTeamBuilder(const ASandboxController& Controller)
{
    BuilderButtons.Reset();
    const FSkirmishRules& Rules = USkirmishTeamSettings::GetRules();
    const FSkirmishTeam& Team = Controller.GetTeam();

    const float PanelW = 860.f, PanelH = 560.f;
    const float X = (Canvas->SizeX - PanelW) * 0.5f, Y = FMath::Max(20.f, (Canvas->SizeY - PanelH) * 0.5f);
    DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.78f), X, Y, PanelW, PanelH);
    DrawText(TEXT("BUILD YOUR TEAM"), FLinearColor::White, X + 28.f, Y + 18.f, GEngine->GetLargeFont(), 1.6f);

    // Budget bar.
    const int32 Spent = Team.SpentPoints(Rules);
    const int32 Remaining = Team.RemainingPoints(Rules);
    DrawText(FString::Printf(TEXT("Points  %d / %d      remaining %d"), Spent, Rules.PointBudget, Remaining),
        FLinearColor(1.f, .9f, .5f), X + 28.f, Y + 70.f, GEngine->GetMediumFont(), 1.2f);
    const float BarW = PanelW - 56.f;
    DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.15f), X + 28.f, Y + 100.f, BarW, 10.f);
    if (Rules.PointBudget > 0)
    {
        DrawRect(FLinearColor(1.f, .75f, .2f), X + 28.f, Y + 100.f, BarW * FMath::Clamp(float(Spent) / Rules.PointBudget, 0.f, 1.f), 10.f);
    }

    DrawText(FString::Printf(TEXT("Command slots  %d / %d      characters %d"), Team.OccupiedSlots(Rules), Rules.MaxCommandSlots, Team.TotalCharacters(Rules)),
        FLinearColor(1.f, .9f, .5f), X + 28.f, Y + 116.f, GEngine->GetMediumFont(), 1.0f);

    // One row per selection type.
    const TCHAR* Names[SkirmishSelectionTypeCount] = { TEXT("SMALL GROUP"), TEXT("MEDIUM GROUP"), TEXT("LARGE UNIT"), TEXT("COMMANDER") };
    for (int32 i = 0; i < SkirmishSelectionTypeCount; ++i)
    {
        const ESkirmishSelectionType Type = static_cast<ESkirmishSelectionType>(i);
        const FSkirmishSelectionDefinition& Def = Rules.GetDefinition(Type);
        const FSkirmishCharacterStats& S = Def.Stats;
        const float RowY = Y + 148.f + i * 78.f;
        DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.06f), X + 20.f, RowY, PanelW - 40.f, 70.f);
        DrawText(FString::Printf(TEXT("%s  (%d)"), Names[i], i + 1), FLinearColor::White, X + 34.f, RowY + 8.f, GEngine->GetLargeFont(), 1.2f);
        DrawText(FString::Printf(TEXT("Cost %d   %d x %s   Body x%.1f"), Def.Cost, Def.CharacterCount, LexToString(S.Size), ASandboxDummy::ScaleForSize(S.Size)),
            FLinearColor(1.f, 1.f, 1.f, 0.85f), X + 34.f, RowY + 38.f, GEngine->GetSmallFont());
        DrawText(FString::Printf(TEXT("HP %d    Ranged %d    Melee %d    Defense %d    Speed %.1f m/s"),
            S.HitPoints, S.RangedAttack, S.MeleeAttack, S.Defense, S.GetSpeedMetersPerSecond()),
            FLinearColor(1.f, 1.f, 1.f, 0.85f), X + 34.f, RowY + 52.f, GEngine->GetSmallFont());
        const float ButtonsX = X + PanelW - 230.f;
        DrawButton(FVector2D(ButtonsX, RowY + 12.f), FVector2D(46.f, 46.f), TEXT("-"), Team.CountOf(Type) > 0, EBuilderAction::Remove, Type);
        DrawText(FString::Printf(TEXT("%d"), Team.CountOf(Type)), FLinearColor::White, ButtonsX + 70.f, RowY + 16.f, GEngine->GetLargeFont(), 1.6f);
        DrawButton(FVector2D(ButtonsX + 134.f, RowY + 12.f), FVector2D(46.f, 46.f), TEXT("+"), Team.CanAdd(Rules, Type), EBuilderAction::Add, Type);
    }

    // Summary and Start.
    const FString Summary = Team.Num() > 0
        ? FString::Printf(TEXT("Team: %s   (%d characters)"), *Team.ToString(), Team.TotalCharacters(Rules))
        : FString(TEXT("Team is empty. Add selections with + or keys 1-4."));
    DrawText(Summary, FLinearColor::White, X + 28.f, Y + PanelH - 74.f, GEngine->GetMediumFont(), 1.1f);
    DrawText(TEXT("1-4 add Small/Medium/Large/Commander   Shift+1-4 remove   Backspace undo   Enter start"),
        FLinearColor(1.f, 1.f, 1.f, 0.6f), X + 28.f, Y + PanelH - 40.f, GEngine->GetSmallFont());
    DrawButton(FVector2D(X + PanelW - 250.f, Y + PanelH - 70.f), FVector2D(222.f, 52.f), TEXT("START MATCH"), Team.Num() > 0, EBuilderAction::Start, ESkirmishSelectionType::SmallGroup);
}

bool ASandboxHUD::HandleBuilderClick(ASandboxController& Controller, const FVector2D& Position)
{
    for (const FBuilderButton& Button : BuilderButtons)
    {
        const bool bInside = Position.X >= Button.Position.X && Position.X <= Button.Position.X + Button.Size.X
            && Position.Y >= Button.Position.Y && Position.Y <= Button.Position.Y + Button.Size.Y;
        if (!bInside) { continue; }
        switch (Button.Action)
        {
        case EBuilderAction::Add: Controller.BuilderAdd(Button.BuilderType); break;
        case EBuilderAction::Remove: Controller.BuilderRemove(Button.BuilderType); break;
        case EBuilderAction::Start: Controller.BuilderStart(); break;
        }
        return true;
    }
    return false;
}
