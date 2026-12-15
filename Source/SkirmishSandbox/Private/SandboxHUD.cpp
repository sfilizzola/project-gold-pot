#include "SandboxHUD.h"
#include "SandboxController.h"
#include "SandboxDummy.h"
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
    DrawSquadStrip(*Controller);
    DrawOverheadLabels(*Controller);
    DrawMoveMarkers(*Controller);
    DrawCrosshair();
    DrawHints();
}

// Bottom-left: one card per dummy with its colour, slot key and stance. The active card is brighter and says YOU.
void ASandboxHUD::DrawSquadStrip(const ASandboxController& Controller)
{
    const float CardW = 150.f, CardH = 64.f, Gap = 8.f;
    const float Left = 24.f, Top = Canvas->SizeY - 120.f;
    const auto& Squad = Controller.GetSquad();
    for (int32 Index = 0; Index < Squad.Num(); ++Index)
    {
        const ASandboxDummy* Dummy = Squad[Index];
        if (!IsValid(Dummy)) { continue; }
        const bool bActive = Index == Controller.GetActiveSlot();
        const float X = Left + Index * (CardW + Gap);
        DrawRect(FLinearColor(0.f, 0.f, 0.f, bActive ? 0.8f : 0.5f), X, Top, CardW, CardH);
        DrawRect(ASandboxDummy::SlotColor(Dummy->GetSlot()), X, Top, 8.f, CardH);
        DrawText(FString::Printf(TEXT("%d"), Index + 1), FLinearColor::White, X + 16.f, Top + 6.f, GEngine->GetLargeFont());
        if (bActive)
        {
            DrawText(TEXT("YOU"), FLinearColor::White, X + 52.f, Top + 10.f, GEngine->GetMediumFont());
            DrawRect(FLinearColor::White, X, Top + CardH - 3.f, CardW, 3.f);
        }
        else
        {
            DrawText(ASandboxDummy::StanceName(Dummy->GetStance()), StanceColor(Dummy->GetStance()), X + 52.f, Top + 10.f, GEngine->GetMediumFont());
            if (!Controller.IsInCommandGroup(Dummy->GetSlot()))
            {
                DrawText(TEXT("not commanded"), FLinearColor(1.f, 1.f, 1.f, 0.5f), X + 16.f, Top + 42.f, GEngine->GetSmallFont());
            }
        }
    }
}

// A stance tag floats above each dummy the player is not controlling.
void ASandboxHUD::DrawOverheadLabels(const ASandboxController& Controller)
{
    for (const ASandboxDummy* Dummy : Controller.GetSquad())
    {
        if (!IsValid(Dummy) || Dummy == Controller.GetPawn()) { continue; }
        const FVector2D Screen = FVector2D(Project(Dummy->GetActorLocation() + FVector(0, 0, 150)));
        const FString Label = ASandboxDummy::StanceName(Dummy->GetStance());
        float W = 0.f, H = 0.f;
        GetTextSize(Label, W, H, GEngine->GetSmallFont());
        DrawText(Label, StanceColor(Dummy->GetStance()), Screen.X - W * 0.5f, Screen.Y, GEngine->GetSmallFont());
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
    DrawText(TEXT("WASD move   Mouse look   Space jump   Ctrl crouch   1-4 switch   Tab next   Shift+1-4 command group"),
        FLinearColor(1.f, 1.f, 1.f, 0.8f), 24.f, Canvas->SizeY - 44.f, GEngine->GetSmallFont());
    DrawText(TEXT("Z idle   X defend   C attack   F follow   G send group to crosshair"),
        FLinearColor(1.f, 1.f, 1.f, 0.8f), 24.f, Canvas->SizeY - 26.f, GEngine->GetSmallFont());
}
