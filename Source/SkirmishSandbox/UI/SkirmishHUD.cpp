#include "UI/SkirmishHUD.h"
#include "UI/SkirmishOrderFlag.h"
#include "Materials/MaterialInterface.h"
#include "Match/SkirmishMatchComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "UI/SkirmishScreenComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "GameFramework/PlayerController.h"
#include "Characters/SkirmishCharacter.h"
#include "UI/SkirmishHudWidgets.h"
#include "UI/SkirmishHudState.h"
#include "UI/SandboxLogWidget.h"
#include "Blueprint/UserWidget.h"
#include "Map/GeneratedMap.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Components/CapsuleComponent.h"

namespace
{
    // Outlives the HUD, so a rematch keeps it; nothing is saved.
    bool bKeysClosed = false;
}

void ASkirmishHUD::ToggleKeys() { bKeysClosed = !bKeysClosed; }
bool ASkirmishHUD::IsShowingKeys() const { return !bKeysClosed; }

void ASkirmishHUD::DrawHUD()
{
    Super::DrawHUD();
    const APlayerController* Controller = GetOwningPlayerController();
    if (!Controller || !Controller->FindComponentByClass<USkirmishFlowComponent>() || !USkirmishMatchComponent::Find(GetWorld()) || !GEngine || !Canvas) { return; }
    ShowHudWidget(*Controller);
    ShowLogWidget(*Controller);
    if (Controller->FindComponentByClass<USkirmishFlowComponent>()->IsInTeamBuilder())
    {
        if (!Controller->FindComponentByClass<USkirmishScreenComponent>()->HasMenuScreen())
        {
            DrawText(TEXT("Builder screen missing. Keys 1-4 add, Enter starts, Esc goes back."), FLinearColor::White, 40.f, 40.f, GEngine->GetMediumFont());
        }
        return;
    }
    const bool bArranging = Controller->FindComponentByClass<USkirmishFlowComponent>()->IsArranging();
    if (Controller->FindComponentByClass<USkirmishFlowComponent>()->GetStep() != ESkirmishStep::Match && !bArranging) { return; }   // the menus are widgets
    if (bArranging) { DrawStartArea(); }
    DrawSandboxCircles(*Controller);
    DrawOrderMarks(*Controller);
    DrawPlacement(*Controller);
    UpdateOrderMeshes();
    DrawForecastLine();
    DrawOrderPrompt(*Controller);
    // The arranging screen says what its own mouse does, and has no crosshair.
    if (!bArranging)
    {
        DrawCrosshair();
        DrawWheel(*Controller);
        DrawHints();
    }
    if (bArranging || IsShowingKeys()) { DrawMapSeed(); }
}

// Top right: the seed of the generated map, so a map can be asked for again with -SandboxSeed=.
void ASkirmishHUD::DrawMapSeed()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    const APlayerController* Controller = GetOwningPlayerController();
    // The sandbox course is not rolled from a seed.
    if (!Map || (Controller && Controller->FindComponentByClass<USandboxTestComponent>() && Controller->FindComponentByClass<USandboxTestComponent>()->IsSandboxTest())) { return; }
    const FString Label = FString::Printf(TEXT("Map seed %d"), Map->GetPlan().Seed);
    float W = 0.f, H = 0.f;
    GetTextSize(Label, W, H, GEngine->GetMediumFont());
    DrawText(Label, FLinearColor::White, Canvas->SizeX - W - 24.f, 20.f, GEngine->GetMediumFont());
}

void ASkirmishHUD::ShowLogWidget(const APlayerController& Controller)
{
    APlayerController* Player = GetOwningPlayerController();
    const bool bShow = Controller.FindComponentByClass<USandboxTestComponent>()->IsSandboxTest() && Controller.FindComponentByClass<USkirmishFlowComponent>()->GetStep() == ESkirmishStep::Match;
    if (bShow && !LogWidget && !bTriedLogWidget && Player && Player->GetLocalPlayer())
    {
        bTriedLogWidget = true;
        if (UClass* Class = LoadClass<USandboxLogWidget>(nullptr, TEXT("/Game/UI/WBP_CombatLog.WBP_CombatLog_C")))
        {
            LogWidget = CreateWidget<USandboxLogWidget>(Player, Class);
        }
        if (LogWidget) { LogWidget->AddToViewport(); }
        else { UE_LOG(LogTemp, Warning, TEXT("SANDBOX_HUD /Game/UI/WBP_CombatLog is missing: run scripts/ue py scripts/create_hud_assets.py")); }
    }
    if (!LogWidget) { return; }
    LogWidget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bShow) { LogWidget->Show(Controller.FindComponentByClass<USandboxTestComponent>()->GetFightSeconds(), Controller.FindComponentByClass<USandboxTestComponent>()->GetCombatLog()); }
}

