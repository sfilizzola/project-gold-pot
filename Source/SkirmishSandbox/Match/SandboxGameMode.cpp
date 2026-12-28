#include "Match/SandboxGameMode.h"
#include "Sandbox/SandboxUnitTest.h"
#include "Sandbox/TestCourse.h"
#include "EngineUtils.h"
#include "Map/GeneratedMap.h"
#include "Map/SandboxArena.h"
#include "Player/SandboxController.h"
#include "Characters/SandboxProjectile.h"
#include "Characters/SandboxDummy.h"
#include "Characters/SandboxArmyBodies.h"
#include "UI/SandboxHUD.h"
#include "Movement/SkirmishFormation.h"
#include "Movement/ArmyDeploy.h"
#include "Army/ArmyRulesSettings.h"
#include "Map/MapPath.h"
#include "Sight/ArmySightComponent.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "Player/SandboxDebug.h"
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
    FTransform StandingSpawn(const AGeneratedMap& Map, const FVector2D& P, EArmyRole Role, const ASandboxDummy* Body)
    {
        const float Scale = Body->ScaleForRole(Role);
        return FTransform(FRotator::ZeroRotator, Map.GroundPoint(P) + FVector(0.f, 0.f, Body->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * Scale + 2.f), FVector(Scale));
    }
}

ASandboxGameMode::ASandboxGameMode()
{
    PlayerControllerClass = ASandboxController::StaticClass();
    HUDClass = ASandboxHUD::StaticClass();
    DefaultPawnClass = nullptr;
}

void ASandboxGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFlatArena"))) { bGeneratedMapEnabled = false; }
#endif
}

bool ASandboxGameMode::ParseSeed(const TCHAR* CommandLine, int32& Out)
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

bool ASandboxGameMode::HasFixedSeed() const
{
#if !UE_BUILD_SHIPPING
    int32 Unused = 0;
    return ParseSeed(FCommandLine::Get(), Unused);
#else
    return false;
#endif
}

int32 ASandboxGameMode::NewPreviewMap()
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
    ASandboxController* Player = Cast<ASandboxController>(GetWorld()->GetFirstPlayerController());
    if (BuilderCamera && Player) { FocusBuilderCamera(Player); }
    return Seed;
}

void ASandboxGameMode::ClearMatchActors()
{
    TArray<AActor*> Old;
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It)
    {
        if (It->GetSide() != 0) { Old.Add(*It); }
    }
    for (TActorIterator<ASandboxProjectile> It(GetWorld()); It; ++It) { Old.Add(*It); }
    for (AActor* Actor : Old) { Actor->Destroy(); }
}

int32 ASandboxGameMode::TakeSeed()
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

int32 ASandboxGameMode::RandomSeed()
{
    // Only the seed may be random; everything planned from it is deterministic.
    return static_cast<int32>(GetTypeHash(FGuid::NewGuid()));
}

void ASandboxGameMode::EnsureBackdrop()
{
    AGeneratedMap* Map = bGeneratedMapEnabled ? EnsureMap() : nullptr;
    if (Map && Map->GetPlan().SizeCm <= 0.f) { Map->Generate(RandomSeed()); }
}

