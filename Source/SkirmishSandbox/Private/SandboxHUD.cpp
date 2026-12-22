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
#include "SandboxEnemy.h"
#include "Components/CapsuleComponent.h"

void ASandboxHUD::DrawHUD()
{
    Super::DrawHUD();
    const ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayerController());
    if (!Controller || !GEngine || !Canvas) { return; }
    ShowHudWidget(*Controller);
    if (Controller->IsInTeamBuilder()) { DrawTeamBuilder(*Controller); return; }
    BuilderButtons.Reset();
    if (Controller->GetStep() != ESandboxStep::Match) { return; }   // the menus are widgets
    DrawOrderMarks(*Controller);
    DrawPlacement(*Controller);
    DrawMoveMarkers(*Controller);
    DrawCrosshair();
    DrawOrderPrompt(*Controller);
    DrawWheel(*Controller);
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
    const bool bShow = Controller.GetStep() == ESandboxStep::Match;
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

void ASandboxHUD::DrawOrderMarks(const ASandboxController& Controller)
{
    // A loop of Points corners on the ground round At: many make a ring, four a diamond.
    const auto Loop = [this](const FVector& At, float Radius, int32 Points, const FLinearColor& Color, float Thickness)
    {
        FVector Last = FVector::ZeroVector;
        for (int32 i = 0; i <= Points; ++i)
        {
            const float Angle = 2.f * PI * i / Points;
            const FVector Screen = Project(At + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Radius);
            if (i > 0 && Screen.Z > 0.f && Last.Z > 0.f) { DrawLine(Last.X, Last.Y, Screen.X, Screen.Y, Color, Thickness); }
            Last = Screen;
        }
    };
    const auto Feet = [](const ASandboxDummy& Dummy)
    {
        return Dummy.GetActorLocation() - FVector(0.f, 0.f, Dummy.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 4.f);
    };
    const TArray<int32> Recipients = Controller.GetRecipients();
    for (int32 Group = 0; Group < Controller.GetGroupCount(); ++Group)
    {
        const TArray<ASandboxDummy*> Members = Controller.GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        const bool bActive = Group == Controller.GetActiveGroup();
        const bool bChosen = Recipients.Contains(Group);
        for (const ASandboxDummy* Member : Members)
        {
            const float Radius = Member->GetCapsuleComponent()->GetScaledCapsuleRadius() * 1.5f;
            if (bActive) { Loop(Feet(*Member), Radius, 4, FLinearColor::White, 2.f); }
            else if (bChosen) { Loop(Feet(*Member), Radius, 20, FLinearColor(0.2f, 0.7f, 1.f), 2.f); }
        }
        const int32 Leader = Controller.GetFollowLeader(Group);
        const ASandboxDummy* Ahead = Controller.GetGroupAnchor(Leader);
        if (bChosen && Ahead && Members[0]->GetStance() == EDummyStance::Follow)
        {
            const FVector From = Project(Feet(*Members[0])), To = Project(Feet(*Ahead));
            if (From.Z > 0.f && To.Z > 0.f) { DrawLine(From.X, From.Y, To.X, To.Y, FLinearColor(0.2f, 0.7f, 1.f, 0.5f), 1.f); }
        }
        if (const ASandboxEnemy* Target = Members[0]->GetPriorityTarget())
        {
            const FVector Above = Project(Target->GetActorLocation() + FVector(0.f, 0.f, ASandboxEnemy::BlockSizeCm));
            if (Above.Z > 0.f) { DrawText(FString::Printf(TEXT("X %d"), Group + 1), FLinearColor(1.f, 0.6f, 0.1f), Above.X - 10.f, Above.Y - 16.f * (Group % 4), GEngine->GetMediumFont()); }
        }
    }
}

