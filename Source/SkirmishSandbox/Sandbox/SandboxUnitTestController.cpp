#include "Player/SkirmishArrangeComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishViewComponent.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "Sandbox/TestCourse.h"
#include "Characters/SkirmishProjectile.h"
#include "Match/SkirmishFieldComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Player/SkirmishController.h"
#include "Army/ArmyRulesSettings.h"
#include "Sight/SkirmishSightComponent.h"
#include "Sandbox/SandboxPostsComponent.h"

// The rest of ASkirmishController: the unit sandbox.

void ASkirmishController::StartSandboxTest(const FSandboxTestSetup& Setup)
{
    SandboxSetup = Setup;
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    SandboxSpot.Reset();
    SandboxPlaces.Reset();
    Selection->bReleased = Setup.bReleased;
    SandboxFight = RollSandboxTest(Setup, UArmyRulesSettings::GetRules(), Stream);
    Selection->bOneUnit = true;
    FieldSandboxTest();
}

void ASkirmishController::EnterSandboxSetup()
{
    Flow->Step = ESkirmishStep::SandboxSetup;
    Flow->LeaveMatch();
    SetInputMode(FInputModeUIOnly());
    ShowScreen();
}

void ASkirmishController::RestartSandboxTest()
{
    // R is also a key outside the sandbox and behind its menu.
    if (!IsSandboxTest() || !Flow->IsPlaying()) { return; }
    if (Match->bHeld) { KeepSandboxPlaces(); }
    FieldSandboxTest();
}

void ASkirmishController::KeepSandboxPlaces()
{
    SandboxPlaces.Reset();
    for (const ASkirmishCharacter* Member : Commands->GetRoster()->GetMembers(0)) { SandboxPlaces.Add(Member->GetActorTransform()); }
    if (const ASkirmishCharacter* Anchor = Commands->GetRoster()->GetAnchor(0)) { SandboxSpot = FVector2D(Anchor->GetActorLocation()); }
}

// The test course, the player's one Group (at SandboxSpot, else the course's start) and the foes.
void ASkirmishController::SpawnSandboxFight()
{
    USkirmishFieldComponent& Field = *USkirmishFieldComponent::Find(GetWorld());
    AGeneratedMap* Map = Field.EnsureMap();
    if (!Map) { return; }
    const FSandboxTestFight& Fight = SandboxFight.GetValue();
    Field.ClearCharacters();
    for (TActorIterator<ASkirmishProjectile> It(GetWorld()); It; ++It) { It->Destroy(); }
    const FMapRules& MapRules = UMapGenSettings::GetRules();
    Map->Build(PlanTestCourse(MapRules), MapRules);

    const auto Stand = [&Field, Map](const FArmyUnitType& Unit, ESkirmishArmy Army, int32 Side, int32 Group, const FVector2D& Anchor)
    {
        const double Turn = Side == 0 ? 1.0 : -1.0;
        return Field.SpawnGroup(Unit, Army, Side, Group, [&](const FVector2D& Offset, const ASkirmishCharacter* Body)
        {
            return USkirmishFieldComponent::StandingSpawn(*Map, Anchor + Offset * Turn, Unit.Role, Body);
        });
    };
    const TArray<ASkirmishCharacter*> Mine = Stand(Fight.Unit, Fight.Army, 0, 0, SandboxSpot.Get(TestCourseStart()));
    TArray<ASkirmishCharacter*> Foes;
    for (int32 Group = 0; Group < Fight.Foes.Num(); ++Group)
    {
        Foes.Append(Stand(Fight.Foes[Group].Unit, Fight.FoeArmy, 1, Group, TestCourseFoeSpot(Group, Fight.Foes.Num())));
    }

#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxRevealAll"))) { Sight->bRevealAll = true; }
#endif
    Match->SetEnemySquad(Foes);
    SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Selection->SetSquad(Mine);
}

