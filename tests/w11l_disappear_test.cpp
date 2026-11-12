// BuildingClass: a building leaving the map (wave 11b, lower range).
// VERIFIES 0x44EBF0 (BuildingClass::Disappear)
//
// Expected values by hand from the disassembly. HouseClass 0x4FAA10 (the
// house abandoning a production) is a pending seam: the handler records
// what it was asked and whether the building counted as off the map then.
#include "w10a_world.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

struct Abandoned
{
	HouseClass * House;
	AbstractType Kind;
	int Index;
	bool Naval;
	bool All;
	bool InLimbo; // the disappearing building's, at the time
};

struct Houses
{
	Houses()
	{
		Ours.Type = &Country;
		Ours.ArrayIndex = 1;
		Theirs.Type = &Country;
		Theirs.ArrayIndex = 2;
	}
	~Houses()
	{
		Ours.Buildings.Clear();
	}
	HouseTypeClass Country;
	HouseClass Ours;
	HouseClass Theirs;
};

// A building type that produces `kind`, owned by house bit 0.
BuildingTypeClass & FactoryType(AbstractType kind, bool naval = false)
{
	static BuildingTypeClass types[8];
	static int used = 0;
	BuildingTypeClass & type = types[used++];
	type.Strength = 100;
	type.Factory = kind;
	type.Naval = naval;
	type.OwnerFlags = 1;
	return type;
}

// Three link slots: an ally, nothing, an enemy.
struct Links
{
	Links(BuildingClass & building, Houses & houses)
	{
		Friend.Owner = &houses.Ours;
		Enemy.Owner = &houses.Theirs;
		building.RadioLinks.SetCapacity(3, nullptr);
		building.RadioLinks.Items[0] = &Friend;
		building.RadioLinks.Items[1] = nullptr;
		building.RadioLinks.Items[2] = &Enemy;
	}
	FakeUnit Friend;
	FakeUnit Enemy;
};

void Test_Temporarily(World &)
{
	Houses houses;
	FakeBuilding building;
	building.Type = &FactoryType(AbstractType::BuildingType);
	building.Owner = &houses.Ours;
	Links links(building, houses);
	DisplayClass::Instance.SetObjectToFollow(&building);
	building.BuildingClass::Disappear(false);
	Check("for now: the enemy is told the link is gone", links.Enemy.RadioCommandsReceived == 1
		&& links.Enemy.LastRadioCommandReceived == RadioCommand::NotifyUnlink && building.RadioLinks.Items[2] == nullptr);
	Check("for now: the ally is not", links.Friend.RadioCommandsReceived == 0 && building.RadioLinks.Items[0] == &links.Friend);
	Check("for now: ObjectClass's body (no longer followed)", DisplayClass::Instance.GetObjectToFollow() == nullptr);
}

