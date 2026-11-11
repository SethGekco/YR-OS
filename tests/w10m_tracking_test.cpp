// VERIFIES 0x4FF550 (HouseClass::RemoveTracking),
// VERIFIES 0x5025F0 (HouseClass::RegisterLoss),
// VERIFIES 0x50B370 (HouseClass::IsAtBuildLimit),
// VERIFIES 0x50D290 (HouseClass::TakeControlOfBuildings) and
// VERIFIES 0x50D2D0 (HouseClass::ReturnControlOfBuildings).
// Expected values worked out by hand from the disassembly.
//
// The powered-unit branch of RegisterLoss reads
// BuildingClass::RegisteredAsPoweredUnitSource, which the lower range's
// header may not declare yet: its checks run only when it does, and the
// test says so otherwise. The same goes for AircraftTypeClass::AirportBound
// in IsAtBuildLimit.
#include "fakes.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "sidebar/sidebarclass.h"
#include "types/tiberiumclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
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

void CheckIs(char const * what, long long got, long long expected)
{
	if (got != expected) {
		std::printf("FAIL %s: got %lld, expected %lld\n", what, got, expected);
		++failures;
	}
}

// Takes what a test added to a game array out again.
template<class T>
struct W10mLent
{
	explicit W10mLent(DynamicVectorClass<T> & vector) : Vector(vector), Count(vector.Count) {}
	~W10mLent()
	{
		while (Vector.Count > Count) {
			Vector.RemoveItem(Vector.Count - 1);
		}
	}
	DynamicVectorClass<T> & Vector;
	int Count;
};

struct Types
{
	UnitTypeClass Unit;
	AircraftTypeClass Aircraft;
	AircraftTypeClass Spawn;
	InfantryTypeClass Infantry;
	BuildingTypeClass Building;
	UnitTypeClass Deployed;
	HouseTypeClass Country; // every multiplier 1
};

Types * typesPointer = nullptr;
#define types (*typesPointer)

