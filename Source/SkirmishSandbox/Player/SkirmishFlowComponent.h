#pragma once

#include "CoreMinimal.h"
#include "Army/ArmyTeam.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "Match/SkirmishMatchComponent.h"
#include "Player/SkirmishMenu.h"
#include "SkirmishFlowComponent.generated.h"

class USkirmishArrangeComponent;
class USkirmishGamepadComponent;
class USkirmishLinkComponent;
class USkirmishOrderInputComponent;
class USkirmishSelectionComponent;
class USkirmishTeamBuilderComponent;
class USkirmishViewComponent;

// Where the player is: which screen, or the match, and whether the menu is over it. Moves between them.
// It sits on a player controller.
UCLASS()
class SKIRMISHSANDBOX_API USkirmishFlowComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    ESkirmishStep Step = ESkirmishStep::Match;
    bool bMatchMenu = false;
    // The step or the match menu changed: whoever draws screens shows the right one.
    FSimpleMulticastDelegate OnStepChanged;
    // The match and its figures are being left for a menu or the builder.
    FSimpleMulticastDelegate OnLeavingMatch;
    // The test course is the map in the world; the main menu wants a full one.
    bool bCourseShown = false;

    ESkirmishStep GetStep() const { return Step; }
    bool IsMatchMenuOpen() const { return bMatchMenu; }
    bool IsInTeamBuilder() const { return Step == ESkirmishStep::Builder; }
    // Arranging: both Teams are on the field and nothing runs until the match begins.
    bool IsArranging() const { return Step == ESkirmishStep::Arrange; }
    // In a match with nothing over it: the player's keys act on the match.
    bool IsPlaying() const { return Step == ESkirmishStep::Match && !bMatchMenu; }
    // Orders are given while playing, and held while arranging.
    bool IsOrdering() const { return IsPlaying() || IsArranging(); }

    // Against a guest or a host, from the moment the guest joins until one of them leaves.
    bool IsTwoPlayer() const;
    // All that is known of the enemy before the match.
    ESkirmishArmy GetEnemyArmy() const;
    // The same enemy comes back with the next start.
    void KeepEnemy() { KeptEnemy = CurrentEnemy; }
    // Takes the field with the builder's Team against a new enemy.
    bool StartMatch();
    void EndMatch(ESkirmishOutcome Result);
    // A side is gone.
    void OnMatchOver(ESkirmishOutcome Result);
    void GiveUp();
    // From the result: the same Team again, a new enemy and a new map.
    // Between two players it is a vote for the same again from the other ends.
    void Rematch();
    // A vote for another map, with Teams chosen again.
    void NewMap();
    void EnterMainMenu();
    // A map has just been loaded: the main menu, or the screen that loading it was for.
    void EnterFirstMenu();
    // Loads the arena open to another player, or waits again on one already open.
    void HostGame();
    void EnterHostWait();
    void EnterJoin();
    // Goes to the host there, and keeps the address. False for what is no address.
    bool JoinGame(const FString& Address);
    // Returns to the match this guest dropped from, if still within 60 s.
    bool RejoinGame();
    // Travels to a host URL (address, Steam ID or rejoin), without changing the saved typed address.
    void Connect(const FString& Url);
    // Acts on an accepted Steam invite or its failure. Called each tick.
    void FollowInvite();
    // Answer to OnInviteAsks: true joins the invited match, false declines it.
    void AnswerInvite(bool bJoin);
    // Fired once when an invite arrives during a two-player match so the UI can ask first.
    FSimpleMulticastDelegate OnInviteAsks;
    // Fired when an invite fails while on a screen, carrying the reason to show.
    DECLARE_MULTICAST_DELEGATE_OneParam(FOnInviteNote, const FString&);
    FOnInviteNote OnInviteNote;
    // On its way to a host. Ends in the host's match, or back at the Join screen with the reason.
    bool IsConnecting() const;
    // The host has not answered.
    void StopConnecting();
    // Neither waiting for a player nor joining one: the main menu.
    void CancelNetwork();
    // Opens a map or an address. Tests replace it.
    TFunction<void(const FString& Url)> Travel;
    void EnterNewGame();
    // From New game to the team builder; the next match plays the map shown.
    void ContinueToBuilder();
    // Another map behind the New game screen. Nothing elsewhere, or when the seed is fixed.
    void RegenerateMap();
    bool CanRegenerate() const;
    // The seed of the generated map behind the screen, 0 when there is none.
    int32 GetPreviewSeed() const;
    // One screen back: New game, hosting and joining to the main menu, the builder to New game. Elsewhere nothing.
    void MenuBack();
    // The menu over a match, which goes on behind it. It takes all input: whatever was held is let go.
    void OpenMatchMenu();
    void CloseMatchMenu();
    // Clears the squad and view and looks at the map behind a menu or the builder.
    void LeaveMatch();

private:
    void OpenMenu(ESkirmishStep Menu);
    void GoTo(const FString& Url);
    void EndConnecting();
    FTimerHandle Connecting;
    APlayerController& PC() const;
    USkirmishArrangeComponent& Arrange() const;
    USkirmishTeamBuilderComponent& Builder() const;
    USkirmishGamepadComponent& Gamepad() const;
    USkirmishLinkComponent& Link() const;
    USkirmishMatchComponent& Match() const;
    USkirmishOrderInputComponent& OrderInput() const;
    USkirmishSelectionComponent& Selection() const;
    USkirmishViewComponent& View() const;

    // Kept while the player is back in the builder.
    TOptional<FArmyTeam> KeptEnemy;
    FArmyTeam CurrentEnemy;
    bool bInviteAsked = false;
};
