// VERIFIES 0x4FF980 (HouseClass::RemoveFactoryCount)
// VERIFIES 0x4FFA50 (HouseClass::AddFactoryCount)
// VERIFIES 0x4FB920 (HouseClass::SDDTORAllAndTriggers)
// VERIFIES 0x5046F0 (HouseClass::GetClassID)
// VERIFIES 0x50D610 (HouseClass::RecordStartingForces)
// VERIFIES 0x5013A0 (HouseClass::Fire_Sale)
// VERIFIES 0x5095D0 (HouseClass::CountTeamsOfType)
// VERIFIES 0x505310 (HouseClass::FirstOwnedFromArray)
// VERIFIES 0x510E10 (HouseClass::GetPlayerAtName)
// VERIFIES 0x510860 (BasePlanningCellContainer::AddCapacity)
// VERIFIES 0x5108F0 (BasePlanningCellContainer::Comparator)
// VERIFIES 0x50E360 (HouseClass::WhatAmI)
// VERIFIES 0x50E370 (HouseClass::GetArrayIndex)
// Expected values worked out by hand from the pseudocode; the class id
// from the four dwords the function stores.
#include "fakes.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "housetype/housetypeclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "trigger/triggerclass.h"
#include "trigger/triggertypeclass.h"
#include "types/technotypeclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <cstring>
#include <memory>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// The TechnoClass constructor appends to TechnoClass::Array and nothing
// in the tree takes a techno out again: each test drops its own.
struct TechnoArrayGuard
{
	int Count = TechnoClass::Array.Count;
	~TechnoArrayGuard()
	{
		while (TechnoClass::Array.Count > Count) {
			TechnoClass::Array.RemoveItem(TechnoClass::Array.Count - 1);
		}
	}
};

int technoDeaths = 0;
int triggerDeaths = 0;
int houseDeaths = 0;

// The executable's destructors take the object out of its array; the
// tree's do not yet, so the doubles do it here.
struct DyingTechno : FakeTechno
{
	~DyingTechno() override
	{
		int const index = TechnoClass::Array.FindItemIndex(this);
		if (index >= 0) {
			TechnoClass::Array.RemoveItem(index);
		}
		++technoDeaths;
	}
};

struct DyingTrigger : TriggerClass
{
	~DyingTrigger() override
	{
		int const index = TriggerClass::Array.FindItemIndex(this);
		if (index >= 0) {
			TriggerClass::Array.RemoveItem(index);
		}
		++triggerDeaths;
	}
};

struct DyingHouse : HouseClass
{
	~DyingHouse() override { ++houseDeaths; }
};

struct SellBuilding : FakeBuilding
{
	void Sell(int control) override
	{
		++Sells;
		LastControl = control;
	}
	int Sells = 0;
	int LastControl = -1;
};

void TestFactoryCounts()
{
	TechnoArrayGuard guard;
	auto house = std::make_unique<HouseClass>();
	BuildingTypeClass type;
	FakeBuilding building;
	building.Type = &type;

	struct Case { int factory; bool naval; int HouseClass::* counter; char const * what; };
	Case const cases[] = {
		{1, false, &HouseClass::NumWarFactories, "Unit: war factories"},
		{0x28, false, &HouseClass::NumWarFactories, "UnitType: war factories"},
		{1, true, &HouseClass::NumShipyards, "naval Unit: shipyards"},
		{0x28, true, &HouseClass::NumShipyards, "naval UnitType: shipyards"},
		{2, false, &HouseClass::NumAirpads, "Aircraft: airpads"},
		{3, true, &HouseClass::NumAirpads, "AircraftType: airpads (naval does not matter)"},
		{6, false, &HouseClass::NumConYards, "Building: construction yards"},
		{7, false, &HouseClass::NumConYards, "BuildingType: construction yards"},
		{0xF, false, &HouseClass::NumBarracks, "Infantry: barracks"},
		{0x10, false, &HouseClass::NumBarracks, "InfantryType: barracks"},
	};
	for (Case const & c : cases) {
		type.Factory = static_cast<AbstractType>(c.factory);
		type.Naval = c.naval;
		int const sumBefore = house->NumWarFactories + house->NumShipyards + house->NumAirpads + house->NumConYards + house->NumBarracks;
		house->AddFactoryCount(&building);
		house->AddFactoryCount(&building);
		Check(c.what, (*house).*(c.counter) == 2);
		int const sumAfter = house->NumWarFactories + house->NumShipyards + house->NumAirpads + house->NumConYards + house->NumBarracks;
		Check("only that counter moved", sumAfter == sumBefore + 2);
		house->RemoveFactoryCount(&building);
		Check("removal takes one back", (*house).*(c.counter) == 1);
		house->RemoveFactoryCount(&building);
		house->RemoveFactoryCount(&building);
		Check("no floor: the counter goes negative", (*house).*(c.counter) == -1);
		house->AddFactoryCount(&building);
	}
	// A building that builds nothing, or another kind, changes nothing.
	for (int factory : {0, 4, 5, 8, 0xE, 0x11, 0x27, 0x29}) {
		type.Factory = static_cast<AbstractType>(factory);
		house->AddFactoryCount(&building);
		house->RemoveFactoryCount(&building);
		house->RemoveFactoryCount(&building);
	}
	Check("other Factory values: nothing", house->NumWarFactories == 0 && house->NumShipyards == 0 && house->NumAirpads == 0 && house->NumConYards == 0 && house->NumBarracks == 0);
	// Not a building: the Type is not even read.
	FakeTechno unit(AbstractType::Unit);
	house->AddFactoryCount(&unit);
	house->RemoveFactoryCount(&unit);
	Check("not a building: nothing", house->NumWarFactories == 0 && house->NumBarracks == 0);
}

