#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishViewer.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Characters/SkirmishProjectile.h"
#include "Army/ArmyRulesSettings.h"
#include "Engine/World.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/StaticMesh.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/ActorChannel.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // The anchor this member forms on has gone out to fight, so the member goes with it.
    bool AnchorIsOut(const USkirmishMoveComponent& Mover)
    {
        const USkirmishMoveComponent* Leader = Mover.IsFormationMember() ? Mover.GetFollowTarget() : nullptr;
        const ASkirmishCharacter* Anchor = Leader ? Cast<ASkirmishCharacter>(Leader->GetOwner()) : nullptr;
        return Anchor && Anchor->GetAttack()->HasLeftPost();
    }

    FSkirmishReach ReachOf(const FArmyUnitType& Unit, const FArmyWho& Who, const FArmyRules& Rules)
    {
        const FArmyNumbers Numbers = ArmyNumbersOf(Unit.Stats, Who, Rules);
        FSkirmishReach Reach;
        Reach.SpeedCmPerSecond = Numbers.SpeedCm;
        Reach.bShoots = Unit.Stats.Range > 0 && Unit.Stats.Ranged > 0;
        Reach.bPrefersShooting = SkirmishPrefersShooting(Unit.Stats);
        Reach.RangeCm = Numbers.RangeCm;
        Reach.MeleeCm = Rules.Field.ContactCm;
        Reach.SightCm = Numbers.SightCm;
        Reach.BlowSteps = Numbers.BlowSteps;
        Reach.bIgnoresSlow = Numbers.bIgnoresSlow;
        return Reach;
    }
}

ASkirmishCharacter::ASkirmishCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    bReplicates = true;
    SetReplicateMovement(true);
    SetNetUpdateFrequency(20.f);
    GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
    // Characters never push a camera in: a follower behind the controlled body would yank the view.
    GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
    bUseControllerRotationYaw = false;
    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
    // Basic Archers until ApplyUnit says otherwise.
    const FArmyRules Rules;
    if (const FArmyUnitType* Basic = Rules.FindUnit(ESkirmishArmy::OrcsAndGoblins, TEXT("Archers"))) { Unit = *Basic; }
    Reach = ReachOf(Unit, GetWho(), Rules);
    Mover = CreateDefaultSubobject<USkirmishMoveComponent>(TEXT("Mover"));
    Attack = CreateDefaultSubobject<USkirmishAttackComponent>(TEXT("Attack"));
    Throw = CreateDefaultSubobject<USkirmishThrowComponent>(TEXT("Throw"));
    Mover->OnOrdered.BindUObject(Attack, &USkirmishAttackComponent::LetGo);
    GetCharacterMovement()->MaxWalkSpeed = Reach.SpeedCmPerSecond;
    // Characters the player is not possessing still need to fall, settle and walk (follow mode).
    GetCharacterMovement()->bRunPhysicsWithNoController = true;
    // Jump peaks at about 1.3 m (v^2 / 2g with g = 980). Crouching shrinks the capsule from 96 to 60 cm half height.
    GetCharacterMovement()->JumpZVelocity = 500.f;
    GetCharacterMovement()->AirControl = 0.3f;
    GetCharacterMovement()->NavAgentProps.bCanCrouch = true;
    GetCharacterMovement()->SetCrouchedHalfHeight(60.f);
    GetCharacterMovement()->MaxWalkSpeedCrouched = 200.f;

    // A unit with no model of its own borrows the Dwarf Warrior, stretched from its 75 cm half height to fill this capsule.
    // The models stand on Z = 0 and face +Y, so the body is turned to face the actor's +X.
    constexpr float StandInScale = 96.f / 75.f;
    static ConstructorHelpers::FObjectFinder<USkeletalMesh> StandIn(TEXT("/Game/Characters/Armies/Dwarves/Warrior/SK_Warrior.SK_Warrior"));
    USkeletalMeshComponent* Body = GetMesh();
    if (StandIn.Succeeded()) { Body->SetSkeletalMesh(StandIn.Object); }
    Body->SetRelativeLocation(FVector(0, 0, -96));
    Body->SetRelativeRotation(FRotator(0, -90, 0));
    Body->SetRelativeScale3D(FVector(StandInScale));
    Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Body->SetGenerateOverlapEvents(false);
    RunClipSpeed = 150.f * StandInScale;
    static ConstructorHelpers::FClassFinder<UAnimInstance> Blueprint(TEXT("/Game/Characters/Armies/Dwarves/Warrior/ABP_Warrior"));
    if (Blueprint.Succeeded()) { AnimClass = Blueprint.Class; }
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(TEXT("/Game/Characters/Armies/Dwarves/Warrior/A_Warrior_Idle.A_Warrior_Idle"));
    static ConstructorHelpers::FObjectFinder<UAnimSequence> Chop(TEXT("/Game/Characters/Armies/Dwarves/Warrior/A_Warrior_Chop.A_Warrior_Chop"));
    if (Idle.Succeeded()) { IdleAnim = Idle.Object; }
    if (Chop.Succeeded()) { MeleeAnim = Chop.Object; ShootAnim = Chop.Object; }

    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Ghost(TEXT("/Game/Characters/M_Ghost.M_Ghost"));
    if (Ghost.Succeeded()) { GhostMaterial = Ghost.Object; }

    CameraArm = CreateDefaultSubobject<USkirmishCameraRigComponent>(TEXT("CameraArm"));
    CameraArm->SetupAttachment(GetCapsuleComponent());
    CameraArm->SetRelativeLocation(FVector(0, 0, 60));
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraArm, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;
    CameraArm->Camera = FollowCamera;
}

