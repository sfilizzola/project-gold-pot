#include "Player/SkirmishSelectionComponent.h"
#include "Characters/SkirmishCharacter.h"
#include "Combat/SkirmishBattleComponent.h"
#include "GameFramework/PlayerController.h"
#include "Match/SkirmishMatchComponent.h"
#include "Orders/GroupCommandComponent.h"
#include "Player/SkirmishCamera.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishGamepadComponent.h"
#include "Player/SkirmishLinkComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Player/SkirmishViewComponent.h"

APlayerController& USkirmishSelectionComponent::PC() const { return *CastChecked<APlayerController>(GetOwner()); }
USkirmishFlowComponent& USkirmishSelectionComponent::Flow() const { return *GetOwner()->FindComponentByClass<USkirmishFlowComponent>(); }
USkirmishMatchComponent& USkirmishSelectionComponent::Match() const { return *USkirmishMatchComponent::Find(GetWorld()); }

namespace
{
    const TCHAR* const AlreadyCommander = TEXT("You already control the Commander");
    template <class T> T& Sibling(const UActorComponent& Self) { return *Self.GetOwner()->FindComponentByClass<T>(); }
}

int32 USkirmishSelectionComponent::GetGroupCount() const { return Match().GetCommands()->GetRoster()->GetGroupCount(); }
int32 USkirmishSelectionComponent::GetCommanderGroup() const { return Match().GetCommands()->GetRoster()->GetCommanderGroup(); }
int32 USkirmishSelectionComponent::GroupIndexOf(const ASkirmishCharacter* Who) const { return Match().GetCommands()->GetRoster()->GroupIndexOf(Who); }
ASkirmishCharacter* USkirmishSelectionComponent::GetGroupAnchor(int32 Group) const { return Match().GetCommands()->GetRoster()->GetAnchor(Group); }
TArray<ASkirmishCharacter*> USkirmishSelectionComponent::GetGroupMembers(int32 Group) const { return Match().GetCommands()->GetRoster()->GetMembers(Group); }

FString USkirmishSelectionComponent::GroupLabels(const TArray<int32>& Groups) const
{
    FString Out;
    for (const int32 Group : Groups) { Out += (Out.IsEmpty() ? TEXT("") : TEXT(", ")) + GroupLabel(Group); }
    return Out;
}

void USkirmishSelectionComponent::Clear()
{
    Squad.Reset();
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    SpawnCommander = INDEX_NONE;
    LastTap = INDEX_NONE;
    CommandMask = 0;
}

void USkirmishSelectionComponent::SetSquad(const TArray<ASkirmishCharacter*>& InSquad)
{
    Squad.Reset();
    ActiveSlot = INDEX_NONE;   // a new squad is possessed afresh, whatever slot was controlled before
    for (ASkirmishCharacter* Who : InSquad) { Squad.Add(Who); }
    // A guest's sides are filled from what the host sends.
    if (PC().HasAuthority()) { Match().GetSideCommands(Match().GetLocalSide())->SetCharacters(InSquad); }
    Match().SetSides();
    CommandMask = 0;
    Sibling<USkirmishOrderInputComponent>(*this).DropAll();
    Sibling<USkirmishOrderInputComponent>(*this).DropPreview();
    Sibling<USkirmishGamepadComponent>(*this).CloseWheel();
    SpawnCommander = GetCommanderGroup();
    bCommanderLost = false;
    for (const int32 Side : { 0, 1 }) { Match().GetSideCommands(Side)->OnSighting.RemoveAll(&Sibling<USkirmishNoticeComponent>(*this)); }
    Match().GetCommands()->OnSighting.AddUObject(&Sibling<USkirmishNoticeComponent>(*this), &USkirmishNoticeComponent::OnScoutSighting);
    LastTap = INDEX_NONE;
    // Every match starts in a fresh action view.
    ActiveGroupNumber = INDEX_NONE;
    Sibling<USkirmishViewComponent>(*this).Reset();
    // The player starts as the Commander. Only the test squad and a -SandboxTeam= without C have none.
    if (SpawnCommander != INDEX_NONE) { SelectGroup(SpawnCommander); }
    else { SelectSlot(0); }
    Sibling<USkirmishViewComponent>(*this).FaceAction();
}

