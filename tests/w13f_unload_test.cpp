// VERIFIES 0x4151E0
// VERIFIES 0x41BBD0
// An aircraft putting its passengers down (wave 13a): the unload mission
// step by step, and the dock an aircraft heads for, on the wave 10a
// ground. Expected values by hand from the disassembly; the mission's
// delay is predicted with a copy of the scenario's generator. FootClass's
// dock search (0x4DF040, converted in wave 13b) runs and asks the
// aircraft's slot 331, which the test answers and records; the landing
// question (slot 340, 0x4DDC60) is answered and recorded by the aircraft
// (both FootClass bodies are pinned in w13l_footguard_test). Joining a
// team runs the converted TeamClass code on a team the test sets up (as
// in w12t_teammembers_test).
#include "w13f_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "team/taskforceclass.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// Whether `object` stands in the cell under it (the cell's object list).
bool InCell(ObjectClass const * object)
{
	CellClass const * const cell = &world->At(object->Location.X / 256, object->Location.Y / 256);
	for (ObjectClass const * here = cell->FirstObject; here != nullptr; here = here->NextObject) {
		if (here == object) {
			return true;
		}
	}
	return false;
}

// An aircraft that records the passengers it lets out (answering
// KickAnswer, noting whether it stood in its cell then) and its marks.
// What slot 340 answers, and the destinations it was asked about.
struct LandAnswers
{
	bool Clear = true;
	std::vector<AbstractClass *> Asked;
};

// What slot 331 answers for each type FootClass's dock search asks about,
// and what it was asked.
struct DockAnswers
{
	BuildingClass * Answer = nullptr;
	int Distance = 0;
	int Asks = 0;
	BuildingTypeClass * LastType = nullptr;
	int LastSecond = -1;
	int LastThird = -1;
};

struct Lifter : Plane
{
	bool IsLandZoneClear(AbstractClass * destination) override
	{
		Land.Asked.push_back(destination);
		return Land.Clear;
	}
	BuildingClass * FindCloserDockBuilding(BuildingTypeClass * type, int second, int third, int * distance) const override
	{
		++Docks.Asks;
		Docks.LastType = type;
		Docks.LastSecond = second;
		Docks.LastThird = third;
		*distance = Docks.Distance;
		return Docks.Answer;
	}
	int KickOutUnit(TechnoClass * techno, CellStruct cell) override
	{
		Kicked.push_back(techno);
		LastKickCell = cell;
		OnCellAtKick = InCell(this);
		return KickAnswer;
	}
	bool Mark(MarkType mark) override
	{
		Marks.push_back(mark);
		return true;
	}
	int KickAnswer = 1;
	std::vector<TechnoClass *> Kicked;
	CellStruct LastKickCell{};
	bool OnCellAtKick = false;
	std::vector<MarkType> Marks;
	LandAnswers Land;
	mutable DockAnswers Docks;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	UnitTypeClass RiderType;
	Lifter Jet;
	Passenger Rider;
	Passenger Second;
	Motor Loco;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Type.FlightLevel = 1500;
		Jet.Type = &Type;
		Jet.Owner = &House;
		Jet.CurrentMission = Mission::Unload;
		for (Passenger * rider : {&Rider, &Second}) {
			rider->Type = &RiderType;
			rider->Owner = &House;
			rider->IsAlive = true;
			rider->Health = 100;
			rider->InLimbo = false;
			rider->RecruitableA = true;
			rider->RecruitableB = true;
			rider->CurrentMission = Mission::None;
			rider->Location = Centre(5, 5);
		}
	}
	~Things()
	{
		Jet.Locomotor = nullptr;
		Jet.Destination = nullptr;
		Jet.Team = nullptr;
		Jet.DockNowHeadingTo = nullptr;
		Jet.Passengers.FirstPassenger = nullptr;
		Jet.Passengers.NumPassengers = 0;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		for (Passenger * rider : {&Rider, &Second}) {
			rider->Team = nullptr;
			rider->NextTeamMember = nullptr;
			rider->NextObject = nullptr;
			rider->Type = nullptr;
			rider->Owner = nullptr;
		}
	}
	// One passenger on board, or two.
	void Board(bool two)
	{
		Jet.Passengers.FirstPassenger = &Rider;
		Rider.NextObject = two ? &Second : nullptr;
		Second.NextObject = nullptr;
		Jet.Passengers.NumPassengers = two ? 2 : 1;
	}
};