void TestRemoveTracking()
{
	auto house = std::make_unique<HouseClass>();
	house->Type = &types.Country;
	types.Unit.ArrayIndex = 2;
	types.Aircraft.ArrayIndex = 1;
	types.Infantry.ArrayIndex = 5;
	types.Building.ArrayIndex = 7;

	// A vehicle, counted first so that there is something to take away.
	FakeUnit unit;
	unit.Type = &types.Unit;
	house->AddTracking(&unit);
	house->AddTracking(&unit);
	CheckIs("tracking: two vehicles counted", house->OwnedUnits, 2);
	house->RemoveTracking(&unit);
	Check("tracking: a vehicle leaves", house->OwnedUnits == 1 && house->OwnedUnitTypes.GetItemCount(2) == 1
		&& !unit.CountedAsOwned && house->OwnedNavy == 0);
	Check("tracking: the built tracker keeps its count", house->BuiltUnitTypes.GetArray()[2] == 2);

	// A naval vehicle without passengers also leaves the navy; one that
	// carries passengers does not.
	types.Unit.Naval = true;
	house->OwnedNavy = 3;
	house->RemoveTracking(&unit);
	Check("tracking: a ship leaves the navy", house->OwnedUnits == 0 && house->OwnedNavy == 2
		&& house->OwnedUnitTypes.GetItemCount(2) == 0);
	types.Unit.Passengers = 4;
	house->RemoveTracking(&unit);
	Check("tracking: a transport ship is no navy", house->OwnedUnits == -1 && house->OwnedNavy == 2);
	types.Unit.Naval = false;
	types.Unit.Passengers = 0;

	// Insignificant and DontScore types only lose the flag.
	unit.CountedAsOwned = true;
	types.Unit.Insignificant = true;
	house->RemoveTracking(&unit);
	Check("tracking: an insignificant type only loses the flag", !unit.CountedAsOwned && house->OwnedUnits == -1);
	types.Unit.Insignificant = false;
	unit.CountedAsOwned = true;
	types.Unit.DontScore = true;
	house->RemoveTracking(&unit);
	Check("tracking: so does a DontScore type", !unit.CountedAsOwned && house->OwnedUnits == -1);
	types.Unit.DontScore = false;

	// An aircraft.
	FakeAircraft aircraft;
	aircraft.Type = &types.Aircraft;
	house->OwnedAircraft = 4;
	house->OwnedAircraftTypes.Increment(1);
	house->RemoveTracking(&aircraft);
	Check("tracking: an aircraft leaves", house->OwnedAircraft == 3 && house->OwnedAircraftTypes.GetItemCount(1) == 0);

	// A building: OwnedBuildings, or OwnedUnits when it undeploys into a
	// resource gatherer.
	FakeBuilding building;
	building.Type = &types.Building;
	house->OwnedBuildings = 5;
	house->OwnedUnits = 10;
	house->OwnedBuildingTypes.Increment(7);
	house->OwnedBuildingTypes.Increment(7);
	house->RemoveTracking(&building);
	Check("tracking: a building leaves", house->OwnedBuildings == 4 && house->OwnedUnits == 10
		&& house->OwnedBuildingTypes.GetItemCount(7) == 1);
	types.Building.UndeploysInto = &types.Deployed;
	types.Building.Shape = Foundation::_2x2;
	house->RemoveTracking(&building);
	Check("tracking: one that undeploys into a plain vehicle too", house->OwnedBuildings == 3 && house->OwnedUnits == 10);
	types.Deployed.ResourceGatherer = true;
	house->OwnedBuildingTypes.Increment(7);
	house->RemoveTracking(&building);
	Check("tracking: one that undeploys into a gatherer counts as a unit", house->OwnedBuildings == 3
		&& house->OwnedUnits == 9);
	types.Deployed.ResourceGatherer = false;
	// On one cell it is "strange" (slot 32) and a unit whatever it
	// undeploys into.
	types.Building.Shape = Foundation::_1x1;
	house->OwnedBuildingTypes.Increment(7);
	house->RemoveTracking(&building);
	Check("tracking: a strange building counts as a unit", house->OwnedBuildings == 3 && house->OwnedUnits == 8);
	types.Building.UndeploysInto = nullptr;

	// An infantry: counted in OwnedInfantry only through its own flag.
	FakeInfantry infantry;
	infantry.Type = &types.Infantry;
	house->OwnedInfantry = 6;
	house->OwnedInfantryTypes.Increment(5);
	house->OwnedInfantryTypes.Increment(5);
	infantry.CountedAsOwnedSpecial = true;
	house->RemoveTracking(&infantry);
	Check("tracking: an infantry leaves", house->OwnedInfantry == 5 && !infantry.CountedAsOwnedSpecial
		&& house->OwnedInfantryTypes.GetItemCount(5) == 1);
	house->RemoveTracking(&infantry);
	Check("tracking: without its flag only the type counter", house->OwnedInfantry == 5
		&& house->OwnedInfantryTypes.GetItemCount(5) == 0);

	// Another kind: only the flag.
	FakeTechno other(AbstractType::Bullet);
	other.TypePtr = &types.Unit;
	other.CountedAsOwned = true;
	int const units = house->OwnedUnits;
	house->RemoveTracking(&other);
	Check("tracking: another kind", !other.CountedAsOwned && house->OwnedUnits == units);
}

template<class Building>
bool SetPoweredSource(Building & building, bool value)
{
	if constexpr (requires { building.RegisteredAsPoweredUnitSource; }) {
		building.RegisteredAsPoweredUnitSource = value;
		return true;
	} else {
		(void)value;
		return false;
	}
}

template<class Building>
bool IsPoweredSource(Building const & building)
{
	if constexpr (requires { building.RegisteredAsPoweredUnitSource; }) {
		return building.RegisteredAsPoweredUnitSource;
	} else {
		return false;
	}
}

