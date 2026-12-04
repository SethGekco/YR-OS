// VERIFIES 0x4C98B0 (FactoryClass::FactoryClass)
// VERIFIES 0x4CA770 (FactoryClass::~FactoryClass)
// VERIFIES 0x4C9A10 (FactoryClass::~FactoryClass, the plain destructor: the same body)
// VERIFIES 0x4C9C70 (FactoryClass::DemandProduction)
// VERIFIES 0x4C9EA0 (FactoryClass::Unsuspend)
// VERIFIES 0x4CA5A0 (FactoryClass::StartProduction)
// VERIFIES 0x6F47A0 (TechnoClass::TimeToBuild)
// VERIFIES 0x4FA350 (HouseClass::Begin_Production)
// VERIFIES 0x6A6140 (SidebarClass::SetCameoFactory)
// Expected values by hand from the disassembly; the build times are worked
// out below with the chopped products spelled out.
//
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "buildingtype/buildingtypeclass.h"
#include "factory/factoryclass.h"
#include "housetype/housetypeclass.h"
#include "object/pointerexpirednotification.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>

using namespace W10a;

namespace {

// A vehicle type that makes recording units and answers what the test
// says about its factories and its price.
struct Makeable : UnitTypeClass
{
	// An index: a unit deleted in a running game is counted down by its
	// owner (the UnitClass destructor 0x735780, HouseClass::RemoveTracking).
	Makeable() { ArrayIndex = 0; }
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Made;
		LastMadeFor = owner;
		if (Refuse) {
			return nullptr;
		}
		FakeUnit * const unit = new FakeUnit;
		unit->Type = this;
		unit->Owner = owner;
		Last = unit;
		return unit;
	}
	int GetActualCost(HouseClass * house) const override
	{
		LastCostHouse = house;
		return Price;
	}
	BuildingClass * FindFactory(bool allowOccupied, bool requirePower, bool requireCanBuild,
		HouseClass const * house) const override
	{
		++Asked;
		(void)allowOccupied;
		(void)requireCanBuild;
		LastFactoryHouse = house;
		return requirePower ? Powered : Any;
	}
	int Made = 0;
	bool Refuse = false;
	HouseClass * LastMadeFor = nullptr;
	FakeUnit * Last = nullptr;
	int Price = 0;
	mutable HouseClass * LastCostHouse = nullptr;
	BuildingClass * Any = nullptr;
	BuildingClass * Powered = nullptr;
	mutable int Asked = 0;
	mutable HouseClass const * LastFactoryHouse = nullptr;
};

// A building type that makes recording buildings.
struct MakeableBuilding : BuildingTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Made;
		FakeBuilding * const building = new FakeBuilding;
		building->Type = this;
		building->Owner = owner;
		Last = building;
		return building;
	}
	int GetActualCost(HouseClass *) const override { return Price; }
	int Made = 0;
	FakeBuilding * Last = nullptr;
	int Price = 0;
};

// Someone in the factory listeners: records what it is told.
struct Listener : AbstractClass
{
	Listener() { PointerExpiredNotification::NotifyInvalidFactory.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidFactory.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		Address = reinterpret_cast<std::uintptr_t>(object);
		Removed = removed;
	}
	int Heard = 0;
	std::uintptr_t Address = 0;
	bool Removed = false;
};

RulesClass * rulesPointer = nullptr;
#define rules (*rulesPointer)

bool Listening(AbstractClass const * object)
{
	DynamicVectorClass<AbstractClass *> const & list = PointerExpiredNotification::NotifyInvalidObject.Array;
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i] == object) {
			return true;
		}
	}
	return false;
}

