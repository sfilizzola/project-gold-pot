#include "UI/SkirmishHudState.h"
#include "Player/SkirmishGivenOrdersComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Sandbox/SandboxTestComponent.h"
#include "Player/SkirmishTeamBuilderComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishFlowComponent.h"
#include "Combat/SkirmishFieldQueries.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Sight/SkirmishSightComponent.h"
#include "Map/MapPlan.h"
#include "Map/GeneratedMap.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Sight/ScoutedGround.h"
#include "Components/CapsuleComponent.h"

ESkirmishPortrait PortraitOf(EArmyRole Role)
{
    switch (Role)
    {
    case EArmyRole::Guards: return ESkirmishPortrait::Small;
    case EArmyRole::Brute: return ESkirmishPortrait::Large;
    case EArmyRole::Commander: return ESkirmishPortrait::Commander;
    default: return ESkirmishPortrait::Medium;
    }
}

FString EmblemTextureName(ESkirmishArmy Army, bool bEnemy)
{
    static const TCHAR* Yours[] = { TEXT("T_Emblem_Dwarves"), TEXT("T_Emblem_Orcs_Blue"), TEXT("T_Emblem_Elves") };
    static const TCHAR* Theirs[] = { TEXT("T_Emblem_Dwarves_Red"), TEXT("T_Emblem_Orcs"), TEXT("T_Emblem_Elves_Red") };
    return (bEnemy ? Theirs : Yours)[static_cast<int32>(Army)];
}

FString PortraitTextureName(ESkirmishArmy Army, ESkirmishPortrait Portrait)
{
    static const TCHAR* Armies[] = { TEXT(""), TEXT("Orc_"), TEXT("Elf_") };
    static const TCHAR* Names[] = { TEXT("Small"), TEXT("Medium"), TEXT("Large"), TEXT("Commander") };
    return FString::Printf(TEXT("T_Portrait_%s%s"), Armies[static_cast<int32>(Army)], Names[static_cast<int32>(Portrait)]);
}

const TCHAR* OrderIconName(EGroupOrder Order)
{
    switch (Order)
    {
    case EGroupOrder::Move: return TEXT("T_Order_Move");
    case EGroupOrder::AttackMove:
    case EGroupOrder::AttackTarget:
    case EGroupOrder::Attack:
    case EGroupOrder::Charge: return TEXT("T_Order_Attack");
    case EGroupOrder::Scout: return TEXT("T_Order_Scout");
    case EGroupOrder::Follow: return TEXT("T_Order_Follow");
    default: return TEXT("T_Order_Defend");
    }
}

namespace
{
    // Where the order takes the group; unset for one that stays, or that trails another.
    TOptional<FVector> DestinationOf(const FGroupOrder& Order, const ASkirmishCharacter& Anchor, bool bArranging)
    {
        switch (Order.Kind)
        {
        case EGroupOrder::Charge:
        case EGroupOrder::Follow: return {};
        case EGroupOrder::AttackTarget: return Order.Target.IsValid() ? Order.Target->GetActorLocation() : TOptional<FVector>();
        // While arranging nobody is walking yet, so a post elsewhere is known by its distance.
        case EGroupOrder::Attack:
        case EGroupOrder::Defend: return Anchor.GetMover()->HasMoveOrder() || (bArranging && FVector::Dist2D(Anchor.GetActorLocation(), Order.Goal) > 100.0)
            ? Order.Goal : TOptional<FVector>();
        default: return Order.Goal;
        }
    }
}

