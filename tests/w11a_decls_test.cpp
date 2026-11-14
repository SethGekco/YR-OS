// VERIFIES 0x41BEF0 (TechnoClass::IsDoorClosed, slot 167)
// VERIFIES 0x41C030 (TechnoClass::ClearDisguise, slot 284)
// VERIFIES 0x522780 (InfantryClass::ClearDisguise, slot 284)
// VERIFIES 0x748160 (UnitTypeClass::Size)
// Expected values by hand from the pseudocode. Also checks that slot 284
// and slot 167 dispatch as virtuals (TechnoClass 0x41C030 / UnitClass
// 0x746720, TechnoClass 0x41BEF0 / UnitClass 0x744180).
#include "fakes.h"
#include "w12a_typerules.h"

#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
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
	static InfantryTypeClass allied;
	static InfantryTypeClass soviet;
	static InfantryTypeClass third;
	static InfantryTypeClass spy;
	static UnitTypeClass tank;
	static HouseClass owner;
	static HouseClass other;
	rules.AlliedDisguise = &allied;
	rules.SovietDisguise = &soviet;
	rules.ThirdDisguise = &third;

	// UnitTypeClass::Size: mov eax, 0xE78.
	Check("UnitTypeClass::Size", tank.Size() == 0xE78);
	Check("the passenger-size field is still there", tank.TechnoTypeClass::Size == 0.0);

	// Slot 167: true for every techno but a unit, whose own body looks at
	// its door.
	{
		FakeTechno techno;
		FakeFoot foot;
		FakeInfantry soldier;
		TechnoClass const * base = &techno;
		Check("slot 167: a techno", base->IsDoorClosed());
		base = &foot;
		Check("slot 167: a foot", base->IsDoorClosed());
		base = &soldier;
		Check("slot 167: an infantry", base->IsDoorClosed());
		Check("slot 167: TechnoClass's body by name", soldier.TechnoClass::IsDoorClosed());
		FakeUnit unit;
		unit.Type = &tank;
		base = &unit;
		bool const closed = unit.UnitClass::IsDoorClosed();
		Check("slot 167: a unit answers through its own body", base->IsDoorClosed() == closed);
	}

	// Slot 284 through the vtable: TechnoClass's body only clears the
	// flag; UnitClass's also forgets the disguise.
	{
		FakeTechno techno;
		techno.Disguised = true;
		techno.Disguise = &spy;
		techno.DisguisedAsHouse = &other;
		TechnoClass * base = &techno;
		base->ClearDisguise();
		Check("slot 284: a techno loses only the flag", !techno.Disguised && techno.Disguise == &spy
			&& techno.DisguisedAsHouse == &other);
		techno.Disguise = nullptr;
		techno.DisguisedAsHouse = nullptr;

		FakeUnit unit;
		unit.Type = &tank;
		unit.Disguised = true;
		unit.Disguise = &spy;
		unit.DisguisedAsHouse = &other;
		base = &unit;
		base->ClearDisguise();
		Check("slot 284: a unit through the vtable runs UnitClass's body", !unit.Disguised && unit.Disguise == nullptr
			&& unit.DisguisedAsHouse == nullptr && unit.RadarFlashes == 1);
	}

	// InfantryClass::ClearDisguise.
	{
		FakeInfantry soldier;
		soldier.Type = &spy;
		soldier.Owner = &owner;
		TechnoClass * const base = &soldier;

		// Not a PermaDisguise type: only the flag goes.
		spy.PermaDisguise = false;
		soldier.Disguised = true;
		soldier.Disguise = &tank;
		soldier.DisguisedAsHouse = &other;
		base->ClearDisguise();
		Check("infantry: the flag goes, the rest stays", !soldier.Disguised && soldier.Disguise == &tank
			&& soldier.DisguisedAsHouse == &other);

		// A PermaDisguise type falls back to its side's disguise.
		spy.PermaDisguise = true;
		owner.SideIndex = 0;
		soldier.Disguised = false;
		base->ClearDisguise();
		Check("infantry: side 0 is AlliedDisguise", soldier.Disguised && soldier.Disguise == &allied
			&& soldier.DisguisedAsHouse == &owner);
		owner.SideIndex = 1;
		soldier.InfantryClass::ClearDisguise();
		Check("infantry: side 1 is SovietDisguise", soldier.Disguised && soldier.Disguise == &soviet
			&& soldier.DisguisedAsHouse == &owner);
		owner.SideIndex = 2;
		soldier.InfantryClass::ClearDisguise();
		Check("infantry: side 2 is ThirdDisguise", soldier.Disguise == &third);
		owner.SideIndex = -1;
		soldier.Disguise = nullptr;
		soldier.InfantryClass::ClearDisguise();
		Check("infantry: any other side too", soldier.Disguise == &third);
		owner.SideIndex = 0;
		spy.PermaDisguise = false;
		soldier.Disguise = nullptr;
		soldier.DisguisedAsHouse = nullptr;
	}

	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
