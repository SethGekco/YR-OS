// AircraftClass::Mission_Move and the Carryall's move mission step by step
// (wave 18, lower range), on the wave 10a ground with the wave 13a flight
// harness. Expected values by hand from the disassembly; the delay is
// predicted with a copy of the scenario's generator. The landing spot
// search (Good_Landing_Spot) and question (Is_Landing_Spot_Free) run their
// converted bodies: the landing question (slot 340) answers yes, so the
// spot is the destination itself, and a spot is free unless a foot on the
// map stands on it. ClickWaypoint runs too: an empty planning path gives no
// next waypoint, which forgets the path (PlanningPathIdx -1). The radio
// sends (slots 157, 158) and Mark (slot 73) are the test's recorders; the
// first radio contact (GetNthLink(0)) is set in RadioLinks.
// VERIFIES 0x4166C0
// VERIFIES 0x416D50
#include "w13f_common.h"
#include "w12a_typerules.h"
#include "w24l_standinlocomotor.h"

#include "game/globals.h"
#include "housetype/housetypeclass.h"
#include "map/waypointpathclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "team/teamclass.h"

#include <cstdio>
#include <map>
#include <vector>

using namespace W13f;

namespace {

World * world = nullptr;

// The moving aircraft: slot 288 and Mark recorded, the first-link sends
// answered from a script (AnswerPositive when not scripted), slot 340 yes.
struct Carrier : Plane
{
	Carrier()
	{
		LandZone = [this](AbstractClass * destination) {
			ZonesAsked.push_back(destination);
			return ZoneClear;
		};
	}
	void SetDestination(AbstractClass * destination, bool unknown) override
	{
		DestinationsAsked.push_back(destination);
		LastUnknown = unknown;
		Destination = destination;
	}
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		FirstLinkSends.push_back(command);
		auto const found = FirstLinkAnswers.find(command);
		return found == FirstLinkAnswers.end() ? RadioCommand::AnswerPositive : found->second;
	}
	bool Mark(MarkType mark) override
	{
		MarksDone.push_back(mark);
		return true;
	}
	std::vector<AbstractClass *> DestinationsAsked;
	bool LastUnknown = false;
	std::map<RadioCommand, RadioCommand> FirstLinkAnswers;
	std::vector<MarkType> MarksDone;
	std::vector<AbstractClass *> ZonesAsked;
	bool ZoneClear = true;
};

// A locomotor that notes where it was told to move and answers a status.
struct Mover : Motor
{
	void OPENYR_SYSTEM_CALL Move_To(CoordStruct to) override
	{
		++Moves;
		LastMove = to;
	}
	int OPENYR_SYSTEM_CALL Get_Status() override { return Status; }
	int Moves = 0;
	CoordStruct LastMove{};
	int Status = 0;
};

