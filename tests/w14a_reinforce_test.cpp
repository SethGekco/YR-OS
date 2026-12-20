// The reinforcements a trigger sends (wave 14a): Reinforcements::Send,
// CreateGroup, Place and ChronoIn, and the building test they use,
// BuildingClass::HasFreeOutsideCell, on the 16 x 16 world of wave 10a.
// VERIFIES 0x65D8E0
// VERIFIES 0x65DD30
// VERIFIES 0x65E010
// VERIFIES 0x65EC30
// VERIFIES 0x459CA0
//
// Expected values by hand from the disassembly. The objects made are the
// test's: vehicle, infantry and aircraft types whose CreateObject (slot 35)
// makes recorders (Concrete's Unlimbo, SetDestination and SetTarget note
// what they were told; Unlimbo can be made to fail; slot 107 answers what
// the test says and notes the cells asked). The missions, the team and its
// members, the passengers and the veterancy are the converted code's. The
// world's legal cells (CoordinatesLegal) are those with 4 < x + y <= 26
// and x and y less than 4 apart. Where a drop pod starts is
// MapClass::NearByLocation's answer (a converted callee, asked here with
// the same arguments), and so is the place ChronoIn puts an object
// (NearByLocation, and for infantry CellClass::FindInfantrySubposition).
// ChronoIn's teleport locomotor is the real class made through the class
// registry, with Move_To (ILocomotion slot 17) a recorder. Not pinned: the
// team's IsTransient cleared (a new team's is false already).
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "layer/logicclass.h"
#include "library/library.h"
#include "locomotion/teleportlocomotionclass.h"
#include "mission/missioncontrolclass.h"
#include "platform/com.h"
#include "radar/radareventclass.h"
#include "team/reinforcements.h"
#include "team/scripttypeclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"
#include "runtime/fixes.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <vector>

using namespace W10a;

namespace {

// The objects alive that the code under test made.
std::vector<ObjectClass *> alive;

void Forget(ObjectClass * object)
{
	alive.erase(std::remove(alive.begin(), alive.end(), object), alive.end());
}

bool Alive(ObjectClass const * object)
{
	return std::find(alive.begin(), alive.end(), object) != alive.end();
}

// A recorder made by a type below: Unlimbo fails `Fails` times first,
// slot 107 answers Occupied.
template<class Base>
class Arrival : public Base
{
public:
	Arrival() { alive.push_back(this); }
	~Arrival() override
	{
		Forget(this);
		// An infantry recorder lets go of its type first: InfantryClass's
		// destructor then skips the house's bookkeeping (CanBuild,
		// RemoveTracking) the bare test house cannot do.
		if constexpr (std::is_base_of_v<InfantryClass, Base>) {
			this->Type = nullptr;
		}
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		bool const result = Base::Unlimbo(coords, facing);
		Cells.push_back(CellStruct{static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256)});
		if (Fails > 0) {
			--Fails;
			return false;
		}
		return result;
	}
	int IsCellOccupied(CellClass * destination, FacingType facing, int, CellClass *, bool) const override
	{
		Asked.push_back(destination->MapCoords);
		AskedFacings.push_back(static_cast<int>(facing));
		return Occupied;
	}
	int Fails = 0;
	int Occupied = 0;
	std::vector<CellStruct> Cells;  // where Unlimbo was asked
	mutable std::vector<CellStruct> Asked;
	mutable std::vector<int> AskedFacings;
};

using Vehicle = Arrival<FakeUnit>;
using Soldier = Arrival<FakeInfantry>;
using Plane = Arrival<FakeAircraft>;

// Healthy, alive, of `owner`: a member the team takes.
template<class T>
void Ready(T * object, HouseClass * owner)
{
	object->Owner = owner;
	object->Health = 100;
	object->IsAlive = true;
}

class VehicleType : public UnitTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		if (Fail) {
			return nullptr;
		}
		Vehicle * const made = new Vehicle;
		made->Type = this;
		Ready(made, owner);
		if (StartAmmo != -2) {
			made->Ammo = StartAmmo;
		}
		made->QueuedMission = Queue;
		if (Driven) {
			FakeLocomotion * const own = new FakeLocomotion;
			own->RefCount = 1; // the vehicle's reference
			made->Locomotor = own;
		}
		Made.push_back(made);
		return made;
	}
	bool Fail = false;
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
	std::vector<Vehicle *> Made;
	int StartAmmo = -2;            // -2: as made
	Mission Queue = Mission::None; // queued on each made
	bool Driven = false;           // each made with a locomotor of its own
};

class SoldierType : public InfantryTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		Soldier * const made = new Soldier;
		made->Type = this;
		Ready(made, owner);
		if (StartAmmo != -2) {
			made->Ammo = StartAmmo;
		}
		Made.push_back(made);
		Drawn = ScenarioClass::Instance->Random;
		return made;
	}
	std::vector<Soldier *> Made;
	int StartAmmo = -2; // -2: as made
	Randomizer Drawn{0u}; // the scenario's random numbers once the last was made
};

class PlaneType : public AircraftTypeClass
{
public:
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		if (Fail) {
			return nullptr;
		}
		Plane * const made = new Plane;
		made->Type = this;
		Ready(made, owner);
		made->UnlimboResult = !FailUnlimbo;
		Made.push_back(made);
		return made;
	}
	bool FailUnlimbo = false;
	bool Fail = false;
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
	std::vector<Plane *> Made;
};