// The roster, orders, minimap and overhead bars are UMG; the canvas keeps the builder, flags, crosshair and hint.
void ASkirmishHUD::ShowHudWidget(const APlayerController& Controller)
{
    APlayerController* Player = GetOwningPlayerController();
    if (!HudWidget && !bTriedHudWidget && Player && Player->GetLocalPlayer())
    {
        bTriedHudWidget = true;
        if (UClass* Class = LoadClass<USkirmishHudWidget>(nullptr, TEXT("/Game/UI/WBP_Hud.WBP_Hud_C")))
        {
            HudWidget = CreateWidget<USkirmishHudWidget>(Player, Class);
        }
        if (HudWidget) { HudWidget->AddToViewport(); }
        else { UE_LOG(LogTemp, Warning, TEXT("SANDBOX_HUD /Game/UI/WBP_Hud is missing: run scripts/ue py scripts/create_hud_assets.py")); }
    }
    const bool bShow = Controller.FindComponentByClass<USkirmishFlowComponent>()->GetStep() == ESkirmishStep::Match || Controller.FindComponentByClass<USkirmishFlowComponent>()->IsArranging();
    if (OrderHost) { OrderHost->SetActorHiddenInGame(!bShow); }
    if (bShow) { State = BuildHudState(Controller); }
    if (!HudWidget) { return; }
    HudWidget->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    if (bShow && Player) { HudWidget->Refresh(State, *Player); }
}

void ASkirmishHUD::DrawStartArea()
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return; }
    const FBox2D Zone = Map->GetPlan().StartZones[USkirmishMatchComponent::Find(GetWorld())->GetLocalSide()];
    const FVector2D Corners[] = { Zone.Min, FVector2D(Zone.Max.X, Zone.Min.Y), Zone.Max, FVector2D(Zone.Min.X, Zone.Max.Y) };
    constexpr double StepCm = 200.0;
    const float Scale = Canvas->SizeY / 1080.f;
    for (int32 Side = 0; Side < 4; ++Side)
    {
        const FVector2D From = Corners[Side], To = Corners[(Side + 1) % 4];
        const int32 Steps = FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(From, To) / StepCm));
        FVector Last = Project(Map->GroundPoint(From) + FVector(0.0, 0.0, 10.0));
        for (int32 i = 1; i <= Steps; ++i)
        {
            const FVector Now = Project(Map->GroundPoint(FMath::Lerp(From, To, static_cast<double>(i) / Steps)) + FVector(0.0, 0.0, 10.0));
            if (Last.Z > 0.f && Now.Z > 0.f) { DrawLine(Last.X, Last.Y, Now.X, Now.Y, FLinearColor(1.f, 0.85f, 0.2f, 0.9f), 3.f * Scale); }
            Last = Now;
        }
    }
}

void ASkirmishHUD::EndPlay(const EEndPlayReason::Type Reason)
{
    if (IsValid(OrderHost)) { OrderHost->Destroy(); }
    Super::EndPlay(Reason);
}

void ASkirmishHUD::UpdateOrderMeshes()
{
    const auto Setup = [](UProceduralMeshComponent* Mesh, UMaterialInterface* Material)
    {
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCastShadow(false);
        Mesh->SetMaterial(0, Material);
        Mesh->RegisterComponent();
    };
    if (!OrderHost)
    {
        OrderHost = GetWorld()->SpawnActor<AActor>();
        if (!OrderHost) { return; }
        Ribbon = NewObject<USkirmishRouteRibbon>(OrderHost);
        OrderHost->SetRootComponent(Ribbon);
        auto* LineMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Materials/M_OrderLine.M_OrderLine"));
        FlagMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/UI/Materials/M_OrderFlag.M_OrderFlag"));
        if (!LineMaterial || !FlagMaterial)
        {
            UE_LOG(LogTemp, Warning, TEXT("Missing order material. Run scripts/ue py scripts/create_order_materials.py"));
        }
        Setup(Ribbon, LineMaterial);
    }
    Ribbon->Show(State.Groups, AGeneratedMap::Find(GetWorld()));
    FVector Eye;
    FRotator Look;
    GetOwningPlayerController()->GetPlayerViewPoint(Eye, Look);
    while (OrderFlags.Num() < State.Flags.Num())
    {
        auto* Flag = NewObject<USkirmishOrderFlag>(OrderHost);
        Flag->SetupAttachment(Ribbon);
        Setup(Flag, FlagMaterial);
        OrderFlags.Add(Flag);
    }
    for (int32 I = 0; I < OrderFlags.Num(); ++I)
    {
        const bool bActive = State.Flags.IsValidIndex(I);
        OrderFlags[I]->SetVisibility(bActive);
        if (bActive) { OrderFlags[I]->Plant(State.Flags[I], Eye, Look); }
    }
}