struct Things
{
	HouseTypeClass Country;
	HouseClass House;
	AircraftTypeClass Type;
	Carrier Jet;
	Mover Loco;
	FakeUnit Spot; // the destination
	LentLocomotor SpotLegs{Spot}; // the landing spot asks its destination
	TechnoClass * Links[1] = {nullptr};
	TechnoClass ** SavedLinks = nullptr;
	int SavedCapacity = 0;
	HouseClass * OldPlayer = nullptr;
	int OldMode = 0;
	Things()
	{
		House.Type = &Country;
		House.ArrayIndex = 0;
		Type.FlightLevel = 1500;
		Jet.Type = &Type;
		Jet.Owner = &House;
		Jet.CurrentMission = Mission::Move;
		Jet.Locomotor = &Loco;
		Place(Jet, Centre(5, 5, 600));
		Spot.Location = Centre(8, 7);
		Spot.Owner = &House;
		SavedLinks = Jet.RadioLinks.Items;
		SavedCapacity = Jet.RadioLinks.Capacity;
		Jet.RadioLinks.Items = Links;
		Jet.RadioLinks.Capacity = 1;
		OldPlayer = HouseClass::CurrentPlayer;
		HouseClass::CurrentPlayer = &House;
		OldMode = SessionClass::Instance.GameMode;
		SessionClass::Instance.GameMode = 1;
	}
	~Things()
	{
		Jet.RadioLinks.Items = SavedLinks;
		Jet.RadioLinks.Capacity = SavedCapacity;
		Jet.Locomotor = nullptr;
		Jet.Destination = nullptr;
		Jet.Team = nullptr;
		Jet.Type = nullptr;
		Jet.Owner = nullptr;
		Spot.Owner = nullptr;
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

struct RateGuard
{
	MissionControlClass & Control = MissionControlClass::Array[static_cast<int>(Mission::Move)];
	double Saved = Control.Rate;
	RateGuard() { Control.Rate = 0.5; } // 450 frames
	~RateGuard() { Control.Rate = Saved; }
};

void TestMoveStart()
{
	Things t;
	RateGuard rate;
	Carrier & jet = t.Jet;
	TeamClass team;
	jet.Team = &team;

	// 0 without a destination: idle, the delay.
	jet.MissionStatus = 0;
	int draw = NextDraw();
	CheckIs("move 0, none: the delay", jet.AircraftClass::Mission_Move(), 450 + draw);
	Check("move 0, none: idle (false, true), still 0", jet.EnterIdles == 1 && !jet.LastEnterIdleInitial
		&& jet.LastEnterIdleUnused && jet.MissionStatus == 0);
	// 0 with one: the landing spot (the destination itself), 1; the team is
	// not told.
	jet.Destination = &t.Spot;
	draw = NextDraw();
	CheckIs("move 0: the delay", jet.AircraftClass::Mission_Move(), 450 + draw);
	Check("move 0: the landing spot, with true", jet.DestinationsAsked == std::vector<AbstractClass *>{&t.Spot}
		&& jet.LastUnknown && jet.MissionStatus == 1 && jet.EnterIdles == 1);
	Check("move 0: the team not told", team.Focus == nullptr && team.QueuedFocus == nullptr);
	jet.Team = nullptr;
	// An unknown status: only the delay.
	jet.MissionStatus = 7;
	draw = NextDraw();
	CheckIs("move 7: the delay", jet.AircraftClass::Mission_Move(), 450 + draw);
	Check("move 7: nothing else", jet.MissionStatus == 7 && jet.EnterIdles == 1 && jet.DestinationsAsked.size() == 1);

	// 1: the locomotor moves to the destination's slot 19 coordinates; 2.
	jet.MissionStatus = 1;
	CheckIs("move 1: answers 1", jet.AircraftClass::Mission_Move(), 1);
	Check("move 1: moved there, 2", t.Loco.Moves == 1 && t.Loco.LastMove.X == t.Spot.Location.X
		&& t.Loco.LastMove.Y == t.Spot.Location.Y && jet.MissionStatus == 2);
	// FIX AircraftMoveNoLocomotor: without a locomotor not told, still 2
	// (the executable raises E_POINTER).
	if constexpr (Fixes::Enabled) {
		jet.MissionStatus = 1;
		jet.Locomotor = nullptr;
		jet.AircraftClass::Mission_Move();
		Check("move 1, no locomotor: 2", t.Loco.Moves == 1 && jet.MissionStatus == 2);
		jet.Locomotor = &t.Loco;
	}
	// 1 without a destination: idle, stays 1.
	jet.Destination = nullptr;
	jet.MissionStatus = 1;
	CheckIs("move 1, none: 1", jet.AircraftClass::Mission_Move(), 1);
	Check("move 1, none: idle", jet.EnterIdles == 2 && jet.MissionStatus == 1);
	// 3: idle once the locomotor stops.
	t.Loco.Moving = true;
	jet.MissionStatus = 3;
	CheckIs("move 3, moving: 1", jet.AircraftClass::Mission_Move(), 1);
	Check("move 3, moving: no idle", jet.EnterIdles == 2 && jet.MissionStatus == 3);
	t.Loco.Moving = false;
	jet.AircraftClass::Mission_Move();
	Check("move 3, stopped: idle", jet.EnterIdles == 3 && jet.MissionStatus == 3);
	// A Carryall's type goes to the Carryall's mission (its 3 lands).
	t.Type.Carryall = true;
	jet.MissionStatus = 3;
	jet.AircraftClass::Mission_Move();
	Check("move, Carryall: the Carryall's 3 (it lands)", jet.MarksDone.size() == 2 && jet.IsCarryallNotLanding);
	t.Type.Carryall = false;
}

void TestMoveFlying()
{
	Things t;
	Carrier & jet = t.Jet;

	// 2 not moving: 3.
	jet.MissionStatus = 2;
	t.Loco.Moving = false;
	CheckIs("move 2, stopped: 1", jet.AircraftClass::Mission_Move(), 1);
	Check("move 2, stopped: 3", jet.MissionStatus == 3);
	// Moving, no destination: 4.
	t.Loco.Moving = true;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move();
	Check("move 2, moving, none: 4", jet.MissionStatus == 4);
	// Moving to a free spot elsewhere: 4; 4 stays 4.
	jet.Destination = &t.Spot;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move();
	Check("move 2, to a free spot: 4", jet.MissionStatus == 4);
	jet.AircraftClass::Mission_Move();
	Check("move 4, to a free spot: stays 4", jet.MissionStatus == 4);
	// A destination in the aircraft's own cell: 3 from 2 and from 4.
	t.Spot.Location = Centre(5, 5);
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move();
	Check("move 2, there: 3", jet.MissionStatus == 3);
	jet.MissionStatus = 4;
	jet.AircraftClass::Mission_Move();
	Check("move 4, there: 3", jet.MissionStatus == 3);
	t.Spot.Location = Centre(8, 7);
	// FIX AircraftMoveNoLocomotor: no locomotor: 3.
	if constexpr (Fixes::Enabled) {
		jet.Locomotor = nullptr;
		jet.MissionStatus = 4;
		jet.AircraftClass::Mission_Move();
		Check("move 4, no locomotor: 3", jet.MissionStatus == 3);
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
	CheckIs("move 2, spot taken: 1", jet.AircraftClass::Mission_Move(), 1);
	Check("move 2, spot taken: 0", jet.MissionStatus == 0);
	jet.MissionStatus = 4;
	jet.AircraftClass::Mission_Move();
	Check("move 4, spot taken: 0", jet.MissionStatus == 0);
	blocker.InLimbo = true;
	jet.MissionStatus = 4;
	t.Loco.Moving = false;
	jet.AircraftClass::Mission_Move();
	Check("move 4, stopped: 3", jet.MissionStatus == 3);
	if (!listed) {
		feet.RemoveItem(feet.FindItemIndex(&blocker));
	}
}

void TestMovePath()
{
	Things t;
	Carrier & jet = t.Jet;
	WaypointPathClass empty(99); // belongs to no slot
	t.House.PlanningPaths[0] = &empty;
	t.Loco.Moving = true;

	// 3 cells away: the path is kept.
	jet.Destination = &t.Spot;
	jet.PlanningPathIdx = 0;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move();
	Check("path, far: kept", jet.PlanningPathIdx == 0 && jet.MissionStatus == 4);
	// 180 and -180 leptons away in X and Y, any height (Z counts 0): the
	// length is the square root of 64,800 (254.56), truncated 254: near,
	// the next waypoint (none) clicked, the path forgotten.
	t.Spot.Location = CoordStruct{jet.Location.X + 180, jet.Location.Y - 180, 0};
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move();
	Check("path, near: forgotten", jet.PlanningPathIdx == -1);
	// 300 leptons straight east (299 or 300 after the game's root): kept.
	t.Spot.Location = CoordStruct{jet.Location.X + 300, jet.Location.Y, 0};
	jet.PlanningPathIdx = 0;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move();
	Check("path, 300 away: kept", jet.PlanningPathIdx == 0);
	// No destination: clicked.
	jet.Destination = nullptr;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move();
	Check("path, no destination: clicked", jet.PlanningPathIdx == -1);
	// FIX AircraftMoveNoPath: a missing path: nothing (the executable
	// calls into it).
	if constexpr (Fixes::Enabled) {
		t.House.PlanningPaths[1] = nullptr;
		jet.PlanningPathIdx = 1;
		jet.MissionStatus = 2;
		jet.AircraftClass::Mission_Move();
		Check("path, missing: kept", jet.PlanningPathIdx == 1 && jet.MissionStatus == 4);
	}
	// Status 4 never asks the path.
	jet.Destination = nullptr;
	t.House.PlanningPaths[0] = &empty;
	jet.PlanningPathIdx = 0;
	jet.MissionStatus = 4;
	jet.AircraftClass::Mission_Move();
	Check("path, 4: not asked", jet.PlanningPathIdx == 0);
	jet.PlanningPathIdx = -1;
}

void TestCarryallValidate()
{
	Things t;
	RateGuard rate;
	Carrier & jet = t.Jet;
	t.Type.Carryall = true;
	TeamClass team;

	// No destination: idle, the delay.
	jet.MissionStatus = 0;
	int draw = NextDraw();
	CheckIs("tote 0, none: the delay", jet.AircraftClass::Mission_Move_Carryall(), 450 + draw);
	Check("tote 0, none: idle", jet.EnterIdles == 1 && jet.MissionStatus == 0 && jet.FirstLinkSends.empty());

	// A friendly vehicle: unlink the other contact, RequestLink it, ask
	// QueryCanTote, NotifyBeginLoad; head there; the team told; 1.
	FakeUnit other;
	t.Links[0] = &other;
	jet.Team = &team;
	jet.Destination = &t.Spot;
	draw = NextDraw();
	CheckIs("tote 0, vehicle: the delay", jet.AircraftClass::Mission_Move_Carryall(), 450 + draw);
	Check("tote 0, vehicle: the radio", jet.FirstLinkSends == std::vector<RadioCommand>{RadioCommand::NotifyUnlink,
		RadioCommand::QueryCanTote, RadioCommand::NotifyBeginLoad}
		&& jet.Sends == std::vector<RadioCommand>{RadioCommand::RequestLink} && jet.LastSendTarget == &t.Spot);
	Check("tote 0, vehicle: heads there, the team told, 1", jet.DestinationsAsked == std::vector<AbstractClass *>{&t.Spot}
		&& jet.LastUnknown && team.Focus == &t.Spot && jet.MissionStatus == 1 && jet.EnterIdles == 1);
	jet.Team = nullptr;

	// Already in contact with it: no NotifyUnlink first.
	t.Links[0] = &t.Spot;
	jet.FirstLinkSends.clear();
	jet.Sends.clear();
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 0, in contact: no unlink", jet.FirstLinkSends == std::vector<RadioCommand>{RadioCommand::QueryCanTote,
		RadioCommand::NotifyBeginLoad} && jet.MissionStatus == 1);

	// RequestLink refused: no destination, idle, still 0.
	jet.FirstLinkSends.clear();
	jet.Sends.clear();
	jet.DestinationsAsked.clear();
	jet.SendAnswer = RadioCommand::AnswerNegative;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 0, refused: no destination, idle", jet.DestinationsAsked == std::vector<AbstractClass *>{nullptr}
		&& jet.LastUnknown && jet.EnterIdles == 2 && jet.MissionStatus == 0 && jet.FirstLinkSends.empty());
	jet.SendAnswer = RadioCommand::AnswerPositive;

