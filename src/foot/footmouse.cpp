#include "foot/footclass.h"

#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "library/delta2.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

#include <algorithm>

namespace {

// `coords` put on the floor there (GetZPos), raised by the bridge height
// over a bridge head (the foot code's copy at 0x8B3DF4, one variable here).
CoordStruct On_Floor(CoordStruct coords)
{
	coords.Z = MapClass::Instance.GetZPos(coords); // 0x578080
	if ((MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->Flags // 0x565730; +0x140
			& static_cast<unsigned>(CellFlag::BridgeHead)) != 0) {
		coords.Z += Unsorted::BridgeHeight;
	}
	return coords;
}

} // namespace

// gamemd 0x4DDDE0 FootClass::MouseOverCell(CellStruct const *, bool, bool) const
int FootClass::MouseOverCell(CellStruct const * cell, bool checkFog, bool ignoreForce) const
{
	int const action = TechnoClass::MouseOverCell(cell, checkFog, ignoreForce); // 0x700600
	CoordStruct const there = On_Floor(CoordStruct{cell->X * 256 + 128, cell->Y * 256 + 128, 0});
	if (MapClass::Instance.IsLocationShrouded(there) && action != 0) { // 0x586360
		if (GetTechnoType()->MoveToShroud && MapClass::Instance.IsWithinUsableArea(*cell, true)) { // slot 33, +0xC8D; 0x578460
			// LIBRARY Delta2 NoManualMove= (Phobos 0.2.2).
			return action == 0x33 ? action : (Library::Points ? Library::Delta2::Manual_Action(GetTechnoType(), 1) : 1); // PatrolWaypoint stays; Move
		}
		return 2; // NoMove
	}
	// LIBRARY Delta2 NoManualMove= (Phobos 0.2.2).
	return Library::Points ? Library::Delta2::Manual_Action(GetTechnoType(), action) : action;
}

// gamemd 0x4DDED0 FootClass::MouseOverObject(ObjectClass const *, bool) const
int FootClass::MouseOverObject(ObjectClass const * object, bool ignoreForce) const
{
	int const action = TechnoClass::MouseOverObject(object, ignoreForce); // 0x6FFEC0
	if constexpr (Fixes::Enabled) {
		// FIX FootMouseNoObject: the executable asks a null object for its
		// position (TechnoClass answered None for it); this answers that.
		if (object == nullptr) {
			return action;
		}
	}
	CoordStruct where;
	CoordStruct const there = On_Floor(*object->GetCoords(&where)); // slot 18
	if (MapClass::Instance.IsLocationShrouded(there) && action != 0 && SessionClass::Instance.GameMode == 0) { // 0xA8B238; Campaign
		// LIBRARY Delta2 NoManualMove= (Phobos 0.2.2).
		return Library::Points ? Library::Delta2::Manual_Action(GetTechnoType(), GetTechnoType()->MoveToShroud ? 1 : 2)
			: (GetTechnoType()->MoveToShroud ? 1 : 2); // +0xC8D
	}
	return Library::Points ? Library::Delta2::Manual_Action(GetTechnoType(), action) : action;
}

