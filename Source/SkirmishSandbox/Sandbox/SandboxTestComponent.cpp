#include "Sandbox/SandboxTestComponent.h"
#include "Characters/SkirmishCharacter.h"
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
#include "Match/SkirmishVersusComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Army/ArmyRulesSettings.h"
#include "Sight/SkirmishSightComponent.h"
#include "Sandbox/SandboxPostsComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Orders/GroupCommandComponent.h"

APlayerController& USandboxTestComponent::PC() const { return *CastChecked<APlayerController>(GetOwner()); }
USandboxPostsComponent& USandboxTestComponent::Posts() const { return *GetOwner()->FindComponentByClass<USandboxPostsComponent>(); }
USkirmishFlowComponent& USandboxTestComponent::Flow() const { return *GetOwner()->FindComponentByClass<USkirmishFlowComponent>(); }
USkirmishMatchComponent& USandboxTestComponent::Match() const { return *USkirmishMatchComponent::Find(GetWorld()); }
USkirmishNoticeComponent& USandboxTestComponent::Notices() const { return *GetOwner()->FindComponentByClass<USkirmishNoticeComponent>(); }
USkirmishOrderInputComponent& USandboxTestComponent::OrderInput() const { return *GetOwner()->FindComponentByClass<USkirmishOrderInputComponent>(); }
USkirmishSelectionComponent& USandboxTestComponent::Selection() const { return *GetOwner()->FindComponentByClass<USkirmishSelectionComponent>(); }
USkirmishViewComponent& USandboxTestComponent::View() const { return *GetOwner()->FindComponentByClass<USkirmishViewComponent>(); }

void USandboxTestComponent::StartSandboxTest(const FSandboxTestSetup& Setup)
{
    SandboxSetup = Setup;
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    SandboxSpot.Reset();
    SandboxPlaces.Reset();
    Circles = ESandboxCircles::Mine;
    Selection().bReleased = Setup.bReleased;
    SandboxFight = RollSandboxTest(Setup, UArmyRulesSettings::GetRules(), Stream);
    Selection().bOneUnit = true;
    FieldSandboxTest();
}

void USandboxTestComponent::EnterSandboxSetup()
{
    Flow().Step = ESkirmishStep::SandboxSetup;
    Flow().LeaveMatch();
    PC().SetInputMode(FInputModeUIOnly());
    Flow().OnStepChanged.Broadcast();
}

void USandboxTestComponent::RestartSandboxTest()
{
    // R is also a key outside the sandbox and behind its menu.
    if (!IsSandboxTest() || !Flow().IsPlaying()) { return; }
    if (Match().bHeld) { KeepSandboxPlaces(); }
    FieldSandboxTest();
}

void USandboxTestComponent::KeepSandboxPlaces()
{
    SandboxPlaces.Reset();
    for (const ASkirmishCharacter* Member : Match().GetCommands()->GetRoster()->GetMembers(0)) { SandboxPlaces.Add(Member->GetActorTransform()); }
    if (const ASkirmishCharacter* Anchor = Match().GetCommands()->GetRoster()->GetAnchor(0)) { SandboxSpot = FVector2D(Anchor->GetActorLocation()); }
}

// The test course, the player's one Group (at SandboxSpot, else the course's start) and the foes.
void USandboxTestComponent::SpawnSandboxFight()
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
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxRevealAll"))) { Match().GetSight()->bRevealAll = true; }
#endif
    Match().SetEnemySquad(Foes);
    PC().SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Selection().SetSquad(Mine);
}