void TestConstructorDestructor()
{
	Unsorted::CurrentFrame = 77;
	Game::IsActive = false;
	int const arrayBefore = FactoryClass::Array.Count;
	FactoryClass * const factory = new FactoryClass;
	Check("ctor: the stage at rest, timer started now", factory->Production.Value == 0 && !factory->Production.HasChanged
		&& factory->Production.Timer.StartTime == 77 && factory->Production.Timer.TimeLeft == 0
		&& factory->Production.Rate == 0 && factory->Production.Step == 1);
	Check("ctor: an empty queue that grows by ten", factory->QueuedObjects.Count == 0 && factory->QueuedObjects.Items == nullptr
		&& factory->QueuedObjects.CapacityIncrement == 10);
	Check("ctor: nothing in production", factory->Object == nullptr && !factory->OnHold && !factory->IsDifferent
		&& factory->Balance == 0 && factory->OriginalBalance == 0 && factory->SpecialItem == -1 && factory->Owner == nullptr);
	Check("ctor: not suspended, IsManual set", !factory->IsSuspended && factory->IsManual);
	Check("ctor: joins the factories", FactoryClass::Array.Count == arrayBefore + 1
		&& FactoryClass::Array.Items[arrayBefore] == factory);
	Check("ctor: joins the object listeners", Listening(factory));

	// The destructor: announced as removed, out of both lists. No game in
	// progress: what is in production is not given up.
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	owner.Balance = 0;
	static Makeable type;
	type.Price = 500;
	FakeUnit * const product = new FakeUnit;
	product->Type = &type;
	product->Owner = &owner;
	factory->Object = product;
	factory->Owner = &owner;
	factory->Balance = 100;
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(factory);
	{
		Listener listener;
		delete factory;
		Check("dtor: announced as removed", listener.Heard == 1 && listener.Address == address && listener.Removed);
	}
	Check("dtor: out of both lists", FactoryClass::Array.Count == arrayBefore
		&& !Listening(reinterpret_cast<AbstractClass const *>(address)));
	Check("dtor: outside a game the product is not given up", owner.Balance == 0);

	// During a game it is: the owner gets the cost less what was paid, and
	// the object is deleted.
	FactoryClass * const second = new FactoryClass;
	second->Object = product;
	second->Owner = &owner;
	second->Balance = 100;
	Game::IsActive = true;
	delete second;
	Game::IsActive = false;
	Check("dtor: in a game the product is given up (500 - 100 back)", owner.Balance == 400);
	owner.Balance = 0;
}

void TestTimeToBuild()
{
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	static UnitTypeClass type;
	// The type's build speed (0x711EE0): 1000 x 0.5 = 500, x 0.9 chopped
	// = 450.
	type.Cost = 1000;
	rules.BuildSpeed = 0.5;
	country.BuildtimeUnitsMult = 1.5f; // 450 x 1.5 = 675
	type.BuildTimeMultiplier = 2.0f;   // 675 x 2 = 1350
	rules.LowPowerPenaltyModifier = 0.5f;
	rules.MinLowPowerProductionSpeed = 0.25f;
	rules.MaxLowPowerProductionSpeed = 0.625f;
	rules.MultipleFactory = 0.5f;
	rules.WallBuildSpeedCoefficient = 3.0;
	FakeUnit unit;
	unit.Type = &type;
	unit.Owner = &owner;

	// Full power, one factory: the factor is 1.
	owner.PowerOutput = 100;
	owner.PowerDrain = 100;
	owner.NumWarFactories = 1;
	CheckIs("time: full power", unit.TimeToBuild(), 1350);
	owner.NumWarFactories = 0;
	CheckIs("time: no factory is as one", unit.TimeToBuild(), 1350);

	// Half power: 1 - (1 - 0.5) x 0.5 = 0.75, above the maximum 0.625 for
	// low power: 1350 / 0.625 = 2160.
	owner.PowerOutput = 50;
	CheckIs("time: low power is capped at the maximum speed", unit.TimeToBuild(), 2160);
	// Three factories: x 0.5 twice, 2160 -> 1080 -> 540.
	owner.NumWarFactories = 3;
	CheckIs("time: each factory after the first", unit.TimeToBuild(), 540);
	// At full power the cap does not apply: 1350 -> 675 -> 337 (chopped).
	owner.PowerOutput = 100;
	CheckIs("time: the products are chopped one by one", unit.TimeToBuild(), 337);
	rules.MultipleFactory = 0.0f;
	CheckIs("time: MultipleFactory 0 does nothing", unit.TimeToBuild(), 1350);
	rules.MultipleFactory = -1.0f;
	CheckIs("time: nor does a negative one", unit.TimeToBuild(), 1350);
	rules.MultipleFactory = 0.5f;
	owner.NumWarFactories = 1;

	// Between the bounds: a quarter of the power, 1 - 0.75 x 0.5 = 0.625;
	// with the maximum at 0.75 the factor stays: 1350 / 0.625 = 2160.
	owner.PowerOutput = 25;
	rules.MaxLowPowerProductionSpeed = 0.75f;
	CheckIs("time: a factor below the maximum stays", unit.TimeToBuild(), 2160);
	// Not above the minimum: it is the minimum. Modifier 2: 1 - 0.75 x 2
	// = -0.5 -> 0.25: 1350 / 0.25 = 5400.
	rules.LowPowerPenaltyModifier = 2.0f;
	CheckIs("time: the minimum speed", unit.TimeToBuild(), 5400);
	// A minimum of 0 and a factor of exactly 0 (half power, modifier 2):
	// the float 0.01, 1350 / 0.009999999776482582 = 135000.003.
	rules.MinLowPowerProductionSpeed = 0.0f;
	owner.PowerOutput = 50;
	CheckIs("time: a factor of 0 is 0.01", unit.TimeToBuild(), 135000);
	rules.LowPowerPenaltyModifier = 0.5f;
	rules.MinLowPowerProductionSpeed = 0.25f;
	rules.MaxLowPowerProductionSpeed = 0.625f;
	owner.PowerOutput = 100;

	// A naval unit type counts the shipyards.
	type.Naval = true;
	owner.NumShipyards = 2;
	owner.NumWarFactories = 5;
	CheckIs("time: a naval unit counts shipyards", unit.TimeToBuild(), 675);
	type.Naval = false;
	owner.NumWarFactories = 1;

	// A building counts construction yards; a Wall type takes
	// WallBuildSpeedCoefficient times as long.
	static BuildingTypeClass buildingType;
	buildingType.Cost = 1000;
	buildingType.BuildTimeMultiplier = 1.0f;
	country.BuildtimeBuildingsMult = 1.0f;
	FakeBuilding building;
	building.Type = &buildingType;
	building.Owner = &owner;
	owner.NumConYards = 2;
	CheckIs("time: a building counts construction yards", building.TimeToBuild(), 225);
	buildingType.Wall = true; // +0x1571
	CheckIs("time: a wall takes the coefficient times that", building.TimeToBuild(), 675);
	buildingType.Wall = false;
	owner.NumConYards = 0;
}

