// AircraftClass::Mission_Enter (wave 20b, lower range), read in the
// disassembly of 0x419C80 (the status table at 0x41A140).
#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "cell/cellclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"

namespace {

// The building a destination is, or null (the WhatAmI test, slot 11,
// with the sbb mask).
BuildingClass * AsBuilding(AbstractClass * destination)
{
	if (destination == nullptr) {
		return nullptr;
	}
	return destination->WhatAmI() == AbstractType::Building ? static_cast<BuildingClass *>(destination) : nullptr;
}

// The locomotor's status (ILocomotion slot 36), defined below
// Mission_Enter.
int Status(AircraftClass const * aircraft);

// A step of at most 5 leptons from `from` toward `to`.
int Step(int to, int from)
{
	int const step = to - from;
	if (step > 0) {
		return step > 5 ? 5 : step;
	}
	return step < -5 ? -5 : step;
}

} // namespace

// gamemd 0x419C80 AircraftClass::Mission_Enter()
int AircraftClass::Mission_Enter()
{
	// An airport-bound aircraft on the ground told to enter a building it
	// is not standing on takes off for it: the dock it heads for is the
	// destination when that is a building, the radio contact is let go,
	// and Move starts at once.
	if (GetHeight() == 0 && Type->AirportBound && Destination != nullptr) { // slot 114; +0x6C4, +0xE0D; +0x5A4
		AbstractClass * const destination = Destination;
		if (destination != GetCell()->GetBuilding()) { // slot 111; 0x47C520
			DockNowHeadingTo = AsBuilding(destination); // +0x6CC
			SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
			QueueMission(Mission::Move, true);           // slot 122
			return 1;
		}
	}
	// In the air, a building destination becomes the dock it heads for.
	if (GetHeight() > 0 && DockNowHeadingTo != Destination && Destination != nullptr
		&& Destination->WhatAmI() == AbstractType::Building) {
		DockNowHeadingTo = AsBuilding(Destination);
	}
	// Nowhere to go, not on the ground, not let in by the radio contact
	// and with nobody queued to enter: idle.
	if (Destination == nullptr && InWhichLayer() != Layer::Ground // slot 30
		&& SendToFirstLink(RadioCommand::RequestLoading) != RadioCommand::AnswerPositive && !ApproachQueued()) { // 0x70D8F0
		EnterIdleMode(false, true); // slot 289
		return 1;
	}

	switch (MissionStatus) { // +0xBC
	case 0:
		MissionStatus = 6;
		[[fallthrough]];
	case 1:
	case 2:
	case 3:
	case 4:
	case 5:
		IsCarryallNotLanding = true; // +0x6D4
		return 1;

	case 6:
		if (Type->AirportBound && GetHeight() != 0) {
			SendToFirstLink(RadioCommand::RequestLoading); // the answer is not read
		}
		if (HasAnyLink()) { // 0x65AE30
			if (Status(this) == 1 || (Type->AirportBound && GetHeight() == 0)) {
				MissionStatus = 7;
				IsCarryallNotLanding = false;
			}
			return 3;
		}
		if (!ApproachQueued()) {
			if (Status(this) == 1) {
				MissionStatus = 7;
				IsCarryallNotLanding = true; // the status's low byte
			}
			if (QueuedMission == Mission::None) { // +0xB4
				SetDestination(nullptr, true); // slot 288
				EnterIdleMode(false, true);
				IsCarryallNotLanding = true;
				return 1;
			}
		}
		IsCarryallNotLanding = true;
		return 1;

	case 7: {
		if (Status(this) == 1) {
			// Still settling: a step of at most 5 leptons in X and Y toward
			// the building's dock (slot 42, this aircraft the docker) or
			// any other destination's position (slot 18); Z stays.
			if (Destination != nullptr) {
				CoordStruct buffer;
				CoordStruct const * const at = Destination->WhatAmI() == AbstractType::Building
					? static_cast<BuildingClass *>(Destination)->GetDockCoords(&buffer, this)
					: Destination->GetCoords(&buffer);
				CoordStruct const toward = *at;
				CoordStruct const location = Location; // +0x9C
				SetLocation(CoordStruct{location.X + Step(toward.X, location.X), location.Y + Step(toward.Y, location.Y),
					location.Z}); // slot 109
			}
			IsCarryallNotLanding = true;
			return 1;
		}
		IsCarryallNotLanding = true;
		RadioCommand const answer = SendToFirstLink(RadioCommand::RequestCompleteEnter);
		if (answer == RadioCommand::unknown_5) {
			// Taken in: off the map and into the contact's passengers.
			Limbo(); // slot 53
			GetNthLink(0)->Passengers.AddPassenger(this); // 0x65AD30; +0x114, 0x4733A0
			return 1;
		}
		if (answer != RadioCommand::AnswerPositive) {
			EnterIdleMode(false, true);
			return 1;
		}
		if (Type->Carryall && Passengers.FirstPassenger != nullptr) { // +0xDFC; +0x118
			// A Carryall hands its cargo over: the cargo asks the contact
			// for a link; granted, it is set down here (between Mark Up and
			// Down), else the aircraft waits near a dock. Move either way.
			TechnoClass * const contact = GetNthLink(0);
			FootClass * const cargo = Passengers.RemoveFirstPassenger(); // 0x473430
			SendToFirstLink(RadioCommand::NotifyUnlink);
			if (cargo->SendCommand(RadioCommand::RequestLink, contact) == RadioCommand::AnswerPositive) { // slot 158
				Passengers.AddPassenger(cargo);
				Mark(MarkType::Up); // slot 73
				Drop_Off_Cargo();   // 0x416AF0
				Mark(MarkType::Down);
			} else {
				SetDestination(Nearby_Dock_Spot(), true); // 0x41A160
			}
			QueueMission(Mission::Move, false);
			return 1;
		}
		QueueMission(Mission::Guard, false);
		return 1;
	}

	default:
		return 1;
	}
}

namespace {

// The locomotor's status (ILocomotion slot 36). A missing locomotor
// (+0x674) raises E_POINTER (0x7DC720), at each of the three asks.
int Status(AircraftClass const * aircraft)
{
	if constexpr (Fixes::Enabled) {
		// FIX AircraftEnterNoLocomotor: the executable raises E_POINTER
		// (0x7DC720, the game ends) for a missing locomotor; this answers
		// status 0 then.
		if (aircraft->Locomotor == nullptr) {
			return 0;
		}
	}
	if (aircraft->Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return aircraft->Locomotor->Get_Status();
}

} // namespace
