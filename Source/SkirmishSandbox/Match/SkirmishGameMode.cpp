#include "Match/SkirmishGameMode.h"
#include "Sandbox/SandboxUnitTest.h"
#include "Sandbox/TestCourse.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "Map/SkirmishArena.h"
#include "Player/SkirmishController.h"
#include "Characters/SkirmishProjectile.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishArmyBodies.h"
#include "UI/SkirmishHUD.h"
#include "Movement/SkirmishFormation.h"
#include "Movement/SkirmishDeploy.h"
#include "Army/ArmyRulesSettings.h"
#include "Map/MapPath.h"
#include "Sight/SkirmishSightComponent.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Player/SkirmishDebug.h"
#include "TimerManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Containers/Ticker.h"
#include "Misc/Guid.h"

namespace
{
    // Where each group's anchor stands so that no two groups touch: side by side along Y, facing +X, from the front of
    // the zone, wrapping into further rows behind. Bounds is the ground each group covers around its anchor.
    TArray<FVector2D> PackGroups(const FBox2D& Zone, const TArray<FBox2D>& Bounds)
    {
        constexpr double Margin = 200.0, Gap = 100.0;
        const double MaxWidth = Zone.GetSize().Y - 2.0 * Margin;
        TArray<FVector2D> Anchors;
        Anchors.SetNum(Bounds.Num());
        double Front = Zone.Max.X - Margin;
        for (int32 First = 0; First < Bounds.Num();)
        {
            double Width = Bounds[First].GetSize().Y;
            double Depth = Bounds[First].GetSize().X;
            int32 End = First + 1;
            for (; End < Bounds.Num() && Width + Gap + Bounds[End].GetSize().Y <= MaxWidth; ++End)
            {
                Width += Gap + Bounds[End].GetSize().Y;
                Depth = FMath::Max(Depth, Bounds[End].GetSize().X);
            }
            double Left = Zone.GetCenter().Y - 0.5 * Width;
            for (; First < End; ++First)
            {
                Anchors[First] = FVector2D(Front - Bounds[First].Max.X, Left - Bounds[First].Min.Y);
                Left += Bounds[First].GetSize().Y + Gap;
            }
            Front -= Depth + Gap;
        }
        return Anchors;
    }

    // The ground covered by a group of these formation offsets and body radius.
    FBox2D GroupBounds(const TArray<FVector2D>& Offsets, double Radius)
    {
        const FBox2D Points(Offsets);
        return Points.ExpandBy(Radius);
    }

    // Standing on the map at P, a little above the ground so it settles instead of starting inside it. The scale is part of
    // the spawn: a full-size capsule spawned at a Small character's height would be pushed up out of the ground.
    FTransform StandingSpawn(const AGeneratedMap& Map, const FVector2D& P, EArmyRole Role, const ASkirmishCharacter* Body)
    {
        const float Scale = Body->ScaleForRole(Role);
        return FTransform(FRotator::ZeroRotator, Map.GroundPoint(P) + FVector(0.f, 0.f, Body->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * Scale + 2.f), FVector(Scale));
    }
}

ASkirmishGameMode::ASkirmishGameMode()
{
    PlayerControllerClass = ASkirmishController::StaticClass();
    HUDClass = ASkirmishHUD::StaticClass();
    DefaultPawnClass = nullptr;
}

void ASkirmishGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFlatArena"))) { bGeneratedMapEnabled = false; }
#endif
}

bool ASkirmishGameMode::ParseSeed(const TCHAR* CommandLine, int32& Out)
{
    FString Text;
    if (!FParse::Value(CommandLine, TEXT("SandboxSeed="), Text, /*bShouldStopOnSeparator=*/ false)) { return false; }
    const int32 FirstDigit = Text.StartsWith(TEXT("-")) || Text.StartsWith(TEXT("+")) ? 1 : 0;
    // No 32-bit number is longer than a sign and ten digits.
    if (Text.Len() <= FirstDigit || Text.Len() > 11) { return false; }
    for (int32 i = FirstDigit; i < Text.Len(); ++i)
    {
        if (!FChar::IsDigit(Text[i])) { return false; }
    }
    const int64 Value = FCString::Atoi64(*Text);
    if (Value < MIN_int32 || Value > MAX_int32) { return false; }
    Out = static_cast<int32>(Value);
    return true;
}

