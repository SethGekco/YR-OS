// CarryoverClass::Create (?) (0x4737F0; wave 27b, batch 08): a kept techno
// made again. Expected values by hand from the disassembly: the house of
// the kept country (HouseClass::FindByCountryIndex 0x502D30 of +0x1C);
// by the kind (+0x0C): 1 a vehicle (0x8E8 bytes, UnitClass 0x7353C0 of
// UnitTypeClass::Array's type at +0x10), 6 a building (0x720 bytes,
// 0x43B740 of BuildingTypeClass::Array's), 0xF a soldier (0x6F0 bytes,
// 0x517A50 of InfantryTypeClass::Array's); any other kind makes nothing.
// The new object's Health (+0x6C) is the kept strength (+0x18); a soldier
// is put down with ScenarioInit (0xA8E7AC) cleared and then set to
// whether it was nonzero (`setne`, so 5 comes back as 1); slot 54
// (Unlimbo) with the centre of the kept cell, (X * 256 + 0x80, Y * 256 +
// 0x80, 0), and facing 0. Always false (`xor al, al`).
//
// On the wave 10a world. With the game not running (Game::IsActive false)
// every Unlimbo answers false and the object stays in limbo: the kind,
// type, owner and health are read off the object made. The position and
// facing Unlimbo is given are not seen: putting a vehicle down for real
// needs its locomotor (a COM object the tests do not have).
// VERIFIES 0x4737F0
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "carryover/carryoverclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using W10a::Check;

template<class T>
T * Named(char const * id, int index)
{
	T * const type = new T;
	std::strcpy(type->ID, id);
	type->ArrayIndex = index;
	return type;
}

struct Types
{
	std::vector<InfantryTypeClass *> Infantry;
	std::vector<UnitTypeClass *> Units;
	std::vector<BuildingTypeClass *> Buildings;
	std::vector<HouseTypeClass *> Countries;
	std::vector<HouseClass *> Houses;
	CellStruct Foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};

	Types()
	{
		// Never deleted (the types tell the rules when they go).
		Infantry = {Named<InfantryTypeClass>("E1", 0), Named<InfantryTypeClass>("E2", 1)};
		Units = {Named<UnitTypeClass>("MTNK", 0), Named<UnitTypeClass>("HTNK", 1), Named<UnitTypeClass>("APOC", 2)};
		Buildings = {Named<BuildingTypeClass>("GAPOWR", 0), Named<BuildingTypeClass>("NAPOWR", 1)};
		for (BuildingTypeClass * type : Buildings) {
			type->FoundationData = Foundation;
		}
		Countries = {Named<HouseTypeClass>("Americans", 0), Named<HouseTypeClass>("Russians", 1),
			Named<HouseTypeClass>("Confederation", 2)};
		for (HouseTypeClass * country : Countries) {
			std::strcpy(country->Name, country->ID);
			HouseClass * const house = new HouseClass;
			house->Type = country;
			Houses.push_back(house);
		}
	}
};

struct Lend
{
	W10a::LentArray<InfantryTypeClass *> InfantryLent;
	W10a::LentArray<UnitTypeClass *> UnitLent;
	W10a::LentArray<BuildingTypeClass *> BuildingLent;
	W10a::LentArray<HouseTypeClass *> CountryLent;
	HouseClass ** Items;
	int Count;
	int Capacity;

	explicit Lend(Types & types)
		: InfantryLent(InfantryTypeClass::Array, types.Infantry.data(), static_cast<int>(types.Infantry.size())),
		  UnitLent(UnitTypeClass::Array, types.Units.data(), static_cast<int>(types.Units.size())),
		  BuildingLent(BuildingTypeClass::Array, types.Buildings.data(), static_cast<int>(types.Buildings.size())),
		  CountryLent(HouseTypeClass::Array, types.Countries.data(), static_cast<int>(types.Countries.size())),
		  Items(HouseClass::ArrayItems), Count(HouseClass::ArrayCount), Capacity(HouseClass::ArrayCapacity)
	{
		HouseClass::ArrayItems = types.Houses.data();
		HouseClass::ArrayCount = static_cast<int>(types.Houses.size());
		HouseClass::ArrayCapacity = HouseClass::ArrayCount;
	}
	~Lend()
	{
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = Count;
		HouseClass::ArrayCapacity = Capacity;
	}
};

