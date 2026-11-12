#include "foot/footclass.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "map/mapclass.h"
#include "session/sessionclass.h"
#include "types/technotypeclass.h"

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
			return action == 0x33 ? action : 1; // PatrolWaypoint stays; Move
		}
		return 2; // NoMove
	}
	return action;
}

// gamemd 0x4DDED0 FootClass::MouseOverObject(ObjectClass const *, bool) const
int FootClass::MouseOverObject(ObjectClass const * object, bool ignoreForce) const
{
	int const action = TechnoClass::MouseOverObject(object, ignoreForce); // 0x6FFEC0
	// Deliberate guard: the executable asks a null object for its position
	// (TechnoClass answered None for it, which this body returns anyway).
	if (object == nullptr) {
		return action;
	}
	CoordStruct where;
	CoordStruct const there = On_Floor(*object->GetCoords(&where)); // slot 18
	if (MapClass::Instance.IsLocationShrouded(there) && action != 0 && SessionClass::Instance.GameMode == 0) { // 0xA8B238; Campaign
		return GetTechnoType()->MoveToShroud ? 1 : 2; // +0xC8D
	}
	return action;
}
