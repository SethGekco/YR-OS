// VERIFIES 0x746B20 (UnitClass::GetUIName, slot 36)
// A vehicle's display name (wave 13a): the disguise's name for a vehicle
// disguised to the current player, the turret tooltip ("<turret> <type>")
// of a multi-turret vehicle with turret tooltips and a soldier inside, and
// the type's name otherwise. Expected values by hand from the disassembly.
// The fakes answer slot 36 with "Fake", so the body is called by its
// qualified name; the CSF table is three labels set up here.
#include "fakes.h"
#include "w12a_typerules.h"

#include "house/houseclass.h"
#include "map/mapclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "text/stringtable.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool Same(WideChar const * a, WideChar const * b)
{
	if (a == nullptr || b == nullptr) {
		return a == b;
	}
	while (*a != 0 && *a == *b) {
		++a;
		++b;
	}
	return *a == *b;
}

WideChar rocket[] = u"Rocket";
WideChar machineGun[] = u"Machine gun";
WideChar repair[] = u"Repair";

// The three tooltip labels, sorted without case.
void LoadTips()
{
	static CSFLabel labels[3] = {};
	std::strcpy(labels[0].Name, "Tip:MachineGun");
	std::strcpy(labels[1].Name, "Tip:Repair");
	std::strcpy(labels[2].Name, "Tip:Rocket");
	for (int i = 0; i < 3; ++i) {
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
	}
	static WideChar * values[3] = {machineGun, repair, rocket};
	static char * extras[3] = {nullptr, nullptr, nullptr};
	StringTable::Labels = labels;
	StringTable::LabelCount = 3;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::IsLoaded = true;
}

void UnloadTips()
{
	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	StringTable::IsLoaded = false;
}

void TestUIName()
{
	static HouseClass house;
	static HouseClass other;
	static UnitTypeClass type;
	static UnitTypeClass disguise;
	static InfantryTypeClass soldierType;
	static WideChar typeName[] = u"IFV";
	static WideChar disguiseName[] = u"Tree";
	static WideChar soldierName[] = u"Medic";
	type.UIName = typeName;
	disguise.UIName = disguiseName;
	soldierType.UIName = soldierName;
	static FakeUnit unit;
	static FakeInfantry soldier;
	unit.Type = &type;
	unit.Owner = &house;
	soldier.Type = &soldierType;
	soldier.Owner = &house;
	HouseClass::CurrentPlayer = &other;

	// No turrets: the type's name, the buffer untouched.
	Check("plain: the type's name", unit.UnitClass::GetUIName() == typeName);

	// UnitClass::IsDisguisedAs (0x746750) is real since wave 13b: it reads
	// the disguise sensors of the cell under the unit, so the map gets a
	// cell table (all empty: MapClass::InvalidCell, no sensors).
	static std::vector<CellClass *> cells(0x40000, nullptr);
	CellClass ** const savedCells = MapClass::Instance.Cells.Items;
	MapClass::Instance.Cells.Items = cells.data();
	// Two different houses (two houses of index -1 count as allied).
	house.ArrayIndex = 0;
	other.ArrayIndex = 1;
	// Disguised (an enemy of the player): the disguise's name; no
	// disguise house, none at all.
	unit.Disguised = true;
	unit.Disguise = &disguise;
	unit.DisguisedAsHouse = &other;
	Check("disguised: the disguise's name", unit.UnitClass::GetUIName() == disguiseName);
	unit.DisguisedAsHouse = nullptr;
	Check("disguised without a house: none", unit.UnitClass::GetUIName() == nullptr);
	// Disguised as nothing: on to the type.
	unit.Disguise = nullptr;
	Check("disguised as nothing: the type's name", unit.UnitClass::GetUIName() == typeName);
	unit.Disguised = false;
	MapClass::Instance.Cells.Items = savedCells;

	// Several turrets, but no turret tooltips: the type's name.
	type.TurretCount = 4;
	type.HasTurretTooltips = false;
	Check("no tooltips: the type's name", unit.UnitClass::GetUIName() == typeName);
	type.HasTurretTooltips = true;

	LoadTips();
	// No passenger: Tip:Rocket.
	WideChar const * name = unit.UnitClass::GetUIName();
	Check("no soldier: the rocket tip in the buffer", name == unit.ToolTipText && Same(name, u"Rocket IFV"));

	unit.Passengers.FirstPassenger = &soldier;
	soldierType.UseOwnName = false;
	struct Case
	{
		int Turret;
		WideChar const * Expected;
		char const * What;
	};
	Case const plain[] = {
		{0, u"Rocket IFV", "turret 0: rocket"},
		{1, u"Machine gun IFV", "turret 1: machine gun"},
		{2, u"Repair IFV", "turret 2: repair"},
		{3, u"Medic IFV", "turret 3: the soldier's type"},
		{4, u"Rocket IFV", "turret 4: the rocket tip"},
	};
	for (Case const & c : plain) {
		unit.CurrentTurretNumber = c.Turret;
		Check(c.What, Same(unit.UnitClass::GetUIName(), c.Expected));
	}
	soldierType.UseOwnName = true;
	Case const own[] = {
		{0, u"Rocket IFV", "own name, turret 0: rocket"},
		{1, u"Medic IFV", "own name, turret 1: the soldier's type"},
		{2, u"Repair IFV", "own name, turret 2: repair"},
		{3, u"Medic IFV", "own name, turret 3: the soldier's type"},
		{7, u"Medic IFV", "own name, turret 7: the soldier's type"},
	};
	for (Case const & c : own) {
		unit.CurrentTurretNumber = c.Turret;
		Check(c.What, Same(unit.UnitClass::GetUIName(), c.Expected));
	}
	// A soldier's type without a name: the rocket tip.
	soldierType.UIName = nullptr;
	unit.CurrentTurretNumber = 3;
	Check("a nameless soldier: the rocket tip", Same(unit.UnitClass::GetUIName(), u"Rocket IFV"));
	soldierType.UIName = soldierName;

	// A passenger that is not a soldier: the rocket tip.
	static FakeUnit car;
	car.Type = &disguise;
	car.Owner = &house;
	unit.Passengers.FirstPassenger = &car;
	unit.CurrentTurretNumber = 2;
	Check("a vehicle inside: the rocket tip", Same(unit.UnitClass::GetUIName(), u"Rocket IFV"));

	unit.Passengers.FirstPassenger = nullptr;
	UnloadTips();
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static RulesClass rules;
	RulesClass::Instance = &rules;
	TestUIName();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