void ASkirmishHUD::DrawForecastLine()
{
    if (!State.Forecast) { return; }
    const FVector From = Project(State.Forecast->From), To = Project(State.Forecast->To);
    if (From.Z <= 0.f || To.Z <= 0.f) { return; }
    const float Scale = Canvas->SizeY / 1080.f;
    const FVector2D Start(From), Way = FVector2D(To) - Start;
    const int32 Dashes = FMath::Clamp(FMath::CeilToInt32(Way.Size() / (24.0 * Scale)), 1, 200);
    for (int32 i = 0; i < Dashes; ++i)
    {
        const FVector2D A = Start + Way * (double(i) / Dashes), B = Start + Way * ((i + 0.6) / Dashes);
        DrawLine(A.X, A.Y, B.X, B.Y, FLinearColor(0.8f, 0.42f, 0.08f), 3.f * Scale);
    }
}

void ASkirmishHUD::DrawSandboxCircles(const APlayerController& Controller)
{
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (!Map) { return; }
    const TArray<FSandboxCircle> Circles = Controller.FindComponentByClass<USandboxTestComponent>()->CirclesToDraw();
    const float Thickness = 2.f * Canvas->SizeY / 1080.f;
    constexpr int32 Steps = 128;
    for (int32 Index = 0; Index < Circles.Num(); ++Index)
    {
        const FSandboxCircle& Circle = Circles[Index];
        for (const bool bView : { true, false })
        {
            const FLinearColor Color = bView ? FLinearColor(0.f, 0.9f, 1.f, 0.9f) : FLinearColor(1.f, 0.5f, 0.f, 0.9f);
            const auto At = [&Circle, bView](double Step)
            {
                return Circle.At + FVector2D(bView ? Circle.ViewCm : Circle.WeaponCm, 0.0).GetRotated(360.0 * Step / Steps);
            };
            for (int32 Step = 0; Step < Steps; ++Step)
            {
                const bool bGap = Circle.Side == 1 && (Step / 2) % 2 == 1;   // dashed
                if (bGap || SandboxCircleCovered(Circles, Index, bView, At(Step + 0.5))) { continue; }
                const FVector From = Project(Map->GroundPoint(At(Step)) + FVector(0.0, 0.0, 10.0));
                const FVector To = Project(Map->GroundPoint(At(Step + 1)) + FVector(0.0, 0.0, 10.0));
                if (From.Z > 0.f && To.Z > 0.f) { DrawLine(From.X, From.Y, To.X, To.Y, Color, Thickness); }
            }
        }
    }
}

void ASkirmishHUD::DrawOrderMarks(const APlayerController& Controller)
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
    const auto Feet = [](const ASkirmishCharacter& Character)
    {
        return Character.GetActorLocation() - FVector(0.f, 0.f, Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - 4.f);
    };
    const TArray<int32> Recipients = Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetRecipients();
    for (int32 Group = 0; Group < Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetGroupCount(); ++Group)
    {
        const TArray<ASkirmishCharacter*> Members = Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetGroupMembers(Group);
        if (Members.Num() == 0) { continue; }
        const bool bActive = Group == Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetActiveGroup();
        const bool bChosen = Recipients.Contains(Group);
        for (const ASkirmishCharacter* Member : Members)
        {
            const float Radius = Member->GetCapsuleComponent()->GetScaledCapsuleRadius() * 1.5f;
            if (bActive) { Loop(Feet(*Member), Radius, 4, FLinearColor::White, 2.f); }
            else if (bChosen) { Loop(Feet(*Member), Radius, 20, FLinearColor(0.2f, 0.7f, 1.f), 2.f); }
        }
        const int32 Leader = Controller.FindComponentByClass<USkirmishOrderInputComponent>()->GetFollowLeader(Group);
        const ASkirmishCharacter* Ahead = Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetGroupAnchor(Leader);
        if (bChosen && Ahead)
        {
            const FVector From = Project(Feet(*Members[0])), To = Project(Feet(*Ahead));
            if (From.Z > 0.f && To.Z > 0.f) { DrawLine(From.X, From.Y, To.X, To.Y, FLinearColor(0.2f, 0.7f, 1.f, 0.5f), 1.f); }
        }
    }
}