void ASkirmishController::FieldSandboxTest()
{
    if (!USkirmishFieldComponent::Find(GetWorld()) || !SandboxFight.IsSet()) { return; }
    Flow->Step = ESkirmishStep::Match;
    Match->SetOutcome(ESkirmishOutcome::Ongoing);
    Flow->bMatchMenu = false;
    ShowScreen();
    ResetIgnoreLookInput();
    View->ResetViewMode();
    bSandboxOver = false;
    Sight->bNoQuietReveal = true;
    SpawnSandboxFight();
    // Each foe takes its post, and strikes or not, as picked.
    const ASkirmishCharacter* Me = Commands->GetRoster()->GetAnchor(0);
    for (int32 Group = 0; Me && Group < EnemyRoster->GetGroupCount() && Group < SandboxFight->Foes.Num(); ++Group)
    {
        const ASkirmishCharacter* Anchor = EnemyRoster->GetAnchor(Group);
        if (!Anchor) { continue; }
        EnemyCommands->SetPassive(Group, !SandboxFight->Foes[Group].bAttacks);
        Posts->SetPost(Group, Anchor->GetActorLocation(), SandboxFight->Foes[Group].Move, Me->GetActorLocation());
    }
    Flow->bCourseShown = true;
    // Spawned in formation around the spot; a wall there would take a figure into it, so each goes back to its own.
    const TArray<ASkirmishCharacter*> Figures = Commands->GetRoster()->GetMembers(0);
    for (int32 i = 0; i < Figures.Num() && i < SandboxPlaces.Num(); ++i)
    {
        Figures[i]->SetActorLocationAndRotation(SandboxPlaces[i].GetLocation(), SandboxPlaces[i].GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
    }
    ResetCombatLog();
    Battle->OnBlow.RemoveAll(this);
    Battle->OnBlow.AddUObject(this, &ASkirmishController::NoteBlow);
    Match->bHeld = true;
    Commands->Hold();
    EnemyCommands->Hold();
    View->SetCursorMode(false);
    if (APawn* Mine = GetPawn()) { SetViewTarget(Mine); }
    if (Selection->IsControlReleased()) { View->EnterTacticalView(); }   // for the cursor
    SetShowHidden(false);
    Notices->Notify(TEXT("Place your unit, then Enter to start"));
}

void ASkirmishController::BeginSandboxFight()
{
    if (!Match->bHeld || !Flow->IsPlaying()) { return; }
    Match->bHeld = false;
    KeepSandboxPlaces();
    // An advancing Group walks to where you start from, the same on every run of this fight.
    const ASkirmishCharacter* Me = Commands->GetRoster()->GetAnchor(0);
    for (int32 Group = 0; Me && SandboxFight.IsSet() && Group < SandboxFight->Foes.Num(); ++Group)
    {
        const ASkirmishCharacter* Foe = EnemyCommands->GetRoster()->GetAnchor(Group);
        if (Foe && SandboxFight->Foes[Group].Move == ESandboxMove::Advance)
        {
            Posts->SetPost(Group, Foe->GetActorLocation(), ESandboxMove::Advance, Me->GetActorLocation());
        }
    }
    Commands->Release();
    EnemyCommands->Release();
    SetShowHidden(false);
    FightStart = GetWorld()->GetTimeSeconds();
    Notices->Notify(TEXT("Fight"));
}

void ASkirmishController::ToggleSandboxControl()
{
    ASkirmishCharacter* Anchor = Cast<ASkirmishCharacter>(GetPawn());
    if (!IsSandboxTest() || !Flow->IsPlaying() || !Anchor) { return; }
    Selection->bReleased = !Selection->bReleased;
    Anchor->SetReleased(Selection->bReleased);
    Selection->ClearRecipients();
    OrderInput->DropGestures();
    OrderInput->DropPreview();
    StopCrouch();
    StopJump();
    Commands->SetControlled(Selection->HandGroup());
    if (Selection->bReleased)
    {
        View->EnterTacticalView();   // for the cursor
        Notices->Notify(TEXT("Your unit is on its own \u2014 Tab to take it back"));
    }
    else
    {
        View->ExitTacticalView();
        Notices->Notify(TEXT("You control the unit"));
    }
}

void ASkirmishController::ToggleShowHidden()
{
    if (!IsSandboxTest() || !Flow->IsPlaying()) { return; }
    SetShowHidden(!bShowHidden);
    Notices->Notify(bShowHidden ? TEXT("Hidden enemies shown") : TEXT("Hidden enemies not shown"));
}

void ASkirmishController::SetShowHidden(bool bShow)
{
    bShowHidden = bShow;
    for (int32 Group = 0; EnemyCommands && Group < EnemyCommands->GetRoster()->GetGroupCount(); ++Group)
    {
        for (ASkirmishCharacter* Member : EnemyCommands->GetRoster()->GetMembers(Group)) { Member->SetGhost(bShow); }
    }
}

void ASkirmishController::EndSandboxTest()
{
    bShowHidden = false;
    ResetCombatLog();
    if (Battle) { Battle->OnBlow.RemoveAll(this); }
    SandboxFight.Reset();
    Selection->bOneUnit = false;
    Selection->bReleased = false;
    SandboxSpot.Reset();
    SandboxPlaces.Reset();
    Match->bHeld = false;
    bSandboxOver = false;
    if (Sight) { Sight->bNoQuietReveal = false; }
}