bool ASkirmishGameMode::HasFixedSeed() const
{
#if !UE_BUILD_SHIPPING
    int32 Unused = 0;
    return ParseSeed(FCommandLine::Get(), Unused);
#else
    return false;
#endif
}

int32 ASkirmishGameMode::NewPreviewMap()
{
    AGeneratedMap* Map = bGeneratedMapEnabled ? EnsureMap() : nullptr;
    if (!Map) { return 0; }
    ClearMatchActors();
    int32 Seed = RandomSeed();
#if !UE_BUILD_SHIPPING
    ParseSeed(FCommandLine::Get(), Seed);
#endif
    Map->Generate(Seed);
    // The camera stood on the last map's ground.
    ASkirmishController* Player = Cast<ASkirmishController>(GetWorld()->GetFirstPlayerController());
    if (BuilderCamera && Player) { FocusBuilderCamera(Player); }
    return Seed;
}

void ASkirmishGameMode::ClearMatchActors()
{
    TArray<AActor*> Old;
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (It->GetSide() != 0) { Old.Add(*It); }
    }
    for (TActorIterator<ASkirmishProjectile> It(GetWorld()); It; ++It) { Old.Add(*It); }
    for (AActor* Actor : Old) { Actor->Destroy(); }
}

int32 ASkirmishGameMode::TakeSeed()
{
#if !UE_BUILD_SHIPPING
    int32 Fixed = 0;
    if (ParseSeed(FCommandLine::Get(), Fixed)) { return Fixed; }
#endif
    if (NextSeed.IsSet())
    {
        const int32 Seed = NextSeed.GetValue();
        NextSeed.Reset();
        return Seed;
    }
    return RandomSeed();
}

int32 ASkirmishGameMode::RandomSeed()
{
    // Only the seed may be random; everything planned from it is deterministic.
    return static_cast<int32>(GetTypeHash(FGuid::NewGuid()));
}

void ASkirmishGameMode::EnsureBackdrop()
{
    AGeneratedMap* Map = bGeneratedMapEnabled ? EnsureMap() : nullptr;
    if (Map && Map->GetPlan().SizeCm <= 0.f) { Map->Generate(RandomSeed()); }
}

AGeneratedMap* ASkirmishGameMode::EnsureMap()
{
    UWorld* World = GetWorld();
    if (!World) { return nullptr; }
    TArray<ASkirmishArena*> Arenas;
    for (TActorIterator<ASkirmishArena> It(World); It; ++It) { Arenas.Add(*It); }
    for (ASkirmishArena* Arena : Arenas) { Arena->Destroy(); }
    if (AGeneratedMap* Map = AGeneratedMap::Find(World)) { return Map; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return World->SpawnActor<AGeneratedMap>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

AGeneratedMap* ASkirmishGameMode::StartGeneratedMatch()
{
    AGeneratedMap* Map = EnsureMap();
    if (!Map) { return nullptr; }
    ClearMatchActors();
    Map->Generate(TakeSeed());
    return Map;
}

void ASkirmishGameMode::BeginPlay()
{
    Super::BeginPlay();
    // The models lined up in the level are for looking at in the editor (scripts/create_skirmish_map.py).
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("EditorLineup"))) { It->Destroy(); }
    }
    // On a generated map the enemies come with each match.
    if (bGeneratedMapEnabled) { EnsureMap(); }
    else { CreateArena(); }
