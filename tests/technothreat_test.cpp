// VERIFIES 0x708B40 (TechnoClass::GetThreatValue), VERIFIES 0x705D50
// (IsNotWarpingIn), VERIFIES 0x70EFE0 (GetDefaultSpeed), VERIFIES 0x4DB1A0
// (FootClass::GetCurrentSpeed), VERIFIES 0x458DB0 (BuildingClass::IsArmed),
// VERIFIES 0x457C90 (BuildingClass::IronCurtain) and VERIFIES 0x5224D0
// (InfantryClass::IsEngineer). Expected values worked out by hand from the
// pseudocode and the disassembly, the x87 products in chop mode.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "house/houseclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/library.h"
#include "rules/rulesclass.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static RulesClass rules;
	RulesClass::Instance = &rules;
	rules.ThreatPerOccupant = 7;
	rules.VeteranSpeed = 1.5;

	UnitTypeClass unitType;
	unitType.ThreatPosed = 70;
	unitType.Speed = 10;

	// GetThreatValue.
	{
		FakeTechno t(AbstractType::Unit);
		Check("no type: 0", t.GetThreatValue() == 0);
		t.TypePtr = &unitType;
		Check("the type's ThreatPosed", t.GetThreatValue() == 70);

		BuildingTypeClass buildingType;
		buildingType.ThreatPosed = 10;
		FakeBuilding b;
		b.Type = &buildingType;
		Check("an empty building: its type's", b.GetThreatValue() == 10);
		FakeInfantry first;
		FakeInfantry second;
		b.Occupants.AddItem(&first);
		b.Occupants.AddItem(&second);
		Check("garrisoned: occupants times ThreatPerOccupant", b.GetThreatValue() == 14);
		b.Occupants.Clear();
		FakeUnit tank;
		UnitTypeClass tankType;
		tankType.ThreatPosed = 33;
		tank.Type = &tankType;
		b.BunkerLinkedItem = &tank;
		Check("a bunker: the unit's type's", b.GetThreatValue() == 33);
		b.BunkerLinkedItem = nullptr;

		// LIBRARY Delta6 (Phobos 0.5's fix): a NeedsEngineer= building of
		// a MultiplayPassive= house poses none.
		HouseTypeClass passiveType;
		passiveType.MultiplayPassive = true;
		HouseClass neutral;
		neutral.Type = &passiveType;
		b.Owner = &neutral;
		buildingType.NeedsEngineer = true;
		Check("a passive house's tech building (gamemd's)", b.GetThreatValue() == 10);
		Library::Select(Library::Id::Delta6);
		Check("delta6: a passive house's tech building, none", b.GetThreatValue() == 0);
		passiveType.MultiplayPassive = false;
		Check("delta6: a player's tech building, its type's", b.GetThreatValue() == 10);
		passiveType.MultiplayPassive = true;
		buildingType.NeedsEngineer = false;
		Check("delta6: a passive house's plain building, its type's", b.GetThreatValue() == 10);
		buildingType.NeedsEngineer = true;
		b.Occupants.AddItem(&first);
		Check("delta6: garrisoned, the occupants'", b.GetThreatValue() == 7);
		b.Occupants.Clear();
		Library::Clear();
		b.Owner = nullptr;
	}

	// IsNotWarpingIn and GetDefaultSpeed.
	{
		FakeTechno t(AbstractType::Unit);
		Check("IsNotWarpingIn", t.IsNotWarpingIn());
		t.WarpingOut = true;
		Check("IsNotWarpingIn while warping in", !t.IsNotWarpingIn());
		Check("GetDefaultSpeed without a type", t.GetDefaultSpeed() == 0);
		t.TypePtr = &unitType;
		Check("GetDefaultSpeed is the type's Speed", t.GetDefaultSpeed() == 10);
	}

	// GetCurrentSpeed.
	{
		HouseTypeClass country;
		country.SpeedUnitsMult = 1.5f;
		HouseClass house;
		house.Type = &country;
		FakeUnit unit;
		unit.Type = &unitType;
		unit.Owner = &house;
		unit.SpeedMultiplier = 1.0;
		unit.SpeedPercentage = 1.0;
		Check("speed times the country multiplier", unit.GetCurrentSpeed() == 15);
		unit.SpeedPercentage = 0.5;
		Check("times the percentage, truncated", unit.GetCurrentSpeed() == 7);
		unit.FlagHouseIndex = 1;
		Check("halved with a flag", unit.GetCurrentSpeed() == 3);
		unit.FlagHouseIndex = -1;
		unit.SpeedPercentage = 1.0;
		unit.SpeedMultiplier = 1.2;
		Check("chop arithmetic: 15 * 1.2 truncates to 17", unit.GetCurrentSpeed() == 17);
		unit.SpeedMultiplier = 1.0;
		unit.Veterancy.SetVeteran(true);
		unitType.VeteranAbilities.Flags[0] = true;
		Check("a FASTER veteran: times VeteranSpeed", unit.GetCurrentSpeed() == 22);
		unitType.VeteranAbilities.Flags[0] = false;
		Check("a veteran without FASTER", unit.GetCurrentSpeed() == 15);
		unit.Owner = nullptr;
		Check("no owner: no country multiplier", unit.GetCurrentSpeed() == 10);
	}

	// BuildingClass::IsArmed.
	{
		BuildingTypeClass buildingType;
		buildingType.CanBeOccupied = true;
		buildingType.CanOccupyFire = true;
		FakeBuilding b;
		b.Type = &buildingType;
		Check("empty, no weapon: unarmed", !b.IsArmed());
		FakeInfantry soldier;
		b.Occupants.AddItem(&soldier);
		Check("a firing garrison counts as armed", b.IsArmed());
		b.Occupants.Clear();
		WeaponTypeClass weapon;
		buildingType.Weapon[0].WeaponType = &weapon;
		Check("else the turret weapon", b.IsArmed());
	}

	// BuildingClass::IronCurtain.
	{
		Unsorted::CurrentFrame = 50;
		BuildingTypeClass buildingType;
		FakeBuilding b;
		b.Type = &buildingType;
		FakeInfantry planter;
		b.C4Applied = true;
		b.C4AppliedBy = &planter;
		b.C4Timer.StartTime = 10;
		b.C4Timer.TimeLeft = 100;
		b.IronCurtain(30, nullptr, false);
		Check("the C4 is dropped", !b.C4Applied && b.C4AppliedBy == nullptr && b.C4Timer.StartTime == 50 && b.C4Timer.TimeLeft == 0);
		Check("and the curtain put up", b.IronCurtainTimer.StartTime == 50 && b.IronCurtainTimer.TimeLeft == 30 && b.ForceShielded == 0
			&& b.IronCurtains == 1);
		b.C4Timer.TimeLeft = 100;
		b.IronCurtain(40, nullptr, true);
		Check("no C4: left alone, the shield up", b.C4Timer.TimeLeft == 100 && b.IronCurtainTimer.TimeLeft == 40 && b.ForceShielded == 1);
	}

	// InfantryClass::IsEngineer.
	{
		InfantryTypeClass type;
		type.Engineer = true;
		FakeInfantry s;
		Check("no type: not an engineer", !s.IsEngineer());
		s.Type = &type;
		Check("Engineer=yes", s.IsEngineer());
		type.Engineer = false;
		Check("Engineer=no", !s.IsEngineer());
	}

	// RulesClass::Instance stays: the unit types die at the return and tell
	// the rules (0x748190).
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