int32 USkirmishSelectionComponent::GetActiveGroup() const
{
    return Squad.IsValidIndex(ActiveSlot) ? GroupIndexOf(Squad[ActiveSlot]) : INDEX_NONE;
}

void USkirmishSelectionComponent::SelectSlot(int32 Slot)
{
    if (Squad.IsValidIndex(Slot)) { SelectGroup(GroupIndexOf(Squad[Slot])); }
}

void USkirmishSelectionComponent::SelectGroup(int32 Group)
{
    ASkirmishCharacter* Anchor = GetGroupAnchor(Group);
    const int32 Slot = Anchor ? Squad.Find(Anchor) : INDEX_NONE;
    if (Slot == INDEX_NONE || Slot == ActiveSlot) { return; }
    // A match starts with the Commander controlled.
    if (Flow().IsArranging() && ActiveSlot != INDEX_NONE) { return; }
    CommandMask = 0;   // only switching control starts a fresh selection
    Sibling<USkirmishOrderInputComponent>(*this).DropAll();
    Sibling<USkirmishNoticeComponent>(*this).Dismiss(AlreadyCommander);   // no longer true
    PossessSlot(Slot);
}

void USkirmishSelectionComponent::PossessSlot(int32 Slot)
{
    const FRotator ViewRotation = PC().GetControlRotation();
    // Do not leave the previous character stuck crouching or jumping when the key is still down.
    if (ACharacter* Body = Cast<ACharacter>(PC().GetPawn()))
    {
        Body->UnCrouch();
        Body->StopJumping();
    }
    if (PC().HasAuthority()) { PC().Possess(Squad[Slot]); }
    else
    {
        // Before the orders below, so that the host has let the Group go when they arrive.
        Sibling<USkirmishLinkComponent>(*this).Control(GroupIndexOf(Squad[Slot]));
        PC().SetViewTarget(Squad[Slot]);
    }
    ActiveSlot = Slot;
    ActiveGroupNumber = GetActiveGroup();
    Sibling<USkirmishViewComponent>(*this).StopRecentering();
    if (const ASkirmishCharacter* Anchor = Squad[Slot]) { Sibling<USkirmishViewComponent>(*this).StartSwitchCamera(*Anchor); }
    UE_LOG(LogTemp, Display, TEXT("SANDBOX_SELECT now controlling slot %d (group %d)"), Slot, GetActiveGroup());
    PC().SetControlRotation(ViewRotation);
    // A released unit that loses its front figure stays released, and keeps its order.
    if (IsControlReleased())
    {
        if (ASkirmishCharacter* Anchor = Squad[Slot]) { Anchor->SetReleased(true); }
        return;
    }
    const int32 Left = Match().GetCommands()->GetControlled();
    // Asked before letting go. A Group whose order only waits out movement input still has it.
    const bool bHandLed = !Match().GetCommands()->HasExplicitOrder(Left);
    Match().GetSideCommands(Match().GetLocalSide())->SetControlled(GetActiveGroup());
    // A group the player leaves with no order carries on attacking the enemy it was set on.
    const int32 Pick = Match().GetBattle()->GetPick(Match().GetLocalSide(), Left);
    if (bHandLed && Left != GetActiveGroup() && Pick != INDEX_NONE)
    {
        FGroupOrder Order;
        Order.Kind = EGroupOrder::AttackTarget;
        Order.Target = Match().GetEnemyCommands()->GetRoster()->GetAnchor(Pick);
        // Not if it cannot be seen: that order would only walk the group off to where it was.
        // The pick is kept, to strike it when it is seen again.
        if (Order.Target.IsValid() && Order.Target->IsSeen())
        {
            // Not explicit: coming back to the Group finds it in hand.
            Match().GetSideCommands(Match().GetLocalSide())->Issue(Left, Order, false);
            Match().GetBattle()->Pick(Match().GetLocalSide(), Left, INDEX_NONE);
        }
    }
    if (Squad[Slot]) { Squad[Slot]->UnCrouch(); }   // the player starts standing; Ctrl crouches again
}

