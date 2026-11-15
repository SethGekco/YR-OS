#include "mapseed/mapregionclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "mapseed/rmgcells.h"

// The random-map generator's region members (wave 17b, middle range).

DynamicVectorClass<MapRegionClass *> MapRegionClass::Array; // 0xABDF90

// gamemd 0x594010 MapRegionClass::CanTakeRect(RectangleStruct const *, int) const (?)
bool MapRegionClass::CanTakeRect(RectangleStruct const * rect, int otherRegion) const
{
	MapClass const & map = MapClass::Instance; // 0x87F7E8
	// The corners as 16-bit words (they wrap as the executable's do).
	short const left = static_cast<short>(rect->X);
	short const top = static_cast<short>(rect->Y);
	short const right = static_cast<short>(rect->Width - 1 + rect->X);
	short const bottom = static_cast<short>(rect->Y - 1 + rect->Height);
	CellStruct const corners[4] = {{left, top}, {right, top}, {left, bottom}, {right, bottom}};
	for (CellStruct const & corner : corners) {
		if (!map.IsWithinUsableArea(corner, true)) { // 0x578460
			return false;
		}
	}
	for (int y = rect->Y; y < rect->Y + rect->Height; ++y) { // +0x04, +0x0C; read again each row
		for (int x = rect->X; x < rect->Width + rect->X; ++x) { // +0x00, +0x08
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			// The grid's region, inline (the words sign extended).
			int region = -1;
			if (RMG::Cells != nullptr) { // 0xABED10
				region = RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X].MapRegionIndex; // 0x89C2DC; +0x38
			}
			if (region != ArrayIndex && region != otherRegion) { // +0x08
				return false;
			}
			if (!map.GetCellAt(cell)->Tile_Is_Blank()) { // 0x5657A0, 0x486380
				return false;
			}
		}
	}
	return true;
}