	// QueryCanTote not answered AnswerPositive: NotifyUnlink, idle.
	jet.Destination = &t.Spot;
	jet.DestinationsAsked.clear();
	jet.FirstLinkAnswers[RadioCommand::QueryCanTote] = RadioCommand::AnswerNegative;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 0, cannot tote: unlink, idle", jet.FirstLinkSends == std::vector<RadioCommand>{RadioCommand::QueryCanTote,
		RadioCommand::NotifyUnlink} && jet.EnterIdles == 3 && jet.MissionStatus == 0 && jet.DestinationsAsked.empty());
	jet.FirstLinkAnswers.clear();

	// Cargo on board: no radio, straight to the spot.
	FakeUnit aboard;
	jet.Passengers.FirstPassenger = &aboard;
	jet.FirstLinkSends.clear();
	jet.Sends.clear();
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 0, loaded: no radio, 1", jet.FirstLinkSends.empty() && jet.Sends.empty() && jet.MissionStatus == 1
		&& jet.DestinationsAsked == std::vector<AbstractClass *>{&t.Spot});
	jet.Passengers.FirstPassenger = nullptr;

	// An enemy's vehicle (another house, not allied): no radio.
	HouseTypeClass enemyCountry;
	HouseClass enemy;
	enemy.Type = &enemyCountry;
	enemy.ArrayIndex = 1;
	t.Spot.Owner = &enemy;
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 0, enemy: no radio, 1", jet.FirstLinkSends.empty() && jet.Sends.empty() && jet.MissionStatus == 1);
	t.Spot.Owner = &t.House;

	// A cell: no radio either.
	jet.Destination = &world->At(8, 7);
	jet.DestinationsAsked.clear();
	jet.MissionStatus = 0;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 0, a cell: no radio, 1", jet.FirstLinkSends.empty() && jet.Sends.empty() && jet.MissionStatus == 1
		&& jet.DestinationsAsked.size() == 1);
}