void USkirmishSelectionComponent::HandleLosses()
{
    if (Flow().Step != ESkirmishStep::Match || ActiveGroupNumber == INDEX_NONE) { return; }
    if (SpawnCommander != INDEX_NONE && !bCommanderLost && GetCommanderGroup() == INDEX_NONE)
    {
        bCommanderLost = true;
        Sibling<USkirmishNoticeComponent>(*this).Notify(TEXT("The Commander is lost"));
    }
    for (int32 Group = 0; Group < GetGroupCount() && Group < 32; ++Group)
    {
        if (!GetGroupAnchor(Group)) { CommandMask &= ~(1u << Group); }
    }
    if (Squad.IsValidIndex(ActiveSlot) && IsValid(Squad[ActiveSlot])) { return; }

    // The group itself if anyone is left in it, else the Commander, else the next living group.
    const int32 Commander = GetCommanderGroup();
    const int32 Next = GetGroupAnchor(ActiveGroupNumber) || Commander == INDEX_NONE ? FindLivingGroup(ActiveGroupNumber - 1, 1) : Commander;
    if (Next != INDEX_NONE)
    {
        if (Next != ActiveGroupNumber)   // control switched
        {
            CommandMask = 0;
            Sibling<USkirmishOrderInputComponent>(*this).DropAll();
        }
        PossessSlot(Squad.Find(GetGroupAnchor(Next)));
        return;
    }
    CommandMask = 0;
    ActiveSlot = INDEX_NONE;
    ActiveGroupNumber = INDEX_NONE;
    Match().GetSideCommands(Match().GetLocalSide())->SetControlled(INDEX_NONE);
    Sibling<USkirmishViewComponent>(*this).ResetViewMode();
    PC().UnPossess();
    Sibling<USkirmishViewComponent>(*this).HoldView();
}

int32 USkirmishSelectionComponent::UnnumberedGroup() const
{
    const int32 Living = GetCommanderGroup();
    return Living != INDEX_NONE ? Living : SpawnCommander;
}

int32 USkirmishSelectionComponent::GroupForNumber(int32 Number) const
{
    if (Number < 1 || Number > 7) { return INDEX_NONE; }
    // The sandbox has one unit, and 1 is its key even when it is a Commander.
    if (bOneUnit && Number == 1 && GetGroupCount() > 0) { return 0; }
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        if (NumberForGroup(Group) == Number) { return Group; }
    }
    return INDEX_NONE;
}

int32 USkirmishSelectionComponent::NumberForGroup(int32 Group) const
{
    if (Group < 0 || Group >= GetGroupCount()) { return INDEX_NONE; }
    const int32 Commander = UnnumberedGroup();
    if (Group == Commander) { return 0; }
    return Commander != INDEX_NONE && Commander < Group ? Group : Group + 1;
}

FString USkirmishSelectionComponent::GroupLabel(int32 Group) const
{
    const int32 Number = NumberForGroup(Group);
    return Number == 0 ? FString(TEXT("C")) : FString::FromInt(Number);
}

void USkirmishSelectionComponent::TapNumber(int32 Number, bool bShift, double Now)
{
    if (!Flow().IsOrdering()) { return; }
    const bool bTwice = !bShift && Number == LastTap && Now - LastTapAt <= DoubleTapSeconds;
    LastTap = bShift ? INDEX_NONE : Number;
    LastTapAt = Now;
    if (Number == 0)
    {
        SelectAllForCommand();
        return;
    }
    const int32 Group = GroupForNumber(Number);
    if (!GetGroupAnchor(Group) || Group == HandGroup()) { return; }
    if (bShift) { ToggleCommandGroup(Group); }
    else if (bTwice)
    {
        LastTap = INDEX_NONE;
        SelectGroup(Group);
    }
    else { SetSelection(1u << Group); }
}

void USkirmishSelectionComponent::TakeCommander()
{
    if (!Flow().IsPlaying()) { return; }
    LastTap = INDEX_NONE;
    // In the sandbox there is one unit: Tab lets it go and takes it back.
    if (bOneUnit)
    {
        OnOneUnitTab.ExecuteIfBound();
        return;
    }
    const int32 Commander = GetCommanderGroup();
    if (Commander == INDEX_NONE)
    {
        Sibling<USkirmishNoticeComponent>(*this).Notify(TEXT("There is no Commander to return to"));
        return;
    }
    if (Commander == GetActiveGroup())
    {
        Sibling<USkirmishNoticeComponent>(*this).Notify(AlreadyCommander);
        return;
    }
    SelectGroup(Commander);
}

