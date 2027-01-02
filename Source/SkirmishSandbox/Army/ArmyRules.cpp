#include "Army/ArmyRules.h"

namespace
{
    FArmyUnitType Make(const TCHAR* Id, const TCHAR* Name, EArmyRole Role, int32 Cost,
        int32 Health, int32 Melee, int32 Ranged, int32 Range, int32 Defense, int32 Speed, int32 Sight, int32 RateOfFire)
    {
        FArmyUnitType Unit;
        Unit.Id = Id;
        Unit.Name = Name;
        Unit.Role = Role;
        Unit.Cost = Cost;
        Unit.Stats = { Health, Melee, Ranged, Range, Defense, Speed, Sight, RateOfFire };
        return Unit;
    }

    // Armies share the base roles and prices.
    FArmyList MakeList(ESkirmishArmy Army, const FArmyUnitType& Commander)
    {
        using R = EArmyRole;
        FArmyList List;
        List.Army = Army;
        List.Units = {
            Make(TEXT("Guards"), TEXT("Guards"), R::Guards, 100, 4, 3, 0, 0, 5, 2, 2, 2),
            Make(TEXT("EliteGuards"), TEXT("Elite Guards"), R::Guards, 200, 5, 4, 0, 0, 5, 2, 2, 2),
            Make(TEXT("Warriors"), TEXT("Warriors"), R::Warriors, 100, 3, 4, 0, 0, 3, 3, 2, 3),
            Make(TEXT("EliteWarriors"), TEXT("Elite Warriors"), R::Warriors, 200, 4, 5, 0, 0, 3, 3, 2, 3),
            Make(TEXT("Archers"), TEXT("Archers"), R::Archers, 100, 2, 1, 4, 4, 1, 3, 4, 3),
            Make(TEXT("Marksmen"), TEXT("Marksmen"), R::Archers, 200, 2, 1, 5, 5, 1, 3, 2, 2),
            Make(TEXT("Pathfinders"), TEXT("Pathfinders"), R::Archers, 200, 3, 2, 4, 4, 1, 4, 5, 3),
            Make(TEXT("Riders"), TEXT("Riders"), R::Riders, 100, 3, 3, 0, 0, 2, 5, 4, 3),
            Make(TEXT("EliteRiders"), TEXT("Elite Riders"), R::Riders, 200, 4, 4, 0, 0, 2, 5, 4, 3),
            Make(TEXT("Brute"), TEXT("Brute"), R::Brute, 200, 5, 5, 0, 0, 3, 2, 1, 2),
            Make(TEXT("EliteBrute"), TEXT("Elite Brute"), R::Brute, 300, 5, 5, 0, 0, 4, 3, 1, 2),
        };
        for (FArmyUnitType& Unit : List.Units)
        {
            if (Army == ESkirmishArmy::Dwarves)
            {
                if (Unit.Id == TEXT("Guards")) { Unit.Name = TEXT("Gate Wardens"); }
                if (Unit.Id == TEXT("Brute")) { Unit.Name = TEXT("Forge Golem"); }
                // The Dwarves' Archers throw axes: shorter reach, tougher when reached.
                if (Unit.Id == TEXT("Archers")) { Unit = Make(TEXT("Berserkers"), TEXT("Berserkers"), R::Archers, 100, 3, 3, 3, 2, 1, 3, 4, 4); }
            }
            else if (Army == ESkirmishArmy::OrcsAndGoblins)
            {
                if (Unit.Id == TEXT("Guards")) { Unit.Name = TEXT("Tuskwall Orcs"); }
                if (Unit.Id == TEXT("Riders")) { Unit.Name = TEXT("Goblin Wolf Riders"); }
            }
            else if (Unit.Id == TEXT("Brute")) { Unit.Name = TEXT("Ent"); }
            const bool bElfReady = Unit.Role == EArmyRole::Warriors || Unit.Role == EArmyRole::Archers || Unit.Role == EArmyRole::Brute;
            Unit.bInGame = (Army != ESkirmishArmy::Elves || bElfReady) && !Unit.Id.ToString().StartsWith(TEXT("Elite"));
        }
        List.Commanders = { Commander };
        return List;
    }

    FArmySpecialRule MakeRule(EArmyRuleRole Role, EArmyRuleRole Against, EArmyRuleAttack When, EArmyRuleEffect Effect, int32 Amount)
    {
        FArmySpecialRule Rule;
        Rule.Role = Role;
        Rule.Against = Against;
        Rule.When = When;
        Rule.Effect = Effect;
        Rule.Amount = Amount;
        return Rule;
    }