#if !UE_BUILD_SHIPPING
    // Agent tooling: -SandboxDumpAfter=<seconds> logs the game state once the squad has spawned.
    float DumpAfterSeconds = 0.f;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxDumpAfter="), DumpAfterSeconds) && DumpAfterSeconds > 0.f)
    {
        GetWorldTimerManager().SetTimer(DebugDumpTimer, FTimerDelegate::CreateLambda([this]()
        {
            SkirmishDebug::DumpState(GetWorld());
        }), DumpAfterSeconds, false);
    }
    // -SandboxAutoWalk makes the possessed character walk along -X (clear of the other characters) with a side-on camera, so a screenshot shows the walk cycle.
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxAutoWalk")))
    {
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
        {
            APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
            if (Player && Player->GetPawn() && GetWorld()->GetTimeSeconds() > 1.f)
            {
                if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFollow")))
                {
                    ASkirmishController* Skirmish = Cast<ASkirmishController>(Player);
                    if (Skirmish && !Skirmish->IsFollowing() && !bFollowRequested) { bFollowRequested = true; Skirmish->SelectAllForCommand(); Skirmish->FollowCommander(); }
                }
                Player->SetControlRotation(FRotator(-5.f, 90.f, 0.f));
                Player->GetPawn()->AddMovementInput(-FVector::XAxisVector, 1.f);
            }
            return true;
        }));
    }
    // -SandboxAttack sends every AI group fighting to the enemy line after a second (combat checks without keyboard input).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxAttack")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (ASkirmishController* Skirmish = Cast<ASkirmishController>(GetWorld()->GetFirstPlayerController()))
            {
                Skirmish->SelectAllForCommand();
                // Short of the blocks, which would be in the way.
                Skirmish->OrderMoveTo(FVector(EnemyLineX() - 500.f, 0.f, 0.f), 0.f, EGroupOrder::AttackMove);
            }
        }), 1.5f, false);
    }
    // -SandboxDefend has them defend where they stand (guard pose check).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxDefend")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (ASkirmishController* Skirmish = Cast<ASkirmishController>(GetWorld()->GetFirstPlayerController()))
            {
                Skirmish->SelectAllForCommand();
                Skirmish->StopSelected();
            }
        }), 1.5f, false);
    }
    // -SandboxOrders=<group><what>[x/y]+... sets groups to work, to see them all at once: C defend, E attack-move, V scout
    // and M move with metres ahead and to the right of you, X stop, H hold fire, ! one hit, S select (put these last). Group 0
    // is you, for H and !. For example 1E60/-20+2V40/30+3H.
    FString OrderList;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxOrders="), OrderList))
    {
        FTimerHandle Unused;
        float After = 1.5f;
        FParse::Value(FCommandLine::Get(), TEXT("SandboxOrdersAfter="), After);
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this, OrderList]()
        {
            if (ASkirmishController* Skirmish = Cast<ASkirmishController>(GetWorld()->GetFirstPlayerController())) { SkirmishDebug::GiveOrders(*Skirmish, OrderList); }
        }), After, false);
    }
    // -SandboxOverview views the squad from the fixed builder camera (screenshots of sizes side by side).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxOverview")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            FocusBuilderCamera(Cast<ASkirmishController>(GetWorld()->GetFirstPlayerController()));
        }), 1.5f, false);
    }
    // -SandboxMapShot views the whole generated map from straight above (the player's end at the bottom of the picture).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxMapShot")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            APlayerController* Player = GetWorld()->GetFirstPlayerController();
            ACameraActor* Above = GetWorld()->SpawnActor<ACameraActor>(FVector(0.f, 0.f, 19000.f), FRotator(-90.f, 0.f, 0.f));
            if (Player && Above) { Player->SetViewTarget(Above); }
        }), 1.5f, false);
    }
    // -SandboxTactical raises the tactical view, for screenshots of it.
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxTactical")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (ASkirmishController* Player = Cast<ASkirmishController>(GetWorld()->GetFirstPlayerController()))
            {
                // A tap: pressed and released at once.
                const double Now = GetWorld()->GetTimeSeconds();
                Player->TacticalPressed(Now);
                Player->TacticalReleased(Now);
            }
        }), 1.5f, false);
    }
    // -SandboxShotAfter=<seconds> requests a screenshot (saved under Saved/Screenshots).
    float ShotAfterSeconds = 0.f;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxShotAfter="), ShotAfterSeconds) && ShotAfterSeconds > 0.f)
    {
        GetWorldTimerManager().SetTimer(DebugShotTimer, FTimerDelegate::CreateLambda([this]()
        {
            if (APlayerController* Player = GetWorld()->GetFirstPlayerController())
            {
                Player->ConsoleCommand(TEXT("Shot showui"));
            }
        }), ShotAfterSeconds, false);
    }