// A building whose KickOutUnit (slot 64) answers from Answers in turn and
// whose first-link command (slot 157) is noted.
class Shelter : public FakeBuilding
{
public:
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override
	{
		KickedOut.push_back(techno);
		KickCell = cell;
		int const answer = Answers.empty() ? 0 : Answers.front();
		if (!Answers.empty()) {
			Answers.erase(Answers.begin());
		}
		return answer;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent.push_back(static_cast<int>(command));
		return RadioCommand::AnswerInvalid;
	}
	std::vector<int> Answers;
	std::vector<TechnoClass *> KickedOut;
	CellStruct KickCell{-1, -1};
	std::vector<int> Sent;
};

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

CoordStruct Centre(int x, int y)
{
	return CoordStruct{x * 256 + 128, y * 256 + 128, 0};
}

CoordStruct CellCoords(int x, int y)
{
	CoordStruct coords;
	MapClass::Instance.GetCellAt(CellStruct{static_cast<short>(x), static_cast<short>(y)})->GetCellCoords(&coords);
	return coords;
}

// The objects still alive deleted (their chains and passengers let go
// first); Game::IsActive is off, so no team is told.
void DeleteAlive()
{
	for (ObjectClass * object : alive) {
		object->NextObject = nullptr;
		if (TechnoClass * const techno = dynamic_cast<TechnoClass *>(object)) {
			techno->Passengers.FirstPassenger = nullptr;
			techno->Passengers.NumPassengers = 0;
		}
	}
	while (!alive.empty()) {
		delete alive.back();
	}
}

void DeleteTeams(TeamTypeClass const & type)
{
	while (TeamClass * const team = type.FindFirstInstance()) {
		delete team;
	}
}

// --- 0x459CA0 -----------------------------------------------------------------

void TestFreeOutsideCell(World & world)
{
	world.Reset();
	BuildingTypeClass type;
	FakeBuilding building;
	building.Type = &type;
	building.Location = Centre(5, 5);
	Check("outside: no list", !building.HasFreeOutsideCell());

	CellStruct around[] = {{1, 0}, {0, 1}, {0x7FFF, 0x7FFF}};
	type.FoundationOutside = around;
	Check("outside: (6, 5) clear", building.HasFreeOutsideCell());
	FakeObject someone;
	world.At(6, 5).FirstObject = &someone;
	Check("outside: (6, 5) taken, (5, 6) clear", building.HasFreeOutsideCell());
	world.At(5, 6).OccupationFlags = 0x40;
	Check("outside: (5, 6) occupied", !building.HasFreeOutsideCell());
	world.At(5, 6).OccupationFlags = 0;
	world.At(5, 6).Land = LandType::Water; // no cost on foot
	Check("outside: (5, 6) no ground for a foot", !building.HasFreeOutsideCell());
	world.At(6, 5).FirstObject = nullptr;
	world.At(5, 6).Land = LandType::Clear;

	// Off the map: (1, 1), (9, 1) and (-32764, 5) (16-bit sums) fail
	// CoordinatesLegal; the end mark is the pair (an X of 0x7FFF alone goes
	// on), so (6, 5) is still reached.
	CellStruct off[] = {{-4, -4}, {4, -4}, {0x7FFF, 0}, {1, 0}, {0x7FFF, 0x7FFF}};
	type.FoundationOutside = off;
	Check("outside: off the map, then (6, 5)", building.HasFreeOutsideCell());
	CellStruct offOnly[] = {{-4, -4}, {4, -4}, {0x7FFF, 0x7FFF}};
	type.FoundationOutside = offOnly;
	Check("outside: only off the map", !building.HasFreeOutsideCell());
	building.Type = nullptr;
}

// --- 0x65DD30 -----------------------------------------------------------------

struct Kit
{
	Kit()
	{
		force.CountEntries = 2;
		force.Entries[0] = TaskForceEntryStruct{2, tank};
		force.Entries[1] = TaskForceEntryStruct{1, truck};
		script.ActionsCount = 1;
		script.ScriptActions[0].Action = 5;
		script.ScriptActions[0].Argument = 0;
		team.TaskForce = &force;
		team.ScriptType = &script;
		team.Owner = &house;
		team.Waypoint = -1;
		tank->Storage = 10;
		truck->Passengers = 2;
	}
	HouseClass house;
	VehicleType * tank = new VehicleType;
	VehicleType * truck = new VehicleType;
	TaskForceClass force;
	ScriptTypeClass script;
	TeamTypeClass team;
};

