#include "Match/SkirmishFieldComponent.h"
#include "Army/ArmyRulesSettings.h"
#include "Match/SkirmishMarch.h"
#include "Camera/CameraActor.h"
#include "Characters/SkirmishArmyBodies.h"
#include "Characters/SkirmishCharacter.h"
#include "Characters/SkirmishProjectile.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "Map/GeneratedMap.h"
#include "Map/MapPath.h"
#include "Map/SkirmishArena.h"
#include "Match/SkirmishMatchComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Guid.h"
#include "Misc/Parse.h"
#include "Movement/SkirmishDeploy.h"
#include "Movement/SkirmishFormation.h"
#include "Sight/SkirmishSightComponent.h"

namespace
{
    // Where each group's anchor stands so that no two groups touch: side by side along Y, facing +X, from the front of
    // the zone, wrapping into further rows behind. Bounds is the ground each group covers around its anchor. With
    // bFirstAlone the first group has the front row to itself.
    TArray<FVector2D> PackGroups(const FBox2D& Zone, const TArray<FBox2D>& Bounds, bool bFirstAlone = false)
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
            for (; End < Bounds.Num() && !(bFirstAlone && First == 0) && Width + Gap + Bounds[End].GetSize().Y <= MaxWidth; ++End)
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
}

USkirmishFieldComponent* USkirmishFieldComponent::Find(const UWorld* World)
{
    const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
    return Mode ? Mode->FindComponentByClass<USkirmishFieldComponent>() : nullptr;
}

FTransform USkirmishFieldComponent::StandingSpawn(const AGeneratedMap& Map, const FVector2D& P, EArmyRole Role, const ASkirmishCharacter* Body)
{
    const float Scale = Body->ScaleForRole(Role);
    return FTransform(FRotator::ZeroRotator, Map.GroundPoint(P) + FVector(0.f, 0.f, Body->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * Scale + 2.f), FVector(Scale));
}

void USkirmishFieldComponent::SpawnBasicSquad(USkirmishMatchComponent& Match)
{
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
    Match.Field(Squad, {}, nullptr, nullptr);
}

bool USkirmishFieldComponent::ParseSeed(const TCHAR* CommandLine, int32& Out)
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

bool USkirmishFieldComponent::HasFixedSeed() const
{
#if !UE_BUILD_SHIPPING
    int32 Unused = 0;
    return ParseSeed(FCommandLine::Get(), Unused);
#else
    return false;
#endif
}

int32 USkirmishFieldComponent::NewPreviewMap()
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
    APlayerController* Player = GetWorld()->GetFirstPlayerController();
    if (BuilderCamera && Player) { FocusBuilderCamera(Player); }
    return Seed;
}

void USkirmishFieldComponent::ClearMatchActors()
{
    TArray<AActor*> Old;
    const USkirmishMatchComponent* Match = USkirmishMatchComponent::Find(GetWorld());
    const int32 Local = Match ? Match->GetLocalSide() : 0;
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It)
    {
        if (It->GetSide() != Local) { Old.Add(*It); }
    }
    for (TActorIterator<ASkirmishProjectile> It(GetWorld()); It; ++It) { Old.Add(*It); }
    for (AActor* Actor : Old) { Actor->Destroy(); }
}

int32 USkirmishFieldComponent::TakeSeed()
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

int32 USkirmishFieldComponent::RandomSeed()
{
    // Only the seed may be random; everything planned from it is deterministic.
    return static_cast<int32>(GetTypeHash(FGuid::NewGuid()));
}

void USkirmishFieldComponent::EnsureBackdrop()
{
    AGeneratedMap* Map = bGeneratedMapEnabled ? EnsureMap() : nullptr;
    if (Map && Map->GetPlan().SizeCm <= 0.f) { Map->Generate(RandomSeed()); }
}

AGeneratedMap* USkirmishFieldComponent::EnsureMap()
{
    return EnsureMapIn(GetWorld());
}