void TestRegisterLoss()
{
	// The sidebar hears of every loss (SidebarClass::OnTechnoDestroyed on
	// the map object); it is switched off here except where that is
	// checked.
	TabClass::Instance.IsSidebarActive = false;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;

	auto house = std::make_unique<HouseClass>();
	house->Type = &types.Country;
	types.Unit.ArrayIndex = 2;
	types.Unit.Cost = 700;
	types.Aircraft.ArrayIndex = 1;
	types.Aircraft.Cost = 1200;
	types.Infantry.ArrayIndex = 5;
	types.Infantry.Cost = 200;
	types.Building.ArrayIndex = 7;

	// A vehicle: the gatherer counts, the sidebar, the cost, the counter.
	FakeUnit unit;
	unit.Type = &types.Unit;
	types.Unit.ResourceGatherer = true;
	types.Unit.ResourceDestination = true;
	house->CountResourceGatherers = 3;
	house->CountResourceDestinations = 2;
	house->TotalOwnedVehicleCost = 2000;
	house->TotalOwnedAircraftCost = 5000;
	house->ActiveUnitTypes.Increment(2);
	house->ActiveUnitTypes.Increment(2);
	house->RegisterLoss(&unit, false);
	Check("loss: the gatherer counts", house->CountResourceGatherers == 2 && house->CountResourceDestinations == 1);
	Check("loss: a vehicle", house->TotalOwnedVehicleCost == 1300 && house->TotalOwnedAircraftCost == 5000
		&& house->ActiveUnitTypes.GetItemCount(2) == 1);
	types.Unit.ResourceGatherer = false;
	types.Unit.ResourceDestination = false;

	// Unlike RegisterGain, a DontScore vehicle is not taken out of the
	// counter.
	types.Unit.DontScore = true;
	house->RegisterLoss(&unit, false);
	Check("loss: a DontScore vehicle costs but keeps its count", house->TotalOwnedVehicleCost == 600
		&& house->ActiveUnitTypes.GetItemCount(2) == 1);
	types.Unit.DontScore = false;
	types.Unit.ConsideredAircraft = true;
	house->RegisterLoss(&unit, false);
	Check("loss: a vehicle considered an aircraft", house->TotalOwnedVehicleCost == 600
		&& house->TotalOwnedAircraftCost == 4300 && house->ActiveUnitTypes.GetItemCount(2) == 0);
	types.Unit.ConsideredAircraft = false;
	types.Unit.Spawns = &types.Spawn;
	house->ActiveUnitTypes.Increment(2);
	house->RegisterLoss(&unit, false);
	Check("loss: a vehicle that spawns", house->TotalOwnedVehicleCost == 600 && house->TotalOwnedAircraftCost == 3600);
	types.Unit.Spawns = nullptr;

	// An aircraft.
	FakeAircraft aircraft;
	aircraft.Type = &types.Aircraft;
	house->ActiveAircraftTypes.Increment(1);
	house->RegisterLoss(&aircraft, false);
	Check("loss: an aircraft", house->TotalOwnedAircraftCost == 2400 && house->ActiveAircraftTypes.GetItemCount(1) == 0);
	types.Aircraft.DontScore = true;
	house->ActiveAircraftTypes.Increment(1);
	house->RegisterLoss(&aircraft, false);
	Check("loss: a DontScore aircraft", house->TotalOwnedAircraftCost == 1200 && house->ActiveAircraftTypes.GetItemCount(1) == 1);
	types.Aircraft.DontScore = false;

	// An infantry.
	FakeInfantry infantry;
	infantry.Type = &types.Infantry;
	house->TotalOwnedInfantryCost = 1000;
	house->ActiveInfantryTypes.Increment(5);
	house->ActiveInfantryTypes.Increment(5);
	house->RegisterLoss(&infantry, false);
	Check("loss: an infantry", house->TotalOwnedInfantryCost == 800 && house->ActiveInfantryTypes.GetItemCount(5) == 1);
	types.Infantry.ConsideredAircraft = true;
	infantry.Technician = true;
	house->RegisterLoss(&infantry, false);
	Check("loss: an infantry considered an aircraft; a technician is taken out too", house->TotalOwnedInfantryCost == 800
		&& house->TotalOwnedAircraftCost == 1000 && house->ActiveInfantryTypes.GetItemCount(5) == 0);
	types.Infantry.ConsideredAircraft = false;
	infantry.Technician = false;

	// A building: the counter, the war factory count, the recheck flag,
	// the storage, and the ore it holds taken out of the house's.
	FakeBuilding building;
	building.Type = &types.Building;
	types.Building.Storage = 250;
	types.Building.WeaponsFactory = true;
	building.Tiberium.AddAmount(3.0f, 0);
	building.Tiberium.AddAmount(1.5f, 2);
	house->OwnedTiberium.AddAmount(10.0f, 0);
	house->OwnedTiberium.AddAmount(4.0f, 2);
	house->TotalStorage = 1000;
	house->CountWarfactories = 2;
	house->PowerDrain = 77;
	house->ActiveBuildingTypes.Increment(7);
	house->RegisterLoss(&building, false);
	Check("loss: a building is taken out", house->ActiveBuildingTypes.GetItemCount(7) == 0);
	Check("loss: a war factory", house->CountWarfactories == 1);
	Check("loss: the power is only flagged", house->RecheckPower && house->PowerDrain == 77);
	CheckIs("loss: its storage", house->TotalStorage, 750);
	Check("loss: its ore leaves the house's", house->OwnedTiberium.GetAmount(0) == 7.0f
		&& house->OwnedTiberium.GetAmount(2) == 2.5f);
	Check("loss: the building keeps its ore", building.Tiberium.GetAmount(0) == 3.0f);

	// A shipyard is no war factory.
	types.Building.Naval = true;
	types.Building.DontScore = true;
	house->ActiveBuildingTypes.Increment(7);
	house->RecheckPower = false;
	house->RegisterLoss(&building, false);
	Check("loss: a shipyard; DontScore keeps its count", house->CountWarfactories == 1
		&& house->ActiveBuildingTypes.GetItemCount(7) == 1 && house->RecheckPower && house->TotalStorage == 500);
	types.Building.Naval = false;
	types.Building.DontScore = false;

	// With the flag the ore is cashed in instead: 3 units of kind 0 worth
	// 25 at an income multiplier of 1.5 (3 * 25 * 1.5 = 112.5, with a
	// balance of 10: 122), and the 1.5 units of kind 2 count as 1 (worth
	// 40: 60, 182). The score takes five per unit: 100 + 15, + 5.
	static TiberiumClass ore0;
	static TiberiumClass ore2;
	static TiberiumClass * ores[4] = {&ore0, &ore0, &ore2, &ore2};
	ore0.Value = 25;
	ore2.Value = 40;
	TiberiumClass ** const savedOres = TiberiumClass::ArrayItems;
	int const savedOreCount = TiberiumClass::ArrayCount;
	TiberiumClass::ArrayItems = ores;
	TiberiumClass::ArrayCount = 4;
	types.Country.IncomeMult = 1.5f;
	house->Balance = 10;
	house->PointTotal = 100;
	StorageClass const before = house->OwnedTiberium;
	house->RegisterLoss(&building, true);
	CheckIs("loss: the ore's worth is credited", house->Balance, 182);
	CheckIs("loss: and scored", house->PointTotal, 120);
	Check("loss: the building is emptied", building.Tiberium.GetAmount(0) == 0.0f && building.Tiberium.GetAmount(2) == 0.0f);
	Check("loss: the house's ore is not reduced", house->OwnedTiberium.GetAmount(0) == before.GetAmount(0)
		&& house->OwnedTiberium.GetAmount(2) == before.GetAmount(2));
	types.Country.IncomeMult = 1.0f;
	TiberiumClass::ArrayItems = savedOres;
	TiberiumClass::ArrayCount = savedOreCount;

	// Another kind: only the gatherer counts and the sidebar.
	FakeTechno other(AbstractType::Bullet);
	other.TypePtr = &types.Unit;
	int const vehicles = house->TotalOwnedVehicleCost;
	house->RegisterLoss(&other, false);
	Check("loss: another kind", house->TotalOwnedVehicleCost == vehicles);

	// The sidebar is told: with the vehicles' tab showing, the loss of a
	// helipad asks for a repaint (SidebarClass::OnTechnoDestroyed).
	TabClass::Instance.IsSidebarActive = true;
	TabClass::Instance.ActiveTabIndex = 3;
	TabClass::Instance.SidebarNeedsRedraw = false;
	TabClass::Instance.Tabs[3].NeedsRedraw = false;
	HouseClass::CurrentPlayer = house.get();
	types.Building.Helipad = true;
	{
		// The sidebar looks the building's type up by its index.
		static BuildingTypeClass * listed[1] = {&types.Building};
		BuildingTypeClass ** const savedItems = BuildingTypeClass::Array.Items;
		int const savedCount = BuildingTypeClass::Array.Count;
		BuildingTypeClass::Array.Items = listed;
		BuildingTypeClass::Array.Count = 1;
		types.Building.ArrayIndex = 0;
		house->RegisterLoss(&building, false);
		types.Building.ArrayIndex = 7;
		BuildingTypeClass::Array.Items = savedItems;
		BuildingTypeClass::Array.Count = savedCount;
	}
	Check("loss: the sidebar is told", TabClass::Instance.SidebarNeedsRedraw && TabClass::Instance.Tabs[3].NeedsRedraw);
	types.Building.Helipad = false;
	TabClass::Instance.IsSidebarActive = false;
	TabClass::Instance.SidebarNeedsRedraw = false;
	TabClass::Instance.Tabs[3].NeedsRedraw = false;
	HouseClass::CurrentPlayer = savedPlayer;

	// The last source of power for a unit type switches the house's units
	// of that type off.
	if (SetPoweredSource(building, true)) {
		types.Building.PowersUnit = &types.Unit;
		FakeUnit robot;
		robot.Type = &types.Unit;
		robot.Owner = house.get();
		robot.InLimbo = false;
		FakeUnit stored;
		stored.Type = &types.Unit;
		stored.Owner = house.get();
		stored.InLimbo = true;
		FakeUnit foreign;
		foreign.Type = &types.Unit;
		foreign.InLimbo = false;
		house->PoweredUnitCenters = 2;
		house->RegisterLoss(&building, false);
		Check("loss: one power source of two", house->PoweredUnitCenters == 1 && !robot.Deactivated
			&& !IsPoweredSource(building));
		house->RegisterLoss(&building, false);
		Check("loss: an unregistered source changes nothing", house->PoweredUnitCenters == 1);
		SetPoweredSource(building, true);
		house->RegisterLoss(&building, false);
		Check("loss: the last power source switches the units on the map off", house->PoweredUnitCenters == 0
			&& robot.Deactivated && !stored.Deactivated && !foreign.Deactivated);
		types.Building.PowersUnit = nullptr;
	} else {
		std::printf("note: BuildingClass::RegisteredAsPoweredUnitSource is not declared; the powered-unit checks are off\n");
	}
}