void ASkirmishCharacter::Dress(const TCHAR* Army, const TCHAR* Model, float HalfHeight, float Radius, float RunSpeed,
    const TCHAR* Melee, const TCHAR* Shoot)
{
    bPlaceholder = false;
    RunClipSpeed = RunSpeed;
    GetCapsuleComponent()->InitCapsuleSize(Radius, HalfHeight);
    GetCharacterMovement()->SetCrouchedHalfHeight(HalfHeight * 0.88f);
    const FString Folder = FString::Printf(TEXT("/Game/Characters/Armies/%s/%s/"), Army, Model);
    const auto ObjectPath = [&Folder](const FString& Asset) { return Folder + Asset + TEXT(".") + Asset; };
    const auto Clip = [&ObjectPath, Model](const TCHAR* Move) { return ObjectPath(FString::Printf(TEXT("A_%s_%s"), Model, Move)); };
    // Not static finders: every body asks for its own assets.
    ConstructorHelpers::FObjectFinder<USkeletalMesh> Body(*ObjectPath(FString(TEXT("SK_")) + Model));
    ConstructorHelpers::FClassFinder<UAnimInstance> Blueprint(*(Folder + TEXT("ABP_") + Model));
    ConstructorHelpers::FObjectFinder<UAnimSequence> Idle(*Clip(TEXT("Idle")));
    ConstructorHelpers::FObjectFinder<UAnimSequence> Blow(*Clip(Melee));
    ConstructorHelpers::FObjectFinder<UAnimSequence> Loose(*Clip(Shoot));
    GetMesh()->SetSkeletalMesh(Body.Object);
    GetMesh()->SetRelativeScale3D(FVector::OneVector);
    GetMesh()->SetRelativeLocation(FVector(0, 0, -HalfHeight));
    // The camera orbits the top of the model so a broad body or a mount does
    // not hide the ground ahead.
    const float TopCm = Body.Object ? Body.Object->GetBounds().Origin.Z + Body.Object->GetBounds().BoxExtent.Z : 2.f * HalfHeight;
    CameraArm->SetRelativeLocation(FVector(0, 0, TopCm - HalfHeight));
    AnimClass = Blueprint.Class;
    IdleAnim = Idle.Object;
    MeleeAnim = Blow.Object;
    ShootAnim = Loose.Object;
}

float ASkirmishCharacter::GaitRate(float SpeedCmPerSecond) const
{
    return FMath::Clamp(SpeedCmPerSecond / RunClipSpeed, 0.3f, 4.f);
}