// Slots clockwise from the top, then All. Brackets mark recipients, so that it reads without colour.
void ASandboxHUD::DrawWheel(const ASandboxController& Controller)
{
    if (!Controller.IsWheelOpen()) { return; }
    const FVector2D Centre(Canvas->SizeX * 0.5f, Canvas->SizeY * 0.5f);
    const TArray<int32> Recipients = Controller.GetRecipients();
    const auto Text = [this](const FString& Label, const FVector2D& At, const FLinearColor& Color)
    {
        float W = 0.f, H = 0.f;
        GetTextSize(Label, W, H, GEngine->GetMediumFont(), 1.2f);
        DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), At.X - W * 0.5f - 8.f, At.Y - H * 0.5f - 4.f, W + 16.f, H + 8.f);
        DrawText(Label, Color, At.X - W * 0.5f, At.Y - H * 0.5f, GEngine->GetMediumFont(), 1.2f);
    };
    for (int32 i = 0; i < ASandboxController::WheelEntries; ++i)
    {
        const float Angle = 2.f * PI * i / ASandboxController::WheelEntries;
        const FVector2D At = Centre + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * 170.f;
        FString Label = TEXT("All");
        if (i != ASandboxController::WheelAll)
        {
            Label = !Controller.GetGroupAnchor(i) ? FString::Printf(TEXT("%d  -"), i + 1)
                : i == Controller.GetActiveGroup() ? FString::Printf(TEXT("%d  you"), i + 1)
                : Recipients.Contains(i) ? FString::Printf(TEXT("> %d <"), i + 1) : FString::FromInt(i + 1);
        }
        const bool bLit = i == Controller.GetWheelHighlight();
        if (bLit) { DrawLine(Centre.X, Centre.Y, FMath::Lerp(Centre.X, At.X, 0.7), FMath::Lerp(Centre.Y, At.Y, 0.7), FLinearColor(1.f, 0.85f, 0.2f), 3.f); }
        Text(bLit ? FString::Printf(TEXT("[ %s ]"), *Label) : Label, At, bLit ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor::White);
    }
    Text(TEXT("A toggle   B close"), Centre + FVector2D(0, 60), FLinearColor::White);
}

void ASandboxHUD::DrawPlacement(const ASandboxController& Controller)
{
    const FPlacement* Planned = Controller.GetPreview();
    if (!Planned) { return; }
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const auto Ground = [Map](const FVector2D& P) { return (Map ? Map->GroundPoint(P) : FVector(P, 0.f)) + FVector(0.f, 0.f, 8.f); };
    const auto Line = [this, &Ground](const FVector2D& A, const FVector2D& B, const FLinearColor& Color, float Thickness)
    {
        const FVector From = Project(Ground(A)), To = Project(Ground(B));
        if (From.Z > 0.f && To.Z > 0.f) { DrawLine(From.X, From.Y, To.X, To.Y, Color, Thickness); }
    };
    for (const FPlacedGroup& Group : Planned->Groups)
    {
        const bool bBlocked = Group.State == EPlacementState::Blocked;
        const bool bWarned = Group.State == EPlacementState::Penalty || Group.State == EPlacementState::Adjusted;
        const FLinearColor Color = bBlocked ? FLinearColor(1.f, 0.15f, 0.1f) : bWarned ? FLinearColor(1.f, 0.7f, 0.1f) : FLinearColor(0.2f, 1.f, 0.3f);
        FVector2D Middle = FVector2D::ZeroVector;
        for (const FVector2D& Member : Group.Members)
        {
            Middle += Member / Group.Members.Num();
            constexpr int32 Sides = 16;
            const float Radius = Group.RadiusCm * 1.2f;
            for (int32 i = 0; i < Sides; ++i)
            {
                // Dashed for a warning.
                if (bWarned && i % 2 == 1) { continue; }
                Line(Member + FVector2D(Radius, 0).GetRotated(360.f * i / Sides), Member + FVector2D(Radius, 0).GetRotated(360.f * (i + 1) / Sides), Color, 2.f);
            }
            if (bBlocked)
            {
                Line(Member + FVector2D(-Radius, -Radius), Member + FVector2D(Radius, Radius), Color, 2.f);
                Line(Member + FVector2D(-Radius, Radius), Member + FVector2D(Radius, -Radius), Color, 2.f);
            }
        }
        // An arrow ahead of the formation shows the facing.
        const FVector2D Ahead = FVector2D(1, 0).GetRotated(Group.Yaw);
        const FVector2D Tip = Middle + Ahead * 220.f;
        Line(Middle + Ahead * 60.f, Tip, Color, 3.f);
        Line(Tip, Tip - Ahead.GetRotated(30.f) * 70.f, Color, 3.f);
        Line(Tip, Tip - Ahead.GetRotated(-30.f) * 70.f, Color, 3.f);
        // The way there, from where the anchor is.
        if (const ASandboxDummy* Anchor = Controller.GetGroupAnchor(Group.Group))
        {
            FVector2D Last(Anchor->GetActorLocation());
            for (const FVector2D& Point : Group.Route)
            {
                Line(Last, Point, FLinearColor(Color.R, Color.G, Color.B, 0.35f), 1.f);
                Last = Point;
            }
        }
        const FVector Label = Project(Ground(Middle));
        if (Label.Z > 0.f)
        {
            const TCHAR* Mark = bBlocked ? TEXT("X blocked") : Group.State == EPlacementState::Adjusted ? TEXT("! moved")
                : Group.State == EPlacementState::Penalty ? TEXT("! slow ground") : TEXT("OK");
            DrawText(FString::Printf(TEXT("%d  %s"), Group.Group + 1, Mark), Color, Label.X - 16.f, Label.Y - 8.f, GEngine->GetSmallFont());
        }
    }
}