void USkirmishSelectionComponent::ToggleCommandGroup(int32 Group)
{
    // Neither the group the player controls (it moves with the player) nor the Commander is ever selected.
    if (Group >= 0 && Group < 32 && Group < GetGroupCount() && Group != HandGroup() && Group != ShieldedGroup()) { SetSelection(CommandMask ^ (1u << Group)); }
}

void USkirmishSelectionComponent::SelectAllForCommand()
{
    CommandMask = 0;
    for (int32 Group = 0; Group < GetGroupCount() && Group < 32; ++Group) { ToggleCommandGroup(Group); }
}

// The first group with anyone left, stepping from From (which is looked at last). INDEX_NONE if all are gone.
int32 USkirmishSelectionComponent::FindLivingGroup(int32 From, int32 Step) const
{
    const int32 Count = GetGroupCount();
    for (int32 i = 1; i <= Count; ++i)
    {
        const int32 Group = ((From + Step * i) % Count + Count) % Count;
        if (GetGroupAnchor(Group)) { return Group; }
    }
    return INDEX_NONE;
}

void USkirmishSelectionComponent::SelectNext() { SelectGroup(FindLivingGroup(GetActiveGroup(), 1)); }

void USkirmishSelectionComponent::SelectPrevious() { SelectGroup(FindLivingGroup(GetActiveGroup(), -1)); }

// Whose order the HUD shows as current: the selected groups, or just the group you control when none are selected.
bool USkirmishSelectionComponent::IsCommandTarget(int32 Group) const
{
    if (Group < 0) { return false; }
    return CommandMask == 0 ? Group == GetActiveGroup() : IsInCommandGroup(Group);
}

bool USkirmishSelectionComponent::IsFollowing() const
{
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        if (GetGroupAnchor(Group) && Match().GetCommands()->GetOrder(Group).Kind == EGroupOrder::Follow) { return true; }
    }
    return false;
}

TArray<int32> USkirmishSelectionComponent::GetRecipients() const
{
    TArray<int32> Out;
    for (int32 Group = 0; Group < GetGroupCount(); ++Group)
    {
        if (IsInCommandGroup(Group) && Group != HandGroup() && GetGroupAnchor(Group)) { Out.Add(Group); }
    }
    return Out;
}

void USkirmishSelectionComponent::ClickRecipient(int32 Group, bool bModify)
{
    if (Group == INDEX_NONE)
    {
        if (!bModify) { CommandMask = 0; }
        return;
    }
    if (Group == HandGroup() || Group == ShieldedGroup() || !GetGroupAnchor(Group) || Group >= 32) { return; }
    if (bModify) { ToggleCommandGroup(Group); }
    else { SetSelection(1u << Group); }
}

void USkirmishSelectionComponent::BoxRecipients(TConstArrayView<int32> Groups, bool bModify)
{
    if (!bModify) { CommandMask = 0; }
    for (const int32 Group : Groups)
    {
        if (!IsInCommandGroup(Group)) { ToggleCommandGroup(Group); }
    }
}

TArray<int32> USkirmishSelectionComponent::GroupsInBox(const FBox2D& Box, TFunctionRef<bool(const FVector&, FVector2D&)> ToScreen) const
{
    TArray<int32> Out;
    for (const ASkirmishCharacter* Who : Squad)
    {
        FVector2D Screen;
        const int32 Group = GroupIndexOf(Who);
        if (Group != INDEX_NONE && Group != HandGroup() && Group != ShieldedGroup() && ToScreen(Who->GetActorLocation(), Screen) && Box.IsInsideOrOn(Screen))
        {
            Out.AddUnique(Group);
        }
    }
    Out.Sort();
    return Out;
}

void USkirmishSelectionComponent::SetSelection(uint32 Mask)
{
    CommandMask = Mask;
    if (Mask != 0) { Sibling<USkirmishNoticeComponent>(*this).DismissSelectPrompt(); }   // done as it asked
}