template<class Type>
bool SetAirportBound(Type & type, bool value)
{
	if constexpr (requires { type.AirportBound; }) {
		type.AirportBound = value;
		return true;
	} else {
		(void)value;
		return false;
	}
}

void TestBuildLimit()
{
	auto house = std::make_unique<HouseClass>();
	house->Type = &types.Country;
	types.Unit.ArrayIndex = 2;
	types.Aircraft.ArrayIndex = 1;
	types.Infantry.ArrayIndex = 5;
	types.Building.ArrayIndex = 7;

	Check("limit: no type is at its limit", house->IsAtBuildLimit(nullptr));

	// A positive limit against what the house owns.
	types.Unit.BuildLimit = 2;
	Check("limit: none owned", !house->IsAtBuildLimit(&types.Unit));
	house->OwnedUnitTypes.Increment(2);
	Check("limit: one of two owned", !house->IsAtBuildLimit(&types.Unit));
	house->OwnedUnitTypes.Increment(2);
	Check("limit: two of two owned", house->IsAtBuildLimit(&types.Unit));

	// What the kind's production line holds counts too: the object in
	// production and the queue.
	house->OwnedUnitTypes.Clear();
	auto factory = std::make_unique<FactoryClass>();
	TechnoTypeClass * queue[4] = {&types.Unit, &types.Aircraft, nullptr, nullptr};
	factory->QueuedObjects.Items = queue;
	factory->QueuedObjects.Capacity = 4;
	factory->QueuedObjects.Count = 2;
	house->Primary_ForVehicles = factory.get();
	house->OwnedUnitTypes.Increment(2);
	Check("limit: one owned and one on order", house->IsAtBuildLimit(&types.Unit));
	// A naval type asks the ships' line.
	types.Unit.Naval = true;
	Check("limit: a ship does not look at the vehicles' line", !house->IsAtBuildLimit(&types.Unit));
	house->Primary_ForShips = factory.get();
	Check("limit: but at the ships'", house->IsAtBuildLimit(&types.Unit));
	types.Unit.Naval = false;
	house->Primary_ForShips = nullptr;
	house->Primary_ForVehicles = nullptr;

	// A limit of zero or below: what the factories ever produced against
	// its magnitude.
	types.Unit.BuildLimit = -2;
	house->OwnedUnitTypes.Increment(2);
	house->OwnedUnitTypes.Increment(2);
	Check("limit: a negative limit ignores what is owned", !house->IsAtBuildLimit(&types.Unit));
	house->FactoryProducedUnitTypes.Increment(2);
	Check("limit: one of two produced", !house->IsAtBuildLimit(&types.Unit));
	house->FactoryProducedUnitTypes.Increment(2);
	Check("limit: two of two produced", house->IsAtBuildLimit(&types.Unit));
	types.Unit.BuildLimit = 0;
	Check("limit: a limit of zero is always reached", house->IsAtBuildLimit(&types.Unit));
	types.Unit.BuildLimit = 0x7FFFFFFF;

	// Buildings and aircraft follow the same rule on their own counters.
	types.Building.BuildLimit = 1;
	Check("limit: a building, none owned", !house->IsAtBuildLimit(&types.Building));
	house->OwnedBuildingTypes.Increment(7);
	Check("limit: a building, one owned", house->IsAtBuildLimit(&types.Building));
	types.Building.BuildLimit = -1;
	Check("limit: a building, none produced", !house->IsAtBuildLimit(&types.Building));
	house->FactoryProducedBuildingTypes.Increment(7);
	Check("limit: a building, one produced", house->IsAtBuildLimit(&types.Building));
	types.Building.BuildLimit = 0x7FFFFFFF;

	types.Aircraft.BuildLimit = 1;
	Check("limit: an aircraft, none owned", !house->IsAtBuildLimit(&types.Aircraft));
	house->OwnedAircraftTypes.Increment(1);
	Check("limit: an aircraft, one owned", house->IsAtBuildLimit(&types.Aircraft));
	types.Aircraft.BuildLimit = -1;
	Check("limit: an aircraft, none produced", !house->IsAtBuildLimit(&types.Aircraft));
	house->FactoryProducedAircraftTypes.Increment(1);
	Check("limit: an aircraft, one produced", house->IsAtBuildLimit(&types.Aircraft));
	types.Aircraft.BuildLimit = 0x7FFFFFFF;

	// Infantry: a non-positive limit not yet reached answers "not at the
	// limit" after looking at the owned count; hijackers inside the
	// house's vehicles count for a VehicleThief type.
	types.Infantry.BuildLimit = -1;
	house->OwnedInfantryTypes.Increment(5);
	house->OwnedInfantryTypes.Increment(5);
	Check("limit: infantry, none produced", !house->IsAtBuildLimit(&types.Infantry));
	house->FactoryProducedInfantryTypes.Increment(5);
	Check("limit: infantry, one produced", house->IsAtBuildLimit(&types.Infantry));
	house->OwnedInfantryTypes.Clear();
	types.Infantry.BuildLimit = 2;
	house->OwnedInfantryTypes.Increment(5);
	Check("limit: infantry, one of two owned", !house->IsAtBuildLimit(&types.Infantry));
	{
		FakeUnit hijacked;
		hijacked.Type = &types.Unit;
		hijacked.Owner = house.get();
		hijacked.HijackerInfantryType = 5;
		FakeUnit foreign;
		foreign.Type = &types.Unit;
		foreign.HijackerInfantryType = 5;
		W10mLent<UnitClass *> lent(UnitClass::Array);
		UnitClass::Array.AddItem(&hijacked);
		UnitClass::Array.AddItem(&foreign);
		Check("limit: a hijacker is not counted for a plain type", !house->IsAtBuildLimit(&types.Infantry));
		types.Infantry.VehicleThief = true;
		Check("limit: but for a VehicleThief type, in the house's own vehicles", house->IsAtBuildLimit(&types.Infantry));
		hijacked.Owner = nullptr;
		Check("limit: not in somebody else's", !house->IsAtBuildLimit(&types.Infantry));
		types.Infantry.VehicleThief = false;
	}
	types.Infantry.BuildLimit = 0x7FFFFFFF;

	// A kind that is no type: an object's kind picks a line but answers
	// false.
	{
		class ObjectKind : public UnitTypeClass
		{
		public:
			AbstractType WhatAmI() const override { return AbstractType::Unit; }
		};
		static ObjectKind odd;
		odd.ArrayIndex = 2;
		odd.BuildLimit = 0;
		Check("limit: only the four type kinds have limits", !house->IsAtBuildLimit(&odd));
	}

	// An aircraft bound to airports: every PadAircraft type the house has
	// active or on order, against its docks.
	if (SetAirportBound(types.Aircraft, true)) {
		static RulesClass rules;
		RulesClass * const savedRules = RulesClass::Instance;
		RulesClass::Instance = &rules;
		AircraftTypeClass * pads[2] = {&types.Aircraft, &types.Spawn};
		types.Spawn.ArrayIndex = 3;
		rules.PadAircraft.Items = pads;
		rules.PadAircraft.Capacity = 2;
		rules.PadAircraft.Count = 2;
		house->AirportDocks = 3;
		house->ActiveAircraftTypes.Increment(1);
		house->ActiveAircraftTypes.Increment(3);
		Check("limit: two aircraft on three docks", !house->IsAtBuildLimit(&types.Aircraft));
		house->Primary_ForAircraft = factory.get(); // one aircraft type queued
		Check("limit: and one on order", house->IsAtBuildLimit(&types.Aircraft));
		house->Primary_ForAircraft = nullptr;
		rules.PadAircraft.Items = nullptr;
		rules.PadAircraft.Capacity = 0;
		rules.PadAircraft.Count = 0;
		RulesClass::Instance = savedRules;
		SetAirportBound(types.Aircraft, false);
	} else {
		std::printf("note: AircraftTypeClass::AirportBound is not declared; the airport checks are off\n");
	}

	factory->QueuedObjects.Items = nullptr;
	factory->QueuedObjects.Capacity = 0;
	factory->QueuedObjects.Count = 0;
}