    void CheckUnit(const FArmyUnitType& Unit, const TCHAR* Army, TSet<FName>& Ids, TArray<FString>& Problems)
    {
        const FString Where = FString::Printf(TEXT("%s: %s"), Army, *Unit.Id.ToString());
        const FString Id = Unit.Id.ToString();
        if (Unit.Id.IsNone() || Id.Contains(TEXT(",")) || Id.Contains(TEXT(":")) || Id.Contains(TEXT(" ")))
        {
            Problems.Add(Where + TEXT(" needs an id without commas, colons or spaces."));
        }
        bool bRepeated = false;
        Ids.Add(Unit.Id, &bRepeated);
        if (bRepeated) { Problems.Add(Where + TEXT(" repeats an id.")); }
        if (Unit.Cost <= 0) { Problems.Add(Where + TEXT(" must cost more than nothing.")); }
        const FArmyStats& S = Unit.Stats;
        for (const int32 Value : { S.Health, S.Melee, S.Ranged, S.Range, S.Defense, S.Speed, S.Sight })
        {
            if (Value < 0 || Value > ArmyMaxStat) { Problems.Add(Where + TEXT(" has a stat outside 0 to 5.")); break; }
        }
        if (S.Health < 1 || S.Speed < 1) { Problems.Add(Where + TEXT(" needs Health and Speed of at least 1.")); }
        if (S.RateOfFire < 1 || S.RateOfFire > ArmyMaxStat) { Problems.Add(Where + TEXT(" needs a Rate of fire of 1 to 5.")); }
    }
}

FArmyRules::FArmyRules()
{
    const EArmyRole C = EArmyRole::Commander;
    Armies = {
        MakeList(ESkirmishArmy::Dwarves, Make(TEXT("Commander"), TEXT("Dwarf Commander"), C, 300, 5, 4, 2, 2, 5, 2, 3, 2)),
        MakeList(ESkirmishArmy::OrcsAndGoblins, Make(TEXT("Commander"), TEXT("Orc Commander"), C, 200, 4, 5, 0, 0, 3, 3, 2, 3)),
        MakeList(ESkirmishArmy::Elves, Make(TEXT("Commander"), TEXT("Elf Commander"), C, 200, 3, 3, 4, 4, 2, 4, 4, 4)),
    };

    using R = EArmyRuleRole;
    using A = EArmyRuleAttack;
    using E = EArmyRuleEffect;
    SpecialRules = {
        MakeRule(R::Guards, R::Riders, A::Any, E::DamageDealt, 15),
        MakeRule(R::Riders, R::Guards, A::Any, E::DamageDealt, -15),
        MakeRule(R::Warriors, R::Guards, A::Any, E::DamageDealt, 15),
        MakeRule(R::Guards, R::Warriors, A::Any, E::DamageDealt, -15),
        MakeRule(R::Brute, R::Guards, A::Any, E::DamageDealt, 15),
        MakeRule(R::Guards, R::Brute, A::Any, E::DamageDealt, -15),
        MakeRule(R::Archers, R::Warriors, A::Shooting, E::DamageDealt, 15),
        MakeRule(R::Archers, R::Brute, A::Shooting, E::DamageDealt, 15),
        MakeRule(R::Archers, R::Any, A::Melee, E::DamageTaken, 15),
        MakeRule(R::Brute, R::Any, A::Any, E::IgnoresSlowGround, 0),
        MakeRule(R::Any, R::Any, A::Any, E::SightPerPoint, 30),
    };
    SpecialRules.Last().Army = EArmyRuleArmy::Elves;
}

const FArmyList* FArmyRules::FindList(ESkirmishArmy Army) const
{
    return Armies.FindByPredicate([Army](const FArmyList& List) { return List.Army == Army; });
}

const FArmyUnitType* FArmyRules::FindUnit(ESkirmishArmy Army, FName Id) const
{
    const FArmyList* List = FindList(Army);
    return List ? List->Units.FindByPredicate([Id](const FArmyUnitType& Unit) { return Unit.Id == Id; }) : nullptr;
}

const FArmyUnitType* FArmyRules::FindCommander(ESkirmishArmy Army) const
{
    const FArmyList* List = FindList(Army);
    return List && List->Commanders.Num() > 0 ? &List->Commanders[0] : nullptr;
}

