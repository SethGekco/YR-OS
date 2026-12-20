// VERIFIES 0x4DFF40 (FootClass::EnterTankBunker, slot 209)
// VERIFIES 0x4DFCB0 (FootClass::EnterBattleBunker, slot 210)
// VERIFIES 0x4DFE00 (FootClass::GarrisonStructure, slot 211)
// VERIFIES 0x4DEBB0 (FootClass::Crash, slot 247)
// VERIFIES 0x4DEE80 (FootClass::FindCloserDockBuilding, slot 331)
//
// Wave 13a, foundation: the FootClass bodies of five TechnoClass slots that
// every foot class's vtable shares. The fakes answer these slots with
// recorders, so the bodies are called by their qualified names.
// Expected values by hand: the distances are whole (3-4-5 and straight
// lines), the zones are the wave 10a world's with a wall of rim cells
// across row 7 (as w12n_state_test builds it). The crash tumble is checked
// against a model: a copy of the scenario's randomizer drawn the same three
// times and the fractions worked out in plain doubles (to a millionth).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/library.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "object/pointerexpirednotification.h"
#include "runtime/randomizer.h"
#include "types/weapontypeclass.h"
#include "unittype/unittypeclass.h"

#include <cmath>
#include <cstdio>

namespace {

using namespace W10a;

World * world = nullptr;

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

// A building that stands at its Location (no foundation) and answers the
// radio as told, counting the questions.
class Plant : public FakeBuilding
{
public:
	Plant() { InLimbo = false; }
	// Back in limbo before BuildingClass's destructor, which would take a
	// placed building off the map.
	~Plant() override { InLimbo = true; }
	CoordStruct * GetCoords(CoordStruct * result) const override
	{
		*result = Location;
		return result;
	}
	RadioCommand ReceiveCommand(TechnoClass * from, RadioCommand command, AbstractClass *& data) override
	{
		(void)from;
		(void)data;
		++Asked;
		LastCommand = command;
		return Answer;
	}
	RadioCommand Answer = RadioCommand::AnswerPositive;
	RadioCommand LastCommand = RadioCommand::AnswerInvalid;
	int Asked = 0;
};

// A foot object whose destination (slot 19) and bridge state (slot 47)
// are scripted and counted, and whose slot 56 records the destroyer (and
// can kill it there).
class Probe : public FakeFoot
{
public:
	explicit Probe(AbstractType kind) : FakeFoot(kind) {}
	CoordStruct * GetDestination(CoordStruct * result, TechnoClass * docker) const override
	{
		++DestinationsAsked;
		LastDocker = docker;
		*result = Heading;
		return result;
	}
	bool IsOnBridge(TechnoClass * docker) const override
	{
		++BridgeAsked;
		LastDocker = docker;
		return false;
	}
	void RegisterDestruction(TechnoClass * destroyer) override
	{
		++Registered;
		LastDestroyer = destroyer;
		if (DieOnRegister) {
			IsAlive = false;
		}
	}
	CoordStruct Heading{};
	mutable int DestinationsAsked = 0;
	mutable int BridgeAsked = 0;
	mutable TechnoClass * LastDocker = reinterpret_cast<TechnoClass *>(1);
	int Registered = 0;
	TechnoClass * LastDestroyer = nullptr;
	bool DieOnRegister = false;
};

// Hears of every object that goes.
class Listener : public AbstractClass
{
public:
	Listener() { PointerExpiredNotification::NotifyInvalidObject.Array.AddItem(this); }
	~Listener() override
	{
		DynamicVectorClass<AbstractClass *> & list = PointerExpiredNotification::NotifyInvalidObject.Array;
		int const index = list.FindItemIndex(this);
		if (index != -1) {
			list.RemoveItem(index);
		}
	}
	AbstractType WhatAmI() const override { return AbstractType::Abstract; }
	void PointerExpired(AbstractClass * object, bool removed) override
	{
		++Heard;
		Last = object;
		LastRemoved = removed;
	}
	int Heard = 0;
	AbstractClass * Last = nullptr;
	bool LastRemoved = true;
};

void TestTankBunker()
{
	// Leaked: a type's destructor wants the rules.
	UnitTypeClass * const type = new UnitTypeClass;
	WeaponTypeClass * const weapon = new WeaponTypeClass;
	HouseClass * const house = new HouseClass;
	type->Turret = true;
	type->Weapon[0].WeaponType = weapon;
	FakeFoot unit(AbstractType::Unit);
	unit.TypePtr = type;
	unit.Owner = house;
	unit.Location = CoordStruct{1000, 1000, 0};

	Plant far;
	Plant linked;
	Plant occupied;
	Plant near;
	FakeTechno someone(AbstractType::Unit);
	far.Location = CoordStruct{1300, 1400, 0};      // 500
	linked.Location = CoordStruct{1100, 1000, 0};   // 100, has radio contact
	occupied.Location = CoordStruct{1000, 1150, 0}; // 150, somebody inside
	near.Location = CoordStruct{1000, 700, 0};      // 300
	linked.RadioLinks.Items[0] = &someone;
	occupied.BunkerLinkedItem = &someone;
	house->Bunkers.AddItem(&far);
	house->Bunkers.AddItem(&linked);
	house->Bunkers.AddItem(&occupied);
	house->Bunkers.AddItem(&near);

	// Not Bunkerable: no bunker is looked at.
	Check("tank bunker: not bunkerable, false", !unit.FootClass::EnterTankBunker() && unit.DestinationsSet == 0
		&& near.Asked == 0);

	type->Bunkerable = true;
	Check("tank bunker: true", unit.FootClass::EnterTankBunker());
	Check("tank bunker: the nearest free one is the destination", unit.DestinationsSet == 1
		&& unit.LastDestinationSet == &near);
	Check("tank bunker: a link asked of it, and made", near.Asked == 1 && near.LastCommand == RadioCommand::RequestLink
		&& unit.RadioLinks.Items[0] == &near);
	Check("tank bunker: the others not asked", far.Asked == 0 && linked.Asked == 0 && occupied.Asked == 0);
	// Queued to start at once: ready, the fake starts it.
	Check("tank bunker: Enter started", unit.CurrentMission == Mission::Enter && unit.QueuedMission == Mission::None);

	// A refused link changes nothing: the destination and mission stand.
	unit.RadioLinks.Items[0] = nullptr;
	unit.CurrentMission = Mission::None;
	near.Answer = RadioCommand::AnswerNegative;
	Check("tank bunker: refused, still true", unit.FootClass::EnterTankBunker() && unit.DestinationsSet == 2
		&& unit.LastDestinationSet == &near && unit.RadioLinks.Items[0] == nullptr && unit.CurrentMission == Mission::Enter);

	// Every bunker in use: false.
	near.BunkerLinkedItem = &someone;
	far.RadioLinks.Items[0] = &someone;
	Check("tank bunker: none free, false", !unit.FootClass::EnterTankBunker() && unit.DestinationsSet == 2);
	near.BunkerLinkedItem = nullptr;
	far.RadioLinks.Items[0] = nullptr;
	linked.RadioLinks.Items[0] = nullptr;
	house->Bunkers.Clear();
}

struct Garrison
{
	Garrison()
	{
		type = new BuildingTypeClass;
		type->CanBeOccupied = true;
		type->MaxNumberOccupants = 2;
		type->Strength = 100;
		closed = new BuildingTypeClass;
		closed->CanBeOccupied = false;
		soldierType = new InfantryTypeClass;
		soldierType->Occupier = true;
		house = new HouseClass;
	}
	void Ready(Plant & plant, BuildingTypeClass * kind, CoordStruct const & where)
	{
		plant.Type = kind;
		plant.Owner = house;
		plant.Health = 100;
		plant.Location = where;
	}
	BuildingTypeClass * type;
	BuildingTypeClass * closed;
	InfantryTypeClass * soldierType;
	HouseClass * house;
};

void TestBattleBunker()
{
	Garrison g;
	CoordStruct const here = Centre(6, 6);
	Plant far;
	Plant shut;
	Plant near;
	Plant tie;
	g.Ready(far, g.type, CoordStruct{here.X + 600, here.Y, 0});      // 600
	g.Ready(shut, g.closed, CoordStruct{here.X + 100, here.Y, 0});   // 100, cannot be occupied
	g.Ready(near, g.type, CoordStruct{here.X + 240, here.Y + 320, 0}); // 400
	g.Ready(tie, g.type, CoordStruct{here.X, here.Y + 400, 0});       // 400
	CoordStruct centre;
	Check("precondition: the buildings stand in the usable area",
		MapClass::Instance.IsWithinUsableArea(*far.GetCoords(&centre)) && MapClass::Instance.IsWithinUsableArea(*near.GetCoords(&centre))
		&& MapClass::Instance.IsWithinUsableArea(*tie.GetCoords(&centre)));

	FakeInfantry soldier;
	soldier.Type = g.soldierType;
	soldier.Owner = g.house;
	soldier.Location = here;
	Check("precondition: the near one takes the soldier", near.CanBeOccupiedBy(&soldier) && !shut.CanBeOccupiedBy(&soldier));
	// Library Delta 4 (Phobos 0.4): not once taken off the map.
	near.InLimbo = true;
	Check("taken off the map: no library, still takes it", near.CanBeOccupiedBy(&soldier));
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	Check("delta4 taken off the map: refuses it", !near.CanBeOccupiedBy(&soldier));
	near.InLimbo = false;
	Check("delta4 on the map: takes it", near.CanBeOccupiedBy(&soldier));
	Library::Clear();

	soldier.ShouldEnterOccupiable = true;
	Check("battle bunker: none, false, the flag cleared", !soldier.FootClass::EnterBattleBunker()
		&& !soldier.ShouldEnterOccupiable && soldier.DestinationsSet == 0);

	g.house->Occupiables.AddItem(&far);
	g.house->Occupiables.AddItem(&near);
	g.house->Occupiables.AddItem(&shut);
	Check("battle bunker: true, the flag raised", soldier.FootClass::EnterBattleBunker() && soldier.ShouldEnterOccupiable);
	Check("battle bunker: the nearest that takes it is the destination", soldier.DestinationsSet == 1
		&& soldier.LastDestinationSet == &near);
	Check("battle bunker: Capture started", soldier.CurrentMission == Mission::Capture);

	// On its way there with Capture: nothing new.
	soldier.Destination = &near;
	Check("battle bunker: on its way, true", soldier.FootClass::EnterBattleBunker() && soldier.DestinationsSet == 1);
	// The destination without Capture: sent again.
	soldier.CurrentMission = Mission::Guard;
	Check("battle bunker: another mission, sent again", soldier.FootClass::EnterBattleBunker() && soldier.DestinationsSet == 2
		&& soldier.LastDestinationSet == &near && soldier.CurrentMission == Mission::Capture);

	// Walked from the last, a tie keeps the one met first: the later one.
	g.house->Occupiables.AddItem(&tie);
	soldier.FootClass::EnterBattleBunker();
	Check("battle bunker: of a tie, the later in the list", soldier.LastDestinationSet == &tie);

	// A vehicle is asked about as nobody: no building takes it.
	FakeFoot unit(AbstractType::Unit);
	unit.Owner = g.house;
	unit.Location = here;
	unit.ShouldEnterOccupiable = true;
	Check("battle bunker: a vehicle, false", !unit.FootClass::EnterBattleBunker() && !unit.ShouldEnterOccupiable
		&& unit.DestinationsSet == 0);
	g.house->Occupiables.Clear();
}

void TestGarrison()
{
	Garrison g;
	CoordStruct const here = Centre(6, 6);
	Plant far;
	Plant shut;
	Plant near;
	Plant tie;
	g.Ready(far, g.type, CoordStruct{here.X, here.Y - 500, 0});       // 500
	g.Ready(shut, g.closed, CoordStruct{here.X + 100, here.Y, 0});   // 100, cannot be occupied
	g.Ready(near, g.type, CoordStruct{here.X + 180, here.Y + 240, 0}); // 300
	g.Ready(tie, g.type, CoordStruct{here.X - 300, here.Y, 0});       // 300

	FakeInfantry soldier;
	soldier.Type = g.soldierType;
	soldier.Owner = g.house;
	soldier.Location = here;

	BuildingClass * none[1] = {nullptr};
	{
		LentArray<BuildingClass *> lent(BuildingClass::Array, none, 0);
		soldier.ShouldGarrisonStructure = true;
		Check("garrison: no building, false, the flag cleared", !soldier.FootClass::GarrisonStructure()
			&& !soldier.ShouldGarrisonStructure && soldier.DestinationsSet == 0);
	}

	BuildingClass * three[3] = {&far, &near, &shut};
	{
		LentArray<BuildingClass *> lent(BuildingClass::Array, three, 3);
		Check("garrison: true, the flag raised", soldier.FootClass::GarrisonStructure() && soldier.ShouldGarrisonStructure);
		Check("garrison: the nearest that takes it is the destination", soldier.DestinationsSet == 1
			&& soldier.LastDestinationSet == &near && soldier.CurrentMission == Mission::Capture);

		soldier.Destination = &near;
		Check("garrison: on its way, true, nothing new", soldier.FootClass::GarrisonStructure() && soldier.DestinationsSet == 1);
		soldier.Destination = &far;
		Check("garrison: another destination, sent again", soldier.FootClass::GarrisonStructure() && soldier.DestinationsSet == 2
			&& soldier.LastDestinationSet == &near);

		FakeFoot unit(AbstractType::Unit);
		unit.Owner = g.house;
		unit.Location = here;
		Check("garrison: a vehicle, false", !unit.FootClass::GarrisonStructure() && unit.DestinationsSet == 0);
	}

	BuildingClass * four[4] = {&near, &far, &tie, &shut};
	{
		LentArray<BuildingClass *> lent(BuildingClass::Array, four, 4);
		soldier.FootClass::GarrisonStructure();
		Check("garrison: of a tie, the later in the list", soldier.LastDestinationSet == &tie);
	}
}

void TestDock()
{
	BuildingTypeClass * const type = new BuildingTypeClass;
	BuildingTypeClass * const other = new BuildingTypeClass;
	UnitTypeClass * const unitType = new UnitTypeClass;
	HouseClass * const house = new HouseClass;
	type->ArrayIndex = 3;
	other->ArrayIndex = 4;
	unitType->MovementZone = 0;

	CoordStruct const here = Centre(5, 5);
	Probe plane(AbstractType::Aircraft);
	plane.Owner = house;
	plane.Location = here;
	FakeTechno someone(AbstractType::Unit);

	Plant limbo;
	Plant wrong;
	Plant full;
	Plant refusing;
	Plant far;
	Plant near;
	Plant primary;
	Plant * const all[] = {&limbo, &wrong, &full, &refusing, &far, &near, &primary};
	for (Plant * plant : all) {
		plant->Type = type;
		plant->Owner = house;
	}
	limbo.Location = CoordStruct{here.X + 50, here.Y, 0};
	limbo.InLimbo = true;
	wrong.Location = CoordStruct{here.X + 60, here.Y, 0};
	wrong.Type = other;
	full.Location = CoordStruct{here.X + 100, here.Y, 0};      // 10,000; no free link
	full.RadioLinks.Items[0] = &someone;
	refusing.Location = CoordStruct{here.X, here.Y + 70, 0};   // refuses
	refusing.Answer = RadioCommand::AnswerNegative;
	far.Location = CoordStruct{here.X, here.Y + 1000, 0};      // 1,000,000
	near.Location = CoordStruct{here.X + 300, here.Y, 0};      // 90,000
	primary.Location = CoordStruct{here.X + 2000, here.Y, 0};  // 4,000,000
	primary.IsPrimaryFactory = true;
	house->Buildings.AddItem(nullptr);
	house->Buildings.AddItem(&limbo);
	house->Buildings.AddItem(&wrong);
	house->Buildings.AddItem(&full);
	house->Buildings.AddItem(&refusing);
	house->Buildings.AddItem(&far);
	house->Buildings.AddItem(&near);
	house->Buildings.AddItem(&primary);

	int distance = -1;
	Check("dock: the house owns none of the type, null", plane.FootClass::FindCloserDockBuilding(type, 0, 0, &distance) == nullptr
		&& distance == -1 && near.Asked == 0);

	house->OwnedBuildingTypes.Increment(type->ArrayIndex);
	BuildingClass * found = plane.FootClass::FindCloserDockBuilding(type, 0, 0, &distance);
	Check("dock: a primary factory wins, however far", found == &primary && distance == 4000000);
	Check("dock: limbo, other type and full ones not asked", limbo.Asked == 0 && wrong.Asked == 0 && full.Asked == 0);
	Check("dock: the rest asked QueryCanEnter once", refusing.Asked == 1 && far.Asked == 1 && near.Asked == 1
		&& primary.Asked == 1 && near.LastCommand == RadioCommand::QueryCanEnter);
	Check("dock: an aircraft asks no zone", plane.DestinationsAsked == 0 && plane.BridgeAsked == 0);

	primary.IsPrimaryFactory = false;
	distance = -1;
	found = plane.FootClass::FindCloserDockBuilding(type, 0, 0, &distance);
	Check("dock: the nearest that takes it", found == &near && distance == 90000);

	// Only nearer than the distance given counts.
	distance = 50000;
	Check("dock: none nearer than given, null", plane.FootClass::FindCloserDockBuilding(type, 0, 0, &distance) == nullptr
		&& distance == 50000);
	distance = 90001;
	Check("dock: one nearer than given", plane.FootClass::FindCloserDockBuilding(type, 0, 0, &distance) == &near
		&& distance == 90000);

	// The third argument 1: a dock without a free link is asked as well.
	distance = -1;
	found = plane.FootClass::FindCloserDockBuilding(type, 0, 1, &distance);
	Check("dock: with 1, a full dock counts", found == &full && distance == 10000 && full.Asked == 1);
	house->Buildings.Clear();

	// A vehicle: the dock's cell must share the zone of the cell it is
	// heading for (slot 19), not the one it stands on.
	for (int x = 0; x < World::Side; ++x) {
		world->Entry(x, 7).CellPassability = 7;
	}
	MapClass & map = MapClass::Instance;
	map.Update_Pathfinding_1();
	for (int level = 0; level < 3; ++level) {
		map.RebuildSubzones(level);
	}
	CellStruct const a{5, 5};
	CellStruct const b{5, 4};
	CellStruct const c{5, 9};
	Check("precondition: the wall parts the zones", map.AreCellsInSameZone(&a, &b, 0, false, false, false)
		&& !map.AreCellsInSameZone(&a, &c, 0, false, false, false));

	Probe tank(AbstractType::Unit);
	tank.TypePtr = unitType;
	tank.Owner = house;
	tank.Location = Centre(5, 10);
	tank.Heading = Centre(5, 5);
	Plant beyond;
	Plant across;
	beyond.Type = type;
	across.Type = type;
	beyond.Location = Centre(5, 9);  // 65,536 from where it stands, the other zone from where it goes
	across.Location = Centre(5, 4);  // 2,359,296, the zone it goes to
	house->Buildings.AddItem(&beyond);
	house->Buildings.AddItem(&across);
	distance = -1;
	found = tank.FootClass::FindCloserDockBuilding(type, 0, 0, &distance);
	Check("dock: a vehicle takes the one in the zone it is heading for", found == &across && distance == 2359296);
	Check("dock: the one in the other zone not asked", beyond.Asked == 0 && across.Asked == 1);
	Check("dock: the destination and bridge asked with no docker", tank.DestinationsAsked == 2 && tank.BridgeAsked == 2
		&& tank.LastDocker == nullptr);
	{
		// A Subterannean mover with only the dock past the wall: gamemd
		// finds none (its zones are parted too); LIBRARY Delta6 (Phobos
		// 0.5's fix) tunnels to it.
		unitType->MovementZone = static_cast<int>(MovementZone::Subterrannean);
		Check("precondition: the wall parts the subterranean zones",
			!map.AreCellsInSameZone(&a, &c, unitType->MovementZone, false, false, false));
		house->Buildings.Clear();
		house->Buildings.AddItem(&beyond);
		distance = -1;
		Check("dock: subterranean, past the wall: none", tank.FootClass::FindCloserDockBuilding(type, 0, 0, &distance) == nullptr);
		Library::Select(Library::Id::Delta6);
		distance = -1;
		found = tank.FootClass::FindCloserDockBuilding(type, 0, 0, &distance);
		Check("dock: subterranean, past the wall, delta6: tunnels to it", found == &beyond && distance == 65536);
		unitType->MovementZone = 0;
		distance = -1;
		Check("dock: past the wall, delta6, not subterranean: none",
			tank.FootClass::FindCloserDockBuilding(type, 0, 0, &distance) == nullptr);
		Library::Clear();
		house->Buildings.Clear();
		house->Buildings.AddItem(&beyond);
		house->Buildings.AddItem(&across);
	}

	// The bio reactors it looks for on its own: gamemd takes the nearest
	// wherever it is; Library Delta 4 (Phobos 0.4) only one in the zone it
	// is heading for (the fake records the destination it is given).
	house->Absorbers.AddItem(&beyond);
	house->Absorbers.AddItem(&across);
	tank.FootClass::EnterBioReactor();
	Check("bio reactor: gamemd takes the nearest, out of reach", tank.LastDestinationSet == &beyond);
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	tank.FootClass::EnterBioReactor();
	Check("delta4 bio reactor: the one it can reach", tank.LastDestinationSet == &across);
	house->Absorbers.Clear();
	house->Grinders.AddItem(&beyond);
	house->Grinders.AddItem(&across);
	tank.FootClass::EnterGrinder();
	Check("delta4 grinder: the one it can reach", tank.LastDestinationSet == &across);
	house->Grinders.Clear();
	Library::Clear();
	house->Buildings.Clear();
	world->Reset();
}

void TestCrash()
{
	UnitTypeClass * const type = new UnitTypeClass;
	// A crash in the air announces the unit, and every techno told reads
	// its own owner's index unchecked (see FIX ExpiredNoOwner), so all of
	// them have a house.
	HouseClass * const owner = new HouseClass;
	owner->ArrayIndex = 0;
	FakeTechno killer(AbstractType::Unit);
	killer.Owner = owner;
	Plant link;
	link.Owner = owner;
	Listener listener;
	double const perUnit = 1.0 / 2147483646.0;

	// On the ground: nothing.
	{
		Probe unit(AbstractType::Unit);
		unit.Owner = owner;
		unit.TypePtr = type;
		unit.Health = 50;
		unit.Height = 0;
		Check("crash: on the ground, false", !unit.FootClass::Crash(&killer) && !unit.IsCrashing && unit.Stuns == 0
			&& unit.Health == 50 && listener.Heard == 0);
	}

	// In the air and alive: destroyed, crashing, tumbling.
	{
		Probe unit(AbstractType::Unit);
		unit.Owner = owner;
		unit.TypePtr = type;
		unit.Health = 50;
		unit.Height = 100;
		unit.IsAlive = true;
		unit.RadioLinks.Items[0] = &link;
		Randomizer model = world->Scenario.Random;
		int const sideways = model.RandomRanged(0, 0x7FFFFFFE);
		bool const flip = model.RandomRanged(0, 1) == 0;
		int const forwards = model.RandomRanged(0, 0x7FFFFFFE);
		double side = sideways * perUnit * 0.15 + 0.1;
		if (flip) {
			side = -side;
		}
		double const ahead = forwards * perUnit * 0.1;
		int const heard = listener.Heard;

		Check("crash: true", unit.FootClass::Crash(&killer));
		Check("crash: the destroyer registered", unit.Registered == 1 && unit.LastDestroyer == &killer);
		Check("crash: no health left, crashing", unit.Health == 0 && unit.IsCrashing);
		Check("crash: the first link told to unlink, and dropped", link.Asked == 1
			&& link.LastCommand == RadioCommand::NotifyUnlink && unit.RadioLinks.Items[0] == nullptr);
		Check("crash: stunned", unit.Stuns == 1);
		Check("crash: the tumble from three draws", std::fabs(unit.RockingSidewaysPerFrame - side) < 1e-6
			&& std::fabs(unit.RockingForwardsPerFrame - ahead) < 1e-6);
		Check("crash: the tumble's size", std::fabs(unit.RockingSidewaysPerFrame) >= 0.1f
			&& std::fabs(unit.RockingSidewaysPerFrame) <= 0.25f && unit.RockingForwardsPerFrame >= 0.0f
			&& unit.RockingForwardsPerFrame <= 0.1f);
		Check("crash: the randomizer moved on by three", world->Scenario.Random.RandomRanged(0, 1000) == model.RandomRanged(0, 1000));
		Check("crash: announced as not removed", listener.Heard == heard + 1 && listener.Last == &unit && !listener.LastRemoved);
	}

	// Held by a magnetron: the health stays.
	{
		Probe unit(AbstractType::Unit);
		unit.Owner = owner;
		unit.TypePtr = type;
		unit.Health = 50;
		unit.Height = 100;
		unit.IsAlive = true;
		unit.IsAttackedByLocomotor = true;
		Check("crash: magnetron, true", unit.FootClass::Crash(nullptr));
		Check("crash: magnetron, health kept, crashing", unit.Health == 50 && unit.IsCrashing && unit.Registered == 1
			&& unit.LastDestroyer == nullptr);
	}

	// Dead already: nothing registered, still crashing.
	{
		Probe unit(AbstractType::Unit);
		unit.Owner = owner;
		unit.TypePtr = type;
		unit.Health = 0;
		unit.Height = 100;
		Check("crash: no health, true", unit.FootClass::Crash(&killer) && unit.Registered == 0 && unit.IsCrashing
			&& unit.Stuns == 1);
	}

	// Killed by the registration: true, and nothing more.
	{
		Probe unit(AbstractType::Unit);
		unit.Owner = owner;
		unit.TypePtr = type;
		unit.Health = 50;
		unit.Height = 100;
		unit.IsAlive = true;
		unit.DieOnRegister = true;
		int const heard = listener.Heard;
		Check("crash: killed on registering, true", unit.FootClass::Crash(&killer) && unit.Registered == 1);
		Check("crash: killed on registering, nothing more", !unit.IsCrashing && unit.Stuns == 0 && unit.Health == 50
			&& listener.Heard == heard);
	}

	// No tumble for infantry, or while the scenario starts.
	{
		Probe soldier(AbstractType::Infantry);
		soldier.Owner = owner;
		soldier.Health = 0;
		soldier.Height = 100;
		Randomizer model = world->Scenario.Random;
		Check("crash: infantry, true", soldier.FootClass::Crash(nullptr) && soldier.IsCrashing);
		Check("crash: infantry, no tumble, nothing drawn", soldier.RockingSidewaysPerFrame == 0.0f
			&& soldier.RockingForwardsPerFrame == 0.0f
			&& world->Scenario.Random.RandomRanged(0, 1000) == model.RandomRanged(0, 1000));

		Probe unit(AbstractType::Unit);
		unit.Owner = owner;
		unit.TypePtr = type;
		unit.Health = 0;
		unit.Height = 100;
		Unsorted::ScenarioInit = 1;
		model = world->Scenario.Random;
		Check("crash: scenario starting, true", unit.FootClass::Crash(nullptr) && unit.IsCrashing);
		Check("crash: scenario starting, no tumble", unit.RockingSidewaysPerFrame == 0.0f
			&& world->Scenario.Random.RandomRanged(0, 1000) == model.RandomRanged(0, 1000));
		Unsorted::ScenarioInit = 0;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	world = new World;
	TestTankBunker();
	TestBattleBunker();
	TestGarrison();
	TestDock();
	TestCrash();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
