// FootClass's search for weeds (wave 17b, lower range): the cell test, the
// ring search and the move to the cell found.

#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "map/mapclass.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

// gamemd 0x4DD9F0 FootClass::IsWeedCell(CellStruct *, int, int) const (?)
bool FootClass::IsWeedCell(CellStruct * cell, int dx, int dy) const
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	CellStruct const at{static_cast<short>(cell->X + dx), static_cast<short>(cell->Y + dy)};
	if (!map.IsWithinUsableArea(at, true)) { // 0x578460
		return false;
	}
	*cell = at;
	if (SessionClass::Instance.GameMode == 0 && IsOwnedByCurrentPlayer) { // 0xA8B238; +0x41A
		CoordStruct centre{at.X * 256 + 128, at.Y * 256 + 128, 0};
		centre.Z = map.GetZPos(centre); // 0x578080
		if (map.IsLocationShrouded(centre)) { // 0x586360
			return false;
		}
	}
	CoordStruct going;
	GetDestination(&going, nullptr); // slot 19
	CellStruct const destination{static_cast<short>(going.X / 256), static_cast<short>(going.Y / 256)};
	bool const onBridge = IsOnBridge(nullptr); // slot 47
	if (!map.AreCellsInSameZone(&destination, cell, GetTechnoType()->MovementZone, onBridge, false, false)) { // 0x56D100; slot 33, +0x5B4
		return false;
	}
	CellClass * const there = map.GetCellAt(*cell); // 0x5657A0
	if (IsCellOccupied(there, FacingType::None, -1, nullptr, true) != 0) { // slot 107
		return false;
	}
	return there->Land == LandType::Weeds && there->OverlayData >= 0x30; // +0xEC; +0x11E
}

// gamemd 0x4DD890 FootClass::SearchForWeeds(CellStruct *, int) const (?)
CellStruct * FootClass::SearchForWeeds(CellStruct * result, int radius) const
{
	CoordStruct where;
	GetCoords(&where); // slot 18
	CellStruct const centre{static_cast<short>(where.X / 256), static_cast<short>(where.Y / 256)};
	CellStruct work = centre;
	if (IsWeedCell(&work, 0, 0)) {
		*result = work;
		return result;
	}
	CellStruct const none{InitialValues::g_8b3d88, InitialValues::g_8b3d8a}; // 0x8B3D88
	CellStruct found = none;
	for (int ring = 1; ring < radius; ++ring) {
		for (int i = -ring; i <= ring; ++i) {
			work = centre;
			if (IsWeedCell(&work, i, -ring)) {
				found = work;
			}
			work = centre;
			if (IsWeedCell(&work, i, ring)) {
				found = work;
			}
			work = centre;
			if (IsWeedCell(&work, -ring, i)) {
				found = work;
			}
			work = centre;
			if (IsWeedCell(&work, ring, i)) {
				found = work;
			}
		}
		if (found.X != none.X || found.Y != none.Y) {
			break;
		}
	}
	*result = found;
	return result;
}

// gamemd 0x4DDB90 FootClass::MoveToWeed(int)
bool FootClass::MoveToWeed(int radius)
{
	if (Destination != nullptr) { // +0x5A4
		return false;
	}
	CellStruct cell;
	SearchForWeeds(&cell, radius);
	if (cell.X == InitialValues::g_8b3d88 && cell.Y == InitialValues::g_8b3d8a) {
		return false;
	}
	CoordStruct coords;
	GetCoords(&coords); // slot 18
	if (cell.X == static_cast<short>(coords.X / 256) && cell.Y == static_cast<short>(coords.Y / 256)) {
		return true;
	}
	SetDestination(MapClass::Instance.GetCellAt(cell), true); // slot 288
	return false;
}
