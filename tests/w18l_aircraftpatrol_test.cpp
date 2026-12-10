// AircraftClass::Mission_Patrol step by step (wave 18, lower range), on the
// wave 10a ground with the wave 13a flight harness. Expected values by
// hand from the disassembly; the delay is predicted with a copy of the
// scenario's generator. The landing spot search (Good_Landing_Spot) and the
// landing spot question (Is_Landing_Spot_Free) run their converted bodies:
// the landing question (slot 340) answers yes, so the spot is the
// destination itself, and a spot is free unless a foot on the map stands
// on it. ClickWaypoint runs too: an empty planning path gives no next
// waypoint, which forgets the path (PlanningPathIdx -1).
// VERIFIES 0x417300
#include "w13f_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "building/buildingclass.h"
#include "housetype/housetypeclass.h"
#include "map/waypointpathclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"

#include <cstdio>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

struct Order
{
	Mission What;
	AbstractClass * Target;
	AbstractClass * Destination;
};

// The patrolling aircraft: slots 288, 125 and 330 recorded (330 answers
// Dock), slot 340 says yes.
struct Patroller : Plane
{
	Patroller()
	{
		LandZone = [](AbstractClass *) { return true; };
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		DestinationsAsked.push_back(destination);
		LastUnknown = unknown;
		Destination = destination;
	}
	void Override_Mission(Mission mission, AbstractClass * target, AbstractClass * destination) override
	{
		Orders.push_back(Order{mission, target, destination});
	}
	BuildingClass * TryNearestDockBuilding(DynamicVectorClass<BuildingTypeClass *> const * types, int second,
		int third) override
	{
		DockLists.push_back(types);
		DockSecond = second;
		DockThird = third;
		if (DockGivesAmmo) {
			Ammo = 3;
		}
		return Dock;
	}
	std::vector<AbstractClass *> DestinationsAsked;
	bool LastUnknown = false;
	std::vector<Order> Orders;
	std::vector<DynamicVectorClass<BuildingTypeClass *> const *> DockLists;
	int DockSecond = -1;
	int DockThird = -1;
	BuildingClass * Dock = nullptr;
	bool DockGivesAmmo = false;
};

// A locomotor that notes where it was told to move.
struct Mover : Motor
{
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		LastMove = to;
	}
	int Moves = 0;
	CoordStruct LastMove{};
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	Patroller Jet;
	Mover Loco;
	FakeUnit Spot; // the destination
	LentLocomotor SpotLegs{Spot}; // the landing spot asks its destination
	HouseClass * OldPlayer = nullptr;
	int OldMode = 0;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Type.FlightLevel = 1500;
		Jet.Type = &Type;
		Jet.Owner = &House;
		Jet.CurrentMission = Mission::Patrol;
		Jet.Locomotor = &Loco;
		Jet.Ammo = 5;
		Place(Jet, Centre(5, 5, 600));
		Spot.Location = Centre(8, 7);
		OldPlayer = HouseClass::CurrentPlayer;
		HouseClass::CurrentPlayer = &House;
		OldMode = SessionClass::Instance.GameMode;
		SessionClass::Instance.GameMode = 1;
	}
	~Things()
	{
		Jet.Locomotor = nullptr;
		Jet.Destination = nullptr;
		Jet.Team = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		House.PlanningPaths[0] = nullptr;
		HouseClass::CurrentPlayer = OldPlayer;
		SessionClass::Instance.GameMode = OldMode;
	}
};

int NextDraw()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(0, 2);
}

