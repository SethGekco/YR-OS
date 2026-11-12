// BuildingClass slot 292: a building put on the map whatever stands there.
// Converted from the disassembly (the pseudocode loses the stack locals).
#include "building/buildingclass.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "runtime/vectorclass.h"
#include "types/technotypeclass.h"

namespace {

// The objects taken off the footprint go back where they stood (their own
// Location, copied first, facing north), the last taken first; one that
// cannot be put back is removed (UnInit, slot 62).
void PutBack(DynamicVectorClass<ObjectClass *> const & moved)
{
	for (int i = moved.Count - 1; i >= 0; --i) {
		ObjectClass * const object = moved.Items[i];
		CoordStruct const where = object->Location; // +0x9C
		if (!object->Unlimbo(where, DirType::North)) { // slot 54
			object->UnInit();
		}
	}
}

} // namespace

// gamemd 0x458A80 BuildingClass::ForceCreate(CoordStruct &, unsigned)
bool BuildingClass::ForceCreate(CoordStruct & coord, unsigned facing)
{
	CellStruct const * offset = GetFoundationData(false); // slot 66
	// The cell of the position, each coordinate divided by 256 toward zero.
	CellStruct const base{static_cast<short>((coord.X + ((coord.X >> 31) & 0xFF)) >> 8),
		static_cast<short>((coord.Y + ((coord.Y >> 31) & 0xFF)) >> 8)};
	DynamicVectorClass<ObjectClass *> moved; // 0x40BD00 with (0, 0), growing by 10

	// Every cell of the footprint (the list ends with 0x7FFF, 0x7FFF)
	// loses its overlay and the objects on it.
	for (; offset->X != 0x7FFF || offset->Y != 0x7FFF; ++offset) {
		CellStruct const at{static_cast<short>(base.X + offset->X), static_cast<short>(base.Y + offset->Y)};
		CellClass * const cell = MapClass::Instance.GetCellAt(at);
		if (cell->OverlayTypeIndex != -1) { // +0x44
			cell->OverlayTypeIndex = -1;
			cell->OverlayData = 0;   // +0x11E
			cell->Rubble = nullptr;  // +0x40
		}
		// The cell's first object again after each one leaves (Limbo takes
		// it off the cell; one that stays would be asked about forever, as
		// in the executable). Something that is no techno, or a building,
		// ends it all: what was taken off goes back, and the overlays
		// removed so far stay removed.
		for (ObjectClass * object = cell->FirstObject; object != nullptr; object = cell->FirstObject) { // +0xE4
			if ((object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Techno)) == 0 // +0x14
				|| object->WhatAmI() == AbstractType::Building) { // slot 11
				PutBack(moved);
				return false;
			}
			// (AddItem inlined; an object it cannot hold is still taken
			// off and not put back.)
			moved.AddItem(object);
			object->Limbo(); // slot 53
		}
	}

	if (!Unlimbo(coord, static_cast<DirType>(facing))) { // slot 54
		UnInit(); // slot 62
		PutBack(moved);
		return false;
	}

	// The objects taken off look for a free cell near their own, moving as
	// their type does, and stand on its centre facing north; one that fits
	// nowhere is removed.
	for (int i = moved.Count - 1; i >= 0; --i) {
		ObjectClass * const object = moved.Items[i];
		CellStruct own;
		object->GetMapCoords(&own); // slot 110
		CellStruct const anywhere{0, 0};
		CellStruct found;
		MapClass::Instance.NearByLocation(found, own, object->GetTechnoType()->SpeedType, -1, MovementZone::Normal, false,
			1, 1, false, false, false, true, anywhere, false, false); // slot 33; +0x67C
		CoordStruct where;
		MapClass::Instance.GetCellAt(found)->GetCoords(&where); // slot 18
		if (!object->Unlimbo(where, DirType::North)) {
			object->UnInit();
		}
	}
	return true;
}
