#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

// One region of the random-map generator (YRpp Vault.h MapRegionClass,
// 0x50 bytes; no vtable). Wave 17b, middle range: declared for the
// generator's region lookup (RMG::FindRegion) and the rectangle test
// (map/mapregionclass.cpp); field names are YRpp's. The fields past +0x24
// (YRpp: a DynamicVectorClass<CellStruct> of the region's cells and four
// dwords) are not declared yet, nor is the constructor (0x58BF70) and the
// destructor (0x58C070): the object the region owns at +0x00 (deleted
// through its vtable) is not identified.
class MapRegionClass
{
public:
	// (?) The generator's regions (the static object at 0xABDF90 that the
	// initializer 0x58BC30 builds: an empty list growing by 10). Named by
	// behavior.
	static DynamicVectorClass<MapRegionClass *> Array; // 0xABDF90

	// (?) Whether the rectangle `rect` (the cells X .. X + Width - 1 by
	// Y .. Y + Height - 1) can be taken for this region: its four corners
	// lie in the map's usable area (MapClass::IsWithinUsableArea with the
	// level check: top left, top right, bottom left, bottom right), and
	// every cell of it belongs to this region (ArrayIndex) or to
	// `otherRegion` by the generator's grid (-1 without a grid) and has no
	// tile (CellClass::Tile_Is_Blank). The cells are walked row by row; the
	// first that fails answers false. Named by behavior; the generator's
	// placers (0x5910F0, 0x591740, 0x591D80, ...) call it.
	bool CanTakeRect(RectangleStruct const * rect, int otherRegion) const;

	int unknown_00 = 0;          // +0x00
	int unknown_04 = 0;          // +0x04
	int ArrayIndex = 0;          // +0x08
	int NumValidCells = 0;       // +0x0C
	int Level = 0;               // +0x10
	bool Wet = false;            // +0x14
	bool GreenTile = false;      // +0x15
	CellStruct BaseCellCoords{}; // +0x16
	bool unknown_bool_1A = false; // +0x1A
	bool unknown_bool_1B = false; // +0x1B
	int unknown_1C = 0;          // +0x1C
	int unknown_20 = 0;          // +0x20
	bool unknown_24 = false;     // +0x24
};
