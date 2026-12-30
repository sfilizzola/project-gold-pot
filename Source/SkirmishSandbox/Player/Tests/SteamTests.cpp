#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "Engine/GameInstance.h"
#include "Match/SkirmishVersusComponent.h"
#include "Misc/ScopeExit.h"
#include "OnlineSessionSettings.h"
#include "Player/SkirmishFlowComponent.h"
#include "Player/SkirmishNetwork.h"
#include "Player/SkirmishSteam.h"

#define STEAM_TEST(Class, Name) ORDER_TEST(Class, "Player." Name)

namespace
{
    struct FDummySessionInfo : FOnlineSessionInfo
    {
        const uint8* GetBytes() const override { return nullptr; }
        int32 GetSize() const override { return 0; }
        bool IsValid() const override { return true; }
        FString ToString() const override { return TEXT("dummy"); }
        FString ToDebugString() const override { return TEXT("dummy"); }
        const FUniqueNetId& GetSessionId() const override { return *Id; }
        FUniqueNetIdRef Id = FUniqueNetIdString::Create(TEXT("lobby-1"), NAME_None);
    };

    FOnlineSessionSearchResult ValidInviteResult()
    {
        FOnlineSessionSearchResult Result;
        Result.Session.OwningUserId = FUniqueNetIdString::Create(TEXT("friend-1"), NAME_None);
        Result.Session.SessionInfo = MakeShared<FDummySessionInfo>();
        return Result;
    }
}

STEAM_TEST(FSteamAbsentTest, "SteamIsAbsentInTests")
bool FSteamAbsentTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    Skirmish.GameInstance->Init();
    ON_SCOPE_EXIT { Skirmish.GameInstance->Shutdown(); };
    USkirmishSteam* Steam = USkirmishSteam::Find(*Skirmish.Controller);
    if (!TestNotNull(TEXT("subsystem"), Steam)) { return false; }
    TestFalse(TEXT("absent in tests"), Steam->IsAvailable());
    Steam->Pretend = true;
    TestTrue(TEXT("pretended present"), Steam->IsAvailable());
    Steam->Pretend = false;
    TestFalse(TEXT("pretended absent"), Steam->IsAvailable());
    return true;
}

STEAM_TEST(FLobbyIsInviteOnlyTest, "LobbyIsInviteOnly")
bool FLobbyIsInviteOnlyTest::RunTest(const FString&)
{
    const FOnlineSessionSettings S = SkirmishLobbySettings();
    TestTrue(TEXT("a Steam lobby"), S.bUsesPresence && S.bUseLobbiesIfAvailable && S.bShouldAdvertise);
    TestTrue(TEXT("invited only"), S.bAllowInvites && !S.bAllowJoinViaPresence && !S.bAllowJoinViaPresenceFriendsOnly && !S.bIsLANMatch);
    TestEqual(TEXT("two players"), S.NumPublicConnections, 2);
    return true;
}

STEAM_TEST(FInviteCannotBeJoinedTest, "InviteThatCannotBeJoined")
bool FInviteCannotBeJoinedTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    Skirmish.GameInstance->Init();
    ON_SCOPE_EXIT { Skirmish.GameInstance->Shutdown(); };
    USkirmishSteam* Steam = USkirmishSteam::Find(*Skirmish.Controller);
    if (!TestNotNull(TEXT("subsystem"), Steam)) { return false; }

    FString Url, Why;
    Steam->Receive(false, FOnlineSessionSearchResult());
    TestTrue(TEXT("failed invite taken"), Steam->TakeInvite(Url, Why));
    TestTrue(TEXT("no url"), Url.IsEmpty());
    TestEqual(TEXT("gone"), Why, FString(TEXT("That match is no longer there.")));
    TestFalse(TEXT("taken once"), Steam->TakeInvite(Url, Why));

    Steam->Receive(true, FOnlineSessionSearchResult());
    TestTrue(TEXT("incompatible invite taken"), Steam->TakeInvite(Url, Why));
    TestTrue(TEXT("no url"), Url.IsEmpty());
    TestEqual(TEXT("version mismatch"), Why, FString(TEXT("The host has another version of the game.")));
    return true;
}

