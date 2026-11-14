// VERIFIES 0x65E850
// Reinforcements::Create_Air_Reinforcement (wave 15a; the seam 0x65E850
// AirstrikeClass::Launch called is replaced), on the wave 10a ground with
// the visible area narrowed to {0, 0, 6, 4} as in w13m_mapedge_test, so that
// each edge answers a cell of its own. Expected values by hand from the
// disassembly. The place an aircraft comes onto the map is asked of the map
// the same way first (MapClass::PickCellOnEdge 0x4AA440 and NearByLocation
// 0x56DC20, converted and pinned elsewhere: Winged, the zero cell as start
// and fallback, validated, zone 0) from the scenario generator, which is put
// back before the call so the function draws the same numbers. The types
// hand out the test's objects; the aircraft record what they are asked, in
// order.
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "airstrike/airstrikeclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "scenario/scenarioclass.h"
#include "team/reinforcements.h"

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

using namespace W12n;

namespace {

World * world = nullptr;

// What the aircraft were asked, in order ("A queue", "A unlimbo", ...).
std::vector<std::string> Events;

// An aircraft that records the calls the function makes on it.
struct Jet : FakeAircraft
{
	explicit Jet(char const * name) : Name(name) {}
	~Jet() override { Events.push_back(Name + " deleted"); }
	void QueueMission(Mission mission, bool start) override
	{
		Events.push_back(Name + " queue");
		LastQueued = mission;
		LastQueueStart = start;
		FakeAircraft::QueueMission(mission, start);
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		Events.push_back(Name + " destination");
		LastDestinationUnknown = unknown;
		FakeAircraft::SetDestination(destination, unknown);
	}
	void SetTarget(AbstractClass * target) override
	{
		Events.push_back(Name + " target");
		FakeAircraft::SetTarget(target);
	}
	bool Unlimbo(CoordStruct const & coords, DirType facing) override
	{
		Events.push_back(Name + " unlimbo");
		ScenarioInitAtUnlimbo = Unsorted::ScenarioInit;
		return FakeAircraft::Unlimbo(coords, facing);
	}
	bool NextMission() override
	{
		Events.push_back(Name + " next");
		return FakeAircraft::NextMission();
	}

	std::string Name;
	Mission LastQueued = Mission::None;
	bool LastQueueStart = true;
	bool LastDestinationUnknown = false;
	int ScenarioInitAtUnlimbo = -1;
};

// An aircraft type whose CreateObject (slot 35) hands out the test's
// objects in turn, then null; the owner and ScenarioInit at each call kept.
struct Hangar : AircraftTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		ScenarioInits.push_back(Unsorted::ScenarioInit);
		return Next < Objects.size() ? Objects[Next++] : nullptr;
	}
	std::vector<ObjectClass *> Objects;
	std::size_t Next = 0;
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
	std::vector<int> ScenarioInits;
};

// The same for the passengers' infantry type.
struct Barracks : InfantryTypeClass
{
	ObjectClass * CreateObject(HouseClass * owner) override
	{
		++Asked;
		LastOwner = owner;
		return Next < Objects.size() ? Objects[Next++] : nullptr;
	}
	std::vector<ObjectClass *> Objects;
	std::size_t Next = 0;
	int Asked = 0;
	HouseClass * LastOwner = nullptr;
};

// The cell the function should put an aircraft at for `edge`, asked of the
// map from the generator as it stands, which is put back afterwards.
CoordStruct Expected(int edge)
{
	Randomizer const saved = ScenarioClass::Instance->Random;
	CellStruct const none{InitialValues::g_b04c38, InitialValues::g_b04c3a};
	CellStruct buffer{0, 0};
	CellStruct const at = *MapClass::Instance.PickCellOnEdge(&buffer, edge, none, none, 4, true, MovementZone::Normal);
	CellStruct near{0, 0};
	CellStruct const anywhere{0, 0};
	CellStruct const place = *MapClass::Instance.NearByLocation(near, at, 4, -1, MovementZone::Normal, false, 1, 1,
		false, false, false, true, anywhere, false, false);
	ScenarioClass::Instance->Random = saved;
	return Centre(place.X, place.Y);
}

bool Same(CoordStruct const & a, CoordStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
}

bool Has(std::vector<std::string> const & events, std::vector<std::string> const & wanted)
{
	return events == wanted;
}

struct Setup
{
	Setup()
	{
		world->Reset();
		savedRect = MapClass::Instance.VisibleRect;
		MapClass::Instance.VisibleRect = RectangleStruct{0, 0, 6, 4};
		house.Type = &country;
		house.ArrayIndex = 0;
		Events.clear();
	}
	~Setup()
	{
		MapClass::Instance.VisibleRect = savedRect;
		Events.clear();
	}
	RectangleStruct savedRect{};
	HouseTypeClass country;
	HouseClass house;
	Hangar hangar;
	AircraftTypeClass * types[3] = {nullptr, nullptr, &hangar};
	LentArray<AircraftTypeClass *> lent{AircraftTypeClass::Array, types, 3};
};