void TestClassIDAndSlots()
{
	auto house = std::make_unique<HouseClass>();
	ClassID id{};
	unsigned const expected[4] = {0xD9D4A910u, 0x11D187C6u, 0xA00007B7u, 0xD1AFDD24u};
	Check("GetClassID answers S_OK", house->GetClassID(&id) == 0);
	Check("the class id", sizeof(id) == sizeof(expected) && std::memcmp(&id, expected, sizeof(id)) == 0);
	Check("null: E_POINTER", house->GetClassID(nullptr) == static_cast<long>(0x80004003u));
	AbstractClass const * base = house.get();
	Check("WhatAmI is House (13)", static_cast<int>(base->WhatAmI()) == 0xD);
	house->ArrayIndex = 7;
	Check("GetArrayIndex is ArrayIndex", base->GetArrayIndex() == 7);
}

void TestRecordStartingForces()
{
	TechnoArrayGuard guard;
	auto house = std::make_unique<HouseClass>();
	auto other = std::make_unique<HouseClass>();
	BuildingTypeClass typeA;
	BuildingTypeClass typeB;
	FakeTechno first;
	first.Owner = house.get();
	first.TypePtr = &typeA;
	first.Location = CoordStruct{0x1234, 0x0580, 0};
	FakeTechno foreign;
	foreign.Owner = other.get();
	foreign.TypePtr = &typeB;
	FakeTechno second;
	second.Owner = house.get();
	second.TypePtr = &typeB;
	second.Location = CoordStruct{0x0700, 0x2AFF, 50};
	FakeTechno typeless;
	typeless.Owner = house.get();
	typeless.Location = CoordStruct{256, 512, 0};

	house->RecordStartingForces();
	// Last techno first: typeless (1, 2), second (7, 0x2A), first (0x12, 5).
	Check("three entries", house->StartingUnits.Count == 3);
	if (house->StartingUnits.Count == 3) {
		StartingTechnoStruct const * a = house->StartingUnits.Items[0];
		StartingTechnoStruct const * b = house->StartingUnits.Items[1];
		StartingTechnoStruct const * c = house->StartingUnits.Items[2];
		Check("the last techno is recorded first", a->Unit == nullptr && a->Cell.X == 1 && a->Cell.Y == 2);
		Check("then the one before", b->Unit == &typeB && b->Cell.X == 7 && b->Cell.Y == 0x2A);
		Check("the first last", c->Unit == &typeA && c->Cell.X == 0x12 && c->Cell.Y == 5);
	}
	Check("another house's techno is not recorded", other->StartingUnits.Count == 0);
	house->RecordStartingForces();
	Check("a second call appends again", house->StartingUnits.Count == 6);
	house->ClearStartingUnits();
	first.Owner = nullptr;
	second.Owner = nullptr;
	typeless.Owner = nullptr;
	foreign.Owner = nullptr;
}

