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
    if (Controller->IsInTeamBuilder())
    {
        if (!Controller->HasMenuScreen())
        {
            DrawText(TEXT("Builder screen missing. Keys 1-4 add, Enter starts, Esc goes back."), FLinearColor::White, 40.f, 40.f, GEngine->GetMediumFont());
        }
        return;
    }
    if (Controller->GetStep() != ESandboxStep::Match) { return; }   // the menus are widgets
    DrawOrderMarks(*Controller);
    DrawPlacement(*Controller);
    DrawRoutes();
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
    const bool bShow = Controller.GetStep() == ESandboxStep::Match;
    if (bShow) { State = BuildHudState(Controller); }
    if (!HudWidget) { return; }
    HudWidget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bShow && Player) { HudWidget->Refresh(State, *Player); }
}

void ASandboxHUD::DrawRoutes()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const float Scale = Canvas->SizeY / 1080.f;
    constexpr double StepCm = 400.0;
    for (const FSandboxGroupView& Group : State.Groups)
    {
        FVector Last = FVector::ZeroVector;
        for (int32 Leg = 0; Leg + 1 < Group.Route.Num(); ++Leg)
        {
            // In short steps, so that it follows the hills and only what is behind the camera is left out.
            const FVector From = Group.Route[Leg], To = Group.Route[Leg + 1];
            const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FVector::Dist2D(From, To) / StepCm));
            for (int32 i = Leg == 0 ? 0 : 1; i <= Steps; ++i)
            {
                FVector At = FMath::Lerp(From, To, static_cast<double>(i) / Steps);
                At.Z = Map ? Map->GroundPoint(FVector2D(At)).Z + 10.0 : 10.0;
                const FVector Now = Project(At);
                if (Last.Z > 0.f && Now.Z > 0.f)
                {
                    DrawLine(Last.X, Last.Y, Now.X, Now.Y, FLinearColor(0.f, 0.f, 0.f, 0.5f), 6.f * Scale);
                    DrawLine(Last.X, Last.Y, Now.X, Now.Y, Group.Color, 3.f * Scale);
                }
                Last = Now;
            }
        }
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
        if (bChosen && Ahead)
        {
            const FVector From = Project(Feet(*Members[0])), To = Project(Feet(*Ahead));
            if (From.Z > 0.f && To.Z > 0.f) { DrawLine(From.X, From.Y, To.X, To.Y, FLinearColor(0.2f, 0.7f, 1.f, 0.5f), 1.f); }
        }
        // An order to attack has its own plate on the enemy; this is a bodyguard joining in.
        const ASandboxEnemy* Target = Controller.GetCommands()->GetOrder(Group).Kind == EGroupOrder::Follow ? Members[0]->GetPriorityTarget() : nullptr;
        if (Target)
        {
            const FVector Above = Project(Target->GetActorLocation() + FVector(0.f, 0.f, ASandboxEnemy::BlockSizeCm));
            if (Above.Z > 0.f) { DrawText(FString::Printf(TEXT("X %s"), *Controller.GroupLabel(Group)), FLinearColor(1.f, 0.6f, 0.1f), Above.X - 10.f, Above.Y - 16.f * (Group % 4), GEngine->GetMediumFont()); }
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
            // Entries past the last group show their place.
            const FString Name = i < Controller.GetGroupCount() ? Controller.GroupLabel(i) : FString::FromInt(i + 1);
            Label = !Controller.GetGroupAnchor(i) ? Name + TEXT("  -")
                : i == Controller.GetActiveGroup() ? Name + TEXT("  you")
                : Recipients.Contains(i) ? FString::Printf(TEXT("> %s <"), *Name) : Name;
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
            DrawText(FString::Printf(TEXT("%s  %s"), *Controller.GroupLabel(Group.Group), Mark), Color, Label.X - 16.f, Label.Y - 8.f, GEngine->GetSmallFont());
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
        const EOrderVerb Verb = Pressed ? Controller.GetPressVerb() : EOrderVerb::Smart;
        Text = Controller.DescribeOrder(Pressed ? *Pressed : Controller.ResolveAim(Start, Direction), bValid, Verb);
        // While placing, or over ground where not everyone fits, say so instead.
        const FPlacement* Planned = Controller.GetPreview();
        if (Planned && !Planned->bValid)
        {
            Text = TEXT("X  ") + Planned->Reason;
            bValid = false;
        }
        else if (Controller.IsPlacing())
        {
            static const TCHAR* Verbs[] = { TEXT("move"), TEXT("attack-move"), TEXT("defend"), TEXT("scout") };
            Text = FString::Printf(TEXT("Release to %s; drag to face"), Verbs[static_cast<int32>(Verb)]);
            bValid = true;
        }
    }
    if (Text.IsEmpty()) { return; }
    float W = 0.f, H = 0.f;
    GetTextSize(Text, W, H, GEngine->GetMediumFont());
    DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), At.X + 12.f, At.Y + 11.f, W + 12.f, H + 6.f);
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
    const float X = (Canvas->SizeX - W) * 0.5f;
    DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X - 8.f, 4.f, W + 16.f, H + 8.f);
    DrawText(Hint, FLinearColor(1.f, 1.f, 1.f, 0.9f), X, 8.f, GEngine->GetSmallFont());
}