void TestFlight()
{
	Setup setup;
	setup.house.StartingEdge = 1; // east
	Jet * const a = new Jet("A");
	Jet * const b = new Jet("B");
	setup.hangar.Objects = {a, b};
	AirstrikeClass strike;
	FakeTechno target(AbstractType::Unit);
	FakeTechno destination(AbstractType::Unit);
	CoordStruct const where = Expected(1);
	int const before = Unsorted::ScenarioInit;

	int const made = Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 2, Mission::Attack, &target,
		&destination, -1, 3, &strike);
	Check("flight: two made", made == 2 && setup.hangar.Asked == 2 && setup.hangar.LastOwner == &setup.house);
	Check("flight: made under ScenarioInit, put back", setup.hangar.ScenarioInits.size() == 2
		&& setup.hangar.ScenarioInits[0] == before + 1 && setup.hangar.ScenarioInits[1] == before + 1
		&& Unsorted::ScenarioInit == before);
	Check("flight: each to the head of the air strike's flight", strike.FirstObject == b && b->NextTeamMember == a
		&& a->NextTeamMember == nullptr);
	Check("flight: joined and spawned", a->Airstrike == &strike && b->Airstrike == &strike && a->Spawned
		&& b->Spawned);
	Check("flight: the order of the calls", Has(Events, {"A queue", "A destination", "A target", "A unlimbo",
		"A next", "B queue", "B destination", "B target", "B unlimbo", "B next"}));
	Check("flight: the mission queued, not started, then started", a->LastQueued == Mission::Attack
		&& !a->LastQueueStart && a->CurrentMission == Mission::Attack && a->QueuedMission == Mission::None);
	Check("flight: the destination (true) and the target", a->LastDestinationSet == &destination
		&& a->LastDestinationUnknown && a->LastTargetSet == &target && b->LastTargetSet == &target);
	Check("flight: onto the map at the east edge's place, facing north, under ScenarioInit",
		Same(a->LastUnlimboCoords, where) && Same(b->LastUnlimboCoords, where)
		&& a->LastUnlimboFacing == static_cast<DirType>(0) && a->ScenarioInitAtUnlimbo == before + 1);
	Check("flight: the passenger type -1, none taken", !a->HasPassengers && !b->HasPassengers);

	strike.FirstObject = nullptr;
	delete a;
	delete b;
}

void TestEdges()
{
	// StartingEdge out of range: the house's Edge (GetEdge); west here.
	{
		Setup setup;
		setup.house.StartingEdge = 4;
		setup.house.Edge = 3;
		Jet * const a = new Jet("A");
		setup.hangar.Objects = {a};
		CoordStruct const west = Expected(3);
		int const made = Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 1, Mission::Guard, nullptr,
			nullptr, -1, 0, nullptr);
		Check("edge: StartingEdge 4, the house's edge (west)", made == 1 && Same(a->LastUnlimboCoords, west));
		Check("edge: no target, destination or air strike", Has(Events, {"A queue", "A unlimbo", "A next"})
			&& a->Airstrike == nullptr && a->CurrentMission == Mission::Guard);
		delete a;
	}
	// StartingEdge -1 and a house edge out of range too: north.
	{
		Setup setup;
		setup.house.StartingEdge = -1;
		setup.house.Edge = 9;
		Jet * const a = new Jet("A");
		setup.hangar.Objects = {a};
		CoordStruct const north = Expected(0);
		Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 1, Mission::Guard, nullptr, nullptr, -1, 0,
			nullptr);
		Check("edge: StartingEdge -1, edge 9: north", Same(a->LastUnlimboCoords, north));
		delete a;
	}
	// The narrowed ground tells the edges apart.
	{
		Setup setup;
		Check("edge: the ground tells east from west", !Same(Expected(1), Expected(3)));
	}
}

