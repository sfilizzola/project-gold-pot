#include "Player/SkirmishSelectionComponent.h"
#include "Player/SkirmishNoticeComponent.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "TestSupport/SkirmishOrderTestHelpers.h"
#include "TestSupport/RecipientTestHelpers.h"
#include "Sight/SkirmishSightComponent.h"
#include "UI/SkirmishHudState.h"

ORDER_TEST(FRecipientSelectTest, "Player.Recipients.ClickBoxCancelAndOwnKey")
bool FRecipientSelectTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,L1,S1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    C->GetSelection()->ClickRecipient(1, false);
    TestTrue(TEXT("click selects"), C->GetSelection()->GetRecipients() == TArray<int32>({ 1 }));
    C->GetSelection()->ClickRecipient(2, false);
    TestTrue(TEXT("click replaces"), C->GetSelection()->GetRecipients() == TArray<int32>({ 2 }));
    C->GetSelection()->ClickRecipient(3, true);
    TestTrue(TEXT("shift adds"), C->GetSelection()->GetRecipients() == TArray<int32>({ 2, 3 }));
    C->GetSelection()->ClickRecipient(3, true);
    TestTrue(TEXT("shift removes"), C->GetSelection()->GetRecipients() == TArray<int32>({ 2 }));
    C->GetSelection()->ClickRecipient(0, false);
    TestTrue(TEXT("clicking your own group changes nothing"), C->GetSelection()->GetRecipients() == TArray<int32>({ 2 }));
    C->GetSelection()->ClickRecipient(INDEX_NONE, true);
    TestEqual(TEXT("shift on empty ground keeps"), C->GetSelection()->GetRecipients().Num(), 1);
    C->GetSelection()->ClickRecipient(INDEX_NONE, false);
    TestEqual(TEXT("empty ground clears"), C->GetSelection()->GetRecipients().Num(), 0);

    // Screen = world X/Y: a box round groups 0, 1 and 2 takes the members once each and never the controlled group.
    const auto Flat = [](const FVector& W, FVector2D& S) { S = FVector2D(W); return true; };
    const FBox2D Box(FVector2D(-1500, -1500), FVector2D(500, 200));
    const TArray<int32> Boxed = C->GetSelection()->GroupsInBox(Box, Flat);
    TestTrue(TEXT("box takes groups once"), Boxed == TArray<int32>({ 1, 2 }));
    C->GetSelection()->ClickRecipient(3, false);
    C->GetSelection()->BoxRecipients(Boxed, true);
    TestTrue(TEXT("shift box adds"), C->GetSelection()->GetRecipients() == TArray<int32>({ 1, 2, 3 }));
    C->GetSelection()->BoxRecipients(Boxed, false);
    TestTrue(TEXT("box replaces"), C->GetSelection()->GetRecipients() == TArray<int32>({ 1, 2 }));

    C->GetSelection()->SelectGroup(0);
    TestEqual(TEXT("own number keeps recipients"), C->GetSelection()->GetRecipients().Num(), 2);
    C->GetSelection()->SelectGroup(8);
    TestEqual(TEXT("empty slot keeps recipients"), C->GetSelection()->GetRecipients().Num(), 2);
    C->CancelPressed();
    TestEqual(TEXT("cancel clears"), C->GetSelection()->GetRecipients().Num(), 0);
    C->GetSelection()->SelectAllForCommand();
    C->GetSelection()->SelectGroup(1);
    TestEqual(TEXT("switching control clears"), C->GetSelection()->GetRecipients().Num(), 0);
    return true;
}

ORDER_TEST(FRecipientNewSquadTest, "Player.NewSquadForgetsSelection")
bool FRecipientNewSquadTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,L1,S1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    Choose(C, { 1, 2 });
    C->GetOrderInput()->PreviewPlacement(FVector(1200.f, 0.f, 0.f), TOptional<float>());
    TestEqual(TEXT("two chosen"), C->GetSelection()->GetRecipients().Num(), 2);
    TestNotNull(TEXT("with a preview"), C->GetOrderInput()->GetPreview());

    SpawnCodes(Skirmish, TEXT("C1,M1,L1,S1"));
    TestEqual(TEXT("nobody chosen"), C->GetSelection()->GetRecipients().Num(), 0);
    TestNull(TEXT("no preview"), C->GetOrderInput()->GetPreview());
    TestTrue(TEXT("no notice"), C->GetNotices()->GetNotice().IsEmpty());
    return true;
}

#endif