void TestUnsuspend()
{
	static HouseTypeClass country;
	static HouseClass owner;
	owner.Type = &country;
	owner.PowerOutput = 50;
	owner.PowerDrain = 100;
	owner.NumWarFactories = 3;
	static UnitTypeClass type;
	type.Cost = 1000; // TimeToBuild is 540 as above: ten frames a step
	type.BuildTimeMultiplier = 2.0f;
	country.BuildtimeUnitsMult = 1.5f;
	Unsorted::CurrentFrame = 200;
	FactoryClass * const factory = new FactoryClass;
	factory->Owner = &owner;
	FakeUnit * const product = new FakeUnit;
	product->Type = &type;
	product->Owner = &owner;

	// Not suspended: nothing.
	factory->Object = product;
	factory->IsManual = false;
	Check("unsuspend: a running line", !factory->Unsuspend(false) && factory->Production.Rate == 0 && !factory->IsManual);
	// Neither object nor special item.
	factory->IsSuspended = true;
	factory->Object = nullptr;
	factory->SpecialItem = 0;
	Check("unsuspend: nothing to make", !factory->Unsuspend(false) && factory->IsSuspended);
	// Finished.
	factory->Object = product;
	factory->SpecialItem = -1;
	factory->Production.Value = 54;
	Check("unsuspend: a finished object", !factory->Unsuspend(false) && factory->IsSuspended);
	factory->Object = nullptr;
	factory->SpecialItem = 3;
	Check("unsuspend: a finished special item", !factory->Unsuspend(false) && factory->IsSuspended);

	// A special item under way: no object, so one frame a step and no
	// cost.
	factory->Production.Value = 10;
	owner.Balance = 0;
	Unsorted::CurrentFrame = 210;
	Check("unsuspend: a special item resumes", factory->Unsuspend(false) && !factory->IsSuspended && factory->IsManual
		&& factory->Production.Rate == 1 && factory->Production.Timer.StartTime == 210
		&& factory->Production.Timer.TimeLeft == 1);

	// An object: 540 / 54 = 10 frames a step; 880 owed over the 44 steps
	// left is 20 a step.
	factory->IsSuspended = true;
	factory->IsManual = false;
	factory->Object = product;
	factory->SpecialItem = -1;
	factory->Balance = 880;
	owner.Balance = 19;
	// Quirk kept: a house that cannot pay is told false with the line
	// already running.
	Check("unsuspend: cannot pay the step: false, but running", !factory->Unsuspend(false) && !factory->IsSuspended
		&& !factory->IsManual && factory->Production.Rate == 10 && factory->Production.Timer.TimeLeft == 10);
	factory->IsSuspended = true;
	owner.Balance = 20;
	Check("unsuspend: can pay", factory->Unsuspend(false) && !factory->IsSuspended && factory->IsManual
		&& factory->Production.Rate == 10);
	// With `hold` the line is put on hold again at once.
	factory->IsSuspended = true;
	factory->IsManual = false;
	Check("unsuspend: and hold", factory->Unsuspend(true) && factory->IsSuspended && factory->IsManual
		&& factory->Production.Rate == 0 && factory->Production.Timer.TimeLeft == 0
		&& factory->Production.Timer.StartTime == 210);

	// The rate is held to 1 .. 255.
	type.Cost = 0;
	factory->IsSuspended = true;
	factory->Unsuspend(false);
	CheckIs("unsuspend: at least one frame a step", factory->Production.Rate, 1);
	type.Cost = 1000000; // 450000 x 1.5 x 2 / 0.625 / 4 = 540000; / 54 = 10000
	factory->IsSuspended = true;
	factory->Unsuspend(false);
	CheckIs("unsuspend: at most 255", factory->Production.Rate, 255);
	type.Cost = 1000;

	factory->Object = nullptr;
	delete product;
	delete factory;
	owner.Balance = 0;
	owner.PowerOutput = 0;
	owner.PowerDrain = 0;
	owner.NumWarFactories = 0;
}