void TestCarryallFly()
{
	Things t;
	Carrier & jet = t.Jet;
	t.Type.Carryall = true;
	t.Links[0] = &t.Spot;

	// 1: moves to the destination's slot 18 coordinates; 2.
	jet.Destination = &t.Spot;
	jet.MissionStatus = 1;
	CheckIs("tote 1: 1", jet.AircraftClass::Mission_Move_Carryall(), 1);
	Check("tote 1: moved, 2", t.Loco.Moves == 1 && t.Loco.LastMove.X == t.Spot.Location.X && jet.MissionStatus == 2);
	jet.Destination = nullptr;
	jet.MissionStatus = 1;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 1, none: idle", jet.EnterIdles == 1 && jet.MissionStatus == 1);

	// 2: the vehicle is the first contact; moving, status 0: stays 2.
	jet.Destination = &t.Spot;
	t.Loco.Moving = true;
	jet.IsCarryallNotLanding = true;
	jet.MissionStatus = 2;
	CheckIs("tote 2: 1", jet.AircraftClass::Mission_Move_Carryall(), 1);
	Check("tote 2, flying: stays 2, the flag kept", jet.MissionStatus == 2 && jet.IsCarryallNotLanding);
	// Landing (status 1) over the vehicle's cell: the flag cleared; stopped: 3.
	t.Loco.Status = 1;
	t.Spot.Location = CoordStruct{jet.Location.X + 100, jet.Location.Y - 100, 0}; // the same cell (5, 5)
	t.Loco.Moving = false;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 2, landing on it: cleared, 3", !jet.IsCarryallNotLanding && jet.MissionStatus == 3);
	// The vehicle has moved to another cell: 0.
	t.Spot.Location = Centre(6, 5);
	jet.IsCarryallNotLanding = true;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 2, target moved: 0", jet.MissionStatus == 0 && jet.IsCarryallNotLanding);
	t.Loco.Status = 0;
	// Not the first contact: 0 (lost contact).
	FakeUnit other;
	t.Links[0] = &other;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 2, lost contact: 0", jet.MissionStatus == 0);
	// A cell destination: the landing zone asked; clear and stopped: 3.
	CellClass & cell = world->At(8, 7);
	jet.Destination = &cell;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 2, a cell, clear: asked, 3", jet.ZonesAsked == std::vector<AbstractClass *>{&cell} && jet.MissionStatus == 3);
	jet.ZoneClear = false;
	jet.MissionStatus = 2;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("tote 2, a cell, not clear: 0", jet.MissionStatus == 0);
	jet.ZoneClear = true;
	// FIX AircraftMoveNoLocomotor: no locomotor: status 0, not moving: 3.
	if constexpr (Fixes::Enabled) {
		jet.Locomotor = nullptr;
		jet.MissionStatus = 2;
		jet.AircraftClass::Mission_Move_Carryall();
		Check("tote 2, no locomotor: 3", jet.MissionStatus == 3);
		jet.Locomotor = &t.Loco;
	}
}