// The generator's next draw from 0 to 2.
int NextDraw()
{
	Randomizer copy = ScenarioClass::Instance->Random;
	return copy.RandomRanged(0, 2);
}

void TestDock()
{
	Things t;
	Lifter & jet = t.Jet;
	FakeBuilding pad;
	FakeBuilding other;
	DockAnswers & seam = jet.Docks;
	BuildingTypeClass padType;
	DynamicVectorClass<BuildingTypeClass *> & docks = t.Type.Dock;
	docks.AddItem(&padType);
	// Not AirportBound: FootClass's search, its second argument 0.
	seam.Answer = &pad;
	Check("dock: the search's answer", jet.TryNearestDockBuilding(&docks, 5, 7) == &pad);
	Check("dock: asked with 0 for the second", seam.Asks == 1 && seam.LastType == &padType
		&& seam.LastSecond == 0 && seam.LastThird == 7);
	Check("dock: kept as the one it heads for", jet.DockNowHeadingTo == &pad && jet.Sends.empty());
	// AirportBound with a dock that lets it in: that dock, no search.
	t.Type.AirportBound = true;
	seam.Answer = &other;
	jet.SendAnswer = RadioCommand::AnswerPositive;
	Check("dock, airport: the one it heads for", jet.TryNearestDockBuilding(&docks, 0, 0) == &pad);
	Check("dock, airport: asked QueryCanEnter", jet.Sends.size() == 1 && jet.Sends[0] == RadioCommand::QueryCanEnter
		&& jet.LastSendTarget == &pad && seam.Asks == 1);
	// A dock that refuses: forgotten, the search's answer instead.
	jet.SendAnswer = RadioCommand::AnswerNegative;
	Check("dock, airport, refused: the search's", jet.TryNearestDockBuilding(&docks, 0, 0) == &other
		&& jet.DockNowHeadingTo == &other && seam.Asks == 2 && jet.Sends.size() == 2);
	// No dock: the search, nothing asked.
	jet.DockNowHeadingTo = nullptr;
	seam.Answer = nullptr;
	Check("dock, airport, none: the search's (none)", jet.TryNearestDockBuilding(&docks, 0, 0) == nullptr
		&& jet.DockNowHeadingTo == nullptr && seam.Asks == 3 && jet.Sends.size() == 2);
	t.Type.AirportBound = false;
	docks.Clear();
}

void TestSteps()
{
	Things t;
	Lifter & jet = t.Jet;
	Place(jet, Centre(5, 5, 0));
	MissionControlClass & control = MissionControlClass::Array[static_cast<int>(Mission::Unload)];
	double const savedRate = control.Rate;
	control.Rate = 0.5; // 450 frames
	LandAnswers & land = jet.Land;

	// 4: back to 0, answer 1.
	jet.MissionStatus = 4;
	CheckIs("4: answer 1", jet.AircraftClass::Mission_Unload(), 1);
	CheckIs("4: back to 0", jet.MissionStatus, 0);
	// Out of range: the delay.
	jet.MissionStatus = 9;
	int draw = NextDraw();
	CheckIs("9: the delay", jet.AircraftClass::Mission_Unload(), 450 + draw);
	CheckIs("9: left alone", jet.MissionStatus, 9);

	// 2: waits for the locomotor to stop (answer 1).
	jet.Locomotor = &t.Loco;
	t.Loco.Moving = true;
	jet.MissionStatus = 2;
	CheckIs("2, moving: answer 1", jet.AircraftClass::Mission_Unload(), 1);
	CheckIs("2, moving: stays", jet.MissionStatus, 2);
	t.Loco.Moving = false;
	jet.AircraftClass::Mission_Unload();
	CheckIs("2, stopped: 3", jet.MissionStatus, 3);
	// FIX AircraftUnloadNoLocomotor: no locomotor counts as stopped (the
	// executable raises E_POINTER).
	if constexpr (Fixes::Enabled) {
		jet.Locomotor = nullptr;
		jet.MissionStatus = 2;
		jet.AircraftClass::Mission_Unload();
		CheckIs("2, no locomotor: 3", jet.MissionStatus, 3);
	}

	// 1: moving and the destination still fine: stays; the delay.
	FakeObject zone;
	Place(zone, Centre(9, 9));
	jet.Destination = &zone;
	jet.Locomotor = &t.Loco;
	t.Loco.Moving = true;
	jet.MissionStatus = 1;
	draw = NextDraw();
	CheckIs("1, moving: the delay", jet.AircraftClass::Mission_Unload(), 450 + draw);
	Check("1, moving: stays, the destination asked", jet.MissionStatus == 1 && land.Asked.size() == 1 && land.Asked[0] == &zone);
	// Stopped: 2; and a destination no longer fine overrides that: 0.
	t.Loco.Moving = false;
	jet.AircraftClass::Mission_Unload();
	CheckIs("1, stopped: 2", jet.MissionStatus, 2);
	jet.MissionStatus = 1;
	land.Clear = false;
	jet.AircraftClass::Mission_Unload();
	CheckIs("1, stopped, not clear: 0", jet.MissionStatus, 0);
	jet.MissionStatus = 1;
	t.Loco.Moving = true;
	jet.AircraftClass::Mission_Unload();
	CheckIs("1, moving, not clear: 0", jet.MissionStatus, 0);
	land.Clear = true;
	jet.Locomotor = nullptr;
	jet.Destination = nullptr;
	control.Rate = savedRate;
}