void TestCreateGroup()
{
	Kit kit;
	kit.team.Full = true;
	kit.team.VeteranLevel = 2;
	FootClass * const group = Reinforcements::CreateGroup(&kit.team);
	Check("group: two tanks and a truck made, for the house", kit.tank->Made.size() == 2 && kit.truck->Made.size() == 1
		&& kit.tank->LastOwner == &kit.house && kit.truck->LastOwner == &kit.house);
	Vehicle * const a = kit.tank->Made.size() == 2 ? kit.tank->Made[0] : nullptr;
	Vehicle * const b = kit.tank->Made.size() == 2 ? kit.tank->Made[1] : nullptr;
	Vehicle * const t = kit.truck->Made.empty() ? nullptr : kit.truck->Made[0];
	if (a == nullptr || t == nullptr) {
		return;
	}
	Check("group: the truck carries the tanks (last made first)", group == t && t->NextObject == nullptr
		&& t->Passengers.FirstPassenger == b && b->NextObject == a && a->NextObject == nullptr
		&& t->Passengers.NumPassengers == 2);
	TeamClass * const made = t->Team;
	Check("group: one team, forced active, not under strength", made != nullptr && made->Type == &kit.team
		&& made->Owner == &kit.house && made->IsForcedActive && !made->IsUnderStrength && a->Team == made
		&& b->Team == made);
	Check("group: initiated veterans", a->IsInitiated && b->IsInitiated && t->IsInitiated && a->Veterancy.IsVeteran()
		&& t->Veterancy.IsVeteran());
	Check("group: full of ore (the tank's Storage)", a->Tiberium.GetAmount(0) == 10.0f
		&& t->Tiberium.GetAmount(0) == 0.0f);
	Check("group: no Transporter, not open-topped", a->Transporter == nullptr && b->Transporter == nullptr
		&& !a->InOpenToppedTransport && t->CurrentWeaponNumber == 0);
	DeleteAlive();
	DeleteTeams(kit.team);

	// LIBRARY Delta6 (Phobos 0.5's fix): a type that is not Trainable= is
	// not promoted (before Delta 6 it is). (The kit's bare types start
	// with Trainable off.)
	kit.truck->Trainable = true;
	for (Library::Id const id : {Library::Id::Delta5, Library::Id::Delta6}) {
		kit.tank->Made.clear();
		kit.truck->Made.clear();
		kit.tank->Trainable = false;
		Library::Clear();
		Library::Select(id);
		Reinforcements::CreateGroup(&kit.team);
		Library::Clear();
		bool const delta6 = id == Library::Id::Delta6;
		if (kit.tank->Made.size() == 2 && kit.truck->Made.size() == 1) {
			Check(delta6 ? "delta6 group: an untrainable tank stays a rookie" : "delta5 group: an untrainable tank promoted",
				kit.tank->Made[0]->Veterancy.IsVeteran() != delta6 && kit.tank->Made[1]->Veterancy.IsVeteran() != delta6);
			Check("delta5/6 group: the trainable truck promoted", kit.truck->Made[0]->Veterancy.IsVeteran());
		} else {
			Check("delta5/6 group: made", false);
		}
		DeleteAlive();
		DeleteTeams(kit.team);
	}
	kit.team.VeteranLevel = 3;
	kit.tank->Made.clear();
	kit.truck->Made.clear();
	kit.tank->Trainable = false;
	Library::Select(Library::Id::Delta6);
	Reinforcements::CreateGroup(&kit.team);
	Library::Clear();
	Check("delta6 group: no elite for an untrainable tank", kit.tank->Made.size() == 2
		&& !kit.tank->Made[0]->Veterancy.IsElite() && kit.truck->Made.size() == 1 && kit.truck->Made[0]->Veterancy.IsElite());
	kit.tank->Trainable = false;
	kit.truck->Trainable = false;
	kit.team.VeteranLevel = 2;
	DeleteAlive();
	DeleteTeams(kit.team);

	// Library Delta 4 (Phobos 0.4): an OpenTopped Gunner truck made loaded
	// is set up as if the tanks had boarded: their Transporter, open-topped
	// and in the logic layer, the one aboard longest (made first, last in
	// the list) the gunner (its IFVMode, 2).
	kit.tank->Made.clear();
	kit.truck->Made.clear();
	kit.truck->OpenTopped = true;
	kit.truck->Gunner = true;
	kit.tank->IFVMode = 2;
	Library::Clear();
	Library::Select(Library::Id::Delta4);
	FootClass * const loaded = Reinforcements::CreateGroup(&kit.team);
	Library::Clear();
	if (kit.tank->Made.size() == 2 && kit.truck->Made.size() == 1) {
		Vehicle * const first = kit.tank->Made[0];
		Vehicle * const second = kit.tank->Made[1];
		Check("delta4 group: the truck carries both", loaded == kit.truck->Made[0]
			&& loaded->Passengers.FirstPassenger == second && second->NextObject == first);
		Check("delta4 group: their Transporter", first->Transporter == loaded && second->Transporter == loaded);
		Check("delta4 group: open-topped, in the logic", first->InOpenToppedTransport && second->InOpenToppedTransport
			&& LogicClass::Instance.FindItemIndex(first) != -1 && LogicClass::Instance.FindItemIndex(second) != -1);
		CheckIs("delta4 group: the first made the gunner", loaded->CurrentWeaponNumber, 2);
		LogicClass::Instance.RemoveObject(first);
		LogicClass::Instance.RemoveObject(second);
	} else {
		Check("delta4 group: made", false);
	}
	DeleteAlive();
	DeleteTeams(kit.team);
	kit.truck->OpenTopped = false;
	kit.truck->Gunner = false;
	kit.tank->IFVMode = 0;

	// Not Full: no transports, no ore; the chain is the last made first.
	// A veteran level of 0 is SetRookie(true): -0.25.
	kit.tank->Made.clear();
	kit.truck->Made.clear();
	kit.team.Full = false;
	kit.team.VeteranLevel = 0;
	FootClass * const plain = Reinforcements::CreateGroup(&kit.team);
	Check("group, not full: a chain", kit.truck->Made.size() == 1 && plain == kit.truck->Made[0]
		&& plain->NextObject == kit.tank->Made[1] && kit.tank->Made[1]->NextObject == kit.tank->Made[0]
		&& plain->Passengers.FirstPassenger == nullptr && kit.tank->Made[0]->Tiberium.GetAmount(0) == 0.0f
		&& plain->Veterancy.Veterancy == -0.25f);
	DeleteAlive();
	DeleteTeams(kit.team);

	// Full, with a naval type in the task force: only a naval transport
	// counts, so the truck goes in the chain.
	kit.tank->Made.clear();
	kit.truck->Made.clear();
	kit.team.Full = true;
	kit.tank->Naval = true;
	FootClass * const wet = Reinforcements::CreateGroup(&kit.team);
	Check("group, naval: no transport", kit.truck->Made.size() == 1 && wet == kit.truck->Made[0]
		&& wet->NextObject == kit.tank->Made[1] && wet->Passengers.FirstPassenger == nullptr);
	DeleteAlive();
	DeleteTeams(kit.team);
	kit.tank->Naval = false;

	// Nothing made: the team goes.
	kit.tank->Fail = true;
	kit.truck->Fail = true;
	Check("group: nothing made", Reinforcements::CreateGroup(&kit.team) == nullptr
		&& kit.team.FindFirstInstance() == nullptr);
	kit.tank->Fail = false;
	kit.truck->Fail = false;
}

