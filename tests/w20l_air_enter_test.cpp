// AircraftClass::Mission_Enter (wave 20b, lower range), run by its
// qualified name on the wave 10a world. Expected values by hand from the
// disassembly of 0x419C80 (the status table at 0x41A140). The radio
// traffic, the missions queued, the layer and the height are recorded or
// scripted by the aircraft; the locomotor's status is scripted. Not
// reached here: a Carryall's cargo granted its link (Drop_Off_Cargo,
// 0x416AF0, has its own test).
#include "w12n_common.h"
#include "w12a_typerules.h"

#include "aircraft/aircraftclass.h"
#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "unit/unitclass.h"

#include <cstdio>
#include <string>

using namespace W12n;

namespace {

World * world = nullptr;

struct Engine : FakeLocomotion
{
	int OPENYR_SYSTEM_CALL Get_Status() override { return Status; }
	int Status = 0;
};

struct Plane : FakeAircraft
{
	RadioCommand SendToFirstLink(RadioCommand command) override
	{
		Sent += std::to_string(static_cast<int>(command)) + ";";
		if (command == RadioCommand::RequestLoading) {
			return LoadingAnswer;
		}
		if (command == RadioCommand::RequestCompleteEnter) {
			return EnterAnswer;
		}
		return RadioCommand::AnswerInvalid;
	}
	void QueueMission(Mission mission, bool start) override
	{
		Queued += std::to_string(static_cast<int>(mission)) + (start ? "s" : "") + ";";
	}
	Layer InWhichLayer() const override { return InLayer; }
	bool Mark(MarkType mark) override
	{
		Marked += std::to_string(static_cast<int>(mark)) + ";";
		return true;
	}
	void SetLocation(CoordStruct const & coords) override
	{
		++Moves;
		Location = coords;
	}