void TestStart()
{
	Things t;
	Patroller & jet = t.Jet;
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Patrol)];
	double const savedRate = control.Rate;
	control.Rate = 0.5; // 450 frames

	// 0 without a destination: idle, the delay.
	jet.MissionStatus = 0;
	jet.unknown_bool_430 = false;
	int draw = NextDraw();
	CheckIs("0, none: the delay", jet.AircraftClass::Mission_Patrol(), 450 + draw);
	Check("0, none: idle (false, true), still 0", jet.EnterIdles == 1 && !jet.LastEnterIdleInitial
		&& jet.LastEnterIdleUnused && jet.MissionStatus == 0 && jet.unknown_bool_430);

	// 0 with one: heads for the landing spot (the destination itself), 1.
	jet.Destination = &t.Spot;
	draw = NextDraw();
	CheckIs("0: the delay", jet.AircraftClass::Mission_Patrol(), 450 + draw);
	Check("0: the landing spot, with true", jet.DestinationsAsked == std::vector<AbstractClass *>{&t.Spot}
		&& jet.LastUnknown && jet.MissionStatus == 1 && jet.EnterIdles == 1);

	// An unknown status: only the delay.
	jet.MissionStatus = 9;
	draw = NextDraw();
	CheckIs("9: the delay", jet.AircraftClass::Mission_Patrol(), 450 + draw);
	Check("9: nothing else", jet.MissionStatus == 9 && jet.EnterIdles == 1 && jet.DestinationsAsked.size() == 1);
	control.Rate = savedRate;

	// 1: the locomotor moves to the destination's coordinates; 2.
	jet.MissionStatus = 1;
	CheckIs("1: answers 1", jet.AircraftClass::Mission_Patrol(), 1);
	Check("1: moved there, 2", t.Loco.Moves == 1 && t.Loco.LastMove.X == t.Spot.Location.X
		&& t.Loco.LastMove.Y == t.Spot.Location.Y && jet.MissionStatus == 2);
	// FIX AircraftPatrolNoLocomotor: without a locomotor not told, still 2
	// (the executable raises E_POINTER).
	if constexpr (Fixes::Enabled) {
		jet.MissionStatus = 1;
		jet.Locomotor = nullptr;
		jet.AircraftClass::Mission_Patrol();
		Check("1, no locomotor: 2", t.Loco.Moves == 1 && jet.MissionStatus == 2);
		jet.Locomotor = &t.Loco;
	}
	// 1 without a destination: idle, stays 1.
	jet.Destination = nullptr;
	jet.MissionStatus = 1;
	CheckIs("1, none: 1", jet.AircraftClass::Mission_Patrol(), 1);
	Check("1, none: idle", jet.EnterIdles == 2 && jet.MissionStatus == 1);
	// 3: idle.
	jet.MissionStatus = 3;
	CheckIs("3: 1", jet.AircraftClass::Mission_Patrol(), 1);
	Check("3: idle", jet.EnterIdles == 3 && jet.MissionStatus == 3);
}

void TestFlying()
{
	Things t;
	Patroller & jet = t.Jet;
	FakeObject prey;
	FakeBuilding pad;

	// 2 out of ammunition with a dock: Enter it, 0.
	jet.MissionStatus = 2;
	jet.Ammo = 0;
	jet.Dock = &pad;
	CheckIs("2, dock: 1", jet.AircraftClass::Mission_Patrol(), 1);
	Check("2, dock: asked with the type's list, 0, 0", jet.DockLists.size() == 1 && jet.DockLists[0] == &t.Type.Dock
		&& jet.DockSecond == 0 && jet.DockThird == 0);
	Check("2, dock: Enter it, 0", jet.Orders.size() == 1 && jet.Orders[0].What == Mission::Enter
		&& jet.Orders[0].Target == nullptr && jet.Orders[0].Destination == &pad && jet.MissionStatus == 0);
	Check("2, dock: no threat asked", jet.ThreatsAsked.empty());

	// No dock, no ammunition: no threat asked; not moving: 3.
	jet.Dock = nullptr;
	jet.MissionStatus = 2;
	jet.Threat = &prey;
	t.Loco.Moving = false;
	jet.AircraftClass::Mission_Patrol();
	Check("2, no dock, no ammo: no threat, 3", jet.ThreatsAsked.empty() && jet.Orders.size() == 1 && jet.MissionStatus == 3);
	// The dock search gave ammunition after all: the threat is asked.
	jet.DockGivesAmmo = true;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Patrol();
	Check("2, ammo after the search: the threat attacked", jet.ThreatsAsked == std::vector<unsigned>{2}
		&& jet.Orders.size() == 2 && jet.Orders[1].What == Mission::Attack && jet.Orders[1].Target == &prey
		&& jet.Orders[1].Destination == nullptr && jet.MissionStatus == 0);
	Check("2: the threat asked from where it is", jet.LastThreatCoords.X == jet.Location.X
		&& jet.LastThreatCoords.Y == jet.Location.Y && jet.LastThreatCoords.Z == jet.Location.Z);
	jet.DockGivesAmmo = false;

	// With ammunition: a threat that is not an object is not attacked.
	jet.Ammo = 5;
	jet.MissionStatus = 2;
	CellClass & cell = world->At(9, 9);
	jet.Threat = &cell;
	jet.AircraftClass::Mission_Patrol();
	Check("2, a cell: not attacked, not moving: 3", jet.Orders.size() == 2 && jet.MissionStatus == 3);
	jet.Threat = nullptr;

	// Moving, no destination: 4.
	t.Loco.Moving = true;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Patrol();
	Check("2, moving, no destination: 4", jet.MissionStatus == 4);
	// Moving to a free spot: 4. FIX AircraftPatrolNoLocomotor: without a
	// locomotor 3.
	jet.Destination = &t.Spot;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Patrol();
	Check("2, moving to a free spot: 4", jet.MissionStatus == 4);
	if constexpr (Fixes::Enabled) {
		jet.Locomotor = nullptr;
		jet.MissionStatus = 2;
		jet.AircraftClass::Mission_Patrol();
		Check("2, no locomotor: 3", jet.MissionStatus == 3);
		jet.Locomotor = &t.Loco;
	}

	// The spot taken by a foot standing on it: 0 from 2 and from 4.
	FakeUnit blocker;
	Place(blocker, Centre(8, 7));
	DynamicVectorClass<FootClass *> & feet = FootClass::Array;
	bool const listed = feet.FindItemIndex(&blocker) >= 0;
	if (!listed) {
		feet.AddItem(&blocker);
	}
	jet.MissionStatus = 2;
	CheckIs("2, spot taken: 1", jet.AircraftClass::Mission_Patrol(), 1);
	Check("2, spot taken: 0", jet.MissionStatus == 0);
	jet.MissionStatus = 4;
	CheckIs("4, spot taken: 1", jet.AircraftClass::Mission_Patrol(), 1);
	Check("4, spot taken: 0", jet.MissionStatus == 0);
	// The blocker leaves the map (limbo): the spot is free again.
	blocker.InLimbo = true;
	// 4, moving to a free spot: stays 4; not moving: 3.
	jet.MissionStatus = 4;
	jet.AircraftClass::Mission_Patrol();
	Check("4, free: stays 4", jet.MissionStatus == 4);
	t.Loco.Moving = false;
	jet.AircraftClass::Mission_Patrol();
	Check("4, not moving: 3", jet.MissionStatus == 3);
	if (!listed) {
		feet.RemoveItem(feet.FindItemIndex(&blocker));
	}
}