void TestFireSale()
{
	TechnoArrayGuard guard;
	auto house = std::make_unique<HouseClass>();
	BuildingTypeClass type;
	SellBuilding alive;
	alive.Type = &type;
	alive.InLimbo = false;
	alive.Health = 10;
	SellBuilding limbo;
	limbo.Type = &type;
	limbo.InLimbo = true;
	limbo.Health = 10;
	SellBuilding dead;
	dead.Type = &type;
	dead.InLimbo = false;
	dead.Health = 0;
	SellBuilding lastOne;
	lastOne.Type = &type;
	lastOne.InLimbo = false;
	lastOne.Health = 1;
	house->Buildings.AddItem(&alive);
	house->Buildings.AddItem(nullptr);
	house->Buildings.AddItem(&limbo);
	house->Buildings.AddItem(&dead);
	house->Buildings.AddItem(&lastOne);

	house->OwnedBuildings = 0;
	Check("no buildings counted: S_FALSE", house->Fire_Sale() == 1);
	Check("and nothing sold", alive.Sells == 0 && lastOne.Sells == 0);
	house->OwnedBuildings = 3;
	Check("buildings counted: S_OK", house->Fire_Sale() == 0);
	Check("the living buildings on the map are sold with 1", alive.Sells == 1 && alive.LastControl == 1 && lastOne.Sells == 1 && lastOne.LastControl == 1);
	Check("not one in limbo, not a dead one", limbo.Sells == 0 && dead.Sells == 0);
	house->Buildings.Clear();
	Check("counted but none listed: still S_OK", house->Fire_Sale() == 0);
	// The destructor is real (tests/fakes.h).
	Retire(alive);
	Retire(dead);
	Retire(lastOne);
}

void TestCountTeams()
{
	auto house = std::make_unique<HouseClass>();
	auto other = std::make_unique<HouseClass>();
	TeamTypeClass typeA;
	TeamTypeClass typeB;
	TeamClass a1;
	a1.Type = &typeA;
	a1.Owner = house.get();
	TeamClass a2;
	a2.Type = &typeA;
	a2.Owner = house.get();
	TeamClass b1;
	b1.Type = &typeB;
	b1.Owner = house.get();
	TeamClass foreign;
	foreign.Type = &typeA;
	foreign.Owner = other.get();
	int const before = TeamClass::Array.Count;
	TeamClass::Array.AddItem(&a1);
	TeamClass::Array.AddItem(nullptr);
	TeamClass::Array.AddItem(&foreign);
	TeamClass::Array.AddItem(&b1);
	TeamClass::Array.AddItem(&a2);
	Check("two teams of type A", house->CountTeamsOfType(&typeA) == 2);
	Check("one of type B", house->CountTeamsOfType(&typeB) == 1);
	Check("the other house has one of A", other->CountTeamsOfType(&typeA) == 1);
	Check("and none of B", other->CountTeamsOfType(&typeB) == 0);
	Check("a null type matches no team here", house->CountTeamsOfType(nullptr) == 0);
	while (TeamClass::Array.Count > before) {
		TeamClass::Array.RemoveItem(TeamClass::Array.Count - 1);
	}
}