void TestCarryallLand()
{
	Things t;
	Carrier & jet = t.Jet;
	t.Type.Carryall = true;

	// Cargo on board while a techno waits to enter: the flag only.
	FakeUnit aboard;
	FakeUnit waiting;
	jet.Passengers.FirstPassenger = &aboard;
	jet.QueueUpToEnter = &waiting;
	jet.IsCarryallNotLanding = false;
	jet.MissionStatus = 3;
	CheckIs("land, waiting: 1", jet.AircraftClass::Mission_Move_Carryall(), 1);
	Check("land, waiting: the flag, nothing else", jet.IsCarryallNotLanding && jet.MarksDone.empty()
		&& jet.MissionStatus == 3 && jet.EnterIdles == 0);
	jet.QueueUpToEnter = nullptr;
	jet.Passengers.FirstPassenger = nullptr;

	// No cargo: the unit under the aircraft, the first contact, answers
	// QueryMoving: limboed, off the bridge, on the Carryall, on board. (The
	// cell's object questions answer only while the game is active.)
	bool const wasActive = Game::IsActive;
	Game::IsActive = true;
	FakeUnit cargo;
	Place(cargo, jet.Location);
	cargo.OnBridge = true;
	CellClass & under = world->At(5, 5);
	under.FirstObject = &cargo;
	t.Links[0] = &cargo;
	jet.IsCarryallNotLanding = false;
	jet.MissionStatus = 3;
	CheckIs("land, pick up: 1", jet.AircraftClass::Mission_Move_Carryall(), 1);
	Check("land, pick up: on board", jet.Passengers.FirstPassenger == &cargo && jet.Passengers.NumPassengers == 1
		&& cargo.Limbos >= 1 && !cargo.OnBridge && cargo.IsOnCarryall);
	Check("land, pick up: the radio and the marks", jet.FirstLinkSends == std::vector<RadioCommand>{RadioCommand::QueryMoving,
		RadioCommand::NotifyUnlink} && jet.MarksDone == std::vector<MarkType>{MarkType::Up, MarkType::Down});
	Check("land, pick up: landed, idle, still 3", jet.IsCarryallNotLanding && jet.EnterIdles == 1 && jet.MissionStatus == 3);
	jet.Passengers.RemoveFirstPassenger();
	cargo.IsOnCarryall = false;

	// The unit says no: 0, the rest as before.
	under.FirstObject = &cargo;
	cargo.NextObject = nullptr;
	jet.FirstLinkSends.clear();
	jet.MarksDone.clear();
	jet.FirstLinkAnswers[RadioCommand::QueryMoving] = RadioCommand::AnswerNegative;
	jet.MissionStatus = 3;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("land, refused: 0, not on board", jet.MissionStatus == 0 && jet.Passengers.FirstPassenger == nullptr
		&& !cargo.IsOnCarryall && jet.FirstLinkSends.size() == 2 && jet.EnterIdles == 2);
	jet.FirstLinkAnswers.clear();
	// Not the first contact: 0, not asked.
	t.Links[0] = nullptr;
	jet.FirstLinkSends.clear();
	jet.MissionStatus = 3;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("land, not in contact: 0, only the unlink", jet.MissionStatus == 0
		&& jet.FirstLinkSends == std::vector<RadioCommand>{RadioCommand::NotifyUnlink});
	// On a bridge head the unit on the bridge is the one looked for.
	under.Flags |= static_cast<unsigned>(CellFlag::BridgeHead);
	under.FirstObject = nullptr;
	under.AltObject = &cargo;
	t.Links[0] = &cargo;
	jet.MissionStatus = 3;
	jet.AircraftClass::Mission_Move_Carryall();
	Check("land, bridge: the bridge's unit picked up", jet.Passengers.FirstPassenger == &cargo && jet.MissionStatus == 3);
	jet.Passengers.RemoveFirstPassenger();
	under.Flags &= ~static_cast<unsigned>(CellFlag::BridgeHead);
	under.AltObject = nullptr;
	under.FirstObject = nullptr;
	t.Links[0] = nullptr;
	Game::IsActive = wasActive;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World w;
	world = &w;
	TestMoveStart();
	TestMoveFlying();
	TestMovePath();
	TestCarryallValidate();
	TestCarryallFly();
	TestCarryallLand();
	if (failures == 0) {
		std::printf("w18l_aircraftmove: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