void USandboxTestComponent::FieldSandboxTest()
{
    if (!USkirmishFieldComponent::Find(GetWorld()) || !SandboxFight.IsSet()) { return; }
    // Alone: no guest is waited for, as in Flow's StartMatch.
    if (USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(GetWorld())) { Versus->Leave(0); }
    Flow().Step = ESkirmishStep::Match;
    Match().SetOutcome(ESkirmishOutcome::Ongoing);
    Match().SetLocalSide(0);
    Match().SetOpponent({});   // its foes take their posts
    Flow().bMatchMenu = false;
    Flow().OnStepChanged.Broadcast();
    PC().ResetIgnoreLookInput();
    View().ResetViewMode();
    bSandboxOver = false;
    Match().GetSight()->bNoQuietReveal = true;
    SpawnSandboxFight();
    // Each foe takes its post, and strikes or not, as picked.
    const ASkirmishCharacter* Me = Match().GetCommands()->GetRoster()->GetAnchor(0);
    for (int32 Group = 0; Me && Group < Match().GetEnemyCommands()->GetRoster()->GetGroupCount() && Group < SandboxFight->Foes.Num(); ++Group)
    {
        const ASkirmishCharacter* Anchor = Match().GetEnemyCommands()->GetRoster()->GetAnchor(Group);
        if (!Anchor) { continue; }
        Match().GetEnemyCommands()->SetPassive(Group, !SandboxFight->Foes[Group].bAttacks);
        Posts().SetPost(Group, Anchor->GetActorLocation(), SandboxFight->Foes[Group].Move, Me->GetActorLocation());
    }
    Flow().bCourseShown = true;
    // Spawned in formation around the spot; a wall there would take a figure into it, so each goes back to its own.
    const TArray<ASkirmishCharacter*> Figures = Match().GetCommands()->GetRoster()->GetMembers(0);
    for (int32 i = 0; i < Figures.Num() && i < SandboxPlaces.Num(); ++i)
    {
        Figures[i]->SetActorLocationAndRotation(SandboxPlaces[i].GetLocation(), SandboxPlaces[i].GetRotation(), false, nullptr, ETeleportType::TeleportPhysics);
    }
    ResetCombatLog();
    Match().GetBattle()->OnBlow.RemoveAll(this);
    Match().GetBattle()->OnBlow.AddUObject(this, &USandboxTestComponent::NoteBlow);
    Match().bHeld = true;
    Match().GetCommands()->Hold();
    Match().GetEnemyCommands()->Hold();
    View().SetCursorMode(false);
    if (APawn* Mine = PC().GetPawn()) { PC().SetViewTarget(Mine); }
    if (Selection().IsControlReleased()) { View().EnterTacticalView(); }   // for the cursor
    SetShowHidden(false);
    Notices().Notify(TEXT("Place your unit, then Enter to start"));
}

void USandboxTestComponent::BeginSandboxFight()
{
    if (!Match().bHeld || !Flow().IsPlaying()) { return; }
    Match().bHeld = false;
    KeepSandboxPlaces();
    // An advancing Group walks to where you start from, the same on every run of this fight.
    const ASkirmishCharacter* Me = Match().GetCommands()->GetRoster()->GetAnchor(0);
    for (int32 Group = 0; Me && SandboxFight.IsSet() && Group < SandboxFight->Foes.Num(); ++Group)
    {
        const ASkirmishCharacter* Foe = Match().GetEnemyCommands()->GetRoster()->GetAnchor(Group);
        if (Foe && SandboxFight->Foes[Group].Move == ESandboxMove::Advance)
        {
            Posts().SetPost(Group, Foe->GetActorLocation(), ESandboxMove::Advance, Me->GetActorLocation());
        }
    }
    Match().GetCommands()->Release();
    Match().GetEnemyCommands()->Release();
    SetShowHidden(false);
    FightStart = GetWorld()->GetTimeSeconds();
    Notices().Notify(TEXT("Fight"));
}

void USandboxTestComponent::ToggleSandboxControl()
{
    ASkirmishCharacter* Anchor = Cast<ASkirmishCharacter>(PC().GetPawn());
    if (!IsSandboxTest() || !Flow().IsPlaying() || !Anchor) { return; }
    Selection().bReleased = !Selection().bReleased;
    Anchor->SetReleased(Selection().bReleased);
    Selection().ClearRecipients();
    OrderInput().DropGestures();
    OrderInput().DropPreview();
    if (ACharacter* Body = Cast<ACharacter>(PC().GetPawn()))
    {
        Body->UnCrouch();
        Body->StopJumping();
    }
    Match().GetCommands()->SetControlled(Selection().HandGroup());
    if (Selection().bReleased)
    {
        View().EnterTacticalView();   // for the cursor
        Notices().Notify(TEXT("Your unit is on its own \u2014 Tab to take it back"));
    }
    else
    {
        Match().GetCommands()->TakeControlledInHand();   // whatever it was doing on its own
        View().ExitTacticalView();
        Notices().Notify(TEXT("You control the unit"));
    }
}