// A record as the constructor leaves it, filled by hand.
void Keep(CarryoverClass & record, AbstractType kind, int type, short x, short y, int strength, int country)
{
	record.Kind = kind;
	record.TypeIndex = type;
	record.Cell = CellStruct{x, y};
	record.Strength = strength;
	record.Country = country;
}

// The object `list` gained, or null.
template<class T>
T * Gained(DynamicVectorClass<T *> const & list, int before)
{
	return list.Count == before + 1 ? list.Items[before] : nullptr;
}

void TestMade(Types & types)
{
	Lend lend(types);
	Game::IsActive = false;

	// A soldier: E2 for the Russians, ScenarioInit 5 comes back as 1.
	CarryoverClass soldier(nullptr);
	Keep(soldier, AbstractType::Infantry, 1, 5, 6, 77, 1);
	Unsorted::ScenarioInit = 5;
	int const infantry = InfantryClass::Array.Count;
	Check("soldier: false", !soldier.Create());
	InfantryClass * const man = Gained(InfantryClass::Array, infantry);
	Check("soldier: made", man != nullptr);
	if (man != nullptr) {
		Check("soldier: type, owner, health", man->Type == types.Infantry[1] && man->Owner == types.Houses[1]
			&& man->Health == 77 && man->InLimbo);
		delete man;
	}
	Check("soldier: ScenarioInit set back to 1, not 5", Unsorted::ScenarioInit == 1);
	Unsorted::ScenarioInit = 0;
	int const again = InfantryClass::Array.Count;
	Check("soldier: false again", !soldier.Create());
	InfantryClass * const second = Gained(InfantryClass::Array, again);
	Check("soldier: ScenarioInit 0 stays 0", Unsorted::ScenarioInit == 0 && second != nullptr);
	delete second;

	// A vehicle: APOC for the Confederation; ScenarioInit left alone.
	CarryoverClass vehicle(nullptr);
	Keep(vehicle, AbstractType::Unit, 2, 7, 4, 900, 2);
	Unsorted::ScenarioInit = 5;
	int const units = UnitClass::Array.Count;
	Check("vehicle: false", !vehicle.Create());
	UnitClass * const tank = Gained(UnitClass::Array, units);
	Check("vehicle: made", tank != nullptr);
	if (tank != nullptr) {
		Check("vehicle: type, owner, health", tank->Type == types.Units[2] && tank->Owner == types.Houses[2]
			&& tank->Health == 900 && tank->InLimbo);
		delete tank;
	}
	Check("vehicle: ScenarioInit untouched", Unsorted::ScenarioInit == 5);

	// A building: NAPOWR for the Americans.
	CarryoverClass building(nullptr);
	Keep(building, AbstractType::Building, 1, 3, 3, 400, 0);
	int const buildings = BuildingClass::Array.Count;
	Check("building: false", !building.Create());
	BuildingClass * const plant = Gained(BuildingClass::Array, buildings);
	Check("building: made", plant != nullptr);
	if (plant != nullptr) {
		Check("building: type, owner, health", plant->Type == types.Buildings[1] && plant->Owner == types.Houses[0]
			&& plant->Health == 400 && plant->InLimbo);
		delete plant;
	}
	Check("building: ScenarioInit untouched", Unsorted::ScenarioInit == 5);

	// Other kinds: nothing made.
	AbstractType const others[] = {AbstractType::None, AbstractType::Aircraft, AbstractType::Bullet,
		AbstractType::Terrain};
	for (AbstractType kind : others) {
		CarryoverClass other(nullptr);
		Keep(other, kind, 0, 5, 5, 10, 0);
		int const i = InfantryClass::Array.Count;
		int const u = UnitClass::Array.Count;
		int const b = BuildingClass::Array.Count;
		char what[80];
		std::snprintf(what, sizeof what, "kind %d: false, nothing made", static_cast<int>(kind));
		Check(what, !other.Create() && InfantryClass::Array.Count == i && UnitClass::Array.Count == u
			&& BuildingClass::Array.Count == b && Unsorted::ScenarioInit == 5);
	}
	Unsorted::ScenarioInit = 0;
}

} // namespace

int main()
{
	W10a::World world;
	Types types;
	// The game registers its locomotor classes at start-up; the vehicle's
	// constructor makes the type's (Drive) and raises a COM error without
	// one, as the executable does (FIX UnitNewNoLocomotor).
	Platform_RegisterComClass(types.Units[0]->Locomotor, MakeStandInLocomotor);
	TestMade(types);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