void TestDemandProduction()
{
	static HouseTypeClass country;
	static HouseClass owner;
	static HouseClass asker;
	owner.Type = &country;
	asker.Type = &country;
	owner.ArrayIndex = 3;
	asker.ArrayIndex = 4;
	static Makeable type;
	type.Price = 700;
	type.ArrayIndex = 0;
	type.BuildLimit = 100;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 3; // human-controlled is IsHumanPlayer
	asker.IsHumanPlayer = true;
	Unsorted::CurrentFrame = 300;
	rules.MaximumQueuedObjects = 2;

	// An idle line begins at once.
	FactoryClass * const factory = new FactoryClass;
	factory->Production.Value = 9;
	factory->Production.Rate = 0;
	Check("demand: an idle line makes the object", factory->DemandProduction(&type, &asker, false)
		&& type.Made == 1 && type.LastMadeFor == &asker && factory->Object == type.Last);
	Check("demand: suspended, flagged, the stage reset", factory->IsSuspended && factory->IsDifferent
		&& factory->Production.Value == 0 && factory->Production.Rate == 0
		&& factory->Production.Timer.StartTime == 300 && factory->Production.Timer.TimeLeft == 0);
	Check("demand: the owner and the balance come from the object", factory->Owner == &asker && factory->Balance == 700
		&& type.LastCostHouse == &asker && type.Last->Value == 700);

	// An object on hold: the next order queues.
	Check("demand: behind an object on hold the order queues", factory->DemandProduction(&type, &asker, false)
		&& type.Made == 1 && factory->QueuedObjects.Count == 1 && factory->QueuedObjects.Items[0] == &type);
	// A running line queues as well.
	factory->IsSuspended = false;
	factory->Production.Rate = 5;
	Check("demand: a running line queues", factory->DemandProduction(&type, &asker, false)
		&& factory->QueuedObjects.Count == 2);
	// The queue is full: refused.
	Check("demand: a full queue refuses", !factory->DemandProduction(&type, &asker, false)
		&& factory->QueuedObjects.Count == 2);
	// At the build limit (asked of the line's owner): refused.
	rules.MaximumQueuedObjects = 10;
	type.BuildLimit = 3; // the line's owner (the asker by now) owns three
	asker.OwnedUnitTypes.Increment(0);
	asker.OwnedUnitTypes.Increment(0);
	asker.OwnedUnitTypes.Increment(0);
	Check("demand: at the build limit the order is refused", !factory->DemandProduction(&type, &asker, false)
		&& factory->QueuedObjects.Count == 2);
	asker.OwnedUnitTypes.Decrement(0);
	Check("demand: below it the order queues", factory->DemandProduction(&type, &asker, false)
		&& factory->QueuedObjects.Count == 3);
	asker.OwnedUnitTypes.Decrement(0);
	asker.OwnedUnitTypes.Decrement(0);
	type.BuildLimit = 100;

	// With `now` the order is begun whatever the line does (the object in
	// production is simply replaced: kept here to delete it).
	FakeUnit * const first = type.Last;
	Check("demand: now", factory->DemandProduction(&type, &asker, true) && type.Made == 2
		&& factory->Object == type.Last && factory->Object != first && factory->IsSuspended
		&& factory->QueuedObjects.Count == 3);
	delete first;

	// A line with orders and no object does not begin by itself.
	delete factory->Object;
	factory->Object = nullptr;
	factory->IsSuspended = false;
	factory->Production.Rate = 0;
	Check("demand: with orders waiting the new one queues", factory->DemandProduction(&type, &asker, false)
		&& type.Made == 2 && factory->QueuedObjects.Count == 4);
	factory->QueuedObjects.Count = 0;

	// An object that is in production but not on hold: the line counts as
	// idle (rate 0) and makes the new one.
	FakeUnit * const loose = new FakeUnit;
	loose->Type = &type;
	loose->Owner = &asker;
	factory->Object = loose;
	factory->IsSuspended = false;
	factory->Production.Rate = 0;
	Check("demand: an object not on hold at rate 0 is replaced", factory->DemandProduction(&type, &asker, false)
		&& type.Made == 3 && factory->Object == type.Last);
	delete loose;

	// A type that makes nothing: false, the line reset all the same.
	delete factory->Object;
	factory->Object = nullptr;
	factory->IsSuspended = false;
	factory->IsDifferent = false;
	factory->Owner = &owner;
	factory->Balance = 5;
	type.Refuse = true;
	Check("demand: nothing made", !factory->DemandProduction(&type, &asker, false) && factory->Object == nullptr
		&& factory->IsSuspended && factory->IsDifferent && factory->Owner == &owner && factory->Balance == 5);
	type.Refuse = false;

	// A building type gives up what the line is making first, and always
	// begins; a building made for a house no human controls is flagged.
	static MakeableBuilding buildingType;
	buildingType.Price = 900;
	factory->DemandProduction(&type, &asker, true);
	FakeUnit * const given = type.Last;
	asker.Balance = 0;
	factory->Balance = 100;
	factory->QueuedObjects.Count = 1; // an order waiting does not stop a building
	(void)given;
	Check("demand: a building type", factory->DemandProduction(&buildingType, &owner, false) && buildingType.Made == 1
		&& factory->Object == buildingType.Last && factory->Owner == &owner && factory->Balance == 900);
	Check("demand: what was in production is given up first (700 - 100 back)", asker.Balance == 600);
	Check("demand: a computer house's building is BeingProduced", buildingType.Last->BeingProduced); // +0x6CA
	// A human's building is not flagged.
	{
		FactoryClass * const other = new FactoryClass;
		Check("demand: a human house's building is not", other->DemandProduction(&buildingType, &asker, false)
			&& buildingType.Made == 2 && !buildingType.Last->BeingProduced);
		delete other->Object;
		other->Object = nullptr;
		delete other;
	}
	factory->QueuedObjects.Count = 0;
	delete factory->Object;
	factory->Object = nullptr;
	delete factory;
	asker.Balance = 0;
	asker.IsHumanPlayer = false;
	SessionClass::Instance.GameMode = savedMode;
}