STEAM_TEST(FInviteAsksFirstTest, "InviteAsksFirst")
bool FInviteAsksFirstTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    Skirmish.GameInstance->Init();
    ON_SCOPE_EXIT { Skirmish.GameInstance->Shutdown(); };
    USkirmishSteam* Steam = USkirmishSteam::Find(*Skirmish.Controller);
    USkirmishFlowComponent* Flow = Skirmish.Controller->GetFlow();
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(Skirmish.World);
    if (!TestTrue(TEXT("setup"), Steam && Flow && Versus)) { return false; }

    int32 Asked = 0;
    Flow->OnInviteAsks.AddLambda([&]() { ++Asked; });

    // In the main menu and in a solo match, accepts without asking.
    Flow->EnterMainMenu();
    Steam->Receive(true, ValidInviteResult());
    TestTrue(TEXT("held"), Steam->HasInvite());
    Flow->FollowInvite();
    TestEqual(TEXT("main menu does not ask"), Asked, 0);
    TestFalse(TEXT("accepted right away"), Steam->HasInvite());

    Flow->StartMatch();
    Steam->Receive(true, ValidInviteResult());
    Flow->FollowInvite();
    TestEqual(TEXT("solo match does not ask"), Asked, 0);
    TestFalse(TEXT("accepted right away"), Steam->HasInvite());

    // Two-player phases: Choosing, Arranging, Fighting, Result each ask once.
    Versus->Join(0);
    Versus->Join(1);   // Choosing
    const auto CheckPhaseAsks = [&](const TCHAR* Label, ESkirmishPhase Expected)
    {
        TestEqual(Label, Versus->GetPhase(), Expected);
        const int32 Before = Asked;
        Steam->Receive(true, ValidInviteResult());
        Flow->FollowInvite();
        Flow->FollowInvite();   // second tick does not ask again
        TestEqual(FString::Printf(TEXT("%s asks once"), Label), Asked, Before + 1);
        TestTrue(FString::Printf(TEXT("%s still held"), Label), Steam->HasInvite());
        TestEqual(FString::Printf(TEXT("%s phase untouched"), Label), Versus->GetPhase(), Expected);
        Flow->AnswerInvite(false);
        TestFalse(FString::Printf(TEXT("%s declined"), Label), Steam->HasInvite());
        TestEqual(FString::Printf(TEXT("%s phase stays"), Label), Versus->GetPhase(), Expected);
    };
    CheckPhaseAsks(TEXT("Choosing"), ESkirmishPhase::Choosing);

    Versus->SubmitTeam(0, TEXT("Elves:Guards"));
    Versus->SubmitTeam(1, TEXT("Dwarves:Guards"));   // Arranging
    CheckPhaseAsks(TEXT("Arranging"), ESkirmishPhase::Arranging);

    Versus->Ready(0);
    Versus->Ready(1);   // Fighting
    CheckPhaseAsks(TEXT("Fighting"), ESkirmishPhase::Fighting);

    Versus->GiveUp(0);   // Result
    CheckPhaseAsks(TEXT("Result"), ESkirmishPhase::Result);

    // Answering true accepts the held invite.
    Steam->Receive(true, ValidInviteResult());
    Flow->FollowInvite();
    Flow->AnswerInvite(true);
    TestFalse(TEXT("accepted"), Steam->HasInvite());
    return true;
}

STEAM_TEST(FInviteLeavesWhatIsOnTest, "InviteLeavesWhatIsOn")
bool FInviteLeavesWhatIsOnTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish(/*bGenerated=*/ true);
    if (!TestTrue(TEXT("world"), Skirmish.IsReady())) { return false; }
    Skirmish.GameInstance->Init();
    ON_SCOPE_EXIT { Skirmish.GameInstance->Shutdown(); };
    const FString Before = SkirmishLastAddress();
    ON_SCOPE_EXIT { SkirmishKeepAddress(Before); };

    USkirmishSteam* Steam = USkirmishSteam::Find(*Skirmish.Controller);
    USkirmishFlowComponent* Flow = Skirmish.Controller->GetFlow();
    USkirmishVersusComponent* Versus = USkirmishVersusComponent::Find(Skirmish.World);
    TArray<FString> Travels;
    Flow->Travel = [&](const FString& Url) { Travels.Add(Url); };

    // From main menu.
    Flow->EnterMainMenu();
    Steam->PendingUrl = TEXT("steam.123:7777");
    Flow->FollowInvite();
    TestEqual(TEXT("travels from menu"), Travels.Last(), FString(TEXT("steam.123:7777")));
    TestEqual(TEXT("open to nobody"), Versus->GetPhase(), ESkirmishPhase::Solo);
    TestEqual(TEXT("typed address kept"), SkirmishLastAddress(), Before);

    // From solo match.
    Flow->StartMatch();
    Steam->PendingUrl = TEXT("steam.123:7777");
    Flow->FollowInvite();
    TestEqual(TEXT("travels from solo"), Travels.Last(), FString(TEXT("steam.123:7777")));
    TestEqual(TEXT("open to nobody"), Versus->GetPhase(), ESkirmishPhase::Solo);
    TestEqual(TEXT("typed address kept"), SkirmishLastAddress(), Before);

    // From hosting with a guest.
    Versus->Join(0);
    Versus->Join(1);
    Steam->PendingUrl = TEXT("steam.123:7777");
    Flow->FollowInvite();
    TestEqual(TEXT("travels from hosting"), Travels.Last(), FString(TEXT("steam.123:7777")));
    TestEqual(TEXT("open to nobody"), Versus->GetPhase(), ESkirmishPhase::Solo);
    TestEqual(TEXT("typed address kept"), SkirmishLastAddress(), Before);
    return true;
}

#endif