// --- 0x65E010 -----------------------------------------------------------------

void TestPlace(World & world)
{
	world.Reset();
	Kit kit;
	kit.house.StartingEdge = 1; // east: facing 2 (0x4000), DirType 0x40

	// In from the edge: both on the cell, guarding.
	Vehicle * const first = new Vehicle;
	Vehicle * const second = new Vehicle;
	first->Type = kit.tank;
	second->Type = kit.tank;
	first->NextObject = second;
	Check("place: placed", Reinforcements::Place(&kit.team, first, CellStruct{5, 5}, false));
	Check("place: both on the cell, facing east", first->Unlimbos == 1 && second->Unlimbos == 1
		&& Same(first->LastUnlimboCoords, CellCoords(5, 5)) && Same(second->LastUnlimboCoords, CellCoords(5, 5))
		&& first->LastUnlimboFacing == static_cast<DirType>(0x40) && first->NextObject == nullptr);
	Check("place: guarding", first->CurrentMission == Mission::Guard && second->CurrentMission == Mission::Guard
		&& Alive(first) && Alive(second) && Unsorted::ScenarioInit == 0);
	DeleteAlive();

	// An aircraft faces the other way and is not sent to guard. No edge
	// (-1) counts as north.
	kit.house.StartingEdge = -1;
	Plane * const plane = new Plane;
	plane->Type = new AircraftTypeClass;
	Check("place: an aircraft", Reinforcements::Place(&kit.team, plane, CellStruct{5, 5}, false));
	Check("place: facing south, no mission", plane->LastUnlimboFacing == static_cast<DirType>(0x80)
		&& plane->CurrentMission == Mission::None);
	DeleteAlive();

	// Unlimbo fails: a neighbour that fails CoordinatesLegal and is free.
	// From (2, 3) the first, north (2, 2), is off the map; the vehicle
	// goes there. The next fails everywhere: from (2, 2) the cells off the
	// map are asked (north, north-east, south-west, west, north-west), all
	// occupied: it is deleted, the cell is the zero cell and the loop
	// ends; the third is left as it is (taken off the chain, never put
	// down) and the fourth deleted.
	kit.house.StartingEdge = 0;
	Vehicle * const lucky = new Vehicle;
	Vehicle * const stuck = new Vehicle;
	Vehicle * const lost = new Vehicle;
	Vehicle * const last = new Vehicle;
	for (Vehicle * vehicle : {lucky, stuck, lost, last}) {
		vehicle->Type = kit.tank;
	}
	lucky->NextObject = stuck;
	stuck->NextObject = lost;
	lost->NextObject = last;
	lucky->Fails = 1;
	stuck->Fails = 100;
	stuck->Occupied = 1;
	Check("place, neighbours: one placed", Reinforcements::Place(&kit.team, lucky, CellStruct{2, 3}, false));
	Check("place, neighbours: the first on (2, 2)", lucky->Cells.size() == 2 && Same(lucky->Cells[1], CellStruct{2, 2})
		&& lucky->Asked.size() == 1 && Same(lucky->Asked[0], CellStruct{2, 2}) && lucky->AskedFacings[0] == 0
		&& lucky->CurrentMission == Mission::Guard);
	Check("place, neighbours: the second deleted", !Alive(stuck));
	Check("place, neighbours: the third left, the fourth deleted", Alive(lost) && lost->Unlimbos == 0
		&& lost->NextObject == nullptr && !Alive(last));
	DeleteAlive();
	Vehicle * const probe = new Vehicle;
	probe->Type = kit.tank;
	probe->Fails = 100;
	probe->Occupied = 1;
	Check("place, neighbours: none free", !Reinforcements::Place(&kit.team, probe, CellStruct{2, 2}, false));
	// (The deleted object's notes are gone; the cells it was asked about
	// are those of the walk above.)

	// The zero cell: everything deleted.
	Vehicle * const nowhere = new Vehicle;
	Vehicle * const nowhereToo = new Vehicle;
	nowhere->Type = kit.tank;
	nowhereToo->Type = kit.tank;
	nowhere->NextObject = nowhereToo;
	Check("place: the zero cell", !Reinforcements::Place(&kit.team, nowhere, CellStruct{0, 0}, false) && alive.empty());

	// By drop pod: from NearByLocation's place, then one cell north each.
	kit.team.Droppod = true;
	Vehicle * const pod = new Vehicle;
	Vehicle * const podToo = new Vehicle;
	pod->Type = kit.tank;
	podToo->Type = kit.tank;
	pod->NextObject = podToo;
	CellStruct start;
	MapClass::Instance.NearByLocation(start, CellStruct{6, 6}, kit.tank->SpeedType, -1, MovementZone::Normal, false, 1, 1,
		false, false, false, true, CellStruct{0, 0}, false, false);
	Check("place, pods: placed", Reinforcements::Place(&kit.team, pod, CellStruct{6, 6}, false));
	Check("place, pods: set down at the place and one north, no Unlimbo", pod->Unlimbos == 0 && podToo->Unlimbos == 0
		&& Same(pod->Location, Centre(start.X, start.Y)) && Same(podToo->Location, Centre(start.X, start.Y - 1))
		&& pod->DestinationsSet == 1
		&& pod->LastDestinationSet == MapClass::Instance.GetCellAt(start)
		&& podToo->LastDestinationSet == MapClass::Instance.GetCellAt(CellStruct{start.X, static_cast<short>(start.Y - 1)})
		&& pod->CurrentMission == Mission::Guard && podToo->CurrentMission == Mission::Guard);
	DeleteAlive();
	kit.team.Droppod = false;
	DeleteTeams(kit.team);
}