void TestArrive()
{
	Things t;
	Lifter & jet = t.Jet;
	Place(jet, Centre(5, 5, 0));
	LandAnswers & land = jet.Land;
	AircraftClass * aircraft[1] = {&jet};
	LentArray<AircraftClass *> lentAircraft(AircraftClass::Array, aircraft, 1);
	FootClass * feet[1] = {&jet};
	LentArray<FootClass *> lentFeet(FootClass::Array, feet, 1);
	CellClass * const under = &world->At(5, 5);

	// On the ground, level, no destination: 3.
	jet.Height = 0;
	jet.PitchAngle = 0.0f;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Unload();
	CheckIs("0, landed: 3", jet.MissionStatus, 3);
	// A NaN pitch counts as level (fcomp's C3).
	jet.PitchAngle = std::numeric_limits<float>::quiet_NaN();
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Unload();
	CheckIs("0, NaN pitch: 3", jet.MissionStatus, 3);
	// Pitched, no destination, no Dropship: 2.
	jet.PitchAngle = 0.25f;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Unload();
	CheckIs("0, pitched: 2", jet.MissionStatus, 2);
	jet.PitchAngle = 0.0f;
	// Landed on its destination's coordinates: 3; elsewhere it goes on.
	FakeObject spot;
	Place(spot, jet.Location);
	jet.Destination = &spot;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Unload();
	Check("0, on the destination: 3, the zone not asked", jet.MissionStatus == 3 && land.Asked.empty());
	Place(spot, Centre(5, 5, 8));
	jet.MissionStatus = 0;
	land.Clear = false;
	jet.AircraftClass::Mission_Unload();
	// Not clear, height 0 against the flight level 1500: 4.
	Check("0, off the destination, not clear, low: 4", jet.MissionStatus == 4 && land.Asked.size() == 1
		&& land.Asked[0] == &spot);
	jet.Height = 1500;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Unload();
	CheckIs("0, not clear, at the flight level: 1", jet.MissionStatus, 1);
	land.Clear = true;
	jet.Destination = nullptr;

	// A Dropship in the air without a destination: a dock, or a spot near
	// one (alone: the cell under it).
	{
		DockAnswers & docks = jet.Docks;
		BuildingTypeClass padType;
		t.Type.Dock.AddItem(&padType);
		FakeBuilding pad;
		docks.Answer = &pad;
		t.Type.IsDropship = true;
		jet.Height = 400;
		jet.MissionStatus = 0;
		jet.AircraftClass::Mission_Unload();
		Check("0, Dropship: to the dock", jet.DestinationsSet == 1 && jet.LastDestinationSet == &pad
			&& docks.LastType == &padType && docks.LastSecond == 0 && docks.LastThird == 0 && jet.MissionStatus == 0);
		docks.Answer = nullptr;
		jet.DockNowHeadingTo = nullptr;
		jet.AircraftClass::Mission_Unload();
		Check("0, Dropship, no dock: the spot near one", jet.DestinationsSet == 2 && jet.LastDestinationSet == under);
		// On the ground (pitched, so not landed): no dock search; 2.
		jet.Height = 0;
		jet.PitchAngle = 0.25f;
		jet.AircraftClass::Mission_Unload();
		Check("0, Dropship on the ground: 2", jet.MissionStatus == 2 && docks.Asks == 2);
		jet.PitchAngle = 0.0f;
		t.Type.IsDropship = false;
		jet.DockNowHeadingTo = nullptr;
		t.Type.Dock.Clear();
	}

	// Clear: the scenario's waypoint 700, its team told.
	ScenarioClass & scenario = *ScenarioClass::Instance;
	CellStruct const saved700 = scenario.Waypoints[700];
	CellStruct const saved5 = scenario.Waypoints[5];
	scenario.Waypoints[700] = CellStruct{8, 3};
	scenario.Waypoints[5] = CellStruct{6, 6};
	jet.Height = 1500;
	Place(spot, Centre(9, 9));
	jet.Destination = &spot;
	jet.DestinationsSet = 0;
	jet.MissionStatus = 0;
	land.Asked.clear();
	jet.AircraftClass::Mission_Unload();
	// Good_Landing_Spot: the cell itself (landing allowed, nobody on it).
	Check("0, clear: waypoint 700", jet.DestinationsSet == 1 && jet.LastDestinationSet == &world->At(8, 3)
		&& jet.MissionStatus == 0);
	Check("0, clear: asked for the destination, then the spot", land.Asked.size() == 2 && land.Asked[0] == &spot
		&& land.Asked[1] == &world->At(8, 3));
	TeamClass own;
	jet.Team = &own;
	jet.AircraftClass::Mission_Unload();
	Check("0, clear, in a team: the team's mission target is the destination", own.QueuedFocus == &spot
		&& own.Focus == &spot && jet.LastDestinationSet == &world->At(8, 3));
	// The first passenger in a team whose type has a waypoint: there; the
	// aircraft's team not told.
	TeamTypeClass riderTeamType;
	riderTeamType.Waypoint = 5;
	TeamClass riders;
	riders.Type = &riderTeamType;
	t.Board(false);
	t.Rider.Team = &riders;
	own.QueuedFocus = nullptr;
	own.Focus = nullptr;
	jet.AircraftClass::Mission_Unload();
	Check("0, clear, the passenger's team: its waypoint", jet.LastDestinationSet == &world->At(6, 6)
		&& own.QueuedFocus == nullptr);
	// That type without a waypoint (-1): the undefined team waypoint, the
	// cell 0,0 as the zero cell: waypoint 700.
	riderTeamType.Waypoint = -1;
	jet.AircraftClass::Mission_Unload();
	Check("0, clear, no team waypoint: waypoint 700", jet.LastDestinationSet == &world->At(8, 3)
		&& own.QueuedFocus == &spot);
	own.QueuedFocus = nullptr;
	own.Focus = nullptr;
	// A passenger team on the zero cell: waypoint 700.
	riderTeamType.Waypoint = 5;
	scenario.Waypoints[5] = CellStruct{InitialValues::g_889e68, InitialValues::g_889e6a};
	jet.AircraftClass::Mission_Unload();
	Check("0, clear, team waypoint the zero cell: waypoint 700", jet.LastDestinationSet == &world->At(8, 3)
		&& own.QueuedFocus == &spot);
	t.Rider.Team = nullptr;
	jet.Team = nullptr;
	jet.Destination = nullptr;
	scenario.Waypoints[700] = saved700;
	scenario.Waypoints[5] = saved5;
}