void ASkirmishCharacter::BeginPlay()
{
    Super::BeginPlay();
    bWalking = false;
    // A guest's copy arrives with a Unit id, not a Unit type.
    if (!HasAuthority())
    {
        const FArmyRules& Rules = UArmyRulesSettings::GetRules();
        const FArmyUnitType* Found = Rules.FindUnit(NetArmy, UnitId);
        if (!Found) { Found = Rules.FindCommander(NetArmy); }
        if (Found && Found->Id == UnitId) { ApplyUnit(*Found, Rules); }
    }
    Mover->GroupId = GetGroupId();
    Mover->Side = Side;
    Mover->SetSpeed(Reach.SpeedCmPerSecond);
    if (AnimClass) { GetMesh()->SetAnimInstanceClass(AnimClass); }
    if (!HasAuthority()) { AGeneratedMap::UpdateBlocks(GetWorld()); }
}

void ASkirmishCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ASkirmishCharacter, Side);
    DOREPLIFETIME(ASkirmishCharacter, Slot);
    DOREPLIFETIME(ASkirmishCharacter, GroupId);
    DOREPLIFETIME(ASkirmishCharacter, NetArmy);
    DOREPLIFETIME(ASkirmishCharacter, UnitId);
    DOREPLIFETIME(ASkirmishCharacter, Help);
    DOREPLIFETIME(ASkirmishCharacter, SpawnIndex);
    DOREPLIFETIME(ASkirmishCharacter, GroupHealth);
    DOREPLIFETIME(ASkirmishCharacter, GroupMaxHealth);
}

bool ASkirmishCharacter::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
    const ISkirmishViewer* Viewer = Cast<ISkirmishViewer>(RealViewer);
    return bSeenByFoe || (Viewer && Viewer->GetViewSide() == Side);
}

FRotator ASkirmishCharacter::GetViewRotation() const
{
    // A guest is let go of its figure while that carries out an Order. The engine would then turn the camera by what
    // is blended for spectators, not by the player's own look.
    const APlayerController* Watcher = !Controller && GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
    if (Watcher && Watcher->IsLocalController() && Watcher->GetViewTarget() == this) { return Watcher->GetControlRotation(); }
    return Super::GetViewRotation();
}

ESkirmishGait ASkirmishCharacter::GetGait() const
{
    if (bWalking) { return ESkirmishGait::Jog; }
    // Posture is not replicated to a guest's copy; the crouch it causes is.
    return (HasAuthority() ? IsGuarding() && !IsHandDriven() : IsCrouched()) ? ESkirmishGait::Guard : ESkirmishGait::Idle;
}

FString ASkirmishCharacter::GetAnimName() const
{
    if (AttackAnimRemaining > 0.f && CurrentAttack) { return CurrentAttack == MeleeAnim ? TEXT("Melee") : TEXT("Shoot"); }
    const ESkirmishGait Gait = GetGait();
    return Gait == ESkirmishGait::Guard ? TEXT("Defend") : Gait == ESkirmishGait::Idle ? TEXT("Idle") : TEXT("Walk");
}

void ASkirmishCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    const float Speed = GetVelocity().Size2D();
    const bool bShouldWalk = Speed > 10.f;
    USkeletalMeshComponent* Body = GetMesh();
    bWalking = bShouldWalk;
    if (AttackAnimRemaining > 0.f) { AttackAnimRemaining -= DeltaSeconds; }
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    Mover->SetTerrainFactor(Map ? Map->SpeedFactorAt(GetActorLocation(), Reach.bIgnoresSlow) : 1.f);
    // A guest's copy is moved by the host or by its player's own input.
    if (!HasAuthority()) { return; }
    // Walking on without a target: the body points the way it goes again.
    if (bWalking && !Attack->bAiming) { Mover->AimedYaw.Reset(); }
    Attack->bAiming = false;
    if (Attack->HasPriority() && !Attack->GetPriorityTarget()) { Attack->SetPriorityTarget(nullptr); }
    RefreshPosture();
    const USkirmishMoveComponent* Leader = Mover->GetFollowTarget();
    if (!Leader) { Mover->EndCatchUp(); }
    const bool bHasPriority = Attack->HasPriority();
    const bool bFromSpot = !bHasPriority && Attack->GetFireRule() == EFireRule::FromSpot;
    // Walking with the player or under a move order, so it has no spot of its own.
    const bool bMarching = Mover->HasMoveOrder() || IsHandDriven()
        || (Leader && (Leader->IsHandDriven() || Leader->HasMoveOrder()));
    if (bMarching) { Attack->DropPost(); }
    // A member never breaks formation to fight: it turns to aim from its spot, and goes where its anchor goes.
    // A follower shoots from its formation spot: it keeps after its leader and never holds or leaves a spot to fight.
    const bool bTrailing = Mover->bTrailing;
    const bool bHeldMember = bFromSpot && !bTrailing && !bMarching && Mover->IsFormationMember() && !AnchorIsOut(*Mover);
    TOptional<FVector> HeldSpot;
    if (bHeldMember && !Mover->Post.IsSet()) { HeldSpot = Mover->FormationSpot(true); }
    const bool bMayMove = bHasPriority ? !Mover->IsFormationMember() : bFromSpot ? !Mover->IsFormationMember() && !bTrailing && !bMarching : Leader == nullptr;
    if (!Mover->TickOrderedMove(DeltaSeconds))
    {
        // A priority attack also takes an anchor away from the group it follows; members keep their formation spot.
        if ((bHasPriority || Attack->GetFireRule() != EFireRule::None) && !IsHandDriven() && Attack->TickAttack(DeltaSeconds, bMayMove))
        {
            // Steering toward (or standing at) an enemy: the attack logic has the body.
            // An anchor pulled off a follow drops its catch-up pace.
            if (bFromSpot || !Mover->IsFormationMember()) { Mover->EndCatchUp(); }
        }
        else
        {
            Mover->TickFollow(DeltaSeconds, HeldSpot, bHeldMember);
        }
    }
    if (!Attack->bAiming) { Mover->TurnToFacing(DeltaSeconds); }
}