void Test_ConstructionYard(World &)
{
	Houses houses;
	HouseClass & ours = houses.Ours;
	FakeBuilding yard;
	yard.Type = &FactoryType(AbstractType::BuildingType);
	yard.Owner = &ours;
	yard.InLimbo = false;
	Links links(yard, houses);
	ours.Buildings.AddItem(&yard);

	// The yard's own factory: its production abandoned (the price back,
	// less what was paid: 500 - 200), then deleted.
	static UnitTypeClass tankType;
	tankType.Cost = 500;
	FakeUnit * const tank = new FakeUnit;
	tank->Type = &tankType;
	tank->Owner = &ours;

	// The house's building factories: two with a building in production,
	// one without.
	static BuildingTypeClass wallType;
	wallType.ArrayIndex = 7;
	wallType.OwnerFlags = 1;
	static BuildingTypeClass towerType;
	towerType.ArrayIndex = 9;
	towerType.OwnerFlags = 1;
	FakeBuilding wall;
	wall.Type = &wallType;
	FakeBuilding tower;
	tower.Type = &towerType;
	FactoryClass first;
	first.Object = &wall;
	FactoryClass empty;
	FactoryClass defenses;
	defenses.Object = &tower;
	ours.Primary_ForBuildings = &first;
	ours.Primary_Unused2 = &empty;
	ours.Primary_ForDefenses = &defenses;

	int const factories = FactoryClass::Array.Count;
	FactoryClass * const own = new FactoryClass;
	own->Owner = &ours;
	own->Object = tank;
	own->Balance = 200;
	ours.Balance = 1000;
	std::vector<Abandoned> asked;
	int const destroyed = DestroyedObjects.Count;
	{
		Pending::Handler guard(0x4FAA10, [&](HouseClass * self, AbstractType kind, int index, bool naval, bool all) {
			asked.push_back(Abandoned{self, kind, index, naval, all, yard.InLimbo});
			return 0;
		});
		yard.Factory = own;
		yard.BuildingClass::Disappear(true);
	}
	Check("for good: the own factory's production given up", ours.Balance == 1300);
	Check("for good: the own factory deleted", yard.Factory == nullptr && FactoryClass::Array.Count == factories);
	// The yard was the only one: it counts as off the map while asked.
	Check("for good: both productions abandoned, in order", asked.size() == 2
		&& asked[0].House == &ours && asked[0].Kind == AbstractType::BuildingType && asked[0].Index == 7
		&& asked[1].House == &ours && asked[1].Kind == AbstractType::BuildingType && asked[1].Index == 9);
	Check("for good: neither naval nor all", asked.size() == 2 && !asked[0].Naval && !asked[0].All && !asked[1].Naval
		&& !asked[1].All);
	Check("for good: off the map while asked, back after", asked.size() == 2 && asked[0].InLimbo && asked[1].InLimbo
		&& !yard.InLimbo);
	Check("for good: every link told", links.Friend.RadioCommandsReceived == 1 && links.Enemy.RadioCommandsReceived == 1
		&& links.Friend.LastRadioCommandReceived == RadioCommand::NotifyUnlink);

	// Another yard of the house can go on: nothing abandoned.
	FakeBuilding other;
	other.Type = yard.Type;
	other.Owner = &ours;
	other.InLimbo = false;
	ours.Buildings.AddItem(&other);
	asked.clear();
	{
		Pending::Handler guard(0x4FAA10, [&](HouseClass * self, AbstractType kind, int index, bool naval, bool all) {
			asked.push_back(Abandoned{self, kind, index, naval, all, yard.InLimbo});
			return 0;
		});
		yard.BuildingClass::Disappear(true);
	}
	Check("for good, another yard: nothing abandoned", asked.empty());

	first.Object = nullptr;
	defenses.Object = nullptr;
	ours.Primary_ForBuildings = nullptr;
	ours.Primary_Unused2 = nullptr;
	ours.Primary_ForDefenses = nullptr;
	DestroyedObjects.Count = destroyed;
}

void Test_Shipyard(World &)
{
	Houses houses;
	HouseClass & ours = houses.Ours;
	FakeBuilding yard;
	yard.Type = &FactoryType(AbstractType::UnitType, true);
	yard.Owner = &ours;
	yard.InLimbo = false;
	ours.Buildings.AddItem(&yard);
	static UnitTypeClass boatType;
	boatType.ArrayIndex = 4;
	boatType.Naval = true;
	boatType.OwnerFlags = 1;
	FakeUnit boat;
	boat.Type = &boatType;
	FactoryClass ships;
	ships.Object = &boat;
	FactoryClass vehicles;
	vehicles.Object = &boat;
	ours.Primary_ForShips = &ships;
	ours.Primary_ForVehicles = &vehicles;
	std::vector<Abandoned> asked;
	{
		Pending::Handler guard(0x4FAA10, [&](HouseClass * self, AbstractType kind, int index, bool naval, bool all) {
			asked.push_back(Abandoned{self, kind, index, naval, all, yard.InLimbo});
			return 0;
		});
		yard.BuildingClass::Disappear(true);
	}
	// The house's primary factory for its kind (ships, by the type's
	// Naval) only; the kind passed on, the naval flag not.
	Check("shipyard: the ship factory's production abandoned", asked.size() == 1 && asked[0].Kind == AbstractType::UnitType
		&& asked[0].Index == 4 && !asked[0].Naval && asked[0].InLimbo);
	ships.Object = nullptr;
	vehicles.Object = nullptr;
	ours.Primary_ForShips = nullptr;
	ours.Primary_ForVehicles = nullptr;

	// Without an owner only the links are told.
	FakeBuilding stray;
	stray.Type = yard.Type;
	Links links(stray, houses);
	stray.BuildingClass::Disappear(true);
	Check("no owner: the links told", links.Friend.RadioCommandsReceived == 1 && links.Enemy.RadioCommandsReceived == 1);
	Retire(stray); // the destructor is real (tests/fakes.h)
	Retire(yard);
}

} // namespace

int main()
{
	static World world;
	Test_Temporarily(world);
	Test_ConstructionYard(world);
	Test_Shipyard(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
