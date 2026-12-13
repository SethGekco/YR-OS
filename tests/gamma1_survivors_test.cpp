// Library Gamma 1 (Ares 0.1), part k: survivors (Survivor.Side#=,
// Survivor.PilotCount=, Survivor.*PilotChance=, Survivor.*PassengerChance=)
// and Operator=.

#include "w12n_common.h"
#include "w24l_standinlocomotor.h"
#include "fakes.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "ini/cciniclass.h"
#include "library/gamma1.h"
#include "library/library.h"
#include "map/cellspread.h"
#include "map/mapclass.h"
#include "rules/rulesclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>

using namespace W12n;

namespace {

InfantryTypeClass & Soldier(char const * id)
{
	InfantryTypeClass & type = *new InfantryTypeClass(id); // kept: types outlive the arrays
	type.Strength = 100;
	// The real constructor (a pilot is made) makes the type's locomotor.
	Platform_RegisterComClass(type.Locomotor, MakeStandInLocomotor);
	return type;
}

struct Rider
{
	explicit Rider(InfantryTypeClass & type, HouseClass & house)
	{
		soldier.Type = &type;
		soldier.Owner = &house;
		legs.Link_To_Object(&soldier);
		soldier.Locomotor = &legs;
	}
	FakeInfantry soldier;
	FakeLocomotion legs;
};

void TestPassengers()
{
	UnitTypeClass & apc = *new UnitTypeClass("G1SVAPC");
	apc.Passengers = 3;
	UnitTypeClass & plain = *new UnitTypeClass("G1SVPLAIN");
	plain.Passengers = 3;
	InfantryTypeClass & gi = Soldier("G1SVGI");
	CCINIClass ini;
	ini.WriteString("G1SVAPC", "Survivor.RookiePassengerChance", "100");
	ini.WriteString("G1SVAPC", "Survivor.ElitePassengerChance", "0");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G1HOMELAND"); // kept: a house always has a country

	FakeUnit vehicle;
	vehicle.Type = &apc;
	vehicle.Owner = &house;
	Place(vehicle, Centre(5, 5));
	Rider first(gi, house);
	Rider second(gi, house);
	second.soldier.UnlimboResult = false; // nowhere takes it
	vehicle.Passengers.AddPassenger(&first.soldier);
	vehicle.Passengers.AddPassenger(&second.soldier);

	Library::Clear();
	Library::Read_Techno_Type(&apc, &ini);
	Check("not chosen: left to the game", !Library::Gamma1::Passengers_Escape(&vehicle, nullptr, false)
		&& vehicle.Passengers.NumPassengers == 2);
	Library::Select(Library::Id::Gamma1);
	Library::Read_Techno_Type(&apc, &ini);
	Library::Read_Techno_Type(&plain, &ini);
	vehicle.Type = &plain;
	Check("no chance given: left to the game", !Library::Gamma1::Passengers_Escape(&vehicle, nullptr, false)
		&& vehicle.Passengers.NumPassengers == 2);
	vehicle.Type = &apc;
	Check("rookie, 100: handled", Library::Gamma1::Passengers_Escape(&vehicle, nullptr, false));
	Check("all out", vehicle.Passengers.NumPassengers == 0 && vehicle.Passengers.FirstPassenger == nullptr);
	CoordStruct here = Centre(5, 5);
	here.Z = MapClass::Instance.GetZPos(here);
	Check("placed in the vehicle's cell", first.soldier.Unlimbos == 1 && first.soldier.LastUnlimboCoords.X == here.X
		&& first.soldier.LastUnlimboCoords.Y == here.Y && first.soldier.LastUnlimboCoords.Z == here.Z
		&& first.soldier.Transporter == nullptr && first.soldier.UnInits == 0);
	CellStruct const last{static_cast<short>(5 + Unsorted::CellSpreadTable[8].X),
		static_cast<short>(5 + Unsorted::CellSpreadTable[8].Y)};
	Check("nowhere in the nine cells: killed", second.soldier.Unlimbos == 9 && second.soldier.UnInits == 1
		&& second.soldier.LastUnlimboCoords.X == last.X * 256 + 128 && second.soldier.LastUnlimboCoords.Y == last.Y * 256 + 128);

	Rider third(gi, house);
	vehicle.Passengers.AddPassenger(&third.soldier);
	vehicle.Veterancy.SetElite(true);
	Check("elite, 0: killed where it sat", Library::Gamma1::Passengers_Escape(&vehicle, nullptr, false)
		&& third.soldier.Unlimbos == 0 && third.soldier.UnInits == 1 && vehicle.Passengers.NumPassengers == 0);
	vehicle.Veterancy.SetElite(false);
	Rider fourth(gi, house);
	vehicle.Passengers.AddPassenger(&fourth.soldier);
	vehicle.Veterancy.SetVeteran(true);
	Check("veteran, no key: left to the game", !Library::Gamma1::Passengers_Escape(&vehicle, nullptr, false)
		&& vehicle.Passengers.NumPassengers == 1);
	vehicle.Passengers.RemoveFirstPassenger();
	Library::Clear();
}

// The pilots made since `before` (each a new InfantryClass); with the game
// off none can be placed, so each is killed (UnInit) where it is made.
int Made_Since(int before, InfantryTypeClass const * type)
{
	int made = 0;
	for (int i = before; i < InfantryClass::Array.Count; ++i) {
		if (InfantryClass::Array.Items[i]->Type == type) {
			++made;
		}
	}
	return made;
}

void TestPilots()
{
	UnitTypeClass & tank = *new UnitTypeClass("G1SVTANK");
	tank.Crewed = true;
	UnitTypeClass & drone = *new UnitTypeClass("G1SVDRONE");
	UnitTypeClass & bus = *new UnitTypeClass("G1SVBUS");
	UnitTypeClass & sure = *new UnitTypeClass("G1SVSURE");
	InfantryTypeClass & ally = Soldier("G1SVALLY");
	InfantryTypeClass & soviet = Soldier("G1SVSOV");
	InfantryTypeClass & pilot = Soldier("G1SVPILOT");
	RulesClass & rules = *RulesClass::Instance;
	InfantryTypeClass * const allied = rules.AlliedCrew;
	InfantryTypeClass * const sovietCrew = rules.SovietCrew;
	rules.AlliedCrew = &ally;
	rules.SovietCrew = &soviet;
	CCINIClass ini;
	ini.WriteString("G1SVDRONE", "Survivor.PilotCount", "2");
	ini.WriteString("G1SVDRONE", "Survivor.RookiePilotChance", "100");
	ini.WriteString("G1SVDRONE", "Survivor.Side1", "G1SVPILOT");
	ini.WriteString("G1SVBUS", "Survivor.PilotCount", "3");
	ini.WriteString("G1SVBUS", "Survivor.RookiePilotChance", "0");
	ini.WriteString("G1SVSURE", "Survivor.RookiePilotChance", "100");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G1HOMELAND"); // kept: a house always has a country

	FakeUnit vehicle;
	vehicle.Owner = &house;
	Place(vehicle, Centre(6, 6));
	Library::Clear();
	Library::Select(Library::Id::Gamma1);
	for (UnitTypeClass * type : {&tank, &drone, &bus, &sure}) {
		Library::Read_Techno_Type(type, &ini);
	}

	house.SideIndex = 0;
	vehicle.Type = &drone;
	int before = InfantryClass::Array.Count;
	Check("handled", Library::Gamma1::Pilots(&vehicle, nullptr, false));
	Check("PilotCount: two of the side's crew (no Survivor.Side0)", Made_Since(before, &ally) == 2
		&& InfantryClass::Array.Count == before + 2);
	house.SideIndex = 1;
	before = InfantryClass::Array.Count;
	Library::Gamma1::Pilots(&vehicle, nullptr, false);
	Check("Survivor.Side1", Made_Since(before, &pilot) == 2 && InfantryClass::Array.Count == before + 2);
	before = InfantryClass::Array.Count;
	vehicle.Type = &bus;
	Check("chance 0: none made, none counted", Library::Gamma1::Pilots(&vehicle, nullptr, false)
		&& InfantryClass::Array.Count == before);
	vehicle.Type = &sure;
	Check("not Crewed, no PilotCount: none", Library::Gamma1::Pilots(&vehicle, nullptr, false)
		&& InfantryClass::Array.Count == before);
	vehicle.Type = &tank;
	house.SideIndex = 0;
	Library::Gamma1::Pilots(&vehicle, nullptr, false);
	Check("Crewed: one by default (CrewEscape drawn)", InfantryClass::Array.Count - before <= 1
		&& Made_Since(before, &ally) == InfantryClass::Array.Count - before);
	Library::Clear();
	before = InfantryClass::Array.Count;
	vehicle.Type = &drone;
	Check("not chosen: the game's crew", !Library::Gamma1::Pilots(&vehicle, nullptr, false)
		&& InfantryClass::Array.Count == before);
	rules.AlliedCrew = allied;
	rules.SovietCrew = sovietCrew;
}

void TestOperator()
{
	UnitTypeClass & tank = *new UnitTypeClass("G1OPTANK");
	tank.Passengers = 1;
	tank.DeactivateSound = -1;
	tank.ActivateSound = -1;
	UnitTypeClass & any = *new UnitTypeClass("G1OPANY");
	any.Passengers = 1;
	any.DeactivateSound = -1;
	any.ActivateSound = -1;
	UnitTypeClass & free = *new UnitTypeClass("G1OPFREE");
	BuildingTypeClass & tower = *new BuildingTypeClass("G1OPTOWER");
	InfantryTypeClass & driver = Soldier("G1OPDRIVER");
	InfantryTypeClass & other = Soldier("G1OPOTHER");
	CCINIClass ini;
	ini.WriteString("G1OPTANK", "Operator", "g1opdriver");
	ini.WriteString("G1OPANY", "Operator", "_ANY_");
	ini.WriteString("G1OPTOWER", "Operator", "G1OPDRIVER");
	ini.WriteString("G1OPFREE", "Operator", "G1NOSUCHSOLDIER");
	HouseClass & house = *new HouseClass; // kept
	house.Type = new HouseTypeClass("G1HOMELAND"); // kept: a house always has a country

	FakeUnit unit;
	unit.Type = &tank;
	unit.Owner = &house;
	Place(unit, Centre(4, 4));
	Library::Clear();
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &any, &free, &tower}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Library::Gamma1::Operate(&unit);
	Check("not chosen: on", Library::Gamma1::Operated(&unit) && !unit.Deactivated);
	Library::Select(Library::Id::Gamma1);
	for (TechnoTypeClass * type : std::initializer_list<TechnoTypeClass *>{&tank, &any, &free, &tower}) {
		Library::Read_Techno_Type(type, &ini);
	}
	Check("no operator: not operated", !Library::Gamma1::Operated(&unit));
	Library::Gamma1::Operate(&unit);
	Check("switched off", unit.Deactivated);
	Rider wrong(other, house);
	unit.Passengers.AddPassenger(&wrong.soldier);
	Library::Gamma1::Operate(&unit);
	Check("another soldier: still off", !Library::Gamma1::Operated(&unit) && unit.Deactivated);
	Rider right(driver, house);
	unit.Passengers.AddPassenger(&right.soldier);
	Library::Gamma1::Operate(&unit);
	Check("its operator inside: on again", Library::Gamma1::Operated(&unit) && !unit.Deactivated);
	unit.Type = &any;
	unit.Passengers.RemoveFirstPassenger();
	Check("_ANY_: any soldier", Library::Gamma1::Operated(&unit));
	unit.Passengers.RemoveFirstPassenger();
	Check("_ANY_: none inside", !Library::Gamma1::Operated(&unit));
	unit.Type = &free;
	Check("an unknown operator: none needed", Library::Gamma1::Operated(&unit));

	FakeBuilding building;
	building.Type = &tower;
	building.Owner = &house;
	Check("a building without its operator", !Library::Gamma1::Operated(&building));
	Rider inside(driver, house);
	building.Passengers.AddPassenger(&inside.soldier);
	Check("a building with it", Library::Gamma1::Operated(&building));
	building.Passengers.RemoveFirstPassenger();
	Library::Clear();
}

} // namespace

int main()
{
	static World world;
	TestPassengers();
	TestPilots();
	TestOperator();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
