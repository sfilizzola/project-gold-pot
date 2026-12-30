#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "SkirmishSelectionComponent.generated.h"

class ASkirmishCharacter;
class USkirmishFlowComponent;
class USkirmishMatchComponent;

// The player's squad: the Group being controlled, the Groups' numbers and the ones orders reach.
// It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishSelectionComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    // Takes new figures as the squad, with control of the Commander and nothing selected.
    void SetSquad(const TArray<ASkirmishCharacter*>& InSquad);
    // No squad, for a menu or the builder. Call before UnPossess.
    void Clear();
    int32 GetActiveSlot() const { return ActiveSlot; }
    const TArray<TObjectPtr<ASkirmishCharacter>>& GetSquad() const { return Squad; }
    // Controls the group the character at this squad index belongs to (the player never controls a member:
    // the group's anchor is possessed and the rest follow it in formation).
    void SelectSlot(int32 Slot);
    // Controls group number Group (0-based, in team order).
    void SelectGroup(int32 Group);
    // Next living group in team order (wraps).
    void SelectNext();
    // Previous living group (wraps). The controller's left and right bumpers cycle like a carousel.
    void SelectPrevious();
    // Tab: back to the Commander. With none left, control stays where it is and a notice says so.
    void TakeCommander();
    // A number key at Now (game seconds): 0 selects every group, 1-7 that group alone, or with bShift adds or removes
    // it. The same number twice within DoubleTapSeconds takes control of the group.
    void TapNumber(int32 Number, bool bShift, double Now);
    static constexpr double DoubleTapSeconds = 0.3;
    // The next tap is the first of a double tap again.
    void ForgetTap() { LastTap = INDEX_NONE; }

    // The Commander's group has no number; the others are 1-7 in team order. Numbers stay put when groups are lost.
    // INDEX_NONE for a number nobody has.
    int32 GroupForNumber(int32 Number) const;
    // 0 for the Commander's group, INDEX_NONE for a group that does not exist.
    int32 NumberForGroup(int32 Group) const;
    // As the screen names a group: its number, or C for the Commander.
    FString GroupLabel(int32 Group) const;
    FString GroupLabels(const TArray<int32>& Groups) const;
    // The Commander's group, or the one it was at the start once it has fallen.
    int32 UnnumberedGroup() const;
    // Groups are the command selections. A group's anchor is its first living character.
    int32 GetGroupCount() const;
    int32 GetActiveGroup() const;
    // The group of the living Commander, INDEX_NONE without one.
    int32 GetCommanderGroup() const;
    int32 GroupIndexOf(const ASkirmishCharacter* Who) const;
    ASkirmishCharacter* GetGroupAnchor(int32 Group) const;
    TArray<ASkirmishCharacter*> GetGroupMembers(int32 Group) const;
    bool IsFollowing() const;

    // The command group is the set of groups that orders reach. It never holds the controlled group or the Commander.
    // It starts empty (orders reach nobody until groups are selected) and is cleared whenever the player switches group.
    bool IsCommandTarget(int32 Group) const;
    bool IsInCommandGroup(int32 Group) const { return Group >= 0 && Group < 32 && (CommandMask & (1u << Group)) != 0; }
    bool HasSelection() const { return CommandMask != 0; }
    void ClearRecipients() { CommandMask = 0; }
    // Every order that was given ends here. Keeping the selection for a while instead would change only this.
    void OnOrderIssued() { ClearRecipients(); }
    void ToggleCommandGroup(int32 Group);
    // Selects every group except the controlled one and the Commander (0, the pad and launch flags).
    void SelectAllForCommand();
    // The selected groups that are still alive: who the next order reaches.
    TArray<int32> GetRecipients() const;
    // Tactical click on a group (INDEX_NONE: empty ground). Replaces the recipients, or with bModify toggles that one.
    void ClickRecipient(int32 Group, bool bModify);
    // Box selection: replaces the recipients, or with bModify adds to them.
    void BoxRecipients(TConstArrayView<int32> Groups, bool bModify);
    // The groups that may be selected with a member inside the screen box, each once.
    TArray<int32> GroupsInBox(const FBox2D& Box, TFunctionRef<bool(const FVector&, FVector2D&)> ToScreen) const;
    // Hands control on when members of the controlled group, or whole groups, are gone.
    void HandleLosses();

    // A sandbox fight has one unit: key 1 is its key and Tab lets it go or takes it back.
    bool bOneUnit = false;
    FSimpleDelegate OnOneUnitTab;
    // Its unit left to act on its own.
    bool bReleased = false;
    bool IsControlReleased() const { return bOneUnit && bReleased; }
    // The Group moved by hand, INDEX_NONE while the sandbox has let it go.
    int32 HandGroup() const { return IsControlReleased() ? INDEX_NONE : GetActiveGroup(); }
    // The Group that takes no orders, being the Commander's; a released Commander takes them.
    int32 ShieldedGroup() const { return IsControlReleased() ? INDEX_NONE : UnnumberedGroup(); }

private:
    APlayerController& PC() const;
    USkirmishFlowComponent& Flow() const;
    USkirmishMatchComponent& Match() const;
    // On a guest the host possesses the figure; here it is only followed.
    void PossessSlot(int32 Slot);
    // Selects these groups.
    void SetSelection(uint32 Mask);
    int32 FindLivingGroup(int32 From, int32 Step) const;

    UPROPERTY()
    TArray<TObjectPtr<ASkirmishCharacter>> Squad;
    int32 ActiveSlot = INDEX_NONE;
    // The group being controlled, kept so control can pass on when its members are gone.
    int32 ActiveGroupNumber = INDEX_NONE;
    // The Commander's group, remembered from the start so that numbers stay put once it has fallen.
    int32 SpawnCommander = INDEX_NONE;
    bool bCommanderLost = false;   // and the player was told
    uint32 CommandMask = 0;
    // The last plain number tapped and when, for the double tap.
    int32 LastTap = INDEX_NONE;
    double LastTapAt = 0.0;
};
