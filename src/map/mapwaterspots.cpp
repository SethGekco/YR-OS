#include "map/mapclass.h"

#include "cell/cellclass.h"

// One of MapClass's cell searches (wave 22b, middle range; no caller in
// the executable is known).

namespace {

// The block's cells all Water or Beach (+0x4C 4 or 3), read through
// MapClass::Instance (the first two sides of a ring; the other two call
// IsAllWater, which reads the same).
bool BlockIsWater(CellStruct const & corner, int width, int height)
{
	for (int j = 0; j < height; ++j) {
		for (int i = 0; i < width; ++i) {
			CellStruct const at{static_cast<short>(corner.X + i), static_cast<short>(corner.Y + j)}; // 0x42D470
			int const passability = MapClass::Instance.GetCellAt(at)->Passability; // 0x5657A0; +0x4C
			if (passability != 4 && passability != 3) {
				return false;
			}
		}
	}
	return true;
}

} // namespace

// gamemd 0x583C60 MapClass::FindWaterSpots(CellStruct const *, int, int, MovementZone, int, DynamicVectorClass<CellStruct> *, int, int) const (?)
void MapClass::FindWaterSpots(CellStruct const * center, int radius, int most, MovementZone movementZone, int zone,
	DynamicVectorClass<CellStruct> * spots, int width, int height) const
{
	for (int r = 1; r <= radius; ++r) {
		for (int i = -r; i <= r; ++i) {
			// The east and west sides: the block tested cell by cell, the
			// cell added with AddItem inlined.
			CellStruct const east{static_cast<short>(center->X + r), static_cast<short>(center->Y + i)};
			if (GetMovementZoneType(east, movementZone, false) == zone && BlockIsWater(east, width, height)) { // 0x56D230
				spots->AddItem(east);
			}
			CellStruct const west{static_cast<short>(center->X - r), static_cast<short>(center->Y + i)};
			if (GetMovementZoneType(west, movementZone, false) == zone && BlockIsWater(west, width, height)) {
				spots->AddItem(west);
			}
			if (i == r || i == -r) {
				continue;
			}
			// The south and north sides, but their corners: IsAllWater and
			// AddItem called.
			CellStruct const south{static_cast<short>(center->X + i), static_cast<short>(center->Y + r)};
			if (GetMovementZoneType(south, movementZone, false) == zone
				&& IsAllWater(RectangleStruct{south.X, south.Y, width, height})) { // 0x584030
				spots->AddItem(south); // 0x589C50
			}
			CellStruct const north = *center + CellStruct{static_cast<short>(i), static_cast<short>(-r)}; // 0x42D510
			if (GetMovementZoneType(north, movementZone, false) == zone
				&& IsAllWater(RectangleStruct{north.X, north.Y, width, height})) {
				spots->AddItem(north);
			}
		}
		if (spots->Count > most) { // +0x10
			return;
		}
	}
}
