#include "SandboxGameMode.h"
#include "EngineUtils.h"
#include "GeneratedMap.h"
#include "SandboxArena.h"
#include "SandboxController.h"
#include "SandboxEnemy.h"
#include "SandboxProjectile.h"
#include "SandboxDummy.h"
#include "SandboxHUD.h"
#include "SkirmishFormation.h"
#include "SkirmishTeamSettings.h"
#include "Camera/CameraActor.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "SandboxDebug.h"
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
    FTransform StandingSpawn(const AGeneratedMap& Map, const FVector2D& P, ESkirmishSize Size, const ASandboxDummy* Body)
    {
        const float Scale = Body->ScaleForSize(Size);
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
    EEnemyMix Mix;
    if (ParseEnemyMix(FCommandLine::Get(), Mix)) { SetEnemyMix(Mix); }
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

bool ASandboxGameMode::ParseEnemyMix(const TCHAR* CommandLine, EEnemyMix& Out)
{
    FString Text;
    if (!FParse::Value(CommandLine, TEXT("SandboxEnemies="), Text)) { return false; }
    const int64 Value = StaticEnum<EEnemyMix>()->GetValueByNameString(Text);
    if (Value == INDEX_NONE || Value > static_cast<int64>(EEnemyMix::MovingFighting)) { return false; }
    Out = static_cast<EEnemyMix>(Value);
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
    return Seed;
}

void ASandboxGameMode::ClearMatchActors()
{
    TArray<AActor*> Old;
    for (TActorIterator<ASandboxEnemy> It(GetWorld()); It; ++It) { Old.Add(*It); }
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
    SpawnEnemies();
    return Map;
}

void ASandboxGameMode::BeginPlay()
{
    Super::BeginPlay();
    // On a generated map the enemies come with each match.
    if (bGeneratedMapEnabled) { EnsureMap(); }
    else
    {
        CreateArena();
        SpawnEnemies();
    }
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
    // Inner face of the +X wall is 25 cm inside the edge of the arena; leave a small gap in front of it.
    return ArenaSizeMeters * 50.f - 25.f - ASandboxEnemy::BlockSizeCm * 0.5f - 15.f;
}

void ASandboxGameMode::SpawnEnemies()
{
    UWorld* World = GetWorld();
    if (!World || TActorIterator<ASandboxEnemy>(World)) { return; }
    const FSkirmishRules& Rules = USkirmishTeamSettings::GetRules();
    const int32 Count = Rules.EnemyCount;
    constexpr float Half = ASandboxEnemy::BlockSizeCm * 0.5f;

    // The line runs along Y at X, centred on Y = 0, at most Width long.
    const float X = EnemyLineX();
    float Width = 0.f;
    const AGeneratedMap* Map = bGeneratedMapEnabled ? AGeneratedMap::Find(World) : nullptr;
    if (bGeneratedMapEnabled)
    {
        if (!Map) { return; }
        Width = Map->GetPlan().StartZones[1].GetSize().Y - 200.f;
    }
    else
    {
        Width = 2.f * (ArenaSizeMeters * 50.f - 100.f);
    }
    const float Spacing = FMath::Min(400.f, Width / FMath::Max(Count, 1));
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Y = (Index - (Count - 1) * 0.5f) * Spacing;
        const float Ground = Map ? Map->GetPlan().HeightAt(FVector2D(X, Y)) : 0.f;
        if (ASandboxEnemy* Enemy = World->SpawnActor<ASandboxEnemy>(FVector(X, Y, Ground + Half), FRotator::ZeroRotator, Params))
        {
            Enemy->SetHitPoints(Rules.EnemyHitPoints);
            // Mixed deals the states in turn along the line.
            const EEnemyMix Mix = GetEnemyMix();
            Enemy->SetState(static_cast<EEnemyState>(Mix == EEnemyMix::Mixed ? Index % 4 : static_cast<int32>(Mix) - 1));
        }
    }
}

EEnemyMix ASandboxGameMode::GetEnemyMix() const
{
    return EnemyMix.Get(USkirmishTeamSettings::GetRules().EnemyMix);
}

void ASandboxGameMode::ResetFlatArenaEnemies()
{
    if (bGeneratedMapEnabled) { return; }
    ClearMatchActors();
    SpawnEnemies();
}

bool ASandboxGameMode::ReadCommandLineTeam(FSkirmishTeam& OutTeam) const
{
    FString Text;
    return FParse::Value(FCommandLine::Get(), TEXT("SandboxTeam="), Text, /*bShouldStopOnSeparator=*/ false)
        && FSkirmishTeam::Parse(Text, USkirmishTeamSettings::GetRules(), OutTeam) && OutTeam.Num() > 0;
}

