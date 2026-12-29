#include "Match/SkirmishSideView.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishRosterComponent.h"
#include "Combat/SkirmishBattleComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Sight/SkirmishSightComponent.h"
#include "Engine/World.h"

namespace
{
    uint8 Pack(const FSkirmishBlowContext& Blow)
    {
        return (Blow.bContact ? 1 : 0) | (Blow.bInRange ? 2 : 0) | (Blow.bHigherGround ? 4 : 0) | (Blow.bTargetInTrees ? 8 : 0)
            | (Blow.bShotBlocked ? 16 : 0) | (static_cast<uint8>(Blow.Side) << 5);
    }

    FSkirmishBlowContext Unpack(uint8 Bits)
    {
        FSkirmishBlowContext Blow;
        Blow.bContact = (Bits & 1) != 0;
        Blow.bInRange = (Bits & 2) != 0;
        Blow.bHigherGround = (Bits & 4) != 0;
        Blow.bTargetInTrees = (Bits & 8) != 0;
        Blow.bShotBlocked = (Bits & 16) != 0;
        Blow.Side = static_cast<ESkirmishSide>(Bits >> 5);
        return Blow;
    }
}

FSkirmishSideView SkirmishExportSide(const USkirmishMatchComponent& Match, int32 Side)
{
    const UGroupCommandComponent& Commands = *Match.GetSideCommands(Side);
    const USkirmishRosterComponent& Roster = *Commands.GetRoster();
    const double Now = Match.GetWorld()->GetTimeSeconds();
    FSkirmishSideView View;
    for (int32 Group = 0; Group < Roster.GetGroupCount(); ++Group)
    {
        const FSkirmishRosterGroup& State = Roster.At(Group);
        const FGroupOrder& Order = Commands.GetOrder(Group);
        const FSkirmishBattleRecord Record = Match.GetBattle()->GetRecord(Side, Group);
        FSkirmishOwnGroup& Out = View.Groups.AddDefaulted_GetRef();
        Out.UnitId = State.Unit.Id;
        Out.Health = State.Health;
        Out.MaxHealth = State.MaxHealth;
        Out.Figures = State.Figures;
        Out.Order = static_cast<uint8>(Order.Kind);
        Out.Goal = Order.Goal;
        Out.bHasYaw = Order.Yaw.IsSet();
        Out.Yaw = Order.Yaw.Get(0.f);
        Out.Leader = Order.Leader;
        Out.bExplicit = Commands.HasExplicitOrder(Group);
        Out.bHoldFire = State.bHoldFire;
        Out.Pick = Match.GetBattle()->GetPick(Side, Group);
        ASkirmishCharacter* Target = Order.Target.Get();
        if (const ASkirmishCharacter* Anchor = Roster.GetAnchor(Group))
        {
            Out.bMoving = Anchor->GetMover()->HasMoveOrder();
            Out.Corners = Anchor->GetMover()->GetRouteCorners();
            if (Order.Kind == EGroupOrder::Follow) { Target = Anchor->GetAttack()->GetPriorityTarget(); }
        }
        // Even the name of an unseen figure stays here.
        Out.Target = Target && Target->IsSeen() ? Target : nullptr;
        Out.DealtTo = Record.DealtTo;
        Out.DealtAge = static_cast<float>(Now - Record.DealtAt);
        Out.TakenAge = static_cast<float>(Now - Record.TakenAt);
        Out.Dealt = Pack(Record.Dealt);
        Out.Taken = Pack(Record.Taken);
    }
    View.Controlled = Commands.GetControlled();
    View.bControlledInHand = Commands.IsControlledInHand();
    for (const FSkirmishMarker& Marker : Match.GetSight()->GetMarkers(Side)) { View.Markers.Add({ .At = Marker.At, .Fade = Marker.Fade }); }
    View.EverSeen = Match.GetSight()->GetEverSeen(Side);
    return View;
}

void SkirmishApplySide(USkirmishMatchComponent& Match, int32 Side, const FSkirmishSideView& View)
{
    UGroupCommandComponent& Commands = *Match.GetSideCommands(Side);
    USkirmishRosterComponent& Roster = *Commands.GetRoster();
    const double Now = Match.GetWorld()->GetTimeSeconds();
    Roster.MirrorCount(View.Groups.Num());
    TArray<FGroupOrder> Orders;
    TArray<bool> Explicit;
    for (int32 Group = 0; Group < View.Groups.Num(); ++Group)
    {
        const FSkirmishOwnGroup& In = View.Groups[Group];
        FSkirmishRosterGroup& State = Roster.At(Group);
        // shortcut: a Group wiped before this machine ever had its figures keeps only its Unit id, no name; look the
        // type up by Army once a guest can join a fight under way.
        if (State.Unit.Id.IsNone()) { State.Unit.Id = In.UnitId; }
        // The view may bring a blow before the figures do, and MirrorFigures would then see no drop.
        if (In.Health < State.Health) { State.HurtAt = Now; }
        // Its figures, where there are any, say it themselves: two sources a moment apart would flicker.
        if (!Roster.GetAnchor(Group)) { State.Health = In.Health; }
        State.MaxHealth = In.MaxHealth;
        State.Figures = In.Figures;
        State.bHoldFire = In.bHoldFire;

        FGroupOrder& Order = Orders.AddDefaulted_GetRef();
        Order.Kind = static_cast<EGroupOrder>(In.Order);
        Order.Goal = In.Goal;
        if (In.bHasYaw) { Order.Yaw = In.Yaw; }
        Order.Leader = In.Leader;
        Explicit.Add(In.bExplicit);
        Order.Target = In.Target.Get();
        if (ASkirmishCharacter* Anchor = Roster.GetAnchor(Group))
        {
            Anchor->GetMover()->MirrorRoute(In.bMoving, In.Corners);
            Anchor->GetAttack()->MirrorPriorityTarget(Order.Kind == EGroupOrder::Follow ? In.Target.Get() : nullptr);
        }

        FSkirmishBattleRecord Record;
        Record.DealtTo = In.DealtTo;
        Record.DealtAt = Now - In.DealtAge;
        Record.TakenAt = Now - In.TakenAge;
        Record.Dealt = Unpack(In.Dealt);
        Record.Taken = Unpack(In.Taken);
        Match.GetBattle()->Mirror(Side, Group, In.Pick, Record);
    }
    Commands.Mirror(Orders, View.Controlled, View.bControlledInHand, Explicit);
    TArray<FSkirmishMarker> Markers;
    for (const FSkirmishMarkerView& Marker : View.Markers) { Markers.Add({ Marker.At, Marker.Fade }); }
    Match.GetSight()->Mirror(Side, Markers, View.EverSeen);
}
