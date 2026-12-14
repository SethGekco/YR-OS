// AircraftClass::Mission_Move and the Carryall's own move mission (wave
// 18, lower range).

#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "cell/cellclass.h"
#include "foot/footclass.h"
#include "house/houseclass.h"
#include "library/gamma11.h"
#include "library/library.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/comerror.h"
#include "runtime/debuglog.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"

namespace {

// The cell of a coordinate pair, each divided by 256 toward zero (cdq, and
// 0xFF, add, sar 8).
CellStruct CellOf(int x, int y)
{
	return CellStruct{static_cast<short>(x / 256), static_cast<short>(y / 256)};
}

// The cell of the destination's slot 19 coordinates.
CellStruct DestinationCell(AbstractClass * destination, TechnoClass * docker)
{
	CoordStruct where;
	destination->GetDestination(&where, docker); // slot 19
	return CellOf(where.X, where.Y);
}

// Rate x 900.0 (0x7E27F8), _ftol (0x7C5F00), plus 0 to 2: the answer of
// statuses that wait.
int Delay(AircraftClass const * aircraft)
{
	int const delay = FPU::Ftol(FPU::Chop_Multiply(aircraft->GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10
	return delay + ScenarioClass::Instance->Random.RandomRanged(0, 2); // +0x218; 0x65C7E0
}

// Whether the locomotor moves (ILocomotion slot 4), and the locomotor told
// to move (slot 17), for both missions: defined below Mission_Move.
bool Moving(AircraftClass const * aircraft);
void TellMoveTo(AircraftClass * aircraft, CoordStruct const & where);

} // namespace

// gamemd 0x4166C0 AircraftClass::Mission_Move()
int AircraftClass::Mission_Move()
{
	if (Type->Carryall) { // +0x6C4, +0xDFC
		return Mission_Move_Carryall(); // a jump to 0x416D50
	}
	// The body at 0x4166E0, the table at 0x416AD0.
	switch (MissionStatus) { // +0xBC
	case 0:
		if (Destination == nullptr) { // +0x5A4
			EnterIdleMode(false, true); // slot 289
		} else {
			SetDestination(Good_Landing_Spot(Destination), true); // 0x418E20; slot 288
			MissionStatus = 1;
		}
		break;
	case 1:
		if (Destination == nullptr) {
			EnterIdleMode(false, true);
		} else {
			CoordStruct where;
			Destination->GetDestination(&where, this); // slot 19
			TellMoveTo(this, where);
			MissionStatus = 2;
		}
		return 1;
	case 2:
		if (PlanningPathIdx != -1) { // +0x520
			bool near = true;
			if (Destination != nullptr) {
				CoordStruct there;
				Destination->GetCoords(&there); // slot 18
				Vector3D<int> const apart(Location.X - there.X, Location.Y - there.Y, 0); // +0x9C; 0x41C230
				near = Math::Length(apart) < 0x100; // 0x41C380
			}
			if (near) {
				// The player and the path are read again for the second
				// call; a missing path is called into.
				WaypointPathClass * const path = HouseClass::CurrentPlayer->PlanningPaths[PlanningPathIdx]; // 0xA83D4C, +0x210
				bool click = true;
				if constexpr (Fixes::Enabled) {
					// FIX AircraftMoveNoPath: the executable asks a missing
					// planning path for its waypoints (through null); this
					// does nothing then.
					click = path != nullptr;
				}
				if (click) {
					WaypointClass * const waypoint = path->GetWaypoint(WaypointIndex); // +0x686 (signed); 0x763980
					ClickWaypoint(path->GetWaypointAfter(waypoint)); // 0x763BA0; 0x4DC8C0
				}
			}
		}
		[[fallthrough]];
	case 4: {
		bool const fromTwo = MissionStatus == 2; // 4 stays 4
		if (!Moving(this)) {
			MissionStatus = 3;
			return 1;
		}
		if (Destination != nullptr) {
			CellStruct const there = DestinationCell(Destination, this);
			CellStruct here;
			GetMapCoords(&here); // slot 110
			if (there.X == here.X && there.Y == here.Y) {
				MissionStatus = 3;
				return 1;
			}
		}
		if (Destination != nullptr && !Is_Landing_Spot_Free(DestinationCell(Destination, this), true)) { // 0x419B00
			MissionStatus = 0;
			return 1;
		}
		if (fromTwo) {
			MissionStatus = 4;
		}
		return 1;
	}
	case 3:
		if (!Moving(this)) {
			EnterIdleMode(false, true);
		}
		return 1;
	default:
		break;
	}
	return Delay(this);
}

namespace {

// A missing locomotor (+0x674) raises E_POINTER (0x7DC720) at each ask,
// in both missions.
bool Moving(AircraftClass const * aircraft)
{
	if constexpr (Fixes::Enabled) {
		// FIX AircraftMoveNoLocomotor: the executable raises E_POINTER
		// (0x7DC720, the game ends) for a missing locomotor in Mission_Move
		// and Mission_Move_Carryall; this counts it as not moving, not
		// told to move and of status 0.
		if (aircraft->Locomotor == nullptr) {
			return false;
		}
	}
	if (aircraft->Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	return aircraft->Locomotor->Is_Moving(); // ILocomotion slot 4
}

void TellMoveTo(AircraftClass * aircraft, CoordStruct const & where)
{
	if constexpr (Fixes::Enabled) {
		// FIX AircraftMoveNoLocomotor (as above).
		if (aircraft->Locomotor == nullptr) {
			return;
		}
	}
	if (aircraft->Locomotor == nullptr) {
		ComSupport::Issue_Error(ComSupport::PointerError);
	}
	aircraft->Locomotor->Move_To(where); // ILocomotion slot 17
}

} // namespace

// gamemd 0x416D50 AircraftClass::Mission_Move_Carryall() (?)
int AircraftClass::Mission_Move_Carryall()
{
	switch (MissionStatus) { // +0xBC, the table at 0x4172E4
	case 0: {
		Debug::Log("Do_MISSION_MOVE_Carryall - VALIDATE_LZ\n"); // 0x817F18
		if (Destination == nullptr) {
			Debug::Log("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - NavCom == NULL\n");
			EnterIdleMode(false, true);
			break;
		}
		TechnoClass * const target = AbstractClass::AsTechno(Destination); // 0x40DD70
		bool tote = target != nullptr && Passengers.GetFirstPassenger() == nullptr // +0x118
			&& Owner->IsAlliedWith(target); // +0x21C; 0x4F9A90
		if (tote && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) != 0) { // +0x14
			tote = target->GetOwningHouse()->IsAlliedWith(this); // slot 15
		}
		if (tote && target->WhatAmI() == AbstractType::Unit) { // slot 11
			Debug::Log("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - target != NULL\n");
			if (GetNthLink(0) != target) { // 0x65AD30
				SendToFirstLink(RadioCommand::NotifyUnlink); // slot 157
			}
			if (SendCommand(RadioCommand::RequestLink, target) != RadioCommand::AnswerPositive) { // slot 158
				SetDestination(nullptr, true);
				EnterIdleMode(false, true);
				break;
			}
			Debug::Log("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - RADIO_HELLO got RADIO_ROGER\n");
			if (SendToFirstLink(RadioCommand::QueryCanTote) != RadioCommand::AnswerPositive) {
				Debug::Log("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - RADIO_WANT_RIDE did not get RADIO_ROGER\n");
				SendToFirstLink(RadioCommand::NotifyUnlink);
				EnterIdleMode(false, true);
				break;
			}
			SendToFirstLink(RadioCommand::NotifyBeginLoad);
		}
		SetDestination(Good_Landing_Spot(Destination), true); // 0x418E20; slot 288
		if (Team != nullptr) { // +0x5D4
			Team->AssignMissionTarget(Destination); // 0x6E9050
		}
		MissionStatus = 1;
		Debug::Log("Do_MISSION_MOVE_Carryall - VALIDATE_LZ - Status = TAKE_OFF\n");
		break;
	}
	case 1:
		if (Destination == nullptr) {
			EnterIdleMode(false, true);
		} else {
			// Slot 18 here (Mission_Move's 1 reads slot 19).
			CoordStruct where;
			Destination->GetCoords(&where);
			TellMoveTo(this, where);
			MissionStatus = 2;
		}
		return 1;
	case 2:
		if (Destination != nullptr && Destination->WhatAmI() != AbstractType::Cell
			&& GetNthLink(0) != Destination) {
			Debug::Log("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Lost contact\n");
			MissionStatus = 0;
			return 1;
		}
		if (Destination != nullptr && Destination->WhatAmI() == AbstractType::Cell
			&& !IsLandZoneClear(Destination)) { // slot 340
			MissionStatus = 0;
			return 1;
		}
		{
			// A missing locomotor raises E_POINTER (see Moving).
			int status = 0;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftMoveNoLocomotor (as in Moving): status 0.
				status = Locomotor != nullptr ? Locomotor->Get_Status() : 0;
			} else {
				if (Locomotor == nullptr) {
					ComSupport::Issue_Error(ComSupport::PointerError);
				}
				status = Locomotor->Get_Status(); // ILocomotion slot 36
			}
			if (status == 1) {
				Debug::Log("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Begin landing\n");
				if (Destination != nullptr && Destination->WhatAmI() == AbstractType::Unit) {
					// Both cells from the raw Location (+0x9C), not slot 18.
					CoordStruct const & target = static_cast<ObjectClass *>(Destination)->Location;
					CellStruct const there = CellOf(target.X, target.Y);
					CellStruct const here = CellOf(Location.X, Location.Y);
					if (there.X != here.X || there.Y != here.Y) {
						MissionStatus = 0;
						Debug::Log("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Target moved\n");
						return 1;
					}
				}
				IsCarryallNotLanding = false; // +0x6D4
			}
			if (!Moving(this)) {
				Debug::Log("Do_MISSION_MOVE_Carryall - FLY_TO_LZ - Stopped moving\n");
				MissionStatus = 3;
			}
			return 1;
		}
	case 3: {
		Debug::Log("Do_MISSION_MOVE_Carryall - LAND\n");
		if (Passengers.GetFirstPassenger() != nullptr) { // +0x118
			if (QueueUpToEnter != nullptr) { // +0x500
				IsCarryallNotLanding = true;
				return 1;
			}
			Mark(MarkType::Up); // slot 73
			Drop_Off_Cargo(); // 0x416AF0
			Mark(MarkType::Down);
			MissionStatus = 0;
			return 1;
		}
		Debug::Log("Do_MISSION_MOVE_Carryall - LAND - Picking up cargo\n");
		Mark(MarkType::Up);
		// The cell under the aircraft is looked up twice (0x565730).
		bool const bridge = (MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->Flags
			& static_cast<unsigned>(CellFlag::BridgeHead)) != 0; // +0x140, bit 8
		ObjectClass * const found = MapClass::Instance.GetTargetCell(Point2D{Location.X, Location.Y})->GetUnit(bridge); // 0x47EBA0
		if (found != nullptr && GetNthLink(0) == found) {
			Debug::Log("Do_MISSION_MOVE_Carryall - LAND - Got Cell_Unit\n");
			if (SendToFirstLink(RadioCommand::QueryMoving) == RadioCommand::AnswerPositive) {
				Debug::Log("Do_MISSION_MOVE_Carryall - LAND - RADIO_NEED_TO_MOVE got RADIO_ROGER\n");
				FootClass * const cargo = static_cast<FootClass *>(found);
				cargo->Limbo(); // slot 53
				cargo->OnBridge = false;    // +0x8C
				cargo->IsOnCarryall = true; // +0x424
				Passengers.AddPassenger(cargo); // +0x114; 0x4733A0
				if constexpr (Library::Points) {
					// LIBRARY Gamma11 Carryall cargo (Ares 2.0): its team.
					Library::Gamma11::Cargo_Picked(cargo);
				}
			} else {
				MissionStatus = 0;
			}
		} else {
			MissionStatus = 0;
		}
		SendToFirstLink(RadioCommand::NotifyUnlink);
		Mark(MarkType::Down);
		IsCarryallNotLanding = true;
		EnterIdleMode(false, true);
		return 1;
	}
	default:
		break;
	}
	return Delay(this);
}