void TestShortfalls()
{
	// Nothing asked for: nothing made.
	{
		Setup setup;
		Jet * const a = new Jet("A");
		setup.hangar.Objects = {a};
		int const made = Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 0, Mission::Attack, nullptr,
			nullptr, -1, 0, nullptr);
		Check("count 0: none made, the type not asked", made == 0 && setup.hangar.Asked == 0 && Events.empty());
		delete a;
	}
	// The type makes one and then none: the count so far.
	{
		Setup setup;
		Jet * const a = new Jet("A");
		setup.hangar.Objects = {a};
		int const before = Unsorted::ScenarioInit;
		int const made = Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 4, Mission::Attack, nullptr,
			nullptr, -1, 0, nullptr);
		Check("none made: the count so far", made == 1 && setup.hangar.Asked == 2 && Unsorted::ScenarioInit == before);
		delete a;
	}
	// The second cannot come onto the map: deleted, and the answer is one
	// less than the count so far (quirk kept).
	{
		Setup setup;
		AirstrikeClass strike;
		Jet * const a = new Jet("A");
		Jet * const b = new Jet("B");
		b->UnlimboResult = false;
		setup.hangar.Objects = {a, b};
		int const before = Unsorted::ScenarioInit;
		int const made = Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 3, Mission::Attack, nullptr,
			nullptr, -1, 0, &strike);
		Check("not on the map: one less than those before", made == 0 && setup.hangar.Asked == 2);
		Check("not on the map: deleted, not started, ScenarioInit put back", Has(Events, {"A queue", "A unlimbo",
			"A next", "B queue", "B unlimbo", "B deleted"}) && Unsorted::ScenarioInit == before);
		// The flight still names it: it was threaded before the attempt.
		Check("not on the map: it had joined the flight", strike.FirstObject == static_cast<FootClass *>(b));
		strike.FirstObject = nullptr;
		delete a;
	}
}

void TestPassengers()
{
	Barracks barracks;
	InfantryTypeClass * infantryTypes[2] = {nullptr, &barracks};
	LentArray<InfantryTypeClass *> lentInfantry(InfantryTypeClass::Array, infantryTypes, 2);

	// Three asked for, the type makes one, none, one: two aboard, each
	// taken off the map (and again by AddPassenger), the last on top.
	{
		Setup setup;
		Jet * const a = new Jet("A");
		setup.hangar.Objects = {a};
		FakeInfantry * const first = new FakeInfantry();
		FakeInfantry * const second = new FakeInfantry();
		barracks.Objects = {first, nullptr, second};
		int const made = Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 1, Mission::Attack, nullptr,
			nullptr, 1, 3, nullptr);
		Check("passengers: the aircraft made", made == 1 && a->HasPassengers);
		Check("passengers: the type asked three times for the house", barracks.Asked == 3
			&& barracks.LastOwner == &setup.house);
		Check("passengers: two aboard, the last made first", a->Passengers.NumPassengers == 2
			&& a->Passengers.FirstPassenger == second && second->NextObject == first);
		Check("passengers: each taken off the map twice", first->Limbos == 2 && second->Limbos == 2);
		Check("passengers: taken before the mission starts", Has(Events, {"A queue", "A unlimbo", "A next"}));
		a->Passengers.FirstPassenger = nullptr;
		a->Passengers.NumPassengers = 0;
		delete a;
		delete first;
		delete second;
		barracks.Asked = 0;
		barracks.Next = 0;
		barracks.Objects.clear();
	}
	// No entry at the index: marked all the same, nobody aboard.
	{
		Setup setup;
		Jet * const a = new Jet("A");
		setup.hangar.Objects = {a};
		Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 1, Mission::Attack, nullptr, nullptr, 0, 2,
			nullptr);
		Check("passengers: no type, marked, none aboard", a->HasPassengers && a->Passengers.NumPassengers == 0
			&& barracks.Asked == 0);
		delete a;
	}
	// No passenger count, or the type -1: not marked, the type not asked.
	{
		Setup setup;
		Jet * const a = new Jet("A");
		Jet * const b = new Jet("B");
		setup.hangar.Objects = {a};
		Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 1, Mission::Attack, nullptr, nullptr, 1, 0,
			nullptr);
		setup.hangar.Objects = {b};
		setup.hangar.Next = 0;
		Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 1, Mission::Attack, nullptr, nullptr, -1, 2,
			nullptr);
		Check("passengers: count 0 or type -1, not marked", !a->HasPassengers && !b->HasPassengers
			&& barracks.Asked == 0);
		delete a;
		delete b;
	}
	// Not an aircraft (a foot of another kind made by the type): no
	// passengers whatever was asked; still joined to the flight.
	{
		Setup setup;
		AirstrikeClass strike;
		FakeFoot * const lander = new FakeFoot(AbstractType::Unit);
		setup.hangar.Objects = {lander};
		int const made = Reinforcements::Create_Air_Reinforcement(&setup.house, 2, 1, Mission::Attack, nullptr,
			nullptr, 1, 2, &strike);
		Check("not an aircraft: made, no passengers asked", made == 1 && barracks.Asked == 0
			&& strike.FirstObject == lander && lander->Spawned && lander->Unlimbos == 1);
		strike.FirstObject = nullptr;
		delete lander;
	}
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft and infantry types die announcing themselves to the rules (0x41CFE0, 0x524D70)
	static World theWorld;
	world = &theWorld;
	TestFlight();
	TestEdges();
	TestShortfalls();
	TestPassengers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
