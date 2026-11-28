// FootClass::EnterIdleMode, the Mission_Unload thunk and
// ProceedToNextPlanningWaypoint (wave 16b, lower range), read in the
// disassembly of 0x4D82B0, 0x4DA2B0 and 0x4DE580.
#include "foot/footclass.h"

#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "locomotion/locomotionclass.h"
#include "map/waypointpathclass.h"
#include "mission/missioncontrolclass.h"
#include "runtime/comerror.h"
#include "runtime/fixes.h"

namespace {

// A coordinate's cell number along one axis: the division by 256 rounds
// toward zero (cdq / and 0xFF / add / sar 8) and the cells are compared
// as 16-bit numbers.
short CellOf(int lepton)
{
	return static_cast<short>(lepton / 256);
}

} // namespace

// gamemd 0x4D82B0 FootClass::EnterIdleMode(bool, bool)
bool FootClass::EnterIdleMode(bool initial, bool followPath)
{
	if (unknown_bool_6B3) { // +0x6B3
		return false;
	}
	unknown_bool_6B3 = true;
	TechnoClass::EnterIdleMode(initial, followPath); // 0x709A40
	if (ShouldScatterInNextIdle) { // +0x687
		ShouldScatterInNextIdle = false;
		CoordStruct const zero{InitialValues::g_8b3da8, InitialValues::g_8b3dac, InitialValues::g_8b3db0}; // 0x8B3DA8
		Scatter(zero, true, false); // slot 93
	}

	bool ended = false;
	IPiggyback * piggy = nullptr;
	if (Locomotor != nullptr) { // +0x674
		long const result = LocomotionClass::TryPiggyback(&piggy, &Locomotor); // 0x45AF20
		if (static_cast<int>(result) < 0 && result != static_cast<long>(0x80004002u)) {
			if constexpr (Fixes::Enabled) {
				// FIX FootIdlePiggyQuery: the executable raises the COM
				// error (0x7DC720 with the HRESULT); this does not use the
				// piggy-back.
				if (piggy != nullptr) {
					piggy->Release();
					piggy = nullptr;
				}
			} else {
				ComSupport::Issue_Error(result);
			}
		}
		if (piggy != nullptr && piggy->Is_Ok_To_End()) { // IPiggyback slot 5
			if (Locomotor != nullptr) {
				Locomotor->Release();
			}
			Locomotor = nullptr;
			piggy->End_Piggyback(&Locomotor); // IPiggyback slot 4
			ended = true;
		}
	}
	auto release = [&piggy]() {
		if (piggy != nullptr) {
			piggy->Release();
		}
	};

	DynamicVectorClass<AbstractClass *> & queue = unknown_abstract_array_588; // +0x588
	if (queue.Count > 0) {
		SetDestination(queue.Items[0], false); // slot 288
		// The first entry leaves the list (RemoveItem by index, in line).
		if (queue.Count > 0) {
			--queue.Count;
			for (int i = 0; i < queue.Count; ++i) {
				queue.Items[i] = queue.Items[i + 1];
			}
		}
		release();
		return true;
	}

	if ((CurrentMission != Mission::Patrol || MissionStatus == 0) && PlanningPathIdx != -1 && followPath) { // +0xAC, +0xBC, +0x520
		WaypointPathClass * const path = HouseClass::CurrentPlayer->PlanningPaths[PlanningPathIdx]; // 0xA83D4C, +0x210
		bool click = true;
		if constexpr (Fixes::Enabled) {
			// FIX FootIdleNoPath: the executable asks a planning path that
			// was never made for its waypoint (a read through null); this
			// skips the click.
			click = path != nullptr;
		}
		if (click) {
			ClickWaypoint(path->GetWaypointAfter(path->GetWaypoint(WaypointIndex))); // +0x686; 0x763980, 0x763BA0, 0x4DC8C0
		}
	}
	if (ended) {
		release();
		return true;
	}

	if (WhatAmI() == AbstractType::Infantry && ArchiveTarget != nullptr && SlaveOwner == nullptr) { // slot 11; +0x218, +0x2DC
		CoordStruct here;
		GetCoords(&here); // slot 18
		CoordStruct there;
		ArchiveTarget->GetCoords(&there);
		if (CellOf(there.X) != CellOf(here.X) || CellOf(there.Y) != CellOf(here.Y)) {
			AbstractClass * const archive = ArchiveTarget;
			if (CurrentMission != Mission::Area_Guard) {
				QueueMission(Mission::Move, false); // slot 122
				SetArchiveTarget(nullptr);          // 0x70C610
			}
			SetDestination(archive, true); // slot 288
		}
	}
	SetSpeedPercentage(0.0); // slot 337
	release();
	return false;
}

// gamemd 0x4DA2B0 FootClass::Mission_Unload()
// (A jump thunk to MissionClass's body, 0x5B2EF0.)
int FootClass::Mission_Unload()
{
	return MissionClass::Mission_Unload();
}

// gamemd 0x4DE580 FootClass::ProceedToNextPlanningWaypoint()
void FootClass::ProceedToNextPlanningWaypoint()
{
	if (PlanningPathIdx == -1) { // +0x520
		return;
	}
	// The player and the path are read again for the second call.
	WaypointPathClass * const path = HouseClass::CurrentPlayer->PlanningPaths[PlanningPathIdx]; // 0xA83D4C, +0x210
	if constexpr (Fixes::Enabled) {
		// FIX FootNextNoPath: the executable asks a planning path that was
		// never made for its waypoint (a read through null); this does
		// nothing.
		if (path == nullptr) {
			return;
		}
	}
	WaypointClass * const waypoint = path->GetWaypoint(WaypointIndex); // +0x686 (signed); 0x763980
	ClickWaypoint(path->GetWaypointAfter(waypoint)); // 0x763BA0; 0x4DC8C0
}

// gamemd 0x4DE620 FootClass::IsInAir() const
// (A jump thunk to ObjectClass's body, 0x5F6B90.)
bool FootClass::IsInAir() const
{
	return ObjectClass::IsInAir();
}
