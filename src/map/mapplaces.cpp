// MapClass: the static helpers that place things on the global map: the
// wall pieces a wall building lays toward its neighbours, and an infantry
// sub-position.

#include "map/mapclass.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
#include "house/houseclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "object/objectclass.h"
#include "overlaytype/overlaytypeclass.h"
#include "runtime/fixes.h"

namespace {

// The pieces of the wall between the building's cell and the far end found
// `count` cells away in direction `step`: one new object of `type` for
// `house` at the centre of each cell from the first one on (height 0,
// facing 0). The executable calls slot 35 (CreateObject, +0x8C) and slot
// 54 (Unlimbo, +0xD8).
void LayPieces(CellStruct const & cell, CellStruct const & step, int count, HouseClass * house, BuildingTypeClass * type)
{
	CellStruct at = cell + step;
	for (; count > 0; --count) {
		if constexpr (Library::Points) {
			// LIBRARY Delta6 [AI] AINodeWallsOnly= (Phobos 0.5): a
			// computer's piece only on its plan's wall nodes.
			if (!Library::Delta6::Wall_Piece_Allowed(house, type, at)) {
				at = at + step;
				continue;
			}
		}
		ObjectClass * const piece = type->CreateObject(house);
		if constexpr (Fixes::Enabled) {
			// FIX MapWallNoPiece (see BuildingToFirestormWall).
			if (piece == nullptr) {
				at = at + step;
				continue;
			}
		}
		CoordStruct const where{at.X * 256 + 0x80, at.Y * 256 + 0x80, 0};
		piece->Unlimbo(where, static_cast<DirType>(0)); // unchecked
		at = at + step;
	}
}

} // namespace

// gamemd 0x588570 MapClass::BuildingToFirestormWall(CellStruct const&, HouseClass*, BuildingTypeClass*)
void MapClass::BuildingToFirestormWall(CellStruct const & cell, HouseClass * house, BuildingTypeClass * type)
{
	// FIX MapWallNoPiece: in LayPieces, the executable unlimbos the object
	// the type makes without a test (a fault when it makes none); this lays
	// nothing in that cell.
	// Four directions: north, east, south, west (0, 2, 4, 6).
	for (int direction = 0; direction < 8; direction += 2) {
		int const range = type->GuardRange >> 8; // +0x5B8, an arithmetic shift
		if (range <= 0) {
			continue;
		}
		CellStruct const step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CellStruct at = cell;
		int count = 0;
		for (;;) {
			at = at + step;
			// GetCellAt in line on the global map's cells (0x87F924); the
			// executable looks the cell up again for the second question,
			// with the same answer.
			CellClass * const here = Instance.GetCellAt(at);
			BuildingClass const * const building = static_cast<BuildingClass const *>(here->GetBuilding()); // 0x47C520
			if (building != nullptr && building->Type->FirestormWall && building->Owner == house) { // +0x520, +0x16C0; +0x21C
				LayPieces(cell, step, count, house, type);
				break;
			}
			if (!here->CanThisExistHere(type->SpeedType, type, house)) { // 0x47C620; +0x67C
				break;
			}
			if (++count >= range) {
				break;
			}
		}
	}
}

// gamemd 0x588750 MapClass::BuildingToWall(CellStruct const&, HouseClass*, BuildingTypeClass*)
void MapClass::BuildingToWall(CellStruct const & cell, HouseClass * house, BuildingTypeClass * type)
{
	OverlayTypeClass const * const wall = type->ToOverlay; // +0xE54
	if (wall == nullptr) {
		return;
	}
	for (int direction = 0; direction < 8; direction += 2) {
		int const range = type->GuardRange >> 8; // +0x5B8, an arithmetic shift
		if (range <= 0) {
			continue;
		}
		CellStruct const step = Unsorted::AdjacentCell[direction & 7]; // 0x89F688
		CellStruct at = cell;
		int count = 0;
		for (;;) {
			at = at + step;
			CellClass * const here = Instance.GetCellAt(at); // in line, 0x87F924
			int const overlay = here->OverlayTypeIndex; // +0x44
			if (overlay != -1 && wall->ArrayIndex == overlay && here->WallOwnerIndex == house->ArrayIndex) { // +0x294; +0x50, +0x30
				LayPieces(cell, step, count, house, type);
				break;
			}
			if (!here->CanThisExistHere(type->SpeedType, type, house)) { // 0x47C620; +0x67C
				break;
			}
			if (++count >= range) {
				break;
			}
		}
	}
}

// gamemd 0x4ACA10 MapClass::PickInfantrySublocation(CoordStruct*, CoordStruct const&, bool)
CoordStruct * MapClass::PickInfantrySublocation(CoordStruct * result, CoordStruct const & coords, bool ignoreContents)
{
	CellClass * const cell = Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730 on 0x87F7E8
	// On the bridge: a bridge head with `coords` at least (Level + 4) bridge
	// heights up (Level read signed).
	bool const alt = (cell->Flags & static_cast<unsigned>(CellFlag::BridgeHead)) != 0 // +0x140, 0x100
		&& coords.Z >= (static_cast<int>(cell->Level) + 4) * InitialValues::g_8a0740; // +0x11B
	CoordStruct found;
	cell->FindInfantrySubposition(&found, coords, ignoreContents, alt, false); // 0x481180
	*result = found;
	return result;
}

// gamemd 0x4ACA90 MapClass::IsSpotFreeAt(CoordStruct const &, bool) (?)
bool MapClass::IsSpotFreeAt(CoordStruct const & coords, bool alt)
{
	// The arguments are made right to left: `alt` pushed, the bit
	// (0x4810A0, the position in ECX, nothing popped), the cell.
	int const bit = CellClass::OccupationBitOfPosition(coords); // 0x4810A0
	CellClass * const cell = Instance.GetTargetCell(Point2D{coords.X, coords.Y}); // 0x565730 on 0x87F7E8
	return cell->IsSpotFree(bit, alt); // 0x481130
}