// --- 0x65D8E0 -----------------------------------------------------------------

void TestSend(World & world)
{
	world.Reset();
	Kit kit;
	kit.force.CountEntries = 1; // one entry: two tanks
	Check("send: no type", !Reinforcements::Send(nullptr, -1));
	TaskForceClass empty;
	kit.team.TaskForce = &empty;
	Check("send: no entries", !Reinforcements::Send(&kit.team, -1) && kit.tank->Asked == 0);
	kit.team.TaskForce = &kit.force;

	// No script: one made, given a Guard action. Nothing made: false, the
	// team deleted (with the fixes: the executable clears the team's
	// IsTransient through the missing first object, a fault, so in the
	// default build the tanks are made, and deleted again by Place).
	kit.team.ScriptType = nullptr;
	if constexpr (Fixes::Enabled) {
		kit.tank->Fail = true;
		Check("send: nothing made", !Reinforcements::Send(&kit.team, -1) && kit.tank->Asked == 2
			&& kit.team.FindFirstInstance() == nullptr);
	} else {
		Reinforcements::Send(&kit.team, -1);
		DeleteTeams(kit.team);
	}
	ScriptTypeClass * const made = kit.team.ScriptType;
	Check("send: a script made, guarding", made != nullptr && made->ActionsCount == 1 && made->ScriptActions[0].Action == 5
		&& made->ScriptActions[0].Argument == 0);
	// An empty script is given the action too.
	kit.script.ActionsCount = 0;
	kit.team.ScriptType = &kit.script;
	Reinforcements::Send(&kit.team, -1);
	DeleteTeams(kit.team);
	Check("send: an empty script given a Guard action", kit.script.ActionsCount == 1 && kit.script.ScriptActions[0].Action == 5);
	kit.tank->Fail = false;

	// The type's waypoint the zero cell: made and deleted by Place, true;
	// no radar event.
	int const events = RadarEventClass::LastEventIndex;
	HouseClass::CurrentPlayer = &kit.house;
	Check("send: to the zero cell", Reinforcements::Send(&kit.team, -1) && alive.empty()
		&& RadarEventClass::LastEventIndex == events);
	DeleteTeams(kit.team);

	// The type's waypoint 2 at (5, 5) (no waypoint asked: not checked for
	// the usable area): in from the house's edge; the player's own house
	// notes the arrival.
	world.Scenario.Waypoints[2] = CellStruct{5, 5};
	kit.team.Waypoint = 2;
	kit.tank->Made.clear();
	Check("send: from the edge", Reinforcements::Send(&kit.team, -1) && kit.tank->Made.size() == 2);
	if (kit.tank->Made.size() == 2) {
		Check("send: both on (5, 5)", Same(kit.tank->Made[0]->LastUnlimboCoords, CellCoords(5, 5))
			&& Same(kit.tank->Made[1]->LastUnlimboCoords, CellCoords(5, 5)));
	}
	Check("send: the arrival noted", RadarEventClass::LastEventIndex == (events + 1) % 8
		&& Same(RadarEventClass::LastEventCells[RadarEventClass::LastEventIndex], CellStruct{5, 5}));
	DeleteAlive();
	DeleteTeams(kit.team);

	// Infantry only, a living building on the waypoint's cell with a free
	// cell around: let out of it; the one it refuses is deleted.
	Game::IsActive = true;
	SoldierType * const rifle = new SoldierType;
	TaskForceClass squad;
	squad.CountEntries = 1;
	squad.Entries[0] = TaskForceEntryStruct{2, rifle};
	kit.team.TaskForce = &squad;
	BuildingTypeClass hallType;
	CellStruct around[] = {{1, 0}, {0x7FFF, 0x7FFF}};
	hallType.FoundationOutside = around;
	Shelter hall;
	hall.Type = &hallType;
	hall.Location = Centre(5, 5);
	hall.Health = 100;
	hall.Answers = {2, 0};
	world.At(5, 5).FirstObject = &hall;
	Check("send, shelter: one let out", Reinforcements::Send(&kit.team, -1) && rifle->Made.size() == 2);
	if (rifle->Made.size() == 2) {
		Soldier * const second = rifle->Made[1];
		Soldier * const firstMade = rifle->Made[0];
		Check("send, shelter: the chain's order (last made first), at the waypoint", hall.KickedOut.size() == 2
			&& hall.KickedOut[0] == second && hall.KickedOut[1] == firstMade && Same(hall.KickCell, CellStruct{5, 5}));
		Check("send, shelter: the link told once, the refused one deleted", hall.Sent == std::vector<int>{3}
			&& Alive(second) && !Alive(firstMade) && second->Unlimbos == 0);
	}
	Game::IsActive = false;
	DeleteAlive();
	DeleteTeams(kit.team);
	// Everyone refused: false.
	Game::IsActive = true;
	rifle->Made.clear();
	hall.Answers = {0, 0};
	Check("send, shelter: none let out", !Reinforcements::Send(&kit.team, -1) && alive.empty());
	// A dead building takes no one: in from the edge.
	hall.Health = 0;
	rifle->Made.clear();
	Check("send, shelter: a dead building", Reinforcements::Send(&kit.team, -1) && rifle->Made.size() == 2
		&& rifle->Made[0]->Unlimbos == 1 && rifle->Made[1]->Unlimbos == 1);
	world.At(5, 5).FirstObject = nullptr;
	Game::IsActive = false;
	DeleteAlive();
	DeleteTeams(kit.team);
	Retire(hall);
	kit.team.TaskForce = &kit.force;

	// By drop pod: a PDPLANE from the type's transport waypoint 3 at
	// (9, 9), aimed at the waypoint (5, 5), carrying the tanks.
	kit.team.Droppod = true;
	kit.team.UseTransportOrigin = true;
	kit.team.TransportWaypoint = 3;
	world.Scenario.Waypoints[3] = CellStruct{9, 9};
	PlaneType * const pdplane = new PlaneType;
	std::strcpy(pdplane->ID, "PDPLANE");
	AircraftTypeClass * planes[1] = {pdplane};
	{
		LentArray<AircraftTypeClass *> lent(AircraftTypeClass::Array, planes, 1);
		kit.tank->Made.clear();
		int const before = RadarEventClass::LastEventIndex;
		Check("send, pods: true", Reinforcements::Send(&kit.team, -1) && pdplane->Made.size() == 1
			&& pdplane->LastOwner == &kit.house);
		if (pdplane->Made.size() == 1 && kit.tank->Made.size() == 2) {
			Plane * const carrier = pdplane->Made[0];
			Check("send, pods: the plane's orders", carrier->Spawned && carrier->CurrentMission == Mission::ParadropApproach
				&& carrier->DestinationsSet == 1 && carrier->LastDestinationSet == nullptr
				&& carrier->LastTargetSet == MapClass::Instance.GetCellAt(CellStruct{5, 5}));
			Check("send, pods: in at the transport waypoint", carrier->Unlimbos == 1
				&& Same(carrier->LastUnlimboCoords, Centre(9, 9)) && carrier->LastUnlimboFacing == static_cast<DirType>(0));
			Check("send, pods: the tanks aboard", carrier->HasPassengers
				&& carrier->Passengers.FirstPassenger == kit.tank->Made[1] && carrier->Passengers.NumPassengers == 2);
			Check("send, pods: the arrival noted", RadarEventClass::LastEventIndex == (before + 1) % 8
				&& Same(RadarEventClass::LastEventCells[RadarEventClass::LastEventIndex], CellStruct{5, 5}));
		}
		DeleteAlive();
		DeleteTeams(kit.team);

		// The plane does not get in: deleted; the tanks stay made.
		pdplane->Made.clear();
		kit.tank->Made.clear();
		pdplane->FailUnlimbo = true;
		int const again = RadarEventClass::LastEventIndex;
		Check("send, pods: no way in", Reinforcements::Send(&kit.team, -1) && pdplane->Made.size() == 1
			&& !Alive(pdplane->Made[0]) && kit.tank->Made.size() == 2 && Alive(kit.tank->Made[0])
			&& RadarEventClass::LastEventIndex == again);
		DeleteAlive();
		DeleteTeams(kit.team);
	}
	// No PDPLANE type: true, no plane.
	pdplane->Made.clear();
	Check("send, pods: no plane type", Reinforcements::Send(&kit.team, -1) && pdplane->Made.empty());
	DeleteAlive();
	DeleteTeams(kit.team);
	kit.team.Droppod = false;
	HouseClass::CurrentPlayer = nullptr;
}