bool FArmyRules::Validate(TArray<FString>* OutProblems) const
{
    TArray<FString> Problems;
    if (TotalPoints <= 0) { Problems.Add(TEXT("Total points must be positive.")); }
    if (MaxGroups <= 0) { Problems.Add(TEXT("Max groups must be positive.")); }

    auto Within = [&Problems](const TCHAR* What, int32 Value, int32 Min, int32 Max)
    {
        if (Value < Min || Value > Max) { Problems.Add(FString::Printf(TEXT("%s must be %d to %d."), What, Min, Max)); }
    };
    Within(TEXT("Health per point"), Combat.HealthPerPoint, 1, 10000);
    Within(TEXT("Damage per point"), Combat.DamagePerPoint, 1, 1000);   // so a blow cannot overflow
    // Below 20, so five points of Defense never block everything.
    Within(TEXT("Defense percent per point"), Combat.DefensePercentPerPoint, 0, 19);
    Within(TEXT("Side percent"), Combat.SidePercent, 0, 1000);
    Within(TEXT("Rear percent"), Combat.RearPercent, 0, 1000);
    Within(TEXT("Higher ground percent"), Combat.HigherGroundPercent, 0, 1000);
    Within(TEXT("Tree cover percent"), Combat.TreeCoverPercent, 0, 99);
    if (Combat.SecondsBetweenBlows.Num() != ArmyMaxStat || Combat.SecondsBetweenBlows.ContainsByPredicate([](float Seconds) { return !(Seconds > 0.f); }))
    {
        Problems.Add(TEXT("Seconds between blows needs five values above zero."));
    }
    Within(TEXT("Sight metres per point"), Sight.SightMetresPerPoint, 1, 1000);
    Within(TEXT("Range metres per point"), Sight.RangeMetresPerPoint, 1, 1000);
    Within(TEXT("Tree concealment percent"), Sight.TreeConcealPercent, 0, 99);
    Within(TEXT("Higher ground sight percent"), Sight.HigherGroundPercent, 0, 1000);
    if (!(Sight.RevealSeconds >= 0.f)) { Problems.Add(TEXT("Reveal seconds cannot be negative.")); }
    if (!(Sight.MarkerSeconds >= 0.f)) { Problems.Add(TEXT("Marker seconds cannot be negative.")); }
    if (!(Sight.GuardZoneFraction > 0.f && Sight.GuardZoneFraction <= 1.f)) { Problems.Add(TEXT("Guard zone fraction must be above zero and at most one.")); }
    if (!(Sight.EngageBreakOffCm >= 0.f)) { Problems.Add(TEXT("Engage break off cm cannot be negative.")); }
    if (!(Match.QuietRevealSeconds > 0.f)) { Problems.Add(TEXT("Quiet reveal seconds must be above zero.")); }
    if (Field.SpeedCm.Num() != ArmyMaxStat) { Problems.Add(TEXT("Speed needs five values.")); }
    for (const int32 Speed : Field.SpeedCm) { Within(TEXT("Speed cm"), Speed, 1, 10000); }
    Within(TEXT("Contact cm"), Field.ContactCm, 1, 10000);
    Within(TEXT("Higher ground cm"), Field.HigherGroundCm, 1, 10000);
    Within(TEXT("Tree near cm"), Field.TreeNearCm, 1, 10000);
    Within(TEXT("Projectile cm per second"), Field.ProjectileCmPerSecond, 1, 100000);

    for (const ESkirmishArmy Army : { ESkirmishArmy::Dwarves, ESkirmishArmy::OrcsAndGoblins, ESkirmishArmy::Elves })
    {
        const TCHAR* Name = LexToString(Army);
        int32 Lists = 0;
        for (const FArmyList& List : Armies) { Lists += List.Army == Army ? 1 : 0; }
        if (Lists != 1) { Problems.Add(FString::Printf(TEXT("%s needs exactly one list; it has %d."), Name, Lists)); }
        const FArmyList* List = FindList(Army);
        if (!List) { continue; }

        TSet<FName> Ids;
        TSet<EArmyRole> Roles;
        for (const FArmyUnitType& Unit : List->Units)
        {
            CheckUnit(Unit, Name, Ids, Problems);
            Roles.Add(Unit.Role);
            if (Unit.Role == EArmyRole::Commander) { Problems.Add(FString::Printf(TEXT("%s: a Commander cannot be bought."), Name)); }
        }
        for (const FArmyUnitType& Commander : List->Commanders)
        {
            CheckUnit(Commander, Name, Ids, Problems);
            if (Commander.Role != EArmyRole::Commander) { Problems.Add(FString::Printf(TEXT("%s: the Commander needs the Commander Role."), Name)); }
        }
        if (List->Commanders.Num() == 0) { Problems.Add(FString::Printf(TEXT("%s has no Commander."), Name)); }
        else if (List->Commanders[0].Cost >= TotalPoints) { Problems.Add(FString::Printf(TEXT("%s: the Commander leaves no points."), Name)); }
        for (int32 i = 0; i < ArmyRoleCount - 1; ++i)
        {
            if (!Roles.Contains(static_cast<EArmyRole>(i))) { Problems.Add(FString::Printf(TEXT("%s has a Role with nothing to buy."), Name)); break; }
        }
    }

    if (SpecialRules.Num() > ArmyMaxSpecialRules) { Problems.Add(FString::Printf(TEXT("There can be at most %d special rules."), ArmyMaxSpecialRules)); }
    for (int32 Row = 0; Row < SpecialRules.Num(); ++Row)
    {
        const FArmySpecialRule& Rule = SpecialRules[Row];
        const FString Where = FString::Printf(TEXT("Special rule %d"), Row);
        const bool bKnown = Rule.Unit.IsNone() || Armies.ContainsByPredicate([&Rule](const FArmyList& List)
        {
            auto Has = [&Rule](const FArmyUnitType& Unit) { return Unit.Id == Rule.Unit; };
            return (Rule.Army == EArmyRuleArmy::Any || static_cast<int32>(Rule.Army) == static_cast<int32>(List.Army) + 1)
                && (List.Units.ContainsByPredicate(Has) || List.Commanders.ContainsByPredicate(Has));
        });
        if (!bKnown) { Problems.Add(FString::Printf(TEXT("%s: no Unit type %s."), *Where, *Rule.Unit.ToString())); }
        if (!ArmyIsDamage(Rule.Effect) && (Rule.Against != EArmyRuleRole::Any || Rule.When != EArmyRuleAttack::Any))
        {
            Problems.Add(Where + TEXT(": Against and When are for damage only."));
        }
        if (ArmyIsPercent(Rule.Effect)) { Within(*(Where + TEXT(" amount")), Rule.Amount, ArmyMinPercent, ArmyMaxPercent); }
        else { Within(*(Where + TEXT(" amount")), Rule.Amount, -1000, 1000); }
        Within(*(Where + TEXT(" nearby metres")), Rule.NearbyMetres, 0, 200);
    }

    const bool bValid = Problems.Num() == 0;
    if (OutProblems) { *OutProblems = MoveTemp(Problems); }
    return bValid;
}