void TestPath()
{
	Things t;
	Patroller & jet = t.Jet;
	WaypointPathClass empty(99); // belongs to no slot
	t.House.PlanningPaths[0] = &empty;
	t.Loco.Moving = true;

	// Destination 3 cells away (more than 256 leptons in X and Y): the path
	// is kept.
	jet.Destination = &t.Spot;
	jet.PlanningPathIdx = 0;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Patrol();
	Check("path, far: kept", jet.PlanningPathIdx == 0 && jet.MissionStatus == 4);
	// 255 leptons away in X and Y (180, 180: 254.55, truncated 254): the
	// next waypoint clicked; there is none, so the path is forgotten.
	t.Spot.Location = CoordStruct{jet.Location.X + 180, jet.Location.Y - 180, 0};
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Patrol();
	Check("path, near: the next waypoint (none): forgotten", jet.PlanningPathIdx == -1 && jet.WaypointIndex == 0);
	// 256 leptons straight east: not near.
	t.Spot.Location = CoordStruct{jet.Location.X + 256, jet.Location.Y, 0};
	jet.PlanningPathIdx = 0;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Patrol();
	Check("path, 256 away: kept", jet.PlanningPathIdx == 0);
	// No destination: clicked.
	jet.Destination = nullptr;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Patrol();
	Check("path, no destination: clicked", jet.PlanningPathIdx == -1);
	// FIX AircraftPatrolNoPath: a missing path: nothing (the executable
	// calls into it).
	if constexpr (Fixes::Enabled) {
		t.House.PlanningPaths[1] = nullptr;
		jet.PlanningPathIdx = 1;
		jet.MissionStatus = 2;
		jet.AircraftClass::Mission_Patrol();
		Check("path, missing: kept", jet.PlanningPathIdx == 1 && jet.MissionStatus == 4);
	}
	jet.PlanningPathIdx = -1;
}

void TestTeam()
{
	Things t;
	Patroller & jet = t.Jet;
	TeamClass team;
	jet.Team = &team;
	jet.Destination = &t.Spot;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Patrol();
	Check("0, team: told the destination", team.QueuedFocus == &t.Spot && team.Focus == &t.Spot
		&& jet.MissionStatus == 1);
	jet.Team = nullptr;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World w;
	world = &w;
	TestStart();
	TestFlying();
	TestPath();
	TestTeam();
	if (failures == 0) {
		std::printf("w18l_aircraftpatrol: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