FString ActivityText(const FSkirmishGroupView& Group)
{
    FString Text;
    switch (Group.Activity)
    {
    case ESkirmishActivity::Fighting: Text = TEXT("Fighting"); break;
    case ESkirmishActivity::Shooting: Text = TEXT("Shooting"); break;
    case ESkirmishActivity::UnderAttack: Text = TEXT("Under attack"); break;
    case ESkirmishActivity::Moving: Text = TEXT("Moving"); break;
    default:
    {
        static const TCHAR* Orders[] = { TEXT("Defend"), TEXT("Move"), TEXT("Attack-move"), TEXT("Attack"), TEXT("Scout"), TEXT("Follow"), TEXT("Attack"), TEXT("Charge") };
        static_assert(UE_ARRAY_COUNT(Orders) == static_cast<int32>(EGroupOrder::Charge) + 1);
        Text = Group.bInHand ? TEXT("In hand") : Orders[static_cast<int32>(Group.Order)];
    }
    }
    if ((Group.Activity == ESkirmishActivity::Fighting || Group.Activity == ESkirmishActivity::Shooting) && !Group.Against.IsEmpty())
    {
        Text += TEXT(" ") + Group.Against;
    }
    return Text + EdgeText(Group.Edge);
}

FString EdgeText(ESkirmishEdge Edge)
{
    static const TCHAR* Edges[] = { TEXT(""), TEXT("Attacked from behind"), TEXT("Flanked"), TEXT("Attacking from behind"), TEXT("Flanking"), TEXT("High ground"), TEXT("In cover") };
    return Edge == ESkirmishEdge::None ? FString() : FString(TEXT(" \u00B7 ")) + Edges[static_cast<int32>(Edge)];
}

namespace
{
    bool IsGroupSeen(const TArray<ASkirmishCharacter*>& Members)
    {
        return Members.ContainsByPredicate([](const ASkirmishCharacter* Member) { return Member->IsSeen(); });
    }

    // What the Group's last blows say it is doing and what helps or hurts it.
    void ReadFight(const APlayerController& Controller, int32 Group, const ASkirmishCharacter& Anchor, FSkirmishGroupView& View)
    {
        USkirmishMatchComponent& Match = *USkirmishMatchComponent::Find(Controller.GetWorld());
        const FSkirmishBattleRecord Record = Match.GetBattle()->GetRecord(Match.GetLocalSide(), Group);
        const double Now = Controller.GetWorld()->GetTimeSeconds();
        const bool bDealt = Record.DealtAt >= Now - 1.5 * Anchor.GetReach().BlowSteps * ArmyStepSeconds;
        // Whoever struck it may be the slowest there is.
        const TArray<float>& Waits = UArmyRulesSettings::GetRules().Combat.SecondsBetweenBlows;
        const bool bTaken = Record.TakenAt >= Now - 1.5 * (Waits.Num() > 0 ? FMath::Max(Waits) : 1.f);
        View.Activity = bDealt ? (Record.Dealt.bContact ? ESkirmishActivity::Fighting : ESkirmishActivity::Shooting)
            : bTaken ? ESkirmishActivity::UnderAttack
            : Anchor.GetVelocity().Size2D() > 10.0 ? ESkirmishActivity::Moving : ESkirmishActivity::Order;
        View.Edge = bTaken && Record.Taken.Side == ESkirmishSide::Behind ? ESkirmishEdge::AttackedBehind
            : bTaken && Record.Taken.Side == ESkirmishSide::Side ? ESkirmishEdge::Flanked
            : bDealt && Record.Dealt.Side == ESkirmishSide::Behind ? ESkirmishEdge::AttackingBehind
            : bDealt && Record.Dealt.Side == ESkirmishSide::Side ? ESkirmishEdge::Flanking
            : bDealt && Record.Dealt.bHigherGround ? ESkirmishEdge::HighGround
            : bTaken && Record.Taken.bTargetInTrees && !Record.Taken.bContact ? ESkirmishEdge::InCover : ESkirmishEdge::None;
        const UGroupCommandComponent* Enemy = Match.GetEnemyCommands();
        if (!bDealt || !Enemy) { return; }
        const TArray<ASkirmishCharacter*> Struck = Enemy->GetRoster()->GetMembers(Record.DealtTo);
        if (IsGroupSeen(Struck)) { View.Against = Struck[0]->GetUnit().Name; }
    }
}