void TestSetCameoFactory()
{
	TabClass & sidebar = TabClass::Instance;
	static BuildingTypeClass plain;
	static BuildingTypeClass defense;
	defense.BuildCat = 5;
	BuildingTypeClass * buildingTypes[2] = {&plain, &defense};
	LentArray<BuildingTypeClass *> lent(BuildingTypeClass::Array, buildingTypes, 2);
	FactoryClass * const line = reinterpret_cast<FactoryClass *>(0x4321);

	for (StripClass & strip : sidebar.Tabs) {
		strip.CameoCount = 0;
		strip.NeedsRedraw = false;
		strip.unknown_3D = 0;
	}
	// Tab 3 (vehicles and aircraft): two cameos.
	sidebar.Tabs[3].CameoCount = 2;
	sidebar.Tabs[3].Cameos[0].ItemType = AbstractType::UnitType;
	sidebar.Tabs[3].Cameos[0].ItemIndex = 7;
	sidebar.Tabs[3].Cameos[0].CurrentFactory = nullptr;
	sidebar.Tabs[3].Cameos[1].ItemType = AbstractType::AircraftType;
	sidebar.Tabs[3].Cameos[1].ItemIndex = 7;
	sidebar.Tabs[3].Cameos[1].CurrentFactory = nullptr;
	Check("cameo: the kind must match", !sidebar.SetCameoFactory(line, AbstractType::Unit, 7)
		&& sidebar.Tabs[3].Cameos[0].CurrentFactory == nullptr && !sidebar.Tabs[3].NeedsRedraw);
	Check("cameo: and the index", !sidebar.SetCameoFactory(line, AbstractType::UnitType, 6));
	Check("cameo: the aircraft cameo of tab 3", sidebar.SetCameoFactory(line, AbstractType::AircraftType, 7)
		&& sidebar.Tabs[3].Cameos[1].CurrentFactory == line && sidebar.Tabs[3].Cameos[0].CurrentFactory == nullptr
		&& sidebar.Tabs[3].NeedsRedraw && sidebar.Tabs[3].unknown_3D == 1);
	// A cameo past the count is not looked at.
	sidebar.Tabs[3].CameoCount = 1;
	sidebar.Tabs[3].Cameos[1].CurrentFactory = nullptr;
	Check("cameo: only the filled ones", !sidebar.SetCameoFactory(line, AbstractType::AircraftType, 7));
	// Infantry on tab 2, buildings on tab 0, defenses on tab 1.
	sidebar.Tabs[2].CameoCount = 1;
	sidebar.Tabs[2].Cameos[0].ItemType = AbstractType::InfantryType;
	sidebar.Tabs[2].Cameos[0].ItemIndex = 1;
	Check("cameo: infantry on tab 2", sidebar.SetCameoFactory(line, AbstractType::InfantryType, 1)
		&& sidebar.Tabs[2].Cameos[0].CurrentFactory == line && sidebar.Tabs[2].NeedsRedraw);
	for (int tab = 0; tab < 2; ++tab) {
		sidebar.Tabs[tab].CameoCount = 1;
		sidebar.Tabs[tab].Cameos[0].ItemType = AbstractType::BuildingType;
		sidebar.Tabs[tab].Cameos[0].ItemIndex = tab; // type 0 is plain, type 1 a defense
		sidebar.Tabs[tab].Cameos[0].CurrentFactory = nullptr;
	}
	Check("cameo: a building on tab 0", sidebar.SetCameoFactory(line, AbstractType::BuildingType, 0)
		&& sidebar.Tabs[0].Cameos[0].CurrentFactory == line && sidebar.Tabs[1].Cameos[0].CurrentFactory == nullptr);
	Check("cameo: a defense on tab 1", sidebar.SetCameoFactory(line, AbstractType::BuildingType, 1)
		&& sidebar.Tabs[1].Cameos[0].CurrentFactory == line);
	// A kind that belongs in no tab.
	Check("cameo: no tab for other kinds", !sidebar.SetCameoFactory(line, AbstractType::Anim, 0));
	for (StripClass & strip : sidebar.Tabs) {
		strip.CameoCount = 0;
		strip.NeedsRedraw = false;
		strip.unknown_3D = 0;
		strip.Cameos[0].CurrentFactory = nullptr;
		strip.Cameos[1].CurrentFactory = nullptr;
	}
}