// --- 0x65EC30 -----------------------------------------------------------------

// The teleport locomotor as the class registry makes it; Move_To recorded.
int telesMade = 0;

struct Tele : TeleportLocomotionClass
{
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		MovedTo = to;
	}
	int Moves = 0;
	CoordStruct MovedTo{};
};

long MakeTele(ClassID const & interfaceId, void ** out)
{
	Tele * const tele = new Tele;
	++telesMade;
	long const result = tele->QueryInterface(interfaceId, out);
	if (static_cast<int>(result) < 0) {
		delete tele;
	}
	return result;
}

ClassID const TeleportID{0x4A582747u, 0x9839, 0x11D1, {0xB7, 0x09, 0x00, 0xA0, 0x24, 0xDD, 0xAF, 0xD1}};

// The cell NearByLocation answers for `cell` and `speedType` with the
// arguments ChronoIn passes.
CellStruct Near(CellStruct const & cell, int speedType)
{
	CellStruct found;
	MapClass::Instance.NearByLocation(found, cell, speedType, -1, MovementZone::Normal, false, 1, 1, false, false, false,
		true, CellStruct{0, 0}, false, false);
	return found;
}

void TestChronoIn(World & world)
{
	world.Reset();
	Kit kit;
	kit.force.CountEntries = 1; // one entry: two tanks
	world.Scenario.Waypoints[4] = CellStruct{5, 5};
	Check("chrono: no type", !Reinforcements::ChronoIn(nullptr, 4));
	TaskForceClass empty;
	kit.team.TaskForce = &empty;
	Check("chrono: no entries", !Reinforcements::ChronoIn(&kit.team, 4) && kit.tank->Asked == 0);
	kit.team.TaskForce = &kit.force;
	// Nothing made: the executable clears the team's IsTransient through
	// the missing first object (a fault), so only with the fixes.
	if constexpr (Fixes::Enabled) {
		kit.tank->Fail = true;
		Check("chrono: nothing made", !Reinforcements::ChronoIn(&kit.team, 4) && kit.tank->Asked == 2
			&& kit.team.FindFirstInstance() == nullptr);
		kit.tank->Fail = false;
	}

	// Two tanks at waypoint 4, (5, 5): each put down on the place
	// NearByLocation answers for (5, 5), facing north; a teleporter rides
	// on its own locomotor and is told to move there; warping in, locked
	// for the rules' ChronoReinfDelay; one Ammo less; then off its cells
	// (Mark Up), the teleporter's state 3, the queued mission begun; the
	// arrival noted for the player's own house.
	Platform_ClearComClasses();
	Platform_RegisterComClass(TeleportID, MakeTele);
	telesMade = 0;
	RulesClass::Instance->ChronoReinfDelay = 77;
	HouseClass::CurrentPlayer = &kit.house;
	kit.tank->StartAmmo = 5;
	kit.tank->Queue = Mission::Hunt;
	kit.tank->Driven = true;
	CellStruct const place = Near(CellStruct{5, 5}, kit.tank->SpeedType);
	CoordStruct const there = Centre(place.X, place.Y); // flat ground: height 0
	int const events = RadarEventClass::LastEventIndex;
	Check("chrono: true", Reinforcements::ChronoIn(&kit.team, 4) && kit.tank->Made.size() == 2 && telesMade == 2);
	if (kit.tank->Made.size() == 2) {
		for (Vehicle * tank : kit.tank->Made) {
			Tele * const tele = dynamic_cast<Tele *>(tank->Locomotor);
			Check("chrono: put down there, facing north", tank->Unlimbos == 1 && Same(tank->LastUnlimboCoords, there)
				&& tank->LastUnlimboFacing == static_cast<DirType>(0));
			Check("chrono: the teleporter rides on the own locomotor", tele != nullptr && tele->LinkedTo == tank
				&& tele->Piggybackee != nullptr && LocomotionClass::Of(tele->Piggybackee)->RefCount == 1 && tele->RefCount == 1);
			Check("chrono: told to move there", tele != nullptr && tele->Moves == 1 && Same(tele->MovedTo, there)
				&& Same(tank->ChronoDestCoords, there));
			Check("chrono: warping in, locked", tank->WarpingOut && tank->ChronoLockRemaining == 77 && tank->Ammo == 4);
			Check("chrono: off its cells, state 3, its mission", tank->Marks == 1 && tank->LastMark == MarkType::Up
				&& tank->unknown_280 == 3 && tank->CurrentMission == Mission::Hunt && tank->NextObject == nullptr);
		}
		Check("chrono: in the team", kit.tank->Made[0]->Team != nullptr && kit.tank->Made[0]->Team->Type == &kit.team);
	}
	Check("chrono: the arrival noted", RadarEventClass::LastEventIndex == (events + 1) % 8
		&& Same(RadarEventClass::LastEventCells[RadarEventClass::LastEventIndex], CellStruct{5, 5})
		&& Unsorted::ScenarioInit == 0);
	DeleteAlive();
	DeleteTeams(kit.team);

	// One that cannot be put down is deleted; the next comes in. Without
	// the waypoint asked (-1), the type's own (waypoint 4 too). Another
	// house's arrival is not noted.
	kit.tank->Made.clear();
	kit.tank->Queue = Mission::None;
	kit.team.Waypoint = 4;
	HouseClass::CurrentPlayer = nullptr;
	int const quiet = RadarEventClass::LastEventIndex;
	struct FirstFails : VehicleType
	{
		ObjectClass * CreateObject(HouseClass * owner) override
		{
			ObjectClass * const made = VehicleType::CreateObject(owner);
			if (Made.size() == 1) {
				static_cast<Vehicle *>(made)->Fails = 1; // the first made: the chain's last
			}
			return made;
		}
	};
	FirstFails * const picky = new FirstFails;
	picky->StartAmmo = 5;
	kit.force.Entries[0] = TaskForceEntryStruct{2, picky};
	Check("chrono, one fails: true", Reinforcements::ChronoIn(&kit.team, -1) && picky->Made.size() == 2);
	if (picky->Made.size() == 2) {
		Check("chrono, one fails: deleted", !Alive(picky->Made[0]));
		Check("chrono, one fails: the other in", Alive(picky->Made[1]) && picky->Made[1]->WarpingOut
			&& Same(picky->Made[1]->LastUnlimboCoords, there) && RadarEventClass::LastEventIndex == quiet);
	}
	DeleteAlive();
	DeleteTeams(kit.team);
	kit.force.Entries[0] = TaskForceEntryStruct{2, kit.tank};
	kit.team.Waypoint = -1;

	// No teleporter registered (FIX ChronoInNoTeleporter; the executable
	// raises a COM error): the tank keeps its own locomotor, told to move
	// there, and warps in all the same.
	if constexpr (Fixes::Enabled) {
		Platform_ClearComClasses();
		kit.tank->Made.clear();
		kit.force.Entries[0] = TaskForceEntryStruct{1, kit.tank};
		telesMade = 0;
		Check("chrono, no teleporter: true", Reinforcements::ChronoIn(&kit.team, 4) && kit.tank->Made.size() == 1
			&& telesMade == 0);
		if (kit.tank->Made.size() == 1) {
			Vehicle * const tank = kit.tank->Made[0];
			Check("chrono, no teleporter: its own locomotor", dynamic_cast<Tele *>(tank->Locomotor) == nullptr
				&& tank->Locomotor != nullptr && LocomotionClass::Of(tank->Locomotor)->RefCount == 1 && tank->WarpingOut
				&& Same(tank->ChronoDestCoords, there));
		}
		DeleteAlive();
		DeleteTeams(kit.team);
	}
	kit.force.Entries[0] = TaskForceEntryStruct{2, kit.tank};
	kit.tank->Driven = false;
	Platform_RegisterComClass(TeleportID, MakeTele);

	// Infantry: spread by the bits of its Ammo. 9 (0b1001): X 1 - 2 = -1
	// cell, Y 8 - 4 = 4 quarters (+1 cell): from (5, 5) under (4, 6); a
	// free spot of the cell NearByLocation answers there (for the centre
	// the order of the spots is drawn from the scenario's random numbers:
	// asked again with their state once the soldier was made); Ammo 8.
	SoldierType * const rifle = new SoldierType;
	rifle->StartAmmo = 9;
	TaskForceClass squad;
	squad.CountEntries = 1;
	squad.Entries[0] = TaskForceEntryStruct{1, rifle};
	kit.team.TaskForce = &squad;
	CellStruct const spread = Near(CellStruct{4, 6}, rifle->SpeedType);
	Check("chrono, infantry: true", Reinforcements::ChronoIn(&kit.team, 4) && rifle->Made.size() == 1);
	CoordStruct spot;
	Randomizer const after = ScenarioClass::Instance->Random;
	ScenarioClass::Instance->Random = rifle->Drawn;
	MapClass::Instance.GetCellAt(spread)->FindInfantrySubposition(&spot, Centre(spread.X, spread.Y), false, false, false);
	ScenarioClass::Instance->Random = after;
	spot.Z = 0;
	if (rifle->Made.size() == 1) {
		Soldier * const soldier = rifle->Made[0];
		Check("chrono, infantry: spread by its Ammo", soldier->Unlimbos == 1 && Same(soldier->LastUnlimboCoords, spot)
			&& soldier->Ammo == 8 && soldier->WarpingOut && dynamic_cast<Tele *>(soldier->Locomotor) != nullptr);
	}
	DeleteAlive();
	DeleteTeams(kit.team);

	// An aircraft: as Track (speed type 1), no Ammo taken.
	float & track = GroundType::Array[static_cast<int>(LandType::Clear)].Cost[1];
	float const savedTrack = track;
	track = 1.0f;
	PlaneType * const jet = new PlaneType;
	TaskForceClass wing;
	wing.CountEntries = 1;
	wing.Entries[0] = TaskForceEntryStruct{1, jet};
	kit.team.TaskForce = &wing;
	CellStruct const strip = Near(CellStruct{5, 5}, 1);
	Check("chrono, aircraft: true", Reinforcements::ChronoIn(&kit.team, 4) && jet->Made.size() == 1);
	if (jet->Made.size() == 1) {
		Plane * const plane = jet->Made[0];
		int const ammo = plane->Ammo;
		Check("chrono, aircraft: put down", plane->Unlimbos == 1
			&& Same(plane->LastUnlimboCoords, Centre(strip.X, strip.Y)) && plane->Ammo == ammo && plane->WarpingOut);
	}
	DeleteAlive();
	DeleteTeams(kit.team);
	track = savedTrack;

	// None put down: true all the same (the executable detaches the empty
	// chain's head through null, a fault, so only with the fixes).
	if constexpr (Fixes::Enabled) {
		jet->Made.clear();
		jet->FailUnlimbo = true;
		Check("chrono: none put down (fix)", Reinforcements::ChronoIn(&kit.team, 4) && jet->Made.size() == 1
			&& alive.empty());
		DeleteTeams(kit.team);
	}
	kit.team.TaskForce = &kit.force;
	Platform_ClearComClasses();
	HouseClass::CurrentPlayer = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	RulesClass::Instance = new RulesClass; // outlives the types
	static World world;
	GroundType::Array[static_cast<int>(LandType::Clear)].Cost[0] = 1.0f; // foot on clear ground
	TestFreeOutsideCell(world);
	TestCreateGroup();
	TestPlace(world);
	TestSend(world);
	TestChronoIn(world);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