void ASandboxGameMode::RestartPlayer(AController* NewPlayer)
{
    ASandboxController* Controller = Cast<ASandboxController>(NewPlayer);
    if (!Controller || Controller->GetPawn() || Controller->GetStep() != ESandboxStep::Match) { return; }

#if !UE_BUILD_SHIPPING
    FString Menu;
    if (FParse::Value(FCommandLine::Get(), TEXT("SandboxMenu="), Menu)) { Controller->OpenMenuForShot(Menu); return; }
#endif
    FSkirmishTeam Team;
    if (ReadCommandLineTeam(Team)) { SpawnTeam(Controller, Team); return; }
    if (bTeamBuilderEnabled) { Controller->EnterMainMenu(); return; }
    // No builder: the original sandbox squad, four independent Medium dummies (each its own group of one).
    ClearDummies();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    const FSkirmishCharacterStats& Medium = USkirmishTeamSettings::GetRules().MediumGroup.Stats;
    TArray<ASandboxDummy*> Squad;
    const AGeneratedMap* Map = bGeneratedMapEnabled ? StartGeneratedMatch() : nullptr;
    TArray<FVector2D> Anchors;
    if (Map)
    {
        TArray<FBox2D> Bounds;
        Bounds.Init(GroupBounds({ FVector2D::ZeroVector }, 42.f * GetDefault<ASandboxDummy>()->ScaleForSize(Medium.Size)), 4);
        Anchors = PackGroups(Map->GetPlan().StartZones[0], Bounds);
    }
    for (int32 Index = 0; Index < 4; ++Index)
    {
        const FTransform Spot = Map ? StandingSpawn(*Map, Anchors[Index], Medium.Size, GetDefault<ASandboxDummy>()) : FTransform(FormationSpot(Index, 4));
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(ASandboxDummy::StaticClass(), Spot, Params);
        if (!Dummy) { continue; }
        Dummy->SetSlot(Index);
        Dummy->ApplySize(Medium.Size, Medium);
        Squad.Add(Dummy);
    }
    Controller->SetControlRotation(FRotator::ZeroRotator);   // SetSquad sets the pitch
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

void ASandboxGameMode::SpawnTeam(ASandboxController* Controller, const FSkirmishTeam& Team)
{
    if (!Controller || !GetWorld()) { return; }
    ClearDummies();
    const FSkirmishRules Rules = Controller->GetTeamRules();
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    TArray<ASandboxDummy*> Squad;
    // Each selection is expanded into its characters, which form one group: they stand in the group's formation
    // around the group's anchor (its first character) and the player controls them together.
    const TArray<FSkirmishRosterEntry> Roster = Team.BuildRoster(Rules);
    TArray<int32> MemberIndex;   // each character's position within its group
    MemberIndex.Init(0, Roster.Num());
    TArray<int32> GroupSizes;
    GroupSizes.Init(0, Team.Num());
    for (int32 Index = 0; Index < Roster.Num(); ++Index) { MemberIndex[Index] = GroupSizes[Roster[Index].SelectionIndex]++; }
    const auto BodyOf = [&Roster, Controller](int32 Index) -> const ASandboxDummy*
    {
        if (Controller->UsesBerserkers(Roster[Index].Type))
        {
            return GetDefault<ASandboxBerserker>();
        }
        return GetDefault<ASandboxDummy>();
    };
    const auto OffsetsOf = [&Roster, &GroupSizes, &BodyOf](int32 Index)
    {
        return SkirmishFormationOffsets(GroupSizes[Roster[Index].SelectionIndex], SkirmishSpacingCm * BodyOf(Index)->StandingScale(Roster[Index].Stats.Size));
    };
    const AGeneratedMap* Map = bGeneratedMapEnabled ? StartGeneratedMatch() : nullptr;
    TArray<FVector2D> Anchors;
    if (Map)
    {
        TArray<FBox2D> Bounds;
        Bounds.Init(FBox2D(FVector2D::ZeroVector, FVector2D::ZeroVector), Team.Num());
        for (int32 Index = 0; Index < Roster.Num(); ++Index)
        {
            if (MemberIndex[Index] > 0) { continue; }
            const ASandboxDummy* Body = BodyOf(Index);
            const float Radius = Body->GetCapsuleComponent()->GetUnscaledCapsuleRadius() * Body->ScaleForSize(Roster[Index].Stats.Size);
            Bounds[Roster[Index].SelectionIndex] = GroupBounds(OffsetsOf(Index), Radius);
        }
        Anchors = PackGroups(Map->GetPlan().StartZones[0], Bounds);
    }
    for (int32 Index = 0; Index < Roster.Num(); ++Index)
    {
        const int32 Group = Roster[Index].SelectionIndex;
        const FVector2D Offset = OffsetsOf(Index)[MemberIndex[Index]];
        const FTransform Spot = Map ? StandingSpawn(*Map, Anchors[Group] + Offset, Roster[Index].Stats.Size, BodyOf(Index))
            : FTransform(FormationSpot(Group, Team.Num()) + FVector(Offset.X, Offset.Y, 0.f));
        ASandboxDummy* Dummy = GetWorld()->SpawnActor<ASandboxDummy>(BodyOf(Index)->GetClass(), Spot, Params);
        if (!Dummy) { continue; }
        Dummy->SetSlot(Group);   // colour and number follow the group
        Dummy->SetGroupId(Group);
        Dummy->SetCommander(Roster[Index].Type == ESkirmishSelectionType::Commander);
        Dummy->ApplySize(Roster[Index].Stats.Size, Roster[Index].Stats);
        Squad.Add(Dummy);
    }
    Controller->SetTeam(Team);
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
    if (BuilderCamera) { Controller->SetViewTarget(BuilderCamera); }
}