TOptional<FSkirmishForecastView> BuildForecast(const APlayerController& Controller, const ASkirmishCharacter* Enemy)
{
    if (!IsValid(Enemy) || Enemy->IsDead()) { return {}; }
    USkirmishSelectionComponent& Selection = *Controller.FindComponentByClass<USkirmishSelectionComponent>();
    USkirmishMatchComponent& Match = *USkirmishMatchComponent::Find(Controller.GetWorld());
    const UGroupCommandComponent* Foe = Match.GetEnemyCommands();
    if (!Foe) { return {}; }
    const int32 TheirGroup = Foe->GetRoster()->GroupIndexOf(Enemy);
    const TArray<ASkirmishCharacter*> Theirs = Foe->GetRoster()->GetMembers(TheirGroup);
    int32 MyGroup = Selection.GetActiveGroup();
    for (int32 Group = 0; Group < Selection.GetGroupCount(); ++Group)
    {
        if (Selection.IsInCommandGroup(Group)) { MyGroup = Group; break; }
    }
    const TArray<ASkirmishCharacter*> Mine = Selection.GetGroupMembers(MyGroup);
    if (Mine.Num() == 0 || !IsGroupSeen(Theirs)) { return {}; }

    // The two nearest figures, from where both stand now.
    const ASkirmishCharacter* A = Mine[0];
    const ASkirmishCharacter* B = Theirs[0];
    double Gap = TNumericLimits<double>::Max();
    for (const ASkirmishCharacter* One : Mine)
    {
        for (const ASkirmishCharacter* Other : Theirs)
        {
            if (const double Between = SkirmishGapCm(*One, *Other); Between < Gap) { Gap = Between; A = One; B = Other; }
        }
    }

    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const FArmyStats& MyStats = A->GetUnit().Stats;
    const FArmyStats& TheirStats = B->GetUnit().Stats;
    const bool bNear = Gap <= Rules.Field.ContactCm;
    const bool bIShoot = !bNear && SkirmishPrefersShooting(MyStats);
    FSkirmishForecastView View;
    View.MyBlow.bContact = !bIShoot;
    View.MyBlow.bInRange = bIShoot;
    // A shooter stops at its own reach; the other strikes back only if it reaches that far.
    const double ShotCm = FMath::Min(Gap, static_cast<double>(A->GetReach().RangeCm));
    const bool bAnswers = !bIShoot || (TheirStats.Range > 0 && TheirStats.Ranged > 0 && B->GetReach().RangeCm >= ShotCm);
    const bool bTheyStrike = bAnswers && !Foe->GetRoster()->IsPassive(TheirGroup);
    View.TheirBlow.bContact = bTheyStrike && !bIShoot;
    View.TheirBlow.bInRange = bTheyStrike && bIShoot;

    const TArray<FSkirmishPine> Pines = SkirmishGatherPines(Controller.GetWorld());
    const auto Place = [&](FSkirmishBlowContext& Blow, const ASkirmishCharacter& From, const ASkirmishCharacter& At)
    {
        Blow.bHigherGround = SkirmishFeetZ(From) - SkirmishFeetZ(At) >= Rules.Field.HigherGroundCm;
        Blow.bTargetInTrees = SkirmishInTrees(Pines, From.GetActorLocation(), At.GetActorLocation(), Rules.Field.TreeNearCm);
    };
    Place(View.MyBlow, *A, *B);
    Place(View.TheirBlow, *B, *A);

    // A defender that can strike back turns to face before the first blow; a moving one fronts where it walks.
    // Your Group turns by attacking, so it is never taken in the side or rear.
    bool bWalking = false;
    const FVector2D Facing = SkirmishGroupFacing(*Theirs[0], bWalking);
    View.MyBlow.Side = bTheyStrike && !bWalking ? ESkirmishSide::Front
        : SkirmishSideOf(Facing, FVector2D(SkirmishGroupCentre(Mine) - SkirmishGroupCentre(Theirs)));

    const int32 Number = Selection.NumberForGroup(MyGroup);
    View.Mine = Number > 0 ? FString::Printf(TEXT("%d %s"), Number, *A->GetUnit().Name) : A->GetUnit().Name;
    View.Theirs = B->GetUnit().Name;
    View.From = Mine[0]->GetActorLocation();
    View.To = Theirs[0]->GetActorLocation();
    View.Forecast = SkirmishForecastFight(
        { MyStats, Match.GetCommands()->GetRoster()->GetHealth(MyGroup), View.MyBlow,
            SkirmishBonusFor(Rules, A->GetWho(), B->GetWho(), View.MyBlow.bContact), A->GetReach().BlowSteps },
        { TheirStats, Foe->GetRoster()->GetHealth(TheirGroup), View.TheirBlow,
            SkirmishBonusFor(Rules, B->GetWho(), A->GetWho(), View.TheirBlow.bContact), B->GetReach().BlowSteps },
        Rules.Combat);
    return View;
}