void TestControl()
{
	auto taker = std::make_unique<HouseClass>();
	auto other = std::make_unique<HouseClass>();
	auto third = std::make_unique<HouseClass>();
	FakeBuilding a;
	FakeBuilding b;
	FakeBuilding c;
	a.Type = b.Type = c.Type = &types.Building;

	// Every building of the other house, from the last: its owner is
	// changed through slot 245 (to the taker, not announced), and it
	// remembers both houses. (The fake slot records and leaves the lists
	// alone.)
	BuildingClass * owned[2] = {&a, &b};
	other->Buildings.Items = owned;
	other->Buildings.Capacity = 2;
	other->Buildings.Count = 2;
	taker->TakeControlOfBuildings(other.get());
	Check("take control: each building changes owner", a.OwningHousesSet == 1 && b.OwningHousesSet == 1
		&& a.LastOwningHouseSet == taker.get() && !a.LastOwningHouseAnnounce);
	Check("take control: and remembers both houses", a.OriginallyOwnedByHouse == other.get()
		&& a.MindControlledByHouse == taker.get() && b.OriginallyOwnedByHouse == other.get()
		&& b.MindControlledByHouse == taker.get());
	other->Buildings.Items = nullptr;
	other->Buildings.Capacity = 0;
	other->Buildings.Count = 0;

	// Giving back: only the buildings whose original owner is the house
	// named.
	c.OriginallyOwnedByHouse = third.get();
	c.MindControlledByHouse = taker.get();
	BuildingClass * held[3] = {&a, &c, &b};
	taker->Buildings.Items = held;
	taker->Buildings.Capacity = 3;
	taker->Buildings.Count = 3;
	taker->ReturnControlOfBuildings(other.get());
	Check("return control: the other house's buildings go back", a.OwningHousesSet == 2 && b.OwningHousesSet == 2
		&& a.LastOwningHouseSet == other.get() && !a.LastOwningHouseAnnounce && a.OriginallyOwnedByHouse == nullptr
		&& a.MindControlledByHouse == nullptr && b.OriginallyOwnedByHouse == nullptr);
	Check("return control: a third house's building stays", c.OwningHousesSet == 0
		&& c.OriginallyOwnedByHouse == third.get() && c.MindControlledByHouse == taker.get());
	taker->Buildings.Items = nullptr;
	taker->Buildings.Capacity = 0;
	taker->Buildings.Count = 0;
}

} // namespace

int main()
{
	static Types theTypes;
	typesPointer = &theTypes;
	types.Unit.BuildLimit = 0x7FFFFFFF;
	types.Aircraft.BuildLimit = 0x7FFFFFFF;
	types.Infantry.BuildLimit = 0x7FFFFFFF;
	types.Building.BuildLimit = 0x7FFFFFFF;

	TestRemoveTracking();
	TestRegisterLoss();
	TestBuildLimit();
	TestControl();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
