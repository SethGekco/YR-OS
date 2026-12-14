#include "foot/footclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "library/delta3.h"
#include "library/gamma5.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "map/waypointpathclass.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "trigger/tagclass.h"
#include "types/technotypeclass.h"

namespace {

// The cell of a position, each coordinate divided by 256 toward zero
// (cdq; and 0xFF; add; sar 8).
CellStruct CellOfCoords(int x, int y)
{
	return CellStruct{static_cast<short>(x / 256), static_cast<short>(y / 256)};
}

} // namespace

// gamemd 0x4D85D0 FootClass::UpdatePosition(int)
void FootClass::UpdatePosition(int how)
{
	if (how == 2) {
		unknown_bool_6B2 = false; // +0x6B2
		unknown_bool_6B0 = false; // +0x6B0
		if (GetTechnoType()->SensorsSight != 0) { // slot 33; +0x5F0
			// LIBRARY Delta3: a jumpjet's come off where they followed it.
			RemoveSensorsAt(Library::Points ? Library::Delta3::Sensors_Cell(this, LastMapCoords) : LastMapCoords); // slot 315; +0x55C
			// Put back with the zero cell (the CellStruct at 0x8B3D88, which
			// stays (0, 0)): the sensor slots read it as the foot's own
			// cell, so the sensors land around where it now stands.
			AddSensorsAt(CellStruct{InitialValues::g_8b3d88, InitialValues::g_8b3d8a}); // slot 314
		}
		MapClass & map = MapClass::Instance; // 0x87F7E8
		CellStruct buffer;
		if (LastMapCoords.X != 0 || LastMapCoords.Y != 0) {
			int const now = MapClass::GetThreatPosedIndex(*GetMapCoords(&buffer)); // slot 110; 0x56BC50
			if (MapClass::GetThreatPosedIndex(LastMapCoords) != now) {
				RemoveThreatFromCell(map.GetCellAt(LastMapCoords)); // 0x5657A0; 0x70F6A0
				AddThreatToCell(GetCell());                          // slot 111; 0x70F670
			}
			// The eight neighbours (0x89F688) count one blocker less
			// around the last cell and one more around the new one.
			for (int i = 0; i < 8; ++i) {
				--map.GetCellAt(LastMapCoords + Unsorted::AdjacentCell[i & 7])->BlockedNeighbours; // +0x122
			}
			LastMapCoords = *GetMapCoords(&buffer);
			for (int i = 0; i < 8; ++i) {
				++map.GetCellAt(LastMapCoords + Unsorted::AdjacentCell[i & 7])->BlockedNeighbours;
			}
		}

		// Cloaked (2) next to an unallied techno that senses it: revealed.
		if (CloakState == 2) { // +0x220
			for (int i = 0; i < 8; ++i) {
				CellStruct const next = *GetMapCoords(&buffer) + Unsorted::AdjacentCell[i & 7];
				if (!map.IsWithinUsableArea(next, true)) { // 0x578460
					continue;
				}
				Point2D const corner{0, 0};
				auto * const techno = static_cast<TechnoClass *>(map.GetCellAt(next)->FindTechnoNearestTo(corner, false, nullptr)); // 0x47C3D0
				if (techno != nullptr && !techno->Owner->IsAlliedWith(this) // +0x21C; 0x4F9A90
					&& (techno->GetTechnoType()->Sensors || techno->HasAbility(12))) { // +0xC9D; 0x70D0D0
					Reveal(); // slot 63
					break;
				}
			}
		}

		// A target (a foot) within reach of the weapon for it.
		int const weapon = SelectWeapon(Target); // slot 185; +0x2B4
		AbstractClass * const target = Target;
		bool inRange = false;
		if (target != nullptr && (target->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0) { // +0x14
			if (GetTechnoType()->OpenTopped) { // +0x5E4
				CoordStruct first;
				CoordStruct const there = *target->GetCoords(&first); // slot 18
				CoordStruct second;
				CoordStruct const here = *GetCoords(&second);
				int const dx = here.X - there.X;
				int const dy = here.Y - there.Y;
				int const dz = here.Z - there.Z;
				// The squares summed on the x87 stack in this order, then
				// the table root (0x4CAC40) truncated (0x7C5F00).
				double const sum = (static_cast<double>(dx) * dx + static_cast<double>(dz) * dz) + static_cast<double>(dy) * dy;
				int const distance = FPU::Ftol(Math::sqrt(sum));
				inRange = distance < GetWeaponRange(weapon); // slot 90
			} else {
				CoordStruct aim;
				inRange = IsCloseEnough3D(static_cast<FootClass *>(target)->vt_entry_4F0(&aim), weapon); // its slot 316; slot 89
			}
		}
		// The mission is asked up to four times (slot 97).
		if ((GetCurrentMission() == Mission::Rescue || GetCurrentMission() == Mission::Area_Guard
				|| GetCurrentMission() == Mission::Attack || GetCurrentMission() == Mission::Hunt)
			&& inRange && unknown_abstract_array_588.Count == 0) { // +0x598
			SetDestination(nullptr, true); // slot 288
			PathDirections[0] = -1;        // +0x5E0
		}

		// The cell's tag.
		CellStruct const at = *GetMapCoords(&buffer);
		CellClass * cell = map.GetCellAt(at);
		TagClass * tag = cell->AttachedTag; // +0x3C
		// 0x500: the BridgeHead bit and 0x400.
		if (((cell->Flags & 0x500u) == 0 || OnBridge) && tag != nullptr) { // +0x140; +0x8C
			tag->RaiseEvent(1, this, *GetMapCoords(&buffer), false, nullptr); // 0x6E53A0
			tag->RaiseEvent(0x3B, this, *GetMapCoords(&buffer), false, nullptr);
			if (WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(this)->Type->Agent) { // slot 11; +0x6C0 +0xEC4
				tag->RaiseEvent(0x35, this, *GetMapCoords(&buffer), false, nullptr);
				tag->RaiseEvent(0x36, this, *GetMapCoords(&buffer), false, nullptr);
			}
		}
		// The tags along the cell's row and column (from MapCoordBounds'
		// Left and Top, as many cells as its Right and Bottom say; both
		// counts read again each pass). Quirk kept: the row's walk leaves
		// its last cell in place of the foot's for the column test and the
		// laser fence below (the original reuses the stack slot).
		if ((cell->Flags & 0x100000u) != 0) {
			for (int i = 0; i < map.MapCoordBounds.Right; ++i) { // 0x87F914
				CellClass * const line = map.GetCellAt(CellStruct{static_cast<short>(map.MapCoordBounds.Left + i), at.Y}); // 0x87F90C
				cell = line;
				tag = line->AttachedTag;
				if (tag != nullptr && tag->HasCrossesHorizontalLineEvent()) { // 0x6E5320
					tag->RaiseEvent(0x19, this, *GetMapCoords(&buffer), false, nullptr);
				}
			}
		}
		if ((cell->Flags & 0x200000u) != 0) {
			for (int i = 0; i < map.MapCoordBounds.Bottom; ++i) { // 0x87F918
				CellClass * const line = map.GetCellAt(CellStruct{at.X, static_cast<short>(map.MapCoordBounds.Top + i)}); // 0x87F910
				tag = line->AttachedTag;
				if (tag != nullptr && tag->HasCrossesVerticalLineEvent()) { // 0x6E5300
					tag->RaiseEvent(0x1A, this, *GetMapCoords(&buffer), false, nullptr);
				}
			}
		}
		// The map's tags with a zone entry event (the walk's index is the
		// global MapTagIndex, read again each pass): the event when the
		// destination's cell shares a zone, for the type's MovementZone,
		// with the tag's cell.
		for (MapClass::MapTagIndex = 0; MapClass::MapTagIndex < MapClass::MapTags.Count; ++MapClass::MapTagIndex) { // 0xA83DBC; 0x8B41A8
			TagClass * const zoneTag = MapClass::MapTags.Items[MapClass::MapTagIndex];
			if (zoneTag == nullptr || !zoneTag->HasZoneEntryByEvent()) { // 0x6E5340
				continue;
			}
			CoordStruct going;
			GetDestination(&going, nullptr); // slot 19
			CellStruct destination = CellOfCoords(going.X, going.Y);
			bool const onBridge = IsOnBridge(nullptr); // slot 47
			CellStruct tagBuffer;
			bool const tagBridge = (map.GetCellAt(*zoneTag->GetDefaultCoords(&tagBuffer))->Flags & 0x100u) != 0; // 0x6E52F0
			int const zone = GetTechnoType()->MovementZone; // +0x5B4
			if (map.AreCellsInSameZone(zoneTag->GetDefaultCoords(&tagBuffer), &destination, zone, tagBridge, onBridge, false)) { // 0x56D100
				GetDestination(&going, nullptr);
				zoneTag->RaiseEvent(0x18, this, CellOfCoords(going.X, going.Y), false, nullptr);
			}
		}

		// A laser fence that is up (frame below 8) kills a unit, aircraft
		// or infantry standing in it: all its health as damage, the rules'
		// C4Warhead, the fence the attacker, defenses ignored.
		auto * const fence = static_cast<BuildingClass *>(cell->GetBuilding()); // 0x47C520
		if (fence != nullptr && fence->Type->LaserFence && static_cast<int>(fence->LaserFenceFrame) < 8) { // +0x520 +0x16BF; +0x618
			int const kind = static_cast<int>(WhatAmI());
			if (kind > 0 && (kind <= 2 || kind == static_cast<int>(AbstractType::Infantry)) && Health > 0) { // +0x6C
				ReceiveDamage(&Health, 0, RulesClass::Instance->C4Warhead, fence, true, true, nullptr); // slot 91; 0x8871E0 +0xFA8
			}
		}
		if constexpr (Library::Points) {
			// LIBRARY Gamma5 TiberiumDamageEnabled= (Ares 0.5): ore hurts a
			// foot that is not proof as it enters the cell.
			Library::Gamma5::Tiberium_Damage(this);
		}
		// On a bridge over a cell that is no bridge head: it falls.
		if (OnBridge) {
			CellClass const * const under = map.GetTargetCell(Point2D{Location.X, Location.Y}); // +0x9C; 0x565730
			if ((under->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) == 0) {
				DropAsBomb(); // slot 59
			}
		}
		if (!IsAlive) { // +0x90: nothing more, not even TechnoClass's body
			return;
		}
		if (!map.IsWithinUsableArea(*GetMapCoords(&buffer), true) && IsLeavingMap()) { // slot 311
			UnInit(); // slot 62
			return;
		}
		if (IsSelected && !Owner->IsControlledByCurrentPlayer() && map.IsLocationShrouded(Location)) { // +0x83; 0x50B6F0; 0x586360
			Deselect(); // slot 84
		}
	}

	if (PlanningPathIdx != -1) { // +0x520
		WaypointPathClass * const path = HouseClass::CurrentPlayer->PlanningPaths[PlanningPathIdx]; // 0xA83D4C; +0x210
		WaypointClass * waypoint = nullptr;
		if constexpr (Fixes::Enabled) {
			// FIX FootPositionNoPath: the executable asks a missing path for
			// its waypoint (a read through null); this counts the waypoint
			// as gone.
			waypoint = path != nullptr ? path->GetWaypoint(WaypointIndex) : nullptr; // +0x686; 0x763980
		} else {
			waypoint = path->GetWaypoint(WaypointIndex); // +0x686; 0x763980
		}
		if (waypoint == nullptr) {
			PlanningPathIdx = -1;
			WaypointIndex = 0;
			WaypointNearbyAccessibleCellDelta = CellStruct{0, 0}; // +0x524
			WaypointCell = CellStruct{0, 0};                      // +0x528
		} else {
			// The waypoint being moved in planning mode counts where its
			// move began.
			DisplayClass const & display = DisplayClass::Instance;
			CellStruct const there = display.unknown_11BC == waypoint // 0x8809A4
				? CellOfCoords(display.MovedWaypointStart.X, display.MovedWaypointStart.Y) // 0x8809A8
				: CellOfCoords(waypoint->X, waypoint->Y);
			if (static_cast<short>(WaypointNearbyAccessibleCellDelta.X + there.X) != WaypointCell.X
				|| static_cast<short>(WaypointNearbyAccessibleCellDelta.Y + there.Y) != WaypointCell.Y) {
				ClickWaypoint(waypoint); // 0x4DC8C0
			}
		}
	}
	TechnoClass::UpdatePosition(how); // 0x6F5090
}