void USandboxTestComponent::ToggleShowHidden()
{
    if (!IsSandboxTest() || !Flow().IsPlaying()) { return; }
    SetShowHidden(!bShowHidden);
    Notices().Notify(bShowHidden ? TEXT("Hidden enemies shown") : TEXT("Hidden enemies not shown"));
}

void USandboxTestComponent::SetShowHidden(bool bShow)
{
    bShowHidden = bShow;
    for (int32 Group = 0; Match().GetEnemyCommands() && Group < Match().GetEnemyCommands()->GetRoster()->GetGroupCount(); ++Group)
    {
        for (ASkirmishCharacter* Member : Match().GetEnemyCommands()->GetRoster()->GetMembers(Group)) { Member->SetGhost(bShow); }
    }
}

void USandboxTestComponent::ShowCircles(ESandboxCircles Which)
{
    if (!IsSandboxTest() || !Flow().IsPlaying()) { return; }
    Circles = Which;
    Notices().Notify(Which == ESandboxCircles::Mine ? TEXT("Range circles: your unit")
        : Which == ESandboxCircles::Enemies ? TEXT("Range circles: enemies")
        : Which == ESandboxCircles::All ? TEXT("Range circles: all") : TEXT("Range circles: off"));
}

TArray<FSandboxCircle> USandboxTestComponent::CirclesToDraw() const
{
    TArray<FSandboxCircle> Out;
    if (!IsSandboxTest()) { return Out; }
    const auto Add = [&Out](const UGroupCommandComponent* Commands, int32 Side)
    {
        if (!Commands) { return; }
        for (int32 Group = 0; Group < Commands->GetRoster()->GetGroupCount(); ++Group)
        {
            for (const ASkirmishCharacter* Member : Commands->GetRoster()->GetMembers(Group))
            {
                const auto& Reach = Member->GetReach();
                const double Body = SkirmishBodyRadiusCm(*Member);
                Out.Add({ FVector2D(Member->GetActorLocation()), Reach.SightCm + Body,
                    (Reach.bShoots ? Reach.RangeCm : Reach.MeleeCm) + Body, Side, Group });
            }
        }
    };
    if (Circles == ESandboxCircles::Mine || Circles == ESandboxCircles::All) { Add(Match().GetCommands(), 0); }
    if (Circles == ESandboxCircles::Enemies || Circles == ESandboxCircles::All) { Add(Match().GetEnemyCommands(), 1); }
    return Out;
}

bool SandboxCircleCovered(const TArray<FSandboxCircle>& Circles, int32 Index, bool bView, const FVector2D& Point)
{
    for (int32 i = 0; i < Circles.Num(); ++i)
    {
        const FSandboxCircle& Other = Circles[i];
        if (i == Index || Other.Side != Circles[Index].Side || Other.Group != Circles[Index].Group) { continue; }
        // A little inside, so that two on one spot do not hide each other.
        if (FVector2D::Distance(Other.At, Point) < (bView ? Other.ViewCm : Other.WeaponCm) - 0.1) { return true; }
    }
    return false;
}

void USandboxTestComponent::EndSandboxTest()
{
    bShowHidden = false;
    ResetCombatLog();
    if (Match().GetBattle()) { Match().GetBattle()->OnBlow.RemoveAll(this); }
    SandboxFight.Reset();
    Selection().bOneUnit = false;
    Selection().bReleased = false;
    SandboxSpot.Reset();
    SandboxPlaces.Reset();
    Match().bHeld = false;
    bSandboxOver = false;
    if (Match().GetSight()) { Match().GetSight()->bNoQuietReveal = false; }
}

void USandboxTestComponent::OnMatchOver(ESkirmishOutcome Result)
{
    if (Flow().Step != ESkirmishStep::Match || !IsSandboxTest()) { return; }
    if (!bSandboxOver)
    {
        bSandboxOver = true;
        if (FightStart.IsSet()) { FightEnd = GetWorld()->GetTimeSeconds(); }
        bool bLeft = false;
        for (int32 Group = 0; Group < Match().GetCommands()->GetRoster()->GetGroupCount(); ++Group) { bLeft |= Match().GetCommands()->GetRoster()->GetAnchor(Group) != nullptr; }
        Notices().Notify(bLeft ? TEXT("All enemies down \u2014 R to restart") : TEXT("Your unit is down \u2014 R to restart"));
    }
}

bool USandboxTestComponent::IsSandboxHeld() const { return Match().bHeld; }