FSkirmishHudState BuildHudState(const APlayerController& Controller)
{
    USkirmishSelectionComponent& Selection = *Controller.FindComponentByClass<USkirmishSelectionComponent>();
    USkirmishMatchComponent& Match = *USkirmishMatchComponent::Find(Controller.GetWorld());
    USkirmishFlowComponent& Flow = *Controller.FindComponentByClass<USkirmishFlowComponent>();
    USandboxTestComponent& Sandbox = *Controller.FindComponentByClass<USandboxTestComponent>();
    USkirmishOrderInputComponent& OrderInput = *Controller.FindComponentByClass<USkirmishOrderInputComponent>();
    FSkirmishHudState State;
    const auto* Given = Controller.FindComponentByClass<USkirmishGivenOrdersComponent>();
    const FPlacement* Preview = OrderInput.GetPreview();
    const AGeneratedMap* Terrain = AGeneratedMap::Find(Controller.GetWorld());
    State.Army = Controller.FindComponentByClass<USkirmishTeamBuilderComponent>()->GetArmy();
    State.EnemyArmy = Flow.GetEnemyArmy();
    const UGroupCommandComponent& Commands = *Match.GetCommands();
    const ASkirmishCharacter* Controlled = Selection.GetGroupAnchor(Selection.GetActiveGroup());
    bool bAnyTarget = false, bAllHoldFire = true;
    const TArray<FSkirmishPine> Pines = SkirmishGatherPines(Controller.GetWorld());
    for (int32 Group = 0; Group < Selection.GetGroupCount(); ++Group)
    {
        const TArray<ASkirmishCharacter*> Members = Selection.GetGroupMembers(Group);
        if (Members.Num() == 0)
        {
            if (const FArmyUnitType* Unit = Commands.GetRoster()->GetUnit(Group))
            {
                State.Fallen.Add({ Selection.NumberForGroup(Group), Unit->Name, Unit->Id, Unit->Role, PortraitOf(Unit->Role) });
            }
            continue;
        }
        const ASkirmishCharacter* Anchor = Members[0];
        FSkirmishGroupView& View = State.Groups.AddDefaulted_GetRef();
        View.Number = Selection.NumberForGroup(Group);
        View.Portrait = PortraitOf(Anchor->GetUnit().Role);
        View.Members = Members.Num();
        View.Name = Anchor->GetUnit().Name;
        View.Unit = Anchor->GetUnit().Id;
        View.Role = Anchor->GetUnit().Role;
        for (const ASkirmishCharacter* Member : Members)
        {
            View.Centre += Member->GetActorLocation();
            View.HeadZ = FMath::Max(View.HeadZ,
                Member->GetActorLocation().Z + Member->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        }
        View.Centre /= Members.Num();
        View.HitPoints = Commands.GetRoster()->GetHealth(Group);
        View.MaxHitPoints = Commands.GetRoster()->GetMaxHealth(Group);
        View.HealthFraction = View.MaxHitPoints > 0 ? FMath::Clamp(float(View.HitPoints) / View.MaxHitPoints, 0.f, 1.f) : 0.f;
        View.Order = Commands.GetOrder(Group).Kind;
        ReadFight(Controller, Group, *Anchor, View);
        View.bHoldFire = Commands.IsHoldingFire(Group);
        View.bUnderFire = Commands.GetRoster()->GetSecondsSinceHurt(Group) < FSkirmishHudState::UnderFireSeconds;
        {
            const float NearCm = UArmyRulesSettings::GetRules().Field.TreeNearCm;
            View.bConcealed = Anchor->GetWho().Role != EArmyRole::Brute;
            for (const ASkirmishCharacter* Member : Members)
            {
                const FVector At = Member->GetActorLocation();
                View.bConcealed &= SkirmishInTrees(Pines, At, At, NearCm);
            }
        }
        View.DistanceM = Controlled ? static_cast<float>(FVector::Dist2D(Controlled->GetActorLocation(), Anchor->GetActorLocation()) / 100.0) : 0.f;
        View.Destination = DestinationOf(Commands.GetOrder(Group), *Anchor, Flow.IsArranging());
        // Holding fire, a group sent at an enemy stands: its target is marked, but there is no way to show.
        const bool bWaits = View.bHoldFire && View.Order == EGroupOrder::AttackTarget;
        if (View.Destination.IsSet() && !bWaits)
        {
            View.Route.Add(Anchor->GetActorLocation());
            for (const FVector2D& Corner : Anchor->GetMover()->GetRouteCorners()) { View.Route.Emplace(Corner, View.Destination->Z); }
            View.Route.Add(*View.Destination);
        }
        const ASkirmishCharacter* Joined = View.Order == EGroupOrder::Follow ? Anchor->GetAttack()->GetPriorityTarget() : nullptr;
        if (Joined) { View.Helping = Joined->GetActorLocation(); }
        // Released in the sandbox, the unit is nobody you move: its card shows its order like any other.
        View.bActive = Group == Selection.GetActiveGroup() && !Selection.IsControlReleased();
        View.bCommanded = !View.bActive && Selection.IsInCommandGroup(Group);
        View.bInHand = View.bActive && Commands.IsControlledInHand();
        const int32 Leader = OrderInput.GetFollowLeader(Group);
        View.FollowNumber = Leader == INDEX_NONE ? 0 : Selection.NumberForGroup(Leader);
        View.Color = ASkirmishCharacter::SlotColor(Anchor->GetSlot());
        if (const auto Age = Given->LineAge(Group))
        {
            View.LineAlpha = FMath::Clamp(1.f - (*Age - State.LineSeconds) / State.LineFadeSeconds, 0.f, 1.f);
        }
        View.Flag = Given->FlagFor(Group, Commands.GetOrder(Group), Anchor->GetActorLocation(), Anchor->GetMover()->HasMoveOrder());
        const FPlacedGroup* Placing = Preview ? Preview->Groups.FindByPredicate(
            [Group](const FPlacedGroup& P) { return P.Group == Group; }) : nullptr;
        if (Placing && !Placing->Members.IsEmpty())
        {
            FVector2D Centre = FVector2D::ZeroVector;
            for (const FVector2D& P : Placing->Members) { Centre += P / Placing->Members.Num(); }
            State.Flags.Add({View.Number, View.Color, Terrain ? Terrain->GroundPoint(Centre) : FVector(Centre, 0.)});
        }
        else if (View.Flag)
        {
            State.Flags.Add({View.Number, View.Color, *View.Flag});
        }

        if (!Selection.IsCommandTarget(Group)) { continue; }
        bAllHoldFire &= View.bHoldFire;
        bAnyTarget = true;
    }

    // The order bar is for whoever the next order reaches.
    const TArray<int32> Targets = OrderInput.EffectiveRecipients();
    State.bOrdersShown = Targets.Num() > 0;
    for (FSkirmishOrderView& Order : State.Orders) { Order.bAvailable = State.bOrdersShown; }
    // The Controlled group moved by hand, with no order to take up again: nothing to stop or to light.
    const bool bNoOrder = Selection.GetRecipients().Num() == 0 && !Selection.IsControlReleased()
        && Commands.IsControlledInHand() && !Commands.HasExplicitOrder(Selection.GetActiveGroup());
    State.Orders[Order_Follow].bAvailable &= Targets != TArray<int32>{ Selection.GetCommanderGroup() };
    State.Orders[Order_Stop].bAvailable &= !bNoOrder;
    State.Orders[Order_HoldFire] = { bAnyTarget, bAnyTarget && bAllHoldFire };
    if (State.bOrdersShown && !bNoOrder
        && !Targets.ContainsByPredicate([&](int32 Group) { return Commands.GetOrder(Group).Kind != Commands.GetOrder(Targets[0]).Kind; }))
    {
        const EGroupOrder Shared = Commands.GetOrder(Targets[0]).Kind;
        // Defend lights none: no button gives it by name.
        switch (Shared)
        {
        case EGroupOrder::Move: State.Orders[Order_Move].bCurrent = true; break;
        case EGroupOrder::AttackMove:
        case EGroupOrder::AttackTarget:
        case EGroupOrder::Attack: State.Orders[Order_AttackMove].bCurrent = true; break;
        case EGroupOrder::Scout: State.Orders[Order_Scout].bCurrent = true; break;
        case EGroupOrder::Charge: State.Orders[Order_Charge].bCurrent = true; break;
        case EGroupOrder::Follow: State.Orders[Order_Follow].bCurrent = true; break;
        case EGroupOrder::Defend: break;
        }
    }

    // The line above the buttons.
    const TArray<int32> Recipients = Selection.GetRecipients();
    const auto NameOf = [&Selection](int32 Group)
    {
        const ASkirmishCharacter* Anchor = Selection.GetGroupAnchor(Group);
        return Anchor ? Anchor->GetUnit().Name : FString();
    };
    int32 Selectable = 0;
    for (int32 Group = 0; Group < Selection.GetGroupCount(); ++Group)
    {
        Selectable += Group != Selection.HandGroup() && Group != Selection.ShieldedGroup() && Selection.GetGroupAnchor(Group) ? 1 : 0;
    }
    const FString Who = Recipients.Num() == 0 ? FString(TEXT("YOUR GROUP"))
        : Recipients.Num() == 1 ? Selection.GroupLabel(Recipients[0]) + TEXT(" ") + NameOf(Recipients[0])
        : Recipients.Num() == Selectable ? FString(TEXT("ALL GROUPS")) : Selection.GroupLabels(Recipients);
    State.OrderBarState = Recipients.Num() > 0 ? ESkirmishOrderBarState::Selected : ESkirmishOrderBarState::Controlled;
    State.OrderBarTitle = TEXT("ORDERS FOR: ") + Who;
    if (Recipients.Num() == 0) { State.OrderBarTitle += FString::Printf(TEXT(" (%s)"), *NameOf(Selection.GetActiveGroup())); }
    if (const TOptional<EOrderVerb> Verb = OrderInput.GetArmedVerb())
    {
        const bool bMove = *Verb == EOrderVerb::Move, bAttack = *Verb == EOrderVerb::AttackMove;
        State.Orders[bMove ? Order_Move : bAttack ? Order_AttackMove : Order_Scout].bArmed = true;
        State.OrderBarState = ESkirmishOrderBarState::Waiting;
        State.OrderBarTitle = FString::Printf(TEXT("%s %s:  %s or left click = place   hold = turn   right click = cancel"),
            bMove ? TEXT("MOVE") : bAttack ? TEXT("ATTACK-MOVE") : TEXT("SCOUT"), *Who, bMove ? TEXT("T") : bAttack ? TEXT("E") : TEXT("V"));
    }
    const double Now = Controller.GetWorld()->GetTimeSeconds();
    for (const FScoutSighting& Sighting : Commands.GetSightings())
    {
        const double Age = Now - Sighting.Time;
        if (Age < FSkirmishHudState::SightingSeconds)
        {
            State.Sightings.Add({ Sighting.At, Sighting.bEnemySeen, static_cast<float>(1.0 - Age / FSkirmishHudState::SightingSeconds) });
        }
    }
    // Where enemies were lost from view.
    for (const FSkirmishMarker& Marker : Match.GetSight()->GetMarkers(Match.GetLocalSide()))
    {
        State.Sightings.Add({ Marker.At, false, Marker.Fade });
    }
    const USkirmishSightComponent& Sight = *Match.GetSight();
    if (!Flow.IsArranging() && !Sandbox.IsSandboxHeld() && !Sight.bRevealAll && Sight.GetScouted().Num() > 0) { State.Scouted = &Sight.GetScouted(); }
    for (TActorIterator<ASkirmishCharacter> It(Controller.GetWorld()); It; ++It)
    {
        if (!It->IsDead() && It->GetSide() != Match.GetLocalSide() && It->IsSeen()) { State.SeenEnemies.Add(It->GetActorLocation()); }
    }
    const UGroupCommandComponent* Enemy = Match.GetEnemyCommands();
    for (int32 Group = 0; Enemy && Group < Enemy->GetRoster()->GetGroupCount(); ++Group)
    {
        const TArray<ASkirmishCharacter*> Members = Enemy->GetRoster()->GetMembers(Group);
        if (Members.Num() == 0 || (!Members[0]->IsSeen() && !Sandbox.IsShowingHidden())) { continue; }
        // Shown on request: marked hidden only when none of its figures is seen.
        const bool bHidden = !IsGroupSeen(Members);
        FSkirmishEnemyView& View = State.Enemies.Add_GetRef({ Members[0]->GetActorLocation(), bHidden,
            Enemy->GetRoster()->GetHealth(Group), Enemy->GetRoster()->GetMaxHealth(Group) });
        if (bHidden) { continue; }
        View.Name = Members[0]->GetUnit().Name;
        View.Unit = Members[0]->GetUnit().Id;
        View.Role = Members[0]->GetUnit().Role;
    }
    if (const AGeneratedMap* Map = AGeneratedMap::Find(Controller.GetWorld())) { State.MapSizeCm = Map->GetPlan().SizeCm; }
    State.bMapTurned = Match.GetLocalSide() == 1;
    State.bSandbox = Sandbox.IsSandboxTest();
    State.Alerts = Controller.FindComponentByClass<USkirmishAlertComponent>()->GetAlerts();
    State.bGamepad = Controller.FindComponentByClass<USkirmishGamepadComponent>()->IsUsingGamepad();
    // The enemy under a held order, else under the pointer.
    FSkirmishAim Aim;
    FVector Start, Direction;
    if (const FSkirmishAim* Held = OrderInput.GetPressAim()) { Aim = *Held; }
    else if (OrderInput.GetAimRay(Start, Direction)) { Aim = OrderInput.ResolveAim(Start, Direction); }
    if (Aim.Kind == ESkirmishAim::Enemy) { State.Forecast = BuildForecast(Controller, Aim.Enemy.Get()); }
    return State;
}

FVector2D WorldToMinimap(const FVector2D& At, float SizeCm, bool bTurned)
{
    const FVector2D World = bTurned ? -At : At;
    if (SizeCm <= 0.f) { return FVector2D(0.5, 0.5); }
    return FVector2D(FMath::Clamp(0.5 + World.Y / SizeCm, 0.0, 1.0), FMath::Clamp(0.5 - World.X / SizeCm, 0.0, 1.0));
}

bool EdgePoint(const FVector2D& Screen, bool bBehind, const FVector2D& Size, float Margin, FVector2D& Out)
{
    if (!bBehind && Screen.X >= 0.0 && Screen.Y >= 0.0 && Screen.X <= Size.X && Screen.Y <= Size.Y) { return false; }
    const FVector2D Middle = Size * 0.5;
    const FVector2D Half = FVector2D::Max(Middle - FVector2D(Margin, Margin), FVector2D::ZeroVector);
    FVector2D Way = bBehind ? Middle - Screen : Screen - Middle;
    // Straight behind is no way at all: down, where you would turn to look.
    if (Way.IsNearlyZero()) { Way = FVector2D(0.0, 1.0); }
    const double AcrossX = FMath::Abs(Way.X) > UE_DOUBLE_SMALL_NUMBER ? Half.X / FMath::Abs(Way.X) : TNumericLimits<double>::Max();
    const double AcrossY = FMath::Abs(Way.Y) > UE_DOUBLE_SMALL_NUMBER ? Half.Y / FMath::Abs(Way.Y) : TNumericLimits<double>::Max();
    Out = Middle + Way * FMath::Min(AcrossX, AcrossY);
    return true;
}

FVector2D PlaceClear(TConstArrayView<FBox2D> Taken, const FVector2D& Wanted, const FVector2D& Size, const FVector2D& Step, const FBox2D* Within)
{
    constexpr int32 MaxSteps = 40;
    const auto IsFree = [&](const FVector2D& At)
    {
        const FBox2D Box(At - Size * 0.5, At + Size * 0.5);
        if (Within && !(Within->IsInsideOrOn(Box.Min) && Within->IsInsideOrOn(Box.Max))) { return false; }
        return !Taken.ContainsByPredicate([&Box](const FBox2D& Other) { return Box.Intersect(Other); });
    };
    for (int32 i = 0; i <= MaxSteps; ++i)
    {
        if (IsFree(Wanted + Step * i)) { return Wanted + Step * i; }
        if (Within && IsFree(Wanted - Step * i)) { return Wanted - Step * i; }
    }
    return Wanted;
}

namespace
{
    // The inverse of WorldToMinimap, at the middle of the pixel.
    FVector2D PixelToWorld(int32 Row, int32 Column, int32 Side, float SizeCm)
    {
        return FVector2D((0.5 - (Row + 0.5) / Side) * SizeCm, ((Column + 0.5) / Side - 0.5) * SizeCm);
    }
}

TArray<FColor> GrayUnseen(const TArray<FColor>& Pixels, int32 Side, const FScoutedGround& Ground)
{
    // Light enough to read roads and water through.
    constexpr float Strength = 0.45f;
    const FColor Gray(128, 130, 132);
    TArray<FColor> Shaded = Pixels;
    for (int32 Row = 0; Row < Side; ++Row)
    {
        for (int32 Column = 0; Column < Side; ++Column)
        {
            const float Part = Strength * Ground.Shade(PixelToWorld(Row, Column, Side, Ground.GetSizeCm()));
            if (Part <= 0.f) { continue; }
            FColor& Pixel = Shaded[Row * Side + Column];
            const auto Mix = [Part](uint8 From, uint8 To) { return static_cast<uint8>(FMath::RoundToInt32(FMath::Lerp(float(From), float(To), Part))); };
            Pixel = FColor(Mix(Pixel.R, Gray.R), Mix(Pixel.G, Gray.G), Mix(Pixel.B, Gray.B), Pixel.A);
        }
    }
    return Shaded;
}

TArray<FColor> MinimapPixels(const FMapPlan& Plan, int32 Side)
{
    TArray<FColor> Pixels;
    Pixels.Init(FColor(78, 96, 52), Side * Side);
    for (int32 Row = 0; Row < Side; ++Row)
    {
        for (int32 Column = 0; Column < Side; ++Column)
        {
            const FVector2D At = PixelToWorld(Row, Column, Side, Plan.SizeCm);
            const uint8 Flags = Plan.FlagsAt(At);
            FColor& Pixel = Pixels[Row * Side + Column];
            if (Flags & Cell_Blocked) { Pixel = FColor(52, 54, 50); }
            else if (Flags & Cell_Water) { Pixel = FColor(58, 112, 140); }
            else if (Flags & Cell_Road) { Pixel = FColor(150, 122, 82); }
            else if (Flags & Cell_Forest) { Pixel = FColor(33, 75, 38); }
            else if (Flags & Cell_Slow) { Pixel = FColor(96, 84, 56); }
            // Higher ground is lighter.
            const float Light = FMath::Clamp(1.f + Plan.HeightAt(At) / 2000.f, 0.75f, 1.35f);
            Pixel = FColor(FMath::Min(255.f, Pixel.R * Light), FMath::Min(255.f, Pixel.G * Light), FMath::Min(255.f, Pixel.B * Light));
        }
    }
    return Pixels;
}

bool NeedsDestinationPlate(const FSkirmishGroupView& Group)
{
    return Group.Order == EGroupOrder::AttackTarget && Group.Destination.IsSet();
}