// Slots clockwise from the top, then All. Brackets mark recipients, so that it reads without colour.
void ASkirmishHUD::DrawWheel(const APlayerController& Controller)
{
    if (!Controller.FindComponentByClass<USkirmishGamepadComponent>()->IsWheelOpen()) { return; }
    const FVector2D Centre(Canvas->SizeX * 0.5f, Canvas->SizeY * 0.5f);
    const TArray<int32> Recipients = Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetRecipients();
    const auto Text = [this](const FString& Label, const FVector2D& At, const FLinearColor& Color)
    {
        float W = 0.f, H = 0.f;
        GetTextSize(Label, W, H, GEngine->GetMediumFont(), 1.2f);
        DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), At.X - W * 0.5f - 8.f, At.Y - H * 0.5f - 4.f, W + 16.f, H + 8.f);
        DrawText(Label, Color, At.X - W * 0.5f, At.Y - H * 0.5f, GEngine->GetMediumFont(), 1.2f);
    };
    for (int32 i = 0; i < USkirmishGamepadComponent::WheelEntries; ++i)
    {
        const float Angle = 2.f * PI * i / USkirmishGamepadComponent::WheelEntries;
        const FVector2D At = Centre + FVector2D(FMath::Sin(Angle), -FMath::Cos(Angle)) * 170.f;
        FString Label = TEXT("All");
        if (i != USkirmishGamepadComponent::WheelAll)
        {
            // Entries past the last group show their place.
            const FString Name = i < Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetGroupCount() ? Controller.FindComponentByClass<USkirmishSelectionComponent>()->GroupLabel(i) : FString::FromInt(i + 1);
            Label = !Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetGroupAnchor(i) ? Name + TEXT("  -")
                : i == Controller.FindComponentByClass<USkirmishSelectionComponent>()->GetActiveGroup() ? Name + TEXT("  you")
                : Recipients.Contains(i) ? FString::Printf(TEXT("> %s <"), *Name) : Name;
        }
        const bool bLit = i == Controller.FindComponentByClass<USkirmishGamepadComponent>()->GetWheelHighlight();
        if (bLit) { DrawLine(Centre.X, Centre.Y, FMath::Lerp(Centre.X, At.X, 0.7), FMath::Lerp(Centre.Y, At.Y, 0.7), FLinearColor(1.f, 0.85f, 0.2f), 3.f); }
        Text(bLit ? FString::Printf(TEXT("[ %s ]"), *Label) : Label, At, bLit ? FLinearColor(1.f, 0.85f, 0.2f) : FLinearColor::White);
    }
    Text(TEXT("A toggle   B close"), Centre + FVector2D(0, 60), FLinearColor::White);
}

void ASkirmishHUD::DrawPlacement(const APlayerController& Controller)
{
    const FPlacement* Planned = Controller.FindComponentByClass<USkirmishOrderInputComponent>()->GetPreview();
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
        if (Group.State == EPlacementState::Valid) { continue; }
        const FVector Label = Project(Ground(Middle));
        if (Label.Z > 0.f)
        {
            const TCHAR* Mark = bBlocked ? TEXT("X blocked") : Group.State == EPlacementState::Adjusted ? TEXT("! moved")
                : TEXT("! slow ground");
            DrawText(FString::Printf(TEXT("%s  %s"), *Controller.FindComponentByClass<USkirmishSelectionComponent>()->GroupLabel(Group.Group), Mark), Color, Label.X - 16.f, Label.Y - 8.f, GEngine->GetSmallFont());
        }
    }
}