AGeneratedMap* ASandboxGameMode::EnsureMap()
{
    UWorld* World = GetWorld();
    if (!World) { return nullptr; }
    TArray<ASandboxArena*> Arenas;
    for (TActorIterator<ASandboxArena> It(World); It; ++It) { Arenas.Add(*It); }
    for (ASandboxArena* Arena : Arenas) { Arena->Destroy(); }
    if (AGeneratedMap* Map = AGeneratedMap::Find(World)) { return Map; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return World->SpawnActor<AGeneratedMap>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

AGeneratedMap* ASandboxGameMode::StartGeneratedMatch()
{
    AGeneratedMap* Map = EnsureMap();
    if (!Map) { return nullptr; }
    ClearMatchActors();
    Map->Generate(TakeSeed());
    return Map;
}

void ASandboxGameMode::BeginPlay()
{
    Super::BeginPlay();
    // The models lined up in the level are for looking at in the editor (scripts/create_sandbox_map.py).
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
            SandboxDebug::DumpState(GetWorld());
        }), DumpAfterSeconds, false);
    }
    // -SandboxAutoWalk makes the possessed dummy walk along -X (clear of the other dummies) with a side-on camera, so a screenshot shows the walk cycle.
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxAutoWalk")))
    {
        FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
        {
            APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
            if (Player && Player->GetPawn() && GetWorld()->GetTimeSeconds() > 1.f)
            {
                if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFollow")))
                {
                    ASandboxController* Sandbox = Cast<ASandboxController>(Player);
                    if (Sandbox && !Sandbox->IsFollowing() && !bFollowRequested) { bFollowRequested = true; Sandbox->SelectAllForCommand(); Sandbox->FollowCommander(); }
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
            if (ASandboxController* Sandbox = Cast<ASandboxController>(GetWorld()->GetFirstPlayerController()))
            {
                Sandbox->SelectAllForCommand();
                // Short of the blocks, which would be in the way.
                Sandbox->OrderMoveTo(FVector(EnemyLineX() - 500.f, 0.f, 0.f), 0.f, EGroupOrder::AttackMove);
            }
        }), 1.5f, false);
    }
    // -SandboxDefend has them defend where they stand (guard pose check).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxDefend")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            if (ASandboxController* Sandbox = Cast<ASandboxController>(GetWorld()->GetFirstPlayerController()))
            {
                Sandbox->SelectAllForCommand();
                Sandbox->StopSelected();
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
            if (ASandboxController* Sandbox = Cast<ASandboxController>(GetWorld()->GetFirstPlayerController())) { SandboxDebug::GiveOrders(*Sandbox, OrderList); }
        }), After, false);
    }
    // -SandboxOverview views the squad from the fixed builder camera (screenshots of sizes side by side).
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxOverview")))
    {
        FTimerHandle Unused;
        GetWorldTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            FocusBuilderCamera(Cast<ASandboxController>(GetWorld()->GetFirstPlayerController()));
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
            if (ASandboxController* Player = Cast<ASandboxController>(GetWorld()->GetFirstPlayerController()))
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

void ASandboxGameMode::CreateArena()
{
    UWorld* World = GetWorld();
    if (!World) { return; }
    // A level that already contains an arena (placed in the editor) is used as is.
    if (TActorIterator<ASandboxArena>(World)) { return; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    World->SpawnActor<ASandboxArena>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

float ASandboxGameMode::EnemyLineX() const
{
    const AGeneratedMap* Map = bGeneratedMapEnabled ? AGeneratedMap::Find(GetWorld()) : nullptr;
    if (Map) { return Map->GetPlan().StartZones[1].GetCenter().X; }
    return -FormationSpot(0, 1).X;
}

bool ASandboxGameMode::ReadCommandLineTeam(const TCHAR* Switch, FArmyTeam& OutTeam) const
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

FArmyTeam ASandboxGameMode::MakeEnemyTeam() const
{
    FArmyTeam Team;
    if (ReadCommandLineTeam(TEXT("SandboxEnemyTeam="), Team)) { return Team; }
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    return ArmyRandomTeam(UArmyRulesSettings::GetRules(), Stream);
}

void ASandboxGameMode::RestartPlayer(AController* NewPlayer)
{
    ASandboxController* Controller = Cast<ASandboxController>(NewPlayer);
    if (!Controller || Controller->GetPawn() || Controller->GetStep() != ESandboxStep::Match) { return; }

#if !UE_BUILD_SHIPPING
    FString Menu;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxMenu="), Menu)) { Controller->OpenMenuForShot(Menu); return; }
#endif
#if !UE_BUILD_SHIPPING
    FSandboxTestSetup Sandbox;
    TArray<FString> Warnings;
    const bool bSandbox = ParseSandboxTest(FCommandLine::Get(), UArmyRulesSettings::GetRules(), Sandbox, Warnings);
    for (const FString& Warning : Warnings) { UE_LOG(LogTemp, Warning, TEXT("%s"), *Warning); }
    if (bSandbox)
    {
        Controller->StartSandboxTest(Sandbox);
        // For screenshots: the fight already begun, or the G view from the first frame.
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxFight"))) { Controller->BeginSandboxFight(); }
        if (FParse::Param(FCommandLine::Get(), TEXT("SandboxShowHidden"))) { Controller->ToggleShowHidden(); }
        return;
    }
#endif
    FArmyTeam Team;
    if (ReadCommandLineTeam(TEXT("SandboxTeam="), Team)) { SpawnTeams(Controller, Team, MakeEnemyTeam()); return; }
    if (bTeamBuilderEnabled) { Controller->EnterMainMenu(); return; }
    // No builder: the original sandbox squad, four independent Medium dummies (each its own group of one).
    ClearDummies();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    TArray<ASandboxDummy*> Squad;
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
        const FTransform Spot = Map ? StandingSpawn(*Map, Anchors[Index], EArmyRole::Archers, GetDefault<ASandboxDummy>()) : FTransform(FormationSpot(Index, 4));
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(ASandboxDummy::StaticClass(), Spot, Params);
        if (!Dummy) { continue; }
        Dummy->SetSlot(Index);
        Squad.Add(Dummy);
    }
    Controller->SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Controller->SetEnemySquad({});
    Controller->SetSquad(Squad);
}

void ASandboxGameMode::ClearDummies()
{
    if (!GetWorld()) { return; }
    TArray<ASandboxDummy*> All;
    for (TActorIterator<ASandboxDummy> It(GetWorld()); It; ++It) { All.Add(*It); }
    for (ASandboxDummy* Dummy : All) { Dummy->Destroy(); }
}

FVector ASandboxGameMode::FormationSpot(int32 Index, int32 Count)
{
    const int32 PerRow = 8;
    const int32 Row = Index / PerRow;
    const int32 InRow = FMath::Min(Count - Row * PerRow, PerRow);
    const float Spacing = 320.f;   // room for a group's formation beside its neighbour
    const float Y = (Index % PerRow - (InRow - 1) * 0.5f) * Spacing;
    // Rows step back toward -X from the front line, so the whole team stays inside the 40 m arena.
    return FVector(-1000.f - Row * 400.f, Y, 200.f);
}

void ASandboxGameMode::SpawnTeams(ASandboxController* Controller, const FArmyTeam& Player, const FArmyTeam& Enemy)
{
    if (!Controller || !GetWorld()) { return; }
    Controller->EndSandboxTest();
    ClearDummies();
    for (TActorIterator<ASandboxProjectile> It(GetWorld()); It; ++It) { It->Destroy(); }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const AGeneratedMap* Map = bGeneratedMapEnabled ? StartGeneratedMatch() : nullptr;
    const auto SpawnSide = [&](int32 Side)
    {
        // Each Group is one Unit type: its figures stand in the group's formation around the anchor (the first) and are
        // controlled together. The Commander is group 0.
        const TArray<FArmyUnitType> Units = (Side == 0 ? Player : Enemy).BuildGroups(Rules);
        const ESandboxArmy Army = (Side == 0 ? Player : Enemy).Army;
        const auto BodyOf = [Army](const FArmyUnitType& Unit) { return SandboxBodyFor(Army, Unit.Role); };
        const auto OffsetsOf = [&BodyOf](const FArmyUnitType& Unit)
        {
            return SkirmishFormationOffsets(ArmyFigures(Unit.Role), SkirmishSpacingCm * BodyOf(Unit)->StandingScale(Unit.Role));
        };
        // The Team faces the enemy, who is the same seen from the other end.
        const double Turn = Side == 0 ? 1.0 : -1.0;
        TArray<FVector2D> Anchors;
        if (Map)
        {
            TArray<FArmyFootprint> Footprints;
            TArray<FBox2D> Bounds;
            for (const FArmyUnitType& Unit : Units)
            {
                const ASandboxDummy* Body = BodyOf(Unit);
                FArmyFootprint& Footprint = Footprints.AddDefaulted_GetRef();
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
            Anchors = ArmyStartLayout(Zone, Footprints, Packed,
                [&Paths](const FVector2D& P, float Radius) { return Paths.NearestOpen(P, Radius).Equals(P, 1.0); },
                [Map](const FVector2D& P) { return (Map->GetPlan().FlagsAt(P) & Cell_Water) != 0; });
        }
        TArray<ASandboxDummy*> Squad;
        for (int32 Group = 0; Group < Units.Num(); ++Group)
        {
            const FArmyUnitType& Unit = Units[Group];
            Squad.Append(SpawnGroup(Unit, Army, Side, Group, [&](const FVector2D& Offset, const ASandboxDummy* Body)
            {
                return Map ? StandingSpawn(*Map, Anchors[Group] + Offset * Turn, Unit.Role, Body)
                    : FTransform((FormationSpot(Group, Units.Num()) + FVector(Offset.X, Offset.Y, 0.f)) * FVector(Turn, Turn, 1.0));
            }));
        }
        return Squad;
    };
    const TArray<ASandboxDummy*> Squad = SpawnSide(0);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxRevealAll"))) { Controller->GetSight()->bRevealAll = true; }
#endif
    // The stand-in enemy takes the far end.
    Controller->SetEnemySquad(SpawnSide(1));
    Controller->SetTeam(Player);
    Controller->SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Controller->SetSquad(Squad);
}

void ASandboxGameMode::FocusBuilderCamera(ASandboxController* Controller)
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

TArray<ASandboxDummy*> ASandboxGameMode::SpawnGroup(const FArmyUnitType& Unit, ESandboxArmy Army, int32 Side, int32 Group,
    TFunctionRef<FTransform(const FVector2D& Offset, const ASandboxDummy* Body)> Place)
{
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const ASandboxDummy* Body = SandboxBodyFor(Army, Unit.Role);
    TArray<ASandboxDummy*> Figures;
    for (const FVector2D& Offset : SkirmishFormationOffsets(ArmyFigures(Unit.Role), SkirmishSpacingCm * Body->StandingScale(Unit.Role)))
    {
        FTransform Spot = Place(Offset, Body);
        Spot.SetRotation(FQuat(FRotator(0.f, Side == 0 ? 0.f : 180.f, 0.f)));
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(Body->GetClass(), Spot, Params);
        if (!Dummy) { continue; }
        Dummy->SetSide(Side);
        Dummy->SetSlot(Group);   // colour and number follow the group
        Dummy->SetGroupId(Group);
        Dummy->ApplyUnit(Unit, Rules);
        Figures.Add(Dummy);
    }
    return Figures;
}

void ASandboxGameMode::SpawnSandboxTest(ASandboxController* Controller, const FSandboxTestFight& Fight, TOptional<FVector2D> MySpot)
{
    AGeneratedMap* Map = Controller && GetWorld() ? EnsureMap() : nullptr;
    if (!Map) { return; }
    ClearDummies();
    for (TActorIterator<ASandboxProjectile> It(GetWorld()); It; ++It) { It->Destroy(); }
    const FMapRules& MapRules = UMapGenSettings::GetRules();
    Map->Build(PlanTestCourse(MapRules), MapRules);

    const auto Field = [this, Map](const FArmyUnitType& Unit, ESandboxArmy Army, int32 Side, int32 Group, const FVector2D& Anchor)
    {
        const double Turn = Side == 0 ? 1.0 : -1.0;
        return SpawnGroup(Unit, Army, Side, Group, [&](const FVector2D& Offset, const ASandboxDummy* Body)
        {
            return StandingSpawn(*Map, Anchor + Offset * Turn, Unit.Role, Body);
        });
    };
    const TArray<ASandboxDummy*> Mine = Field(Fight.Unit, Fight.Army, 0, 0, MySpot.Get(TestCourseStart()));
    TArray<ASandboxDummy*> Foes;
    for (int32 Group = 0; Group < Fight.Foes.Num(); ++Group)
    {
        Foes.Append(Field(Fight.Foes[Group].Unit, Fight.FoeArmy, 1, Group, TestCourseFoeSpot(Group, Fight.Foes.Num())));
    }

#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxRevealAll"))) { Controller->GetSight()->bRevealAll = true; }
#endif
    Controller->SetEnemySquad(Foes);
    Controller->SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
    Controller->SetSquad(Mine);

    UGroupCommandComponent* Theirs = Controller->GetEnemyCommands();
    const ASandboxDummy* Me = Controller->GetCommands()->GetAnchor(0);
    for (int32 Group = 0; Group < Theirs->GetGroupCount() && Group < Fight.Foes.Num(); ++Group)
    {
        const ASandboxDummy* Anchor = Theirs->GetAnchor(Group);
        if (!Anchor || !Me) { continue; }
        Theirs->SetPassive(Group, !Fight.Foes[Group].bAttacks);
        Theirs->SetPost(Group, Anchor->GetActorLocation(), Fight.Foes[Group].Move, Me->GetActorLocation());
    }
}