#endif
}

void ASkirmishGameMode::CreateArena()
{
    UWorld* World = GetWorld();
    if (!World) { return; }
    // A level that already contains an arena (placed in the editor) is used as is.
    if (TActorIterator<ASkirmishArena>(World)) { return; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    World->SpawnActor<ASkirmishArena>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

float ASkirmishGameMode::EnemyLineX() const
{
    const AGeneratedMap* Map = bGeneratedMapEnabled ? AGeneratedMap::Find(GetWorld()) : nullptr;
    if (Map) { return Map->GetPlan().StartZones[1].GetCenter().X; }
    return -FormationSpot(0, 1).X;
}

bool ASkirmishGameMode::ReadCommandLineTeam(const TCHAR* Switch, FArmyTeam& OutTeam) const
{
    FString Text;
    if (!FParse::Value(FCommandLine::Get(), Switch, Text, /*bShouldStopOnSeparator=*/ false)) { return false; }
    // The value ends at the next space.
    int32 Space = INDEX_NONE;
    if (Text.FindChar(TEXT(' '), Space)) { Text.LeftInline(Space); }
    if (FArmyTeam::Parse(Text, UArmyRulesSettings::GetRules(), OutTeam)) { return true; }
    UE_LOG(LogTemp, Warning, TEXT("Ignoring %s%s: not an Army and Unit types it can afford, such as Elves:Marksmen,Guards."), Switch, *Text);
    return false;
}

FArmyTeam ASkirmishGameMode::MakeEnemyTeam() const
{
    FArmyTeam Team;
    if (ReadCommandLineTeam(TEXT("SandboxEnemyTeam="), Team)) { return Team; }
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    return ArmyRandomTeam(UArmyRulesSettings::GetRules(), Stream);
}

void ASkirmishGameMode::RestartPlayer(AController* NewPlayer)
{
    ASkirmishController* Controller = Cast<ASkirmishController>(NewPlayer);
    if (!Controller || Controller->GetPawn() || Controller->GetStep() != ESkirmishStep::Match) { return; }

#if !UE_BUILD_SHIPPING
    FString Menu;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxMenu="), Menu)) { Controller->OpenMenuForShot(Menu); return; }
#endif
#if !UE_BUILD_SHIPPING
    FSandboxTestSetup Setup;
    TArray<FString> Warnings;
    const bool bSandbox = ParseSandboxTest(FCommandLine::Get(), UArmyRulesSettings::GetRules(), Setup, Warnings);
    for (const FString& Warning : Warnings) { UE_LOG(LogTemp, Warning, TEXT("%s"), *Warning); }
    if (bSandbox)
    {
        Controller->StartSandboxTest(Setup);
        // For screenshots: the fight already begun, or the G view from the first frame.
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFight"))) { Controller->BeginSandboxFight(); }
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxShowHidden"))) { Controller->ToggleShowHidden(); }
        return;
    }
#endif
    FArmyTeam Team;
    if (ReadCommandLineTeam(TEXT("SandboxTeam="), Team)) { SpawnTeams(Controller, Team, MakeEnemyTeam()); return; }
    if (bTeamBuilderEnabled) { Controller->EnterMainMenu(); return; }
    // No builder: the original sandbox squad, four independent Medium characters (each its own group of one).
    ClearCharacters();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    TArray<ASkirmishCharacter*> Squad;
    const AGeneratedMap* Map = bGeneratedMapEnabled ? StartGeneratedMatch() : nullptr;
    TArray<FVector2D> Anchors;
    if (Map)
    {
        TArray<FBox2D> Bounds;
        Bounds.Init(GroupBounds({ FVector2D::ZeroVector }, 42.f), 4);
        Anchors = PackGroups(Map->GetPlan().StartZones[0], Bounds);
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const FTransform Spot = Map ? StandingSpawn(*Map, Anchors[Index], EArmyRole::Archers, GetDefault<ASkirmishCharacter>()) : FTransform(FormationSpot(Index, 4));
        ASkirmishCharacter* Character = GetWorld()->SpawnActor<ASkirmishCharacter>(ASkirmishCharacter::StaticClass(), Spot, Params);
        if (!Character) { continue; }
        Character->SetSlot(Index);
        Squad.Add(Character);
    }
    Controller->SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Controller->GetMatch()->SetEnemySquad({});
    Controller->SetSquad(Squad);
}

void ASkirmishGameMode::ClearCharacters()
{
    if (!GetWorld()) { return; }
    TArray<ASkirmishCharacter*> All;
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It) { All.Add(*It); }
    for (ASkirmishCharacter* Character : All) { Character->Destroy(); }
}

FVector ASkirmishGameMode::FormationSpot(int32 Index, int32 Count)
{
    const int32 PerRow = 8;
    const int32 Row = Index / PerRow;
    const int32 InRow = FMath::Min(Count - Row * PerRow, PerRow);
    const float Spacing = 320.f;   // room for a group's formation beside its neighbour
    const float Y = (Index % PerRow - (InRow - 1) * 0.5f) * Spacing;
    // Rows step back toward -X from the front line, so the whole team stays inside the 40 m arena.
    return FVector(-1000.f - Row * 400.f, Y, 200.f);
}

void ASkirmishGameMode::SpawnTeams(ASkirmishController* Controller, const FArmyTeam& Player, const FArmyTeam& Enemy)
{
    if (!Controller || !GetWorld()) { return; }
    Controller->EndSandboxTest();
    ClearCharacters();
    for (TActorIterator<ASkirmishProjectile> It(GetWorld()); It; ++It) { It->Destroy(); }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const AGeneratedMap* Map = bGeneratedMapEnabled ? StartGeneratedMatch() : nullptr;
    const auto SpawnSide = [&](int32 Side)
    {
        // Each Group is one Unit type: its figures stand in the group's formation around the anchor (the first) and are
        // controlled together. The Commander is group 0.
        const TArray<FArmyUnitType> Units = (Side == 0 ? Player : Enemy).BuildGroups(Rules);
        const ESkirmishArmy Army = (Side == 0 ? Player : Enemy).Army;
        const auto BodyOf = [Army](const FArmyUnitType& Unit) { return SkirmishBodyFor(Army, Unit.Role); };
        const auto OffsetsOf = [&BodyOf](const FArmyUnitType& Unit)
        {
            return SkirmishFormationOffsets(ArmyFigures(Unit.Role), SkirmishSpacingCm * BodyOf(Unit)->StandingScale(Unit.Role));
        };
        // The Team faces the enemy, who is the same seen from the other end.
        const double Turn = Side == 0 ? 1.0 : -1.0;
        TArray<FVector2D> Anchors;
        if (Map)
        {
            TArray<FSkirmishFootprint> Footprints;
            TArray<FBox2D> Bounds;
            for (const FArmyUnitType& Unit : Units)
            {
                const ASkirmishCharacter* Body = BodyOf(Unit);
                FSkirmishFootprint& Footprint = Footprints.AddDefaulted_GetRef();
                for (const FVector2D& Offset : OffsetsOf(Unit)) { Footprint.Offsets.Add(Offset * Turn); }
                Footprint.BodyRadiusCm = Body->GetCapsuleComponent()->GetUnscaledCapsuleRadius() * Body->ScaleForRole(Unit.Role);
                // Room for the circle a Group is checked by, so that packed Groups do not overlap by that measure.
                Bounds.Add(GroupBounds({ FVector2D::ZeroVector }, Footprint.RadiusCm()));
            }
            // Packed for a Team facing +X, then moved off whatever the map put there.
            const FBox2D Zone = Map->GetPlan().StartZones[Side];
            TArray<FVector2D> Packed = PackGroups(Side == 0 ? Zone : FBox2D(-Zone.Max, -Zone.Min), Bounds);
            for (FVector2D& Spot : Packed) { Spot *= Turn; }
            const FMapPathfinder& Paths = Map->GetPathfinder();
            Anchors = SkirmishStartLayout(Zone, Footprints, Packed,
                [&Paths](const FVector2D& P, float Radius) { return Paths.NearestOpen(P, Radius).Equals(P, 1.0); },
                [Map](const FVector2D& P) { return (Map->GetPlan().FlagsAt(P) & Cell_Water) != 0; });
        }
        TArray<ASkirmishCharacter*> Squad;
        for (int32 Group = 0; Group < Units.Num(); ++Group)
        {
            const FArmyUnitType& Unit = Units[Group];
            Squad.Append(SpawnGroup(Unit, Army, Side, Group, [&](const FVector2D& Offset, const ASkirmishCharacter* Body)
            {
                return Map ? StandingSpawn(*Map, Anchors[Group] + Offset * Turn, Unit.Role, Body)
                    : FTransform((FormationSpot(Group, Units.Num()) + FVector(Offset.X, Offset.Y, 0.f)) * FVector(Turn, Turn, 1.0));
            }));
        }
        return Squad;
    };
    const TArray<ASkirmishCharacter*> Squad = SpawnSide(0);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxRevealAll"))) { Controller->GetMatch()->GetSight()->bRevealAll = true; }
#endif
    // The stand-in enemy takes the far end.
    Controller->GetMatch()->SetEnemySquad(SpawnSide(1));
    Controller->SetTeam(Player);
    Controller->SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Controller->SetSquad(Squad);
}

void ASkirmishGameMode::FocusBuilderCamera(ASkirmishController* Controller)
{
    if (!Controller || !GetWorld()) { return; }
    if (!BuilderCamera)
    {
        FActorSpawnParameters Params;
        Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        // 9 m behind the team's front line. The camera outlives each map, so the start zone comes from the rules.
        const FMapRules& Rules = UMapGenSettings::GetRules();
        const float X = bGeneratedMapEnabled ? -0.5f * Rules.SizeCm + Rules.StartDepthCm - 1100.f : -1900.f;
        BuilderCamera = GetWorld()->SpawnActor<ACameraActor>(FVector(X, 0.f, 650.f), FRotator(-22.f, 0.f, 0.f), Params);
    }
    if (!BuilderCamera) { return; }
    // Start areas have hills and rocks now: stand that high above the highest ground out to the team's front line.
    FVector At = BuilderCamera->GetActorLocation();
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    double Ground = 0.0;
    for (double Ahead = 0.0; Map && Ahead <= 1100.0; Ahead += 100.0)
    {
        Ground = FMath::Max(Ground, Map->GroundPoint(FVector2D(At.X + Ahead, At.Y)).Z);
    }
    At.Z = Ground + 650.0;
    const FCollisionShape Room = FCollisionShape::MakeSphere(150.f);
    for (int32 Step = 0; Step < 10 && GetWorld()->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Camera, Room); ++Step) { At.Z += 200.0; }
    BuilderCamera->SetActorLocation(At);
    Controller->SetViewTarget(BuilderCamera);
}