int32 ArmyFigures(EArmyRole Role)
{
    switch (Role)
    {
    case EArmyRole::Guards: return 4;
    case EArmyRole::Warriors:
    case EArmyRole::Archers: return 3;
    case EArmyRole::Riders: return 2;
    default: return 1;
    }
}

const TCHAR* LexToString(ESkirmishArmy Army)
{
    switch (Army)
    {
    case ESkirmishArmy::OrcsAndGoblins: return TEXT("Orcs");
    case ESkirmishArmy::Elves: return TEXT("Elves");
    default: return TEXT("Dwarves");
    }
}

const TCHAR* ArmyDisplayName(ESkirmishArmy Army)
{
    return Army == ESkirmishArmy::OrcsAndGoblins ? TEXT("Orcs & Goblins") : LexToString(Army);
}

bool SkirmishPrefersShooting(const FArmyStats& Stats)
{
    return Stats.Range > 0 && Stats.Ranged >= Stats.Melee;
}

double SkirmishSpotCm(double SightCm, bool bTrees, bool bObserverHigher, const FArmySightRules& Rules)
{
    const int32 Conceal = bTrees ? Rules.TreeConcealPercent : 0;
    const int32 Higher = bObserverHigher ? Rules.HigherGroundPercent : 0;
    return SightCm * (100 - Conceal) * (100 + Higher) / 10000.0;
}

int32 SkirmishMaxHealth(const FArmyStats& Stats, const FArmyCombatRules& Rules)
{
    return Stats.Health * Rules.HealthPerPoint;
}