void TestFirstOwned()
{
	HouseTypeClass america;
	std::strcpy(america.ID, "Americans");
	america.ArrayIndex = 0;
	HouseTypeClass russia;
	std::strcpy(russia.ID, "Russians");
	russia.ArrayIndex = 5;
	HouseTypeClass child;
	std::strcpy(child.ID, "Child");
	child.ArrayIndex = 9;
	std::strcpy(child.ParentCountry, "Russians");
	HouseTypeClass * countries[] = {&america, &russia, &child};
	HouseTypeClass::ArrayItems = countries;
	HouseTypeClass::ArrayCount = 3;

	auto house = std::make_unique<HouseClass>();
	house->Type = &child;
	BuildingTypeClass forAmerica;
	forAmerica.OwnerFlags = 1u << 0;
	BuildingTypeClass forRussia;
	forRussia.OwnerFlags = (1u << 5) | (1u << 0);
	BuildingTypeClass forRussiaToo;
	forRussiaToo.OwnerFlags = 1u << 5;
	BuildingTypeClass forChild;
	forChild.OwnerFlags = 1u << 9;
	BuildingTypeClass forNobody;
	forNobody.OwnerFlags = 1u << 31;
	BuildingTypeClass forRandom;
	forRandom.OwnerFlags = 1u << 30;
	DynamicVectorClass<BuildingTypeClass *> types;
	types.AddItem(&forChild);
	types.AddItem(&forAmerica);
	types.AddItem(&forNobody);
	types.AddItem(&forRandom);
	types.AddItem(&forRussia);
	types.AddItem(&forRussiaToo);

	Check("the parent country's bit decides, first match", house->FirstOwnedFromArray(types) == &forRussia);
	std::strcpy(child.ParentCountry, "Americans");
	Check("another parent, another entry", house->FirstOwnedFromArray(types) == &forAmerica);
	std::strcpy(child.ParentCountry, "Nowhere");
	Check("an unknown parent (-1) tests bit 31", house->FirstOwnedFromArray(types) == &forNobody);
	std::strcpy(child.ParentCountry, "<random>");
	Check("\"<random>\" (-2) tests bit 30", house->FirstOwnedFromArray(types) == &forRandom);
	std::strcpy(child.ParentCountry, "Child");
	types.RemoveItem(0);
	Check("no entry with the bit: null", house->FirstOwnedFromArray(types) == nullptr);
	DynamicVectorClass<BuildingTypeClass *> empty;
	Check("an empty list: null", house->FirstOwnedFromArray(empty) == nullptr);

	HouseTypeClass::ArrayItems = nullptr;
	HouseTypeClass::ArrayCount = 0;
}

void TestPlayerAtName()
{
	char buffer[32];
	char const * const names[] = {"<Player @ A>", "<Player @ B>", "<Player @ C>", "<Player @ D>",
		"<Player @ E>", "<Player @ F>", "<Player @ G>", "<Player @ H>"};
	bool all = true;
	for (int index = 0; index < 8; ++index) {
		std::memset(buffer, 'x', sizeof(buffer));
		HouseClass::GetPlayerAtName(4475 + index, buffer, 16);
		all = all && std::strcmp(buffer, names[index]) == 0 && buffer[13] == 'x';
	}
	Check("4475..4482 give <Player @ A>..<Player @ H>", all);
	std::memset(buffer, 'x', sizeof(buffer));
	HouseClass::GetPlayerAtName(4474, buffer, 16);
	Check("4474: the empty string", buffer[0] == '\0' && buffer[1] == 'x');
	std::memset(buffer, 'x', sizeof(buffer));
	HouseClass::GetPlayerAtName(4483, buffer, 32);
	Check("4483: the empty string", buffer[0] == '\0' && buffer[1] == 'x');
	std::memset(buffer, 'x', sizeof(buffer));
	HouseClass::GetPlayerAtName(4475, buffer, 0);
	Check("size 0: nothing written", buffer[0] == 'x');
	HouseClass::GetPlayerAtName(4475, buffer, -5);
	Check("a negative size: nothing written", buffer[0] == 'x');
	std::memset(buffer, 'x', sizeof(buffer));
	HouseClass::GetPlayerAtName(4476, buffer, 13);
	Check("size 13 holds the whole name", std::strcmp(buffer, "<Player @ B>") == 0 && buffer[13] == 'x');
	std::memset(buffer, 'x', sizeof(buffer));
	HouseClass::GetPlayerAtName(4476, buffer, 5);
	if constexpr (Fixes::Enabled) {
		Check("a short buffer gets what fits (FIX HousePlayerAtNameBound)", std::strcmp(buffer, "<Pla") == 0 && buffer[5] == 'x');
	} else {
		// The executable copies all 13 bytes whatever the size (the test's
		// buffer holds them).
		Check("a short size still gets the whole name", std::strcmp(buffer, "<Player @ B>") == 0 && buffer[13] == 'x');
	}
	std::memset(buffer, 'x', sizeof(buffer));
	HouseClass::GetPlayerAtName(4476, buffer, 1);
	if constexpr (Fixes::Enabled) {
		Check("size 1: the terminator only (FIX HousePlayerAtNameBound)", buffer[0] == '\0' && buffer[1] == 'x');
	} else {
		Check("size 1: the whole name", std::strcmp(buffer, "<Player @ B>") == 0 && buffer[13] == 'x');
	}
}