void ASkirmishHUD::DrawOrderPrompt(const APlayerController& Controller)
{
    FBox2D Box;
    if (Controller.FindComponentByClass<USkirmishOrderInputComponent>()->GetSelectionBox(Box))
    {
        DrawRect(FLinearColor(0.2f, 0.7f, 1.f, 0.15f), Box.Min.X, Box.Min.Y, Box.GetSize().X, Box.GetSize().Y);
        const FVector2D Corners[] = { Box.Min, FVector2D(Box.Max.X, Box.Min.Y), Box.Max, FVector2D(Box.Min.X, Box.Max.Y) };
        for (int32 i = 0; i < 4; ++i) { DrawLine(Corners[i].X, Corners[i].Y, Corners[(i + 1) % 4].X, Corners[(i + 1) % 4].Y, FLinearColor(0.2f, 0.7f, 1.f), 1.f); }
        return;
    }
    FVector2D At(Canvas->SizeX * 0.5f, Canvas->SizeY * 0.5f);
    if (Controller.FindComponentByClass<USkirmishViewComponent>()->IsTacticalView())
    {
        if (Controller.FindComponentByClass<USkirmishGamepadComponent>()->IsUsingGamepad()) { At.Y = Canvas->SizeY * Controller.FindComponentByClass<USkirmishGamepadComponent>()->GetPadAimHeight(); }
        else if (!Controller.GetMousePosition(At.X, At.Y)) { return; }
    }
    const auto Line = [this, &At](const FString& Text, const FLinearColor& Color)
    {
        float W = 0.f, H = 0.f;
        GetTextSize(Text, W, H, GEngine->GetMediumFont());
        DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), At.X + 12.f, At.Y + 11.f, W + 12.f, H + 6.f);
        DrawText(Text, Color, At.X + 18.f, At.Y + 14.f, GEngine->GetMediumFont());
        At.Y += H + 8.f;
    };
    const FLinearColor Amber(1.f, 0.65f, 0.2f);
    bool bValid = false;
    const FString Prompt = Controller.FindComponentByClass<USkirmishOrderInputComponent>()->OrderPrompt(bValid);
    if (!Prompt.IsEmpty()) { Line(Prompt, bValid ? FLinearColor::White : Amber); }
    // Under it, so that neither hides the other. A refused order's reason may be in the prompt already.
    const FString Notice = Controller.FindComponentByClass<USkirmishNoticeComponent>()->GetNotice();
    if (!Notice.IsEmpty() && !Prompt.EndsWith(Notice)) { Line(Notice, Amber); }
}

void ASkirmishHUD::DrawCrosshair()
{
    const APlayerController* Controller = GetOwningPlayerController();
    const bool bPadAim = Controller && Controller->FindComponentByClass<USkirmishViewComponent>()->IsTacticalView() && Controller->FindComponentByClass<USkirmishGamepadComponent>()->IsUsingGamepad();
    const float X = Canvas->SizeX * 0.5f, Y = Canvas->SizeY * (bPadAim ? Controller->FindComponentByClass<USkirmishGamepadComponent>()->GetPadAimHeight() : 0.5f);
    const FLinearColor Color(1.f, 1.f, 1.f, 0.7f);
    DrawLine(X - 8.f, Y, X + 8.f, Y, Color, 1.f);
    DrawLine(X, Y - 8.f, X, Y + 8.f, Color, 1.f);
}

void ASkirmishHUD::DrawHints()
{
    const APlayerController* Controller = GetOwningPlayerController();
    const bool bPad = Controller && Controller->FindComponentByClass<USkirmishGamepadComponent>()->IsUsingGamepad();
    float W = 0.f, H = 0.f;
    // The pad has no key for the guide, so it always shows its own.
    if (!bPad && !IsShowingKeys())
    {
        const FString Label = TEXT("K keys");
        GetTextSize(Label, W, H, GEngine->GetSmallFont());
        DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), Canvas->SizeX - W - 32.f, Canvas->SizeY - H - 16.f, W + 16.f, H + 8.f);
        DrawText(Label, FLinearColor(1.f, 1.f, 1.f, 0.9f), Canvas->SizeX - W - 24.f, Canvas->SizeY - H - 12.f, GEngine->GetSmallFont());
        return;
    }
    const FString Hint = USkirmishGamepadComponent::ControlHints(bPad, Controller && Controller->FindComponentByClass<USandboxTestComponent>()->IsSandboxTest());
    GetTextSize(Hint, W, H, GEngine->GetSmallFont());
    const float X = (Canvas->SizeX - W) * 0.5f;
    DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), X - 8.f, 4.f, W + 16.f, H + 8.f);
    DrawText(Hint, FLinearColor(1.f, 1.f, 1.f, 0.9f), X, 8.f, GEngine->GetSmallFont());
}
