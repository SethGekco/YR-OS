// BuildingClass: a building leaving the map (wave 11b, lower range).
// VERIFIES 0x44EBF0 (BuildingClass::Disappear)
//
// Expected values by hand from the disassembly. HouseClass 0x4FAA10 (the
// house abandoning a production) is converted (wave 12b, middle range): the
// tests see what it does to the house's factories.
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "display/displayclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "trigger/destroyedobjects.h"
#include "unittype/unittypeclass.h"


using namespace W10a;

namespace {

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
	HouseClass::CurrentPlayer = nullptr; // not the player: no sidebar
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

	// The house's building factories (HouseClass::AbandonProduction, 0x4FAA10,
	// is real): a wall in production on the building line, nothing on an
	// unused line, a tower (a defense, BuildCat 5) on the defense line. The
	// types stand at 0 and 1 of BuildingTypeClass::Array.
	static BuildingTypeClass wallType;
	wallType.ArrayIndex = 0;
	wallType.OwnerFlags = 1;
	wallType.Cost = 100;
	static BuildingTypeClass towerType;
	towerType.ArrayIndex = 1;
	towerType.OwnerFlags = 1;
	towerType.Cost = 50;
	towerType.BuildCat = 5;
	BuildingTypeClass * types[2] = {&wallType, &towerType};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, types, 2);
	auto const inProduction = [&ours](BuildingTypeClass & type) {
		FakeBuilding * const object = new FakeBuilding;
		object->Type = &type;
		object->Owner = &ours;
		FactoryClass * const factory = new FactoryClass;
		factory->Owner = &ours;
		factory->Object = object;
		return factory;
	};
	int const factories = FactoryClass::Array.Count;
	FactoryClass * const first = inProduction(wallType);
	FactoryClass * const empty = new FactoryClass;
	empty->Owner = &ours;
	FactoryClass * const defenses = inProduction(towerType);
	ours.Primary_ForBuildings = first;
	ours.Primary_Unused2 = empty;
	ours.Primary_ForDefenses = defenses;

	FactoryClass * const own = new FactoryClass;
	own->Owner = &ours;
	own->Object = tank;
	own->Balance = 200;
	ours.Balance = 1000;
	int const destroyed = DestroyedObjects.Count;
	yard.Factory = own;
	yard.BuildingClass::Disappear(true);
	Check("for good: the own factory's production given up and the factory deleted", yard.Factory == nullptr);
	// The yard was the only one (it counts as off the map while the
	// factories are asked): both productions are abandoned, their prices
	// back, their lines deleted; the empty line stays.
	Check("for good: every price back (300 + 100 + 50)", ours.Balance == 1450);
	Check("for good: both lines deleted", ours.Primary_ForBuildings == nullptr && ours.Primary_ForDefenses == nullptr
		&& ours.Primary_Unused2 == empty && FactoryClass::Array.Count == factories + 1);
	Check("for good, back on the map after", !yard.InLimbo);
	Check("for good: every link told", links.Friend.RadioCommandsReceived == 1 && links.Enemy.RadioCommandsReceived == 1
		&& links.Friend.LastRadioCommandReceived == RadioCommand::NotifyUnlink);

	// Another yard of the house can go on: nothing abandoned.
	FakeBuilding other;
	other.Type = yard.Type;
	other.Owner = &ours;
	other.InLimbo = false;
	ours.Buildings.AddItem(&other);
	FactoryClass * const again = inProduction(wallType);
	ours.Primary_ForBuildings = again;
	TechnoClass * const wall = again->Object;
	ours.Balance = 1000;
	yard.BuildingClass::Disappear(true);
	Check("for good, another yard: nothing abandoned", ours.Primary_ForBuildings == again && again->Object == wall
		&& ours.Balance == 1000);

	again->Object = nullptr;
	delete wall;
	delete again;
	delete empty;
	ours.Primary_ForBuildings = nullptr;
	ours.Primary_Unused2 = nullptr;
	Check("for good: the lines given back", FactoryClass::Array.Count == factories);
	DestroyedObjects.Count = destroyed;
}

void Test_Shipyard(World &)
{
	Houses houses;
	HouseClass & ours = houses.Ours;
	HouseClass::CurrentPlayer = nullptr;
	FakeBuilding yard;
	yard.Type = &FactoryType(AbstractType::UnitType, true);
	yard.Owner = &ours;
	yard.InLimbo = false;
	ours.Buildings.AddItem(&yard);
	// The boat type at 4 of UnitTypeClass::Array (only read here).
	static UnitTypeClass boatType;
	boatType.ArrayIndex = 4;
	boatType.Naval = true;
	boatType.OwnerFlags = 1;
	UnitTypeClass * types[5] = {&boatType, &boatType, &boatType, &boatType, &boatType};
	LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, types, 5);
	auto const building = [&ours]() {
		FakeUnit * const boat = new FakeUnit;
		boat->Type = &boatType;
		boat->Owner = &ours;
		FactoryClass * const factory = new FactoryClass;
		factory->Owner = &ours;
		factory->Object = boat;
		return factory;
	};
	FactoryClass * const ships = building();
	FactoryClass * const vehicles = building();
	TechnoClass * const boat = ships->Object;
	ours.Primary_ForShips = ships;
	ours.Primary_ForVehicles = vehicles;
	int const factories = FactoryClass::Array.Count;
	yard.BuildingClass::Disappear(true);
	// The house's primary factory for its kind (ships, by the type's Naval)
	// is asked; the kind is passed on but the naval flag is not, so the
	// house gives up the vehicle line's boat (of the same type) and leaves
	// the ship line alone (kept).
	Check("shipyard: the vehicle line given up instead", ours.Primary_ForVehicles == nullptr
		&& FactoryClass::Array.Count == factories - 1);
	Check("shipyard: the ship line kept", ours.Primary_ForShips == ships && ships->Object == boat);
	ships->Object = nullptr;
	delete boat;
	delete ships;
	ours.Primary_ForShips = nullptr;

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
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World world;
	Test_Temporarily(world);
	Test_ConstructionYard(world);
	Test_Shipyard(world);
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
