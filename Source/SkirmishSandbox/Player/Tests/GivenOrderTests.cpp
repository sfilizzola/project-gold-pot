#include "Player/SkirmishGivenOrdersComponent.h"
#include "Player/SkirmishOrderInputComponent.h"
#include "Match/SkirmishMatchComponent.h"
#include "Characters/SkirmishCharacter.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "TestSupport/SkirmishOrderTestHelpers.h"

ORDER_TEST(FGivenOrderTest, "Player.GivenOrders")
bool FGivenOrderTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    USkirmishGivenOrdersComponent& Given = *C->FindComponentByClass<USkirmishGivenOrdersComponent>();
    const UGroupCommandComponent& Commands = *C->GetMatch()->GetCommands();
    const auto Flag = [&](int32 Group)
    {
        const ASkirmishCharacter* Anchor = C->GetSelection()->GetGroupAnchor(Group);
        return Given.FlagFor(Group, Commands.GetOrder(Group), Anchor->GetActorLocation(), Anchor->GetMover()->HasMoveOrder());
    };

    TestFalse(TEXT("setup is nobody's order"), Given.LineAge(1).IsSet() || Flag(1).IsSet());
    C->GetSelection()->SelectAllForCommand();
    TestEqual(TEXT("ordered"), C->GetOrderInput()->OrderMoveTo(FVector(1500.f, 0.f, 96.f)), 2);
    TestTrue(TEXT("a line, just now"), Given.LineAge(1).IsSet() && *Given.LineAge(1) < 0.1f);
    if (!TestTrue(TEXT("a flag"), Flag(1).IsSet())) { return false; }
    const FVector Planted = *Flag(1);
    TestEqual(TEXT("planted on the floor even for a raised aim"), Planted.Z, 0.0);

    C->GetSelection()->SelectAllForCommand();
    TestEqual(TEXT("no room there"), C->GetOrderInput()->OrderMoveTo(FVector(50000.f, 0.f, 0.f)), 0);
    TestTrue(TEXT("refused: the flag stays put"), Flag(1).IsSet() && Flag(1)->Equals(Planted, 1.0));

    Skirmish.Tick(900);
    TestFalse(TEXT("there: no flag"), Flag(1).IsSet());
    FVector Centre = FVector::ZeroVector;
    const auto Members = C->GetSelection()->GetGroupMembers(1);
    for (const ASkirmishCharacter* Member : Members) { Centre += Member->GetActorLocation() / Members.Num(); }
    TestTrue(TEXT("it stood in the middle of the group"), FVector::Dist2D(Centre, Planted) < 100.0);

    C->GetSelection()->GetGroupAnchor(1)->Destroy();
    Skirmish.Tick(300);
    TestFalse(TEXT("a new anchor, still there: no flag"), Flag(1).IsSet());

    MoveGroupTo(C->GetMatch()->GetCommands(), 1, FVector2D(-600.f, 0.f));
    TestTrue(TEXT("away from it: back"), Flag(1).IsSet() && Flag(1)->Equals(Planted, 1.0));

    // A scout keeps the spot it will go back to.
    FGroupOrder Before = Commands.GetOrder(2);
    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->OrderMoveTo(FVector(0.f, 900.f, 0.f), TOptional<float>(), EGroupOrder::Scout);
    TestTrue(TEXT("the earlier spot is remembered"), Given.FlagFor(2, Before, FVector(-600.f, 0.f, 0.f), false).IsSet());

    C->GetSelection()->SelectAllForCommand();
    C->GetOrderInput()->StopSelected();
    MoveGroupTo(C->GetMatch()->GetCommands(), 1, FVector2D(-600.f, -900.f));
    TestFalse(TEXT("stopped: neither line nor flag"), Given.LineAge(1).IsSet() || Flag(1).IsSet());

    ASkirmishCharacter* Enemy = SpawnEnemy(Skirmish, FVector2D(1500.f, 1500.f));
    Skirmish.Tick(1);
    C->GetSelection()->SelectAllForCommand();
    FSkirmishAim Aim;
    Aim.Kind = ESkirmishAim::Enemy;
    Aim.Enemy = Enemy;
    Aim.Point = Enemy->GetActorLocation();
    TestTrue(TEXT("attack"), C->GetOrderInput()->OrderContext(Aim));
    TestTrue(TEXT("an attack: a line, no flag"), Given.LineAge(2).IsSet() && !Flag(2).IsSet());

    Skirmish.Tick(300);
    Given.Replay();
    TestTrue(TEXT("shown again"), Given.LineAge(2).IsSet() && *Given.LineAge(2) < 0.1f);
    SpawnCodes(Skirmish, TEXT("C1,M1,M1"));
    TestFalse(TEXT("a new squad forgets"), Given.LineAge(2).IsSet());
    return true;
}

ORDER_TEST(FPreviewOnlyWhenPlacingTest, "Player.PreviewOnlyWhenPlacing")
bool FPreviewOnlyWhenPlacingTest::RunTest(const FString&)
{
    FSkirmishTestWorld Skirmish;
    if (!TestTrue(TEXT("team"), SpawnSpread(Skirmish, TEXT("C1,M1,M1")))) { return false; }
    ASkirmishController* C = Skirmish.Controller;
    auto& Input = *C->GetOrderInput();
    C->GetSelection()->SelectAllForCommand();
    TestFalse(TEXT("chosen alone"), Input.WantsPreview());
    Input.ArmOrder(EKeys::T, EOrderVerb::Move);
    TestTrue(TEXT("T waits"), Input.WantsPreview());
    Input.Disarm();
    TestFalse(TEXT("put away"), Input.WantsPreview());
    FSkirmishAim Ground;
    Ground.Kind = ESkirmishAim::Ground;
    Ground.Point = FVector(600.f, 0.f, 0.f);
    Input.BeginOrder(Ground);
    TestTrue(TEXT("button held"), Input.WantsPreview());
    return true;
}
#endif