void TestBeginProduction()
{
	static HouseTypeClass country;
	auto house = std::make_unique<HouseClass>();
	house->Type = &country;
	house->ArrayIndex = 1;
	static Makeable tank;
	static Makeable boat;
	tank.ArrayIndex = 0;
	boat.ArrayIndex = 1;
	boat.Naval = true;
	tank.BuildLimit = 100;
	boat.BuildLimit = 100;
	tank.Price = 300;
	boat.Price = 400;
	tank.Cost = 1000; // build speed 450 (see TestTimeToBuild)
	boat.Cost = 1000;
	tank.BuildTimeMultiplier = 1.0f;
	boat.BuildTimeMultiplier = 1.0f;
	UnitTypeClass * unitTypes[2] = {&tank, &boat};
	LentArray<UnitTypeClass *> lent(UnitTypeClass::Array, unitTypes, 2);
	BuildingClass * const someFactory = reinterpret_cast<BuildingClass *>(0x1000);
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = nullptr;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;
	rules.MaximumQueuedObjects = 5;
	TabClass & sidebar = TabClass::Instance;
	sidebar.ActiveTabIndex = 3;
	sidebar.SidebarNeedsRedraw = false;
	Unsorted::CurrentFrame = 400;
	house->Balance = 10000;

	// Nothing can build it: refused; the factory flag is cleared all the
	// same.
	house->VehicleType_53D2 = 1;
	tank.Any = nullptr;
	tank.Powered = nullptr;
	CheckIs("begin: no-one can build", house->Begin_Production(AbstractType::UnitType, 0, false, false), 3);
	Check("begin: the flag is cleared first, no line is made", house->VehicleType_53D2 == 0
		&& house->Primary_ForVehicles == nullptr && tank.LastFactoryHouse == house.get());
	// Only an occupied or unpowered factory: refused unless queued.
	tank.Any = someFactory;
	CheckIs("begin: only an unpowered factory, not queued", house->Begin_Production(AbstractType::UnitType, 0, false, false), 3);
	Check("begin: still no line", house->Primary_ForVehicles == nullptr);

	// A powered factory: a line is made, takes the order and runs.
	tank.Powered = someFactory;
	int const linesBefore = FactoryClass::Array.Count;
	CheckIs("begin: taken", house->Begin_Production(AbstractType::UnitType, 0, false, false), 0);
	FactoryClass * const line = house->Primary_ForVehicles;
	Check("begin: a new line for vehicles", line != nullptr && FactoryClass::Array.Count == linesBefore + 1
		&& house->Primary_ForShips == nullptr);
	if (line == nullptr) {
		return;
	}
	// TimeToBuild: 450 x 1 x 1 / 1 = 450; 450 / 54 = 8 frames a step.
	Check("begin: the object is in production and the line runs", line->Object == tank.Last && tank.Made == 1
		&& line->Owner == house.get() && line->Balance == 300 && !line->IsSuspended && line->Production.Rate == 8
		&& line->IsManual);
	Check("begin: another house's sidebar is left alone", !sidebar.SidebarNeedsRedraw);

	// A second order queues behind it and only repaints the tab.
	sidebar.Tabs[3].NeedsRedraw = false;
	CheckIs("begin: a second order", house->Begin_Production(AbstractType::Unit, 0, false, false), 0);
	Check("begin: it queues, the line is not touched", line->QueuedObjects.Count == 1 && tank.Made == 1
		&& line->Production.Rate == 8 && sidebar.SidebarNeedsRedraw && sidebar.Tabs[3].NeedsRedraw);
	sidebar.SidebarNeedsRedraw = false;
	sidebar.Tabs[3].NeedsRedraw = false;

	// The same type on hold: resumed, nothing made, nothing queued.
	line->Suspend(true);
	CheckIs("begin: the type on hold", house->Begin_Production(AbstractType::UnitType, 0, false, false), 0);
	Check("begin: it resumes", !line->IsSuspended && tank.Made == 1 && line->QueuedObjects.Count == 1
		&& line->Production.Rate == 8);

	// Queued (an order from the queue) with only an unpowered factory:
	// the line takes it at once and is put on hold.
	line->QueuedObjects.Count = 0;
	delete line->Object;
	line->Object = nullptr;
	line->IsSuspended = false;
	line->Production.Rate = 0;
	tank.Powered = nullptr;
	CheckIs("begin: queued, unpowered", house->Begin_Production(AbstractType::UnitType, 0, false, true), 0);
	Check("begin: made, then put on hold", tank.Made == 2 && line->Object == tank.Last && line->IsSuspended
		&& line->IsManual && line->Production.Rate == 0);
	tank.Powered = someFactory;

	// A refusal by the line (the type makes nothing) deletes an empty line
	// and clears the house's pointer.
	delete line->Object;
	line->Object = nullptr;
	line->IsSuspended = false;
	tank.Refuse = true;
	int const linesNow = FactoryClass::Array.Count;
	CheckIs("begin: the line refuses", house->Begin_Production(AbstractType::UnitType, 0, false, false), 3);
	Check("begin: the empty line is deleted", house->Primary_ForVehicles == nullptr && FactoryClass::Array.Count == linesNow - 1);
	tank.Refuse = false;

	// Naval: the ships' line and the ships' flag.
	boat.Any = someFactory;
	boat.Powered = someFactory;
	house->ShipType_53D3 = 1;
	house->VehicleType_53D2 = 1;
	CheckIs("begin: a ship", house->Begin_Production(AbstractType::UnitType, 1, true, false), 0);
	FactoryClass * const ships = house->Primary_ForShips;
	Check("begin: the ships' line and flag", ships != nullptr && house->Primary_ForVehicles == nullptr
		&& house->ShipType_53D3 == 0 && house->VehicleType_53D2 == 1 && ships->Object == boat.Last);
	house->VehicleType_53D2 = 0;

	// The player's cameo gets the line.
	HouseClass::CurrentPlayer = house.get();
	sidebar.Tabs[3].CameoCount = 1;
	sidebar.Tabs[3].Cameos[0].ItemType = AbstractType::UnitType;
	sidebar.Tabs[3].Cameos[0].ItemIndex = 1;
	sidebar.Tabs[3].Cameos[0].CurrentFactory = nullptr;
	if (ships != nullptr) {
		ships->Suspend(true);
		CheckIs("begin: the player's ship on hold", house->Begin_Production(AbstractType::UnitType, 1, true, false), 0);
		Check("begin: the player's cameo gets the line", sidebar.Tabs[3].Cameos[0].CurrentFactory == ships);
	}
	sidebar.Tabs[3].CameoCount = 0;
	sidebar.Tabs[3].Cameos[0].CurrentFactory = nullptr;
	HouseClass::CurrentPlayer = nullptr;

	// The head start of a multiplayer order. It is only taken by a line
	// that was not suspended when it resumed, which the line's own steps
	// rule out unless the queue could not take the order: a running line
	// whose queue cannot grow. For a human house in a multiplayer game
	// whose factory flag was set the stage then starts MaxAhead x
	// RequestedFPS / 60 x 54 / build speed along: 12 x 60 / 60 = 12;
	// 12 x 54 / 450 = 1.
	if (ships != nullptr) {
		ships->IsSuspended = false;
		ships->Production.Rate = 3;
		ships->Production.Value = 0;
		ships->QueuedObjects.CapacityIncrement = 0;
		SessionClass::Instance.GameMode = 3;
		house->IsHumanPlayer = true;
		Game::Network::MaxAhead = 12;
		Game::Network::RequestedFPS = 60;
		house->ShipType_53D3 = 1;
		int const madeSoFar = boat.Made;
		CheckIs("begin: multiplayer, the queue cannot grow", house->Begin_Production(AbstractType::UnitType, 1, true, false), 0);
		Check("begin: nothing made, nothing queued, the line left running", boat.Made == madeSoFar
			&& ships->QueuedObjects.Count == 0 && ships->Production.Rate == 3 && !ships->IsSuspended);
		CheckIs("begin: the stage starts one step along", ships->Production.Value, 1);
		// Not without the flag (the call above cleared it).
		ships->Production.Value = 0;
		house->Begin_Production(AbstractType::UnitType, 1, true, false);
		CheckIs("begin: not when the factory flag was clear", ships->Production.Value, 0);
		// At most 53 steps: 10000 x 54 / 450 = 1200.
		Game::Network::MaxAhead = 10000;
		house->ShipType_53D3 = 1;
		house->Begin_Production(AbstractType::UnitType, 1, true, false);
		CheckIs("begin: at most 53 steps", ships->Production.Value, 53);
		// Not for a computer house, nor in the campaign.
		ships->Production.Value = 0;
		house->IsHumanPlayer = false;
		house->ShipType_53D3 = 1;
		house->Begin_Production(AbstractType::UnitType, 1, true, false);
		CheckIs("begin: not for a computer house", ships->Production.Value, 0);
		house->IsHumanPlayer = true;
		SessionClass::Instance.GameMode = 0;
		house->ShipType_53D3 = 1;
		house->Begin_Production(AbstractType::UnitType, 1, true, false);
		CheckIs("begin: not in the campaign", ships->Production.Value, 0);
		Game::Network::MaxAhead = 0;
		Game::Network::RequestedFPS = 0;
		house->IsHumanPlayer = false;
		ships->QueuedObjects.CapacityIncrement = 10;

		// StartProduction: the first order leaves the queue and is begun
		// as a queued order.
		delete ships->Object;
		ships->Object = nullptr;
		ships->IsSuspended = true;
		ships->Production.Value = 0;
		TechnoTypeClass * queue[3] = {&boat, &boat, nullptr};
		ships->QueuedObjects.Items = queue;
		ships->QueuedObjects.Capacity = 3;
		ships->QueuedObjects.Count = 2;
		int const madeBefore = boat.Made;
		ships->StartProduction();
		Check("start: the first order is begun", boat.Made == madeBefore + 1 && ships->Object == boat.Last
			&& ships->QueuedObjects.Count == 1 && !ships->IsSuspended);
		// Not while an object is in production.
		ships->StartProduction();
		Check("start: not with an object in production", boat.Made == madeBefore + 1 && ships->QueuedObjects.Count == 1);
		// Not while the stage runs.
		delete ships->Object;
		ships->Object = nullptr;
		ships->Production.Rate = 3;
		ships->IsSuspended = false;
		ships->StartProduction();
		Check("start: not while the stage runs", boat.Made == madeBefore + 1 && ships->QueuedObjects.Count == 1);
		// A type without an array index only leaves the queue.
		static Makeable odd;
		odd.ArrayIndex = -1;
		queue[0] = &odd;
		ships->Production.Rate = 0;
		ships->StartProduction();
		Check("start: a type without an index only leaves the queue", odd.Made == 0 && ships->QueuedObjects.Count == 0
			&& ships->Object == nullptr);
		// Nothing queued.
		ships->StartProduction();
		Check("start: nothing queued", ships->Object == nullptr);
		ships->QueuedObjects.Items = nullptr;
		ships->QueuedObjects.Capacity = 0;
		ships->QueuedObjects.Count = 0;
		house->Primary_ForShips = nullptr;
		delete ships;
	}

	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static RulesClass theRules;
	rulesPointer = &theRules;
	RulesClass::Instance = &theRules;
	static ScenarioClass scenario;
	ScenarioClass::Instance = &scenario;

	TestConstructorDestructor();
	TestTimeToBuild();
	TestUnsuspend();
	TestDemandProduction();
	TestSetCameoFactory();
	TestBeginProduction();

	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