// gamemd 0x4DC8C0 FootClass::ClickWaypoint(WaypointClass const *) (?)
bool FootClass::ClickWaypoint(WaypointClass const * waypoint)
{
	bool clicked = false;
	if (unknown_bool_430) { // +0x430
		unknown_bool_43A = true; // +0x43A
	}
	if (waypoint != nullptr) {
		HouseClass::CurrentPlayer->GetPlanningWaypointProperties(waypoint, PlanningPathIdx, // 0xA83D4C, 0x502460; +0x520
			reinterpret_cast<unsigned char &>(WaypointIndex)); // +0x686
		CoordStruct const coords{waypoint->X, waypoint->Y, waypoint->Unknown_08};
		ObjectClass * const first = MapClass::Instance.GetTargetCell(Point2D{coords.X, coords.Y})->FirstObject; // 0x565730; +0xE4
		TechnoClass * const techno = AbstractClass::AsTechno(first); // 0x40DD70
		// Leptons to cells, rounding toward zero.
		CellStruct const waypointCell(static_cast<short>(coords.X / 256), static_cast<short>(coords.Y / 256));
		WaypointCell = waypointCell; // +0x528
		bool const feedback = TechnoClass::MoveFeedback; // 0x822CF2
		TechnoClass::MoveFeedback = false;
		bool oldDelta = true;
		bool clickObject = false;
		if (techno != nullptr) {
			int const action = MouseOverObject(first, true); // slot 29
			if (!HouseClass::CurrentPlayer->IsAlliedWith(techno->Owner)) { // 0x4F9A50; +0x21C
				clickObject = action != 8 && action != 7 && action != 1 && action != 2;
			} else if (techno->WhatAmI() == AbstractType::Building) {
				BuildingTypeClass const * const type = static_cast<BuildingClass *>(techno)->Type; // +0x520
				bool const repair = type->UnitRepair // +0x16A9
					&& Health < GetTechnoType()->Strength // +0x6C; slot 33, +0xA0
					&& WhatAmI() != AbstractType::Infantry;
				bool const reload = type->UnitReload // +0x16AA
					&& Ammo < GetTechnoType()->Ammo && Ammo != -1; // +0x2FC; +0x684
				bool const allied = HouseClass::CurrentPlayer->IsAlliedWith(techno->Owner); // asked again
				clickObject = (repair || reload) && allied && action != 7 && action != 8;
			}
			if (!clickObject) {
				// The nearest free cell around the waypoint, where the
				// waypoint's cell (the techno's) is taken.
				CellStruct const none{0, 0};
				TechnoTypeClass const * const type = GetTechnoType();
				bool const bridge = (MapClass::Instance.GetCellAt(waypointCell)->Flags // 0x5657A0; +0x140
					& static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
				int const zone = MapClass::Instance.GetMovementZoneType(waypointCell, // 0x56D230
					static_cast<MovementZone>(GetTechnoType()->MovementZone), bridge); // +0x5B4
				CellStruct found;
				MapClass::Instance.NearByLocation(found, waypointCell, GetTechnoType()->SpeedType, zone, // 0x56DC20; +0x67C
					static_cast<MovementZone>(type->MovementZone), false, 1, 1, false, true, false, true, none, false,
					false);
				if (found.X != Jumpjet_NoCell.X || found.Y != Jumpjet_NoCell.Y) { // 0x8B3D88
					WaypointNearbyAccessibleCellDelta = CellStruct( // +0x524
						static_cast<short>(found.X - waypointCell.X), static_cast<short>(found.Y - waypointCell.Y));
					oldDelta = false;
				}
			}
		}
		if (clickObject) {
			clicked = ObjectClickedAction(MouseOverObject(first, true), first, true); // slots 29, 81
			WaypointNearbyAccessibleCellDelta = CellStruct(0, 0);
		} else {
			// Quirk kept: without a techno, or when the search found
			// nothing, the delta of an earlier waypoint is used.
			int const waypointAction = MouseOverCell(&waypointCell, false, true); // slot 28
			CellStruct const delta = WaypointNearbyAccessibleCellDelta;
			CellStruct target(static_cast<short>(waypointCell.X + delta.X), static_cast<short>(waypointCell.Y + delta.Y));
			CellClass * const targetCell = MapClass::Instance.GetCellAt(target);
			CellClass * const atWaypoint = MapClass::Instance.GetCellAt(waypointCell);
			int const targetAction = MouseOverCell(&target, false, true);
			bool const waypointBridge = (atWaypoint->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
			bool const targetBridge = (targetCell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0;
			int const waypointZone = MapClass::Instance.GetMovementZoneType(waypointCell,
				static_cast<MovementZone>(GetTechnoType()->MovementZone), waypointBridge);
			int const targetZone = MapClass::Instance.GetMovementZoneType(target,
				static_cast<MovementZone>(GetTechnoType()->MovementZone), targetBridge);
			CoordStruct heading;
			CoordStruct const * const destination = GetDestination(&heading, nullptr); // slot 19
			CellStruct const destinationCell(static_cast<short>(destination->X / 256), static_cast<short>(destination->Y / 256));
			bool const onBridge = IsOnBridge(nullptr); // slot 47
			int const destinationZone = MapClass::Instance.GetMovementZoneType(destinationCell,
				static_cast<MovementZone>(GetTechnoType()->MovementZone), onBridge);
			int const occupied = IsCellOccupied(targetCell, static_cast<FacingType>(-1), // slot 107
				targetCell->Level + (targetBridge ? 4 : 0), nullptr, true); // +0x11B
			// The longer axis of the delta plus 3, at most 5 (16-bit
			// values, as the executable reads them).
			int const dx = delta.X < 0 ? -delta.X : delta.X;
			int const dy = delta.Y < 0 ? -delta.Y : delta.Y;
			int const limit = std::min((dx > dy ? dx : dy) + 3, 5);
			CellStruct none(-1, -1);
			bool useTarget = (waypointAction == targetAction || !oldDelta) && occupied == 0
				&& waypointZone == targetZone && destinationZone == waypointZone;
			if (useTarget && oldDelta) {
				CellStruct waypointCopy = waypointCell;
				useTarget = AStarClass::Instance.AttemptPath(&target, &waypointCopy, this, targetBridge, waypointBridge, // 0x87E8B8, 0x42D170
					static_cast<MovementZone>(-1)) <= limit;
			}
			if (useTarget) {
				clicked = CellClickedAction(waypointAction, &target, &none, true); // slot 80
				WaypointCell = target;
			} else {
				CellStruct waypointCopy = waypointCell;
				clicked = CellClickedAction(waypointAction, &waypointCopy, &none, true);
				WaypointNearbyAccessibleCellDelta = CellStruct(0, 0);
			}
		}
		if (feedback) {
			TechnoClass::MoveFeedback = true;
		}
	}
	if (!clicked) {
		PlanningPathIdx = -1;
		WaypointIndex = 0;
		WaypointNearbyAccessibleCellDelta = CellStruct(0, 0);
		WaypointCell = CellStruct(0, 0);
	}
	unknown_bool_43A = false;
	return clicked;
}