void ASandboxHUD::DrawOrderPrompt(const ASandboxController& Controller)
{
    FBox2D Box;
    if (Controller.GetSelectionBox(Box))
    {
        DrawRect(FLinearColor(0.2f, 0.7f, 1.f, 0.15f), Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
        const FVector2D Corners[] = { Box.Min, FVector2D(Box.Max.X, Box.Min.Y), Box.Max, FVector2D(Box.Min.X, Box.Max.Y) };
        for (int32 i = 0; i < 4; ++i) { DrawLine(Corners[i].X, Corners[i].Y, Corners[(i + 1) % 4].X, Corners[(i + 1) % 4].Y, FLinearColor(0.2f, 0.7f, 1.f), 1.f); }
        return;
    }
    FVector2D At(Canvas->SizeX * 0.5f, Canvas->SizeY * 0.5f);
    if (Controller.IsTacticalView())
    {
        if (Controller.IsUsingGamepad()) { At.Y = Canvas->SizeY * Controller.GetPadAimHeight(); }
        else if (!Controller.GetMousePosition(At.X, At.Y)) { return; }
    }
    FString Text = Controller.GetNotice();
    bool bValid = false;
    if (Text.IsEmpty() && Controller.GetRecipients().Num() > 0)
    {
        // A held button keeps what it went down on.
        const FSandboxAim* Pressed = Controller.GetPressAim();
        FVector Start, Direction;
        if (!Pressed && !Controller.GetAimRay(Start, Direction)) { return; }
        Text = Controller.DescribeOrder(Pressed ? *Pressed : Controller.ResolveAim(Start, Direction), bValid);
        // While placing, or over ground where not everyone fits, say so instead.
        const FPlacement* Planned = Controller.GetPreview();
        if (Planned && !Planned->bValid)
        {
            Text = TEXT("X  ") + Planned->Reason;
            bValid = false;
        }
        else if (Controller.IsPlacing())
        {
            Text = TEXT("Release to move; drag to face");
            bValid = true;
        }
    }
    if (Text.IsEmpty()) { return; }
    DrawText(Text, bValid ? FLinearColor::White : FLinearColor(1.f, 0.65f, 0.2f), At.X + 18.f, At.Y + 14.f, GEngine->GetMediumFont());
}

void ASandboxHUD::DrawCrosshair()
{
    const ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayerController());
    const bool bPadAim = Controller && Controller->IsTacticalView() && Controller->IsUsingGamepad();
    const float X = Canvas->SizeX * 0.5f, Y = Canvas->SizeY * (bPadAim ? Controller->GetPadAimHeight() : 0.5f);
    const FLinearColor Color(1.f, 1.f, 1.f, 0.7f);
    DrawLine(X - 8.f, Y, X + 8.f, Y, Color, 1.f);
    DrawLine(X, Y - 8.f, X, Y + 8.f, Color, 1.f);
}

void ASandboxHUD::DrawHints()
{
    const ASandboxController* Controller = Cast<ASandboxController>(GetOwningPlayerController());
    const FString Hint = ASandboxController::ControlHints(Controller && Controller->IsUsingGamepad(), USandboxCameraSettings::GetRules().bTacticalViewToggle);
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

    DrawButton(FVector2D(X + PanelW - 250.f, Y + 18.f), FVector2D(222.f, 44.f), TEXT("BACK"), true, EBuilderAction::Back, ESkirmishSelectionType::SmallGroup);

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
    DrawText(TEXT("1-4 add Small/Medium/Large/Commander   Shift+1-4 remove   Backspace undo   Enter start   Esc back"),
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
        case EBuilderAction::Back: Controller.MenuBack(); break;
        }
        return true;
    }
    return false;
}
