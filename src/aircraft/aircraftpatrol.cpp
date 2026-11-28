// AircraftClass::Mission_Patrol (wave 18, lower range).

#include "aircraft/aircraftclass.h"

#include "aircrafttype/aircrafttypeclass.h"
#include "building/buildingclass.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/waypointpathclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "scenario/scenarioclass.h"
#include "team/teamclass.h"

namespace {

// The cell of the destination's slot 19 coordinates (each divided by 256
// toward zero: cdq, and 0xFF, add, sar 8).
CellStruct DestinationCell(AbstractClass * destination, TechnoClass * docker)
{
	CoordStruct where;
	destination->GetDestination(&where, docker); // slot 19
	return CellStruct{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
}

} // namespace

// gamemd 0x417300 AircraftClass::Mission_Patrol()
int AircraftClass::Mission_Patrol()
{
	// A missing locomotor (+0x674) raises E_POINTER (0x7DC720) at each
	// ask (ILocomotion slot 4) and at the move order (slot 17).
	auto const moving = [this] {
		if constexpr (Fixes::Enabled) {
			// FIX AircraftPatrolNoLocomotor: the executable raises
			// E_POINTER (0x7DC720, the game ends) for a missing locomotor;
			// this counts it as not moving and does not tell it to move.
			if (Locomotor == nullptr) {
				return false;
			}
		}
		if (Locomotor == nullptr) {
			ComSupport::Issue_Error(ComSupport::PointerError);
		}
		return Locomotor->Is_Moving();
	};
	unknown_bool_430 = true; // +0x430
	switch (MissionStatus) { // +0xBC, the table at 0x4176DC
	case 0:
		if (Destination == nullptr) { // +0x5A4
			EnterIdleMode(false, true); // slot 289
		} else {
			SetDestination(Good_Landing_Spot(Destination), true); // 0x418E20; slot 288
			if (Team != nullptr) { // +0x5D4
				Team->AssignMissionTarget(Destination); // 0x6E9050
			}
			MissionStatus = 1;
		}
		break;
	case 1:
		if (Destination == nullptr) {
			EnterIdleMode(false, true);
			return 1;
		} else {
			CoordStruct where;
			Destination->GetDestination(&where, this); // slot 19
			bool tell = true;
			if constexpr (Fixes::Enabled) {
				// FIX AircraftPatrolNoLocomotor (as above).
				tell = Locomotor != nullptr;
			}
			if (tell) {
				if (Locomotor == nullptr) {
					ComSupport::Issue_Error(ComSupport::PointerError);
				}
				Locomotor->Move_To(where); // ILocomotion slot 17
			}
			MissionStatus = 2;
			return 1;
		}
	case 3:
		EnterIdleMode(false, true);
		return 1;
	case 2: {
		if (Ammo == 0) { // +0x2FC
			BuildingClass * const dock = TryNearestDockBuilding(&Type->Dock, 0, 0); // slot 330; +0x6C4, +0x3E8
			if (dock != nullptr) {
				Override_Mission(Mission::Enter, nullptr, dock); // slot 125
				MissionStatus = 0;
				return 1;
			}
		}
		if (Ammo != 0) {
			CoordStruct where = Location; // +0x9C
			AbstractClass * const threat = GreatestThreat(2, &where, false); // slot 241
			if (threat != nullptr
				&& (threat->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Object)) != 0) { // +0x14
				Override_Mission(Mission::Attack, threat, nullptr);
				MissionStatus = 0;
				return 1;
			}
		}
		if (PlanningPathIdx != -1) { // +0x520
			bool near = true;
			if (Destination != nullptr) {
				// The distance in X and Y: (dx dx + dy dy) on the x87 at 53
				// bits, chopped; the game's square root, truncated.
				CoordStruct there;
				Destination->GetCoords(&there); // slot 18
				double const dx = static_cast<double>(static_cast<int>(
					static_cast<unsigned>(Location.X) - static_cast<unsigned>(there.X)));
				double const dy = static_cast<double>(static_cast<int>(
					static_cast<unsigned>(Location.Y) - static_cast<unsigned>(there.Y)));
				double const sum = FPU::Chop_Add(FPU::Chop_Multiply(dx, dx), FPU::Chop_Multiply(dy, dy));
				near = FPU::Ftol(Math::sqrt(sum)) < 0x100; // 0x4CAC40; 0x7C5F00
			}
			if (near) {
				// The player and the path are read again for the second
				// call; a missing path is called into.
				WaypointPathClass * const path = HouseClass::CurrentPlayer->PlanningPaths[PlanningPathIdx]; // 0xA83D4C, +0x210
				bool click = true;
				if constexpr (Fixes::Enabled) {
					// FIX AircraftPatrolNoPath: the executable asks a
					// missing planning path for its waypoints (through
					// null); this does nothing then.
					click = path != nullptr;
				}
				if (click) {
					WaypointClass * const waypoint = path->GetWaypoint(WaypointIndex); // +0x686 (signed); 0x763980
					ClickWaypoint(path->GetWaypointAfter(waypoint)); // 0x763BA0; 0x4DC8C0
				}
			}
		}
		if (!moving()) {
			MissionStatus = 3;
			return 1;
		}
		if (Destination != nullptr && !Is_Landing_Spot_Free(DestinationCell(Destination, this), true)) { // 0x419B00
			MissionStatus = 0;
			return 1;
		}
		MissionStatus = 4;
		return 1;
	}
	case 4:
		if (!moving()) {
			MissionStatus = 3;
			return 1;
		}
		if (Destination != nullptr && !Is_Landing_Spot_Free(DestinationCell(Destination, this), true)) {
			MissionStatus = 0;
		}
		return 1;
	default:
		break;
	}
	// Rate x 900.0 (0x7E27F8), _ftol (0x7C5F00), plus 0 to 2.
	int const delay = FPU::Ftol(FPU::Chop_Multiply(GetMissionControl()->Rate, 900.0)); // 0x5B3A00; +0x10
	return delay + ScenarioClass::Instance->Random.RandomRanged(0, 2); // +0x218; 0x65C7E0
}
