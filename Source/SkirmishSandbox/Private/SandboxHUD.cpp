#include "SandboxHUD.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
#include "SandboxEnemy.h"
#include "EngineUtils.h"
#include "GeneratedMap.h"
#include "SkirmishTeamSettings.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"

namespace
{
    FLinearColor StanceColor(EDummyStance Stance)
    {
        switch (Stance)
        {
        case EDummyStance::Defend: return FLinearColor(.35f, .6f, 1.f);
        case EDummyStance::Attack: return FLinearColor(1.f, .35f, .3f);
        case EDummyStance::Follow: return FLinearColor(.5f, 1.f, .5f);
        default: return FLinearColor(.8f, .8f, .8f);
        }
    }
}

void ASandboxHUD::DrawHUD()
{
    Super::DrawHUD();
    const ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayerController());
    if (!Controller || !GEngine || !Canvas) { return; }
    if (Controller->IsInTeamBuilder()) { DrawTeamBuilder(*Controller); return; }
    BuilderButtons.Reset();
    DrawSquadStrip(*Controller);
    DrawOverheadLabels(*Controller);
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

// Bottom-left: one card per group (command selection) with its colour, number, size, headcount, total HP and stance.
// The active card is brighter and says YOU.
void ASandboxHUD::DrawSquadStrip(const ASandboxController& Controller)
{
    const float Gap = 6.f, Left = 24.f, CardH = 64.f, Top = Canvas->SizeY - 120.f;
    const int32 Count = FMath::Max(Controller.GetGroupCount(), 1);
    const float Available = Canvas->SizeX - 2.f * Left;
    const float CardW = FMath::Clamp((Available - Gap * (Count - 1)) / Count, 40.f, 190.f);
    const bool bWide = CardW >= 120.f;
    for (int32 Group = 0; Group < Controller.GetGroupCount(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = Controller.GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        const ASandboxDummy* Anchor = Members[0];
        int32 TotalHp = 0;
        for (const ASandboxDummy* Member : Members) { TotalHp += Member->GetHitPoints(); }
        const bool bActive = Group == Controller.GetActiveGroup();
        const float X = Left + Group * (CardW + Gap);
        DrawRect(FLinearColor(0.f, 0.f, 0.f, bActive ? 0.8f : 0.5f), X, Top, CardW, CardH);
        DrawRect(ASandboxDummy::SlotColor(Anchor->GetSlot()), X, Top, 6.f, CardH);
        DrawText(FString::Printf(TEXT("%d"), Group + 1), FLinearColor::White, X + 10.f, Top + 4.f, GEngine->GetMediumFont());
        DrawText(FString::Printf(TEXT("%s x%d"), ASandboxDummy::SizeLetter(Anchor->GetSize()), Members.Num()), FLinearColor(1.f, 1.f, 1.f, 0.7f), X + 10.f, Top + 24.f, GEngine->GetMediumFont());
        const FString StanceText = bActive ? FString(TEXT("YOU")) : FString(ASandboxDummy::StanceName(Anchor->GetStance()));
        const FLinearColor StanceTint = bActive ? FLinearColor::White : StanceColor(Anchor->GetStance());
        if (bWide)
        {
            DrawText(StanceText, StanceTint, X + 70.f, Top + 8.f, GEngine->GetMediumFont());
            DrawText(FString::Printf(TEXT("HP %d  Spd %.1f"), TotalHp, Anchor->GetStats().GetSpeedMetersPerSecond()),
                FLinearColor(1.f, 1.f, 1.f, 0.8f), X + 70.f, Top + 28.f, GEngine->GetSmallFont());
            if (bActive)
            {
                DrawText(ASandboxDummy::StanceName(Anchor->GetStance()), StanceColor(Anchor->GetStance()), X + 10.f, Top + 46.f, GEngine->GetSmallFont());
            }
            else if (Controller.IsInCommandGroup(Group))
            {
                DrawText(TEXT("SELECTED"), FLinearColor(1.f, .9f, .3f), X + 10.f, Top + 46.f, GEngine->GetSmallFont());
            }
        }
        else
        {
            const FString Letter = FString(ASandboxDummy::StanceName(Anchor->GetStance())).Left(1);
            DrawText(Letter, StanceTint, X + 26.f, Top + 24.f, GEngine->GetMediumFont());
            if (!bActive && Controller.IsInCommandGroup(Group))
            {
                DrawRect(FLinearColor(1.f, .9f, .3f), X + 6.f, Top, CardW - 6.f, 3.f);
            }
        }
        if (bActive) { DrawRect(FLinearColor::White, X, Top + CardH - 3.f, CardW, 3.f); }
    }
}

// Each enemy block shows its hit points above it.
static void DrawEnemyLabels(ASandboxHUD& Hud)
{
    UWorld* World = Hud.GetWorld();
    if (!World) { return; }
    for (TActorIterator<ASandboxEnemy> It(World); It; ++It)
    {
        const FVector Screen = Hud.Project(It->GetActorLocation() + FVector(0, 0, 100));
        if (Screen.Z <= 0.f) { continue; }
        const FString Label = FString::Printf(TEXT("%d / %d"), It->GetHitPoints(), It->GetMaxHitPoints());
        float W = 0.f, H = 0.f;
        Hud.GetTextSize(Label, W, H, GEngine->GetSmallFont());
        Hud.DrawText(Label, FLinearColor(1.f, .5f, .5f), Screen.X - W * 0.5f, Screen.Y, GEngine->GetSmallFont());
    }
}

// A stance tag floats above the anchor of each group the player is not controlling.
void ASandboxHUD::DrawOverheadLabels(const ASandboxController& Controller)
{
    DrawEnemyLabels(*this);
    for (int32 Group = 0; Group < Controller.GetGroupCount(); ++Group)
    {
        const ASandboxDummy* Anchor = Controller.GetGroupAnchor(Group);
        if (!Anchor || Group == Controller.GetActiveGroup()) { continue; }
        const FVector2D Screen = FVector2D(Project(Anchor->GetActorLocation() + FVector(0, 0, 150)));
        const FString Label = FString::Printf(TEXT("%d %s"), Group + 1, ASandboxDummy::StanceName(Anchor->GetStance()));
        float W = 0.f, H = 0.f;
        GetTextSize(Label, W, H, GEngine->GetSmallFont());
        DrawText(Label, StanceColor(Anchor->GetStance()), Screen.X - W * 0.5f, Screen.Y, GEngine->GetSmallFont());
    }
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
    DrawText(TEXT("WASD move   Mouse look   Space jump   Ctrl crouch   1-8 select group   Tab next group   Shift+1-8 select groups to command (Z/X/C/F/G reach only those)   B new team"),
        FLinearColor(1.f, 1.f, 1.f, 0.8f), 24.f, Canvas->SizeY - 44.f, GEngine->GetSmallFont());
    DrawText(TEXT("Z idle   X defend   C attack   F follow   G send group to crosshair"),
        FLinearColor(1.f, 1.f, 1.f, 0.8f), 24.f, Canvas->SizeY - 26.f, GEngine->GetSmallFont());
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