TArray<ASkirmishCharacter*> ASkirmishGameMode::SpawnGroup(const FArmyUnitType& Unit, ESkirmishArmy Army, int32 Side, int32 Group,
    TFunctionRef<FTransform(const FVector2D& Offset, const ASkirmishCharacter* Body)> Place)
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const ASkirmishCharacter* Body = SkirmishBodyFor(Army, Unit.Role);
    TArray<ASkirmishCharacter*> Figures;
    for (const FVector2D& Offset : SkirmishFormationOffsets(ArmyFigures(Unit.Role), SkirmishSpacingCm * Body->StandingScale(Unit.Role)))
    {
        FTransform Spot = Place(Offset, Body);
        Spot.SetRotation(FQuat(FRotator(0.f, Side == 0 ? 0.f : 180.f, 0.f)));
        ASkirmishCharacter* Character = GetWorld()->SpawnActor<ASkirmishCharacter>(Body->GetClass(), Spot, Params);
        if (!Character) { continue; }
        Character->SetSide(Side);
        Character->SetSlot(Group);   // colour and number follow the group
        Character->SetGroupId(Group);
        Character->ApplyUnit(Unit, Rules);
        Figures.Add(Character);
    }
    return Figures;
}

void ASkirmishGameMode::SpawnSandboxTest(ASkirmishController* Controller, const FSandboxTestFight& Fight, TOptional<FVector2D> MySpot)
{
    AGeneratedMap* Map = Controller && GetWorld() ? EnsureMap() : nullptr;
    if (!Map) { return; }
    ClearCharacters();
    for (TActorIterator<ASkirmishProjectile> It(GetWorld()); It; ++It) { It->Destroy(); }
    const FMapRules& MapRules = UMapGenSettings::GetRules();
    Map->Build(PlanTestCourse(MapRules), MapRules);

    const auto Field = [this, Map](const FArmyUnitType& Unit, ESkirmishArmy Army, int32 Side, int32 Group, const FVector2D& Anchor)
    {
        const double Turn = Side == 0 ? 1.0 : -1.0;
        return SpawnGroup(Unit, Army, Side, Group, [&](const FVector2D& Offset, const ASkirmishCharacter* Body)
        {
            return StandingSpawn(*Map, Anchor + Offset * Turn, Unit.Role, Body);
        });
    };
    const TArray<ASkirmishCharacter*> Mine = Field(Fight.Unit, Fight.Army, 0, 0, MySpot.Get(TestCourseStart()));
    TArray<ASkirmishCharacter*> Foes;
    for (int32 Group = 0; Group < Fight.Foes.Num(); ++Group)
    {
        Foes.Append(Field(Fight.Foes[Group].Unit, Fight.FoeArmy, 1, Group, TestCourseFoeSpot(Group, Fight.Foes.Num())));
    }

#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxRevealAll"))) { Controller->GetMatch()->GetSight()->bRevealAll = true; }
#endif
    Controller->GetMatch()->SetEnemySquad(Foes);
    Controller->SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Controller->SetSquad(Mine);

    UGroupCommandComponent* Theirs = Controller->GetMatch()->GetEnemyCommands();
    const ASkirmishCharacter* Me = Controller->GetMatch()->GetCommands()->GetAnchor(0);
    for (int32 Group = 0; Group < Theirs->GetGroupCount() && Group < Fight.Foes.Num(); ++Group)
    {
        const ASkirmishCharacter* Anchor = Theirs->GetAnchor(Group);
        if (!Anchor || !Me) { continue; }
        Theirs->SetPassive(Group, !Fight.Foes[Group].bAttacks);
        Theirs->SetPost(Group, Anchor->GetActorLocation(), Fight.Foes[Group].Move, Me->GetActorLocation());
    }
}