void TestPutDown()
{
	Things t;
	Lifter & jet = t.Jet;
	Place(jet, Centre(5, 5, 0));
	LentLocomotor lent(jet); // the executable asks its layer when it leaves its cell
	t.Type.AllowCellContent = true;
	CellStruct const none{InitialValues::g_889e68, InitialValues::g_889e6a};

	// Tethered: nothing.
	jet.MissionStatus = 3;
	jet.IsTether = true;
	jet.AircraftClass::Mission_Unload();
	Check("3, tethered: nothing", jet.EnterIdles == 0 && jet.Kicked.empty() && jet.MissionStatus == 3);
	jet.IsTether = false;
	// Nobody on board: idle.
	jet.AircraftClass::Mission_Unload();
	Check("3, empty: idle (false, true)", jet.EnterIdles == 1 && !jet.LastEnterIdleInitial && jet.LastEnterIdleUnused);
	// A Carryall: lifted off its cells around the drop (FIX
	// AircraftCargoNone: no cargo in the list here, so the drop does
	// nothing; the executable writes through the null cargo). FIX
	// AircraftUnloadNoPassenger: a count without a list: nothing (the
	// executable kicks out the null).
	if constexpr (Fixes::Enabled) {
		t.Type.Carryall = true;
		jet.Passengers.NumPassengers = 1;
		jet.AircraftClass::Mission_Unload();
		Check("3, Carryall: Up, the drop, Down", jet.Marks.size() == 2 && jet.Marks[0] == MarkType::Up
			&& jet.Marks[1] == MarkType::Down && jet.Kicked.empty() && jet.EnterIdles == 1);
		t.Type.Carryall = false;
		jet.AircraftClass::Mission_Unload();
		Check("3, count without a list: nothing", jet.Kicked.empty() && jet.EnterIdles == 1 && jet.Marks.size() == 2);
	}

	// One passenger let out: off its cell meanwhile, back after; no team.
	t.Board(false);
	t.Rider.IsOnCarryall = true;
	jet.AircraftClass::Mission_Unload();
	Check("3, let out: the first passenger, at the zero cell", jet.Kicked.size() == 1 && jet.Kicked[0] == &t.Rider
		&& jet.LastKickCell.X == none.X && jet.LastKickCell.Y == none.Y);
	Check("3, let out: off the cell meanwhile, on it after", !jet.OnCellAtKick && InCell(&jet));
	Check("3, let out: no longer on a Carryall; off the list; idle", !t.Rider.IsOnCarryall
		&& jet.Passengers.NumPassengers == 0 && jet.Passengers.FirstPassenger == nullptr && jet.EnterIdles == 2);

	// Not let out: still on a Carryall, off the list all the same.
	t.Board(true);
	t.Rider.IsOnCarryall = true;
	jet.KickAnswer = 0;
	jet.AircraftClass::Mission_Unload();
	Check("3, refused: still on a Carryall, off the list", t.Rider.IsOnCarryall && jet.Passengers.NumPassengers == 1
		&& jet.Passengers.FirstPassenger == &t.Second && jet.EnterIdles == 2);
	jet.KickAnswer = 1;

	// The passenger of a team joins the aircraft's team (of higher
	// priority; it leaves its own first).
	TaskForceClass force;
	force.CountEntries = 1;
	force.Entries[0] = TaskForceEntryStruct{1, &t.RiderType};
	TeamTypeClass highType;
	highType.Priority = 5;
	highType.TaskForce = &force;
	TeamTypeClass lowType;
	lowType.Priority = 1;
	TeamClass high;
	high.Type = &highType;
	high.Owner = &t.House;
	high.SpawnCell = &world->At(2, 2); // no centre to compute (CalcCenter wants a script)
	TeamClass low;
	low.Type = &lowType;
	low.Owner = &t.House;
	low.FirstUnit = &t.Second;
	low.TotalObjects = 1;
	t.Second.Team = &low;
	t.Second.IsOnCarryall = false;
	jet.Team = &high;
	jet.AircraftClass::Mission_Unload();
	Check("3, a team's passenger: joins the aircraft's team", t.Second.Team == &high && high.FirstUnit == &t.Second
		&& low.FirstUnit == nullptr && high.TotalObjects == 1);
	Check("3, the last one: idle", jet.Passengers.NumPassengers == 0 && jet.EnterIdles == 3);
	high.FirstUnit = nullptr;
	t.Second.Team = nullptr;
	t.Second.NextTeamMember = nullptr;

	// FIX AircraftUnloadNoTeam: an aircraft without a team adds nobody (the
	// executable calls through the null team).
	if constexpr (Fixes::Enabled) {
		t.Board(false);
		low.FirstUnit = &t.Rider;
		low.TotalObjects = 1;
		t.Rider.Team = &low;
		jet.Team = nullptr;
		jet.AircraftClass::Mission_Unload();
		Check("3, no team of its own: the passenger stays in its team", t.Rider.Team == &low && low.FirstUnit == &t.Rider);
		low.FirstUnit = nullptr;
		t.Rider.Team = nullptr;
	}
	CellStruct const under{5, 5};
	MapClass::Instance.RemoveContentAt(&under, &jet);
	Check("3: off the cell again at the end", !InCell(&jet));
	t.Type.AllowCellContent = false;
}

} // namespace

int main()
{
	RulesToTheEnd(); // aircraft, building and infantry types die announcing themselves to the rules (0x41CFE0, 0x45E580, 0x524D70)
	static World w;
	world = &w;
	TestDock();
	TestSteps();
	TestArrive();
	TestPutDown();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