void USkirmishFieldComponent::RemoveEditorLineup(UWorld* World)
{
    for (TActorIterator<AActor> It(World); It; ++It)
    {
        if (It->ActorHasTag(TEXT("EditorLineup"))) { It->Destroy(); }
    }
}

int32 USkirmishFieldComponent::PickSeed()
{
    NextSeed.Reset();
    return TakeSeed();
}

AGeneratedMap* USkirmishFieldComponent::EnsureMapIn(UWorld* World)
{
    if (!World) { return nullptr; }
    RemoveEditorLineup(World);
    TArray<ASkirmishArena*> Arenas;
    for (TActorIterator<ASkirmishArena> It(World); It; ++It) { Arenas.Add(*It); }
    for (ASkirmishArena* Arena : Arenas) { Arena->Destroy(); }
    if (AGeneratedMap* Map = AGeneratedMap::Find(World)) { return Map; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    return World->SpawnActor<AGeneratedMap>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

AGeneratedMap* USkirmishFieldComponent::StartGeneratedMatch()
{
    AGeneratedMap* Map = EnsureMap();
    if (!Map) { return nullptr; }
    ClearMatchActors();
    Map->Generate(TakeSeed());
    return Map;
}

void USkirmishFieldComponent::CreateArena()
{
    UWorld* World = GetWorld();
    if (!World) { return; }
    // A level that already contains an arena (placed in the editor) is used as is.
    if (TActorIterator<ASkirmishArena>(World)) { return; }
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    World->SpawnActor<ASkirmishArena>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
}

float USkirmishFieldComponent::EnemyLineX() const
{
    const AGeneratedMap* Map = bGeneratedMapEnabled ? AGeneratedMap::Find(GetWorld()) : nullptr;
    const USkirmishMatchComponent* Match = USkirmishMatchComponent::Find(GetWorld());
    const int32 Local = Match ? Match->GetLocalSide() : 0;
    if (Map) { return Map->GetPlan().StartZones[1 - Local].GetCenter().X; }
    return (Local == 0 ? -1.f : 1.f) * FormationSpot(0, 1).X;
}

bool USkirmishFieldComponent::ReadCommandLineTeam(const TCHAR* Switch, FArmyTeam& OutTeam)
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

FArmyTeam USkirmishFieldComponent::MakeEnemyTeam() const
{
    FArmyTeam Team;
    if (ReadCommandLineTeam(TEXT("SandboxEnemyTeam="), Team)) { return Team; }
    FRandomStream Stream(static_cast<int32>(FPlatformTime::Cycles()));
    return ArmyRandomTeam(UArmyRulesSettings::GetRules(), Stream);
}

void USkirmishFieldComponent::ClearCharacters()
{
    if (!GetWorld()) { return; }
    TArray<ASkirmishCharacter*> All;
    for (TActorIterator<ASkirmishCharacter> It(GetWorld()); It; ++It) { All.Add(*It); }
    for (ASkirmishCharacter* Character : All) { Character->Destroy(); }
}

FVector USkirmishFieldComponent::FormationSpot(int32 Index, int32 Count)
{
    const int32 PerRow = 8;
    const int32 Row = Index / PerRow;
    const int32 InRow = FMath::Min(Count - Row * PerRow, PerRow);
    const float Spacing = 320.f;   // room for a group's formation beside its neighbour
    const float Y = (Index % PerRow - (InRow - 1) * 0.5f) * Spacing;
    // Rows step back toward -X from the front line, so the whole team stays inside the 40 m arena.
    return FVector(-1000.f - Row * 400.f, Y, 200.f);
}

void USkirmishFieldComponent::SpawnTeams(USkirmishMatchComponent& Match, const FArmyTeam& Mine, const FArmyTeam& Theirs)
{
    if (!GetWorld()) { return; }
    Match.OnTeamsSpawning.Broadcast();
    ClearCharacters();
    for (TActorIterator<ASkirmishProjectile> It(GetWorld()); It; ++It) { It->Destroy(); }
    const FArmyRules& Rules = UArmyRulesSettings::GetRules();
    const AGeneratedMap* Map = bGeneratedMapEnabled ? StartGeneratedMatch() : nullptr;
    const FArmyTeam* Teams[] = { &Mine, &Theirs };
    if (Match.GetLocalSide() == 1) { Swap(Teams[0], Teams[1]); }
    const auto SpawnSide = [&](int32 Side)
    {
        // Each Group is one Unit type: its figures stand in the group's formation around the anchor (the first) and are
        // controlled together. The Commander is group 0.
        const TArray<FArmyUnitType> Units = Teams[Side]->BuildGroups(Rules);
        const ESkirmishArmy Army = Teams[Side]->Army;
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
            // The computer opponent is packed in its order of march, its leading Group out in front.
            TArray<int32> Order;
            for (int32 Group = 0; Group < Units.Num(); ++Group) { Order.Add(Group); }
            if (Match.GetOpponentSide() == Side)
            {
                TArray<bool> Alive;
                Alive.Init(true, Units.Num());
                Order = SkirmishOrderOfMarch(Units, Alive).Ordered();
            }
            TArray<FBox2D> InOrder;
            for (const int32 Group : Order) { InOrder.Add(Bounds[Group]); }
            const TArray<FVector2D> Spots = PackGroups(Side == 0 ? Zone : FBox2D(-Zone.Max, -Zone.Min), InOrder, Match.GetOpponentSide() == Side);
            TArray<FVector2D> Packed;
            Packed.SetNum(Units.Num());
            for (int32 Index = 0; Index < Order.Num(); ++Index) { Packed[Order[Index]] = Spots[Index] * Turn; }
            const FMapPathfinder& Paths = Map->GetPathfinder();
            Anchors = SkirmishStartLayout(Zone, Footprints, Packed,
                [&Paths](const FVector2D& P, float Radius) { return Paths.IsOpen(P, Radius, nullptr, 1.0); },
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
    const TArray<ASkirmishCharacter*> First = SpawnSide(0);
#if !UE_BUILD_SHIPPING
    if (FParse::Param(FCommandLine::Get(), TEXT("SandboxRevealAll"))) { Match.GetSight()->bRevealAll = true; }
#endif
    const TArray<ASkirmishCharacter*> Second = SpawnSide(1);
    Match.Field(First, Second, Teams[0], Teams[1]);
}

void USkirmishFieldComponent::FocusBuilderCamera(APlayerController* Controller)
{
    if (!Controller || !GetWorld()) { return; }
    // Behind the local side's Team, which is the same seen from the other end.
    const USkirmishMatchComponent* Match = USkirmishMatchComponent::Find(GetWorld());
    const double Turn = Match && Match->GetLocalSide() == 1 ? -1.0 : 1.0;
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
    At.X = Turn * -FMath::Abs(At.X);   // the camera outlives a change of side
    const AGeneratedMap* Map = AGeneratedMap::Find(GetWorld());
    double Ground = 0.0;
    for (double Ahead = 0.0; Map && Ahead <= 1100.0; Ahead += 100.0)
    {
        Ground = FMath::Max(Ground, Map->GroundPoint(FVector2D(At.X + Turn * Ahead, At.Y)).Z);
    }
    At.Z = Ground + 650.0;
    const FCollisionShape Room = FCollisionShape::MakeSphere(150.f);
    for (int32 Step = 0; Step < 10 && GetWorld()->OverlapBlockingTestByChannel(At, FQuat::Identity, ECC_Camera, Room); ++Step) { At.Z += 200.0; }
    BuilderCamera->SetActorLocationAndRotation(At, FRotator(-22.f, Turn > 0.0 ? 0.f : 180.f, 0.f));
    Controller->SetViewTarget(BuilderCamera);
}

TArray<ASkirmishCharacter*> USkirmishFieldComponent::SpawnGroup(const FArmyUnitType& Unit, ESkirmishArmy Army, int32 Side, int32 Group,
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
        Character->SetNetIdentity(Army, Figures.Num());
        Figures.Add(Character);
    }
    return Figures;
}