FVector ASkirmishCharacter::GetEyeLocation() const
{
    return GetActorLocation() + FVector(0.f, 0.f, 0.5f * GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FCollisionQueryParams ASkirmishCharacter::GetSightParams() const
{
    FCollisionQueryParams Params(SCENE_QUERY_STAT(SkirmishSight), false, this);
    return Params;
}

void ASkirmishCharacter::SetSeen(bool bSeen)
{
    const bool bLost = bSeenByFoe && !bSeen;
    bSeenByFoe = bSeen;
    Mover->bSeen = bSeen;
    ApplyVisibility();
    if (bSeen) { LastSeenByFoe = GetActorLocation(); }
    if (bLost && HasAuthority()) { StopSendingToFoes(); }
}

// The engine goes on sending down an open channel until RelevantTimeout has passed, without asking IsNetRelevantFor,
// so close it here with the call the engine itself drops irrelevant actors with.
void ASkirmishCharacter::StopSendingToFoes()
{
    const UNetDriver* Driver = GetWorld()->GetNetDriver();
    if (!Driver) { return; }
    for (UNetConnection* Connection : Driver->ClientConnections)
    {
        if (!Connection || IsNetRelevantFor(Connection->PlayerController, Connection->ViewTarget, FVector::ZeroVector)) { continue; }
        if (UActorChannel* Channel = Connection->FindActorChannelRef(this)) { Channel->Close(EChannelCloseReason::Relevancy); }
    }
}

void ASkirmishCharacter::SetGhost(bool bInGhost)
{
    bGhost = bInGhost;
    ApplyVisibility();
}

void ASkirmishCharacter::SetViewerSide(int32 InSide)
{
    ViewerSide = InSide;
    ApplyVisibility();
}

void ASkirmishCharacter::ApplyVisibility()
{
    // Only the other side from the viewer's is ever out of sight.
    const bool bOut = GetSide() != ViewerSide && !bSeenByFoe;
    // Not the capsule: a shape drawn in game shows its outline.
    GetMesh()->SetHiddenInGame(bOut && !bGhost, true);
    const bool bFade = bOut && bGhost;
    if (bFade == bFaded || !GhostMaterial) { return; }
    bFaded = bFade;
    if (bFade)
    {
        for (int32 i = 0; i < GetMesh()->GetNumMaterials(); ++i) { GetMesh()->SetMaterial(i, GhostMaterial); }
    }
    else
    {
        GetMesh()->EmptyOverrideMaterials();
        }
}

bool ASkirmishCharacter::IsDrawn() const
{
    return !GetMesh()->bHiddenInGame;
}

void ASkirmishCharacter::Strikes(ASkirmishCharacter& Target, bool bMelee, float ShotCmPerSecond)
{
    MulticastStrikes(&Target, bMelee, ShotCmPerSecond);
}

void ASkirmishCharacter::MulticastStrikes_Implementation(ASkirmishCharacter* Target, bool bMelee, float ShotCmPerSecond)
{
    // The others turn as they aim; the one the player leads has nobody to turn it.
    if (Target && IsHandDriven())
    {
        SetActorRotation(FRotator(0.f, (Target->GetActorLocation() - GetActorLocation()).Rotation().Yaw, 0.f));
    }
    UAnimSequence* Blow = bMelee ? MeleeAnim : ShootAnim;
    // A long swing is hurried so that it ends before the next blow.
    const float Seconds = Reach.BlowSteps * ArmyStepSeconds;
    UAnimMontage* Montage = PlayAttackAnim(Blow, Blow ? FMath::Max(1.f, Blow->GetPlayLength() / Seconds) : 1.f);
    // A guest may not have the one struck at: the swing still plays, with nothing to note or to shoot at.
    if (Target) { Attack->NoteAttack(Target); }
    Throw->Begin(Target ? Target->GetActorLocation() : FVector::ZeroVector, Montage, Blow == ShootAnim, Target && !bMelee ? ShotCmPerSecond : 0.f, GetEyeLocation());
}

// Plays an attack once over the upper body; the blueprint blends back to the gait underneath when it ends.
UAnimMontage* ASkirmishCharacter::PlayAttackAnim(UAnimSequence* Anim, float Rate)
{
    UAnimInstance* Instance = GetMesh()->GetAnimInstance();
    if (!Anim || !Instance) { return nullptr; }
    CurrentAttack = Anim;
    AttackAnimRemaining = Anim->GetPlayLength() / Rate;
    // Blends shrink with the swing, so a quick one still reaches its full pose.
    return Instance->PlaySlotAnimationAsDynamicMontage(Anim, TEXT("DefaultSlot"), 0.1f / Rate, 0.15f / Rate, Rate);
}

void ASkirmishCharacter::SetSide(int32 InSide)
{
    Side = InSide;
    Mover->Side = InSide;
    AGeneratedMap::UpdateBlocks(GetWorld());
}

void ASkirmishCharacter::Destroyed()
{
    Super::Destroyed();
    // A guest loses a figure from sight this way too, whatever its side; with two viewers the other may walk round any.
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    if (Side != ViewerSide || !HasAuthority() || (Map && Map->HasTwoViewers())) { AGeneratedMap::UpdateBlocks(GetWorld()); }
}

// Only an enemy that ForSide can see is walked round.
TOptional<FMapFootprint> ASkirmishCharacter::MapBlock(int32 ForSide) const
{
    if (Side == ForSide || IsDead() || !IsSeen()) { return {}; }
    const FVector At = GetActorLocation();
    const double Half = GetCapsuleComponent()->GetScaledCapsuleRadius();
    return FMapFootprint{ FVector2D(At.X, At.Y), FVector2D(Half, Half), 0.f };
}

float ASkirmishCharacter::DistanceToSurface2D(const FVector& From) const
{
    return FMath::Max(0.f, static_cast<float>(FVector::Dist2D(From, GetActorLocation())) - GetCapsuleComponent()->GetScaledCapsuleRadius());
}

// No model has a crouch animation; the stand-in squashes toward the feet so that guarding shows.
void ASkirmishCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    if (bPlaceholder) { GetMesh()->SetRelativeScale3D(GetDefault<ACharacter>(GetClass())->GetMesh()->GetRelativeScale3D() * FVector(1.f, 1.f, 0.65f)); }
}

void ASkirmishCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
    Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
    GetMesh()->SetRelativeScale3D(GetDefault<ACharacter>(GetClass())->GetMesh()->GetRelativeScale3D());
}

float ASkirmishCharacter::StandingScale(EArmyRole InRole) const
{
    const ASkirmishCharacter* Defaults = GetClass()->GetDefaultObject<ASkirmishCharacter>();
    return Defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * ScaleForRole(InRole) / 96.f;
}