void TestPlanningCells()
{
	BasePlanningCellContainer cells;
	Check("a negative amount fails", !cells.AddCapacity(-1) && cells.Items == nullptr && cells.Capacity == 0);
	cells.Sorted = true;
	cells.Unknown_10 = 9;
	Check("room for four", cells.AddCapacity(4) && cells.Items != nullptr && cells.Capacity == 4 && cells.Count == 0);
	Check("Unknown_10 is cleared, Sorted is not", cells.Unknown_10 == 0 && cells.Sorted);
	cells.Items[0] = BasePlanningCell{30, CellStruct{1, 2}};
	cells.Items[1] = BasePlanningCell{-5, CellStruct{3, 4}};
	cells.Items[2] = BasePlanningCell{30, CellStruct{5, 6}};
	cells.Count = 3;
	BasePlanningCell const * old = cells.Items;
	cells.Unknown_10 = 3;
	Check("three more", cells.AddCapacity(3) && cells.Capacity == 7 && cells.Count == 3 && cells.Unknown_10 == 0);
	Check("the items moved to a new block", cells.Items != old && cells.Items[0].Weight == 30 && cells.Items[1].Weight == -5 && cells.Items[1].Position.X == 3 && cells.Items[2].Position.Y == 6);
	Check("zero more still reallocates and succeeds", cells.AddCapacity(0) && cells.Capacity == 7 && cells.Items[2].Position.X == 5);

	BasePlanningCell const heavy{30, CellStruct{0, 0}};
	BasePlanningCell const light{-5, CellStruct{9, 9}};
	BasePlanningCell const heavyToo{30, CellStruct{7, 7}};
	Check("heavier first argument: 1", BasePlanningCellContainer::Comparator(&heavy, &light) == 1);
	Check("lighter first argument: -1", BasePlanningCellContainer::Comparator(&light, &heavy) == -1);
	Check("equal weights: 0, whatever the cells", BasePlanningCellContainer::Comparator(&heavy, &heavyToo) == 0);
	delete[] cells.Items;
}

void TestDestroyAll()
{
	TechnoArrayGuard guard;
	HouseTypeClass country;
	HouseTypeClass otherCountry;
	auto * house = new DyingHouse;
	house->Type = &country;
	auto other = std::make_unique<HouseClass>();
	other->Type = &otherCountry;

	auto * mine1 = new DyingTechno;
	mine1->Owner = house;
	FakeTechno theirs;
	theirs.Owner = other.get();
	auto * mine2 = new DyingTechno;
	mine2->Owner = house;
	auto * mine3 = new DyingTechno;
	mine3->Owner = house;
	int const technosBefore = TechnoClass::Array.Count;

	TriggerTypeClass myTriggerType;
	myTriggerType.House = &country;
	TriggerTypeClass theirTriggerType;
	theirTriggerType.House = &otherCountry;
	auto * trigger1 = new DyingTrigger;
	trigger1->Type = &myTriggerType;
	TriggerClass theirTrigger;
	theirTrigger.Type = &theirTriggerType;
	auto * trigger2 = new DyingTrigger;
	trigger2->Type = &myTriggerType;
	int const triggersBefore = TriggerClass::Array.Count;
	TriggerClass::Array.AddItem(trigger1);
	TriggerClass::Array.AddItem(&theirTrigger);
	TriggerClass::Array.AddItem(trigger2);

	house->SDDTORAllAndTriggers();
	Check("the three technos of the house are deleted", technoDeaths == 3 && TechnoClass::Array.Count == technosBefore - 3);
	Check("the other house's techno stays", TechnoClass::Array.FindItemIndex(&theirs) >= 0);
	Check("the two triggers of the country are deleted", triggerDeaths == 2 && TriggerClass::Array.Count == triggersBefore + 1);
	Check("the other country's trigger stays", TriggerClass::Array.FindItemIndex(&theirTrigger) >= 0);
	Check("and the house itself", houseDeaths == 1);
	TriggerClass::Array.RemoveItem(TriggerClass::Array.FindItemIndex(&theirTrigger));
	theirs.Owner = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	// The type destructors announce the death (wave 12t), and
	// RulesClass::PointerGotInvalid hears it: rules that outlive every
	// type, never deleted.
	RulesClass::Instance = new RulesClass;
	TestFactoryCounts();
	TestClassIDAndSlots();
	TestRecordStartingForces();
	TestFireSale();
	TestCountTeams();
	TestFirstOwned();
	TestPlayerAtName();
	TestPlanningCells();
	TestDestroyAll();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