	std::string Sent;
	std::string Queued;
	std::string Marked;
	RadioCommand LoadingAnswer = RadioCommand::AnswerInvalid;
	RadioCommand EnterAnswer = RadioCommand::AnswerInvalid;
	Layer InLayer = Layer::Air;
	int Moves = 0;
};

// A cargo whose request for a link is answered as the test says.
struct Cargo : FakeUnit
{
	RadioCommand SendCommand(RadioCommand command, TechnoClass * target) override
	{
		++Asked;
		AskedCommand = command;
		AskedTarget = target;
		return Answer;
	}
	int Asked = 0;
	RadioCommand AskedCommand = RadioCommand::AnswerInvalid;
	TechnoClass * AskedTarget = nullptr;
	RadioCommand Answer = RadioCommand::AnswerNegative;
};

BuildingTypeClass * padType = nullptr;

Plane * Fresh(Engine * engine)
{
	world->Reset();
	Plane * const plane = new Plane; // never deleted
	plane->Type = new AircraftTypeClass; // never deleted
	plane->Locomotor = engine;
	plane->Location = Centre(4, 4, 600);
	plane->Height = 600;
	engine->Status = 0;
	return plane;
}

FakeBuilding * Pad()
{
	FakeBuilding * const pad = new FakeBuilding; // never deleted
	pad->Type = padType;
	pad->Location = Centre(6, 4);
	return pad;
}

void TestBeforeTheStatuses()
{
	Engine * const engine = new Engine; // never deleted
	// An airport-bound aircraft on the ground, its pad elsewhere: off it
	// goes.
	{
		Plane * const plane = Fresh(engine);
		plane->Type->AirportBound = true;
		plane->Height = 0;
		FakeBuilding * const pad = Pad();
		plane->Destination = pad;
		Game::IsActive = true;
		// VERIFIES 0x419C80
		CheckIs("grounded, the pad elsewhere: 1", plane->AircraftClass::Mission_Enter(), 1);
		Game::IsActive = false;
		Check("grounded: heads for the pad, lets the contact go, Move started",
			plane->DockNowHeadingTo == pad && plane->Sent == "3;" && plane->Queued == "2s;" && plane->MissionStatus == 0);
	}
	// ... but standing on the pad it goes on to the statuses.
	{
		Plane * const plane = Fresh(engine);
		plane->Type->AirportBound = true;
		plane->Height = 0;
		FakeBuilding * const pad = Pad();
		plane->Destination = pad;
		plane->Location = Centre(6, 4);
		world->At(6, 4).FirstObject = pad;
		Game::IsActive = true;
		plane->AircraftClass::Mission_Enter();
		Game::IsActive = false;
		world->At(6, 4).FirstObject = nullptr;
		// VERIFIES 0x419C80
		Check("grounded on the pad: no take-off, status 0 becomes 6", plane->Queued.empty() && plane->MissionStatus == 6
			&& plane->IsCarryallNotLanding && plane->DockNowHeadingTo == nullptr);
	}
	// In the air, a building destination becomes the dock; a vehicle one
	// does not.
	{
		Plane * const plane = Fresh(engine);
		FakeBuilding * const pad = Pad();
		plane->Destination = pad;
		plane->MissionStatus = 3;
		plane->IsCarryallNotLanding = false;
		// VERIFIES 0x419C80
		Check("airborne, a building destination: the dock, statuses 1 to 5 set the flag, 1",
			plane->AircraftClass::Mission_Enter() == 1 && plane->DockNowHeadingTo == pad && plane->IsCarryallNotLanding
				&& plane->MissionStatus == 3);
		Cargo * const truck = new Cargo; // never deleted
		plane->Destination = truck;
		plane->DockNowHeadingTo = nullptr;
		plane->AircraftClass::Mission_Enter();
		// VERIFIES 0x419C80
		Check("airborne, a vehicle destination: no dock", plane->DockNowHeadingTo == nullptr);
	}
	// No destination, in the air, loading refused, nobody queued: idle.
	{
		Plane * const plane = Fresh(engine);
		plane->MissionStatus = 6;
		// VERIFIES 0x419C80
		Check("nowhere to go: idle (not initial), 1", plane->AircraftClass::Mission_Enter() == 1 && plane->EnterIdles == 1
			&& !plane->LastEnterIdleInitial && plane->LastEnterIdleUnused && plane->Sent == "14;" && plane->MissionStatus == 6);
		Plane * const loading = Fresh(engine);
		loading->LoadingAnswer = RadioCommand::AnswerPositive;
		loading->MissionStatus = 1;
		// VERIFIES 0x419C80
		Check("loading granted: no idle, status 1", loading->AircraftClass::Mission_Enter() == 1 && loading->EnterIdles == 0);
		Plane * const ground = Fresh(engine);
		ground->InLayer = Layer::Ground;
		ground->MissionStatus = 1;
		ground->AircraftClass::Mission_Enter();
		// VERIFIES 0x419C80
		Check("on the ground layer: loading not asked, no idle", ground->Sent.empty() && ground->EnterIdles == 0);
	}
}

void TestStatusSix()
{
	Engine * const engine = new Engine; // never deleted
	FakeBuilding * const pad = Pad();
	// A contact: 3; status 1 gives 7 with the flag cleared.
	{
		Plane * const plane = Fresh(engine);
		plane->Destination = pad;
		plane->MissionStatus = 6;
		plane->RadioLinks.Items[0] = pad;
		// VERIFIES 0x419C80
		CheckIs("6, a contact, status 0: 3", plane->AircraftClass::Mission_Enter(), 3);
		Check("6, status 0: stays 6", plane->MissionStatus == 6 && plane->Sent.empty());
		engine->Status = 1;
		// VERIFIES 0x419C80
		Check("6, a contact, status 1: 7, the flag cleared, 3",
			plane->AircraftClass::Mission_Enter() == 3 && plane->MissionStatus == 7 && !plane->IsCarryallNotLanding);
		plane->RadioLinks.Items[0] = nullptr;
	}
	// Airport-bound in the air asks for loading first; on the ground with a
	// contact it settles whatever the status.
	{
		Plane * const plane = Fresh(engine);
		plane->Type->AirportBound = true;
		plane->Destination = pad;
		plane->DockNowHeadingTo = pad;
		plane->MissionStatus = 6;
		plane->RadioLinks.Items[0] = pad;
		plane->AircraftClass::Mission_Enter();
		// VERIFIES 0x419C80
		Check("6, airport-bound in the air: loading asked, status 0 stays 6", plane->Sent == "14;" && plane->MissionStatus == 6);
		plane->Height = 0;
		plane->Location = Centre(6, 4);
		plane->Sent.clear();
		Game::IsActive = true;
		world->At(6, 4).FirstObject = pad;
		// VERIFIES 0x419C80
		Check("6, airport-bound on its pad: 7", plane->AircraftClass::Mission_Enter() == 3 && plane->MissionStatus == 7
			&& plane->Sent.empty());
		world->At(6, 4).FirstObject = nullptr;
		Game::IsActive = false;
		plane->RadioLinks.Items[0] = nullptr;
	}
	// No contact: status 1 gives 7; with nothing queued the destination
	// goes and the aircraft idles.
	{
		Plane * const plane = Fresh(engine);
		plane->Destination = pad;
		plane->MissionStatus = 6;
		engine->Status = 1;
		plane->IsCarryallNotLanding = false;
		// VERIFIES 0x419C80
		Check("6, no contact, status 1, nothing queued: 7, destination dropped, idle, 1",
			plane->AircraftClass::Mission_Enter() == 1 && plane->MissionStatus == 7 && plane->DestinationsSet == 1
				&& plane->LastDestinationSet == nullptr && plane->EnterIdles == 1 && plane->IsCarryallNotLanding);
		Plane * const queued = Fresh(engine);
		queued->Destination = pad;
		queued->MissionStatus = 6;
		queued->QueuedMission = Mission::Guard;
		// VERIFIES 0x419C80
		Check("6, no contact, status 0, a mission queued: 1, nothing else",
			queued->AircraftClass::Mission_Enter() == 1 && queued->MissionStatus == 6 && queued->DestinationsSet == 0
				&& queued->EnterIdles == 0 && queued->IsCarryallNotLanding);
	}
}

void TestStatusSeven()
{
	Engine * const engine = new Engine; // never deleted
	// Status 1: a step of at most 5 leptons toward the pad's dock (its
	// position) in X and Y.
	{
		Plane * const plane = Fresh(engine);
		FakeBuilding * const pad = Pad(); // (1664, 1152, 0)
		plane->Destination = pad;
		plane->MissionStatus = 7;
		engine->Status = 1;
		plane->Location = CoordStruct{1662, 1160, 600};
		// VERIFIES 0x419C80
		Check("7, status 1: one step, 1", plane->AircraftClass::Mission_Enter() == 1 && plane->Moves == 1
			&& plane->Location.X == 1664 && plane->Location.Y == 1155 && plane->Location.Z == 600 && plane->Sent.empty());
		plane->Location = CoordStruct{1000, 2000, 600};
		plane->AircraftClass::Mission_Enter();
		// VERIFIES 0x419C80
		Check("7, status 1: at most 5 each way", plane->Location.X == 1005 && plane->Location.Y == 1995);
	}
	// Otherwise RequestCompleteEnter.
	{
		Plane * const plane = Fresh(engine);
		FakeBuilding * const pad = Pad();
		plane->Destination = pad;
		plane->MissionStatus = 7;
		plane->EnterAnswer = RadioCommand::AnswerNegative;
		// VERIFIES 0x419C80
		Check("7, refused: idle, 1", plane->AircraftClass::Mission_Enter() == 1 && plane->Sent == "21;" && plane->EnterIdles == 1
			&& plane->IsCarryallNotLanding);
		plane->Sent.clear();
		plane->EnterAnswer = RadioCommand::AnswerPositive;
		// VERIFIES 0x419C80
		Check("7, granted, no Carryall: Guard queued (not started)",
			plane->AircraftClass::Mission_Enter() == 1 && plane->Queued == "5;" && plane->EnterIdles == 1);

		Cargo * const transport = new Cargo; // never deleted
		plane->RadioLinks.Items[0] = transport;
		plane->EnterAnswer = RadioCommand::unknown_5;
		plane->Queued.clear();
		// VERIFIES 0x419C80
		// Limbo twice: here (slot 53) and again by PassengersClass::AddPassenger.
		Check("7, taken in: limboed, into the contact's passengers",
			plane->AircraftClass::Mission_Enter() == 1 && plane->Limbos == 2 && transport->Passengers.FirstPassenger == plane
				&& plane->Queued.empty());
		transport->Passengers.FirstPassenger = nullptr;
		transport->Passengers.NumPassengers = 0;
		plane->RadioLinks.Items[0] = nullptr;
	}
	// A Carryall with cargo whose request for a link is refused: the cargo
	// stays out of the passengers, the aircraft waits near a dock (no dock
	// types, no other aircraft: the cell under it), Move queued.
	{
		Plane * const plane = Fresh(engine);
		plane->Type->Carryall = true;
		FakeBuilding * const pad = Pad();
		plane->Destination = pad;
		plane->MissionStatus = 7;
		plane->EnterAnswer = RadioCommand::AnswerPositive;
		plane->RadioLinks.Items[0] = pad;
		Cargo * const cargo = new Cargo; // never deleted
		plane->Passengers.AddPassenger(cargo);
		// VERIFIES 0x419C80
		CheckIs("Carryall, cargo refused: 1", plane->AircraftClass::Mission_Enter(), 1);
		Check("Carryall, cargo refused: it asked the contact for a link; the contact let go; Move queued",
			cargo->Asked == 1 && cargo->AskedCommand == RadioCommand::RequestLink && cargo->AskedTarget == pad
				&& plane->Sent == "21;3;" && plane->Queued == "2;" && plane->Passengers.FirstPassenger == nullptr
				&& plane->Marked.empty());
		// VERIFIES 0x419C80
		Check("Carryall, cargo refused: heads for a spot near a dock (its own cell)", plane->DestinationsSet == 1
			&& plane->LastDestinationSet == &world->At(4, 4));
		plane->RadioLinks.Items[0] = nullptr;
	}
	// A status above 7: 1, nothing done.
	{
		Plane * const plane = Fresh(engine);
		plane->Destination = Pad();
		plane->MissionStatus = 8;
		// VERIFIES 0x419C80
		Check("status 8: 1, nothing", plane->AircraftClass::Mission_Enter() == 1 && plane->Sent.empty() && plane->Queued.empty()
			&& plane->EnterIdles == 0 && plane->MissionStatus == 8);
	}
}

} // namespace

int main()
{
	RulesToTheEnd();
	world = new World;
	padType = new BuildingTypeClass; // never deleted
	TestBeforeTheStatuses();
	TestStatusSix();
	TestStatusSeven();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