float ASkirmishCharacter::ScaleForRole(EArmyRole InRole) const
{
    // Only the placeholder is scaled: it has no model of its own for the Brute.
    return bPlaceholder && InRole == EArmyRole::Brute ? 1.5f : 1.f;
}

void ASkirmishCharacter::Fall()
{
    bFallen = true;
    Destroy();
}

void ASkirmishCharacter::SetNetIdentity(ESkirmishArmy InArmy, int32 InSpawnIndex)
{
    NetArmy = InArmy;
    SpawnIndex = InSpawnIndex;
    RefreshReach(UArmyRulesSettings::GetRules());
}

void ASkirmishCharacter::SetHelp(uint64 InHelp)
{
    if (Help == InHelp) { return; }
    Help = InHelp;
    OnRep_Help();
}

void ASkirmishCharacter::OnRep_Help() { RefreshReach(UArmyRulesSettings::GetRules()); }

void ASkirmishCharacter::RefreshReach(const FArmyRules& Rules)
{
    Reach = ReachOf(Unit, GetWho(), Rules);
    Mover->SetSpeed(Reach.SpeedCmPerSecond);
    Mover->bIgnoresSlow = Reach.bIgnoresSlow;
}

void ASkirmishCharacter::ApplyUnit(const FArmyUnitType& InUnit, const FArmyRules& Rules)
{
    Unit = InUnit;
    UnitId = Unit.Id;
    // The stat is the real speed in the arena (cm/s). Crouching is slower, in the same proportion as before (200 of 450).
    RefreshReach(Rules);
    BodyScale = StandingScale(Unit.Role);
    SetActorScale3D(FVector(ScaleForRole(Unit.Role)));

    UCharacterMovementComponent* Movement = GetCharacterMovement();
    // Jump height follows body size (a Medium peaks near 1.3 m): v^2 scales with the scale.
    Movement->JumpZVelocity = 500.f * FMath::Sqrt(BodyScale);
    // Keep the camera framing the same share of the body.
    if (CameraArm) { CameraArm->TargetArmLength = 400.f * BodyScale; }
}

void ASkirmishCharacter::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);
    // Characters placed in the editor show the idle pose instead of the raw T-pose.
    if (IdleAnim && GetMesh())
    {
        GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
        GetMesh()->SetAnimation(IdleAnim);
        // Nothing ticks the pose outside play, so evaluate it once now.
        GetMesh()->TickAnimation(0.f, false);
        GetMesh()->RefreshBoneTransforms();
    }
}

void ASkirmishCharacter::SetSlot(int32 InSlot)
{
    Slot = InSlot;
    Mover->GroupId = GetGroupId();
#if WITH_EDITOR
    SetActorLabel(FString::Printf(TEXT("Character %d"), Slot + 1));
#endif
}

FLinearColor ASkirmishCharacter::SlotColor(int32 InSlot)
{
    static const FLinearColor Colors[] = {
        FLinearColor(.8f, .52f, .12f), FLinearColor(.85f, .22f, .08f),
        FLinearColor(.12f, .55f, .35f), FLinearColor(.12f, .4f, .85f),
        FLinearColor(.6f, .2f, .75f), FLinearColor(.1f, .7f, .75f),
        FLinearColor(.85f, .8f, .15f), FLinearColor(.85f, .45f, .65f)
    };
    return Colors[FMath::Max(InSlot, 0) % UE_ARRAY_COUNT(Colors)];
}

// Read afresh every tick, so that whatever changes the order, the rule or the post, the posture follows.
void ASkirmishCharacter::RefreshPosture()
{
    if (IsHandDriven()) { return; }
    // Members of a group on the move stay on their feet so the group keeps pace.
    const USkirmishMoveComponent* Leader = Mover->GetFollowTarget();
    const bool bLed = (Leader && (Leader->IsHandDriven() || (Mover->IsFormationMember() && Leader->HasMoveOrder()))) || AnchorIsOut(*Mover);
    if (IsGuarding() && !Attack->HasLeftPost() && !Mover->HasMoveOrder() && !bLed) { Crouch(); } else { UnCrouch(); }
}
