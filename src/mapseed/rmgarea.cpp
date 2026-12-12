// The random-map generator's connected-area marker (wave 23a): the cells
// reached from a start over blank cells of its level (or over wet ones),
// and the cells round them.
#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

namespace {

// GetCellAt's lookup in line: the global map's array, the invalid cell
// (its MapCoords set to `at`) for a missing one.
CellClass * CellOrInvalid(CellStruct const & at)
{
	int const index = at.Y * 0x200 + at.X;
	CellClass * cell = nullptr;
	if (index >= 0 && index < 0x40000) {
		cell = MapClass::Instance.Cells.Items[index]; // 0x87F924
	}
	if (cell == nullptr) {
		MapClass::InvalidCell.MapCoords = at; // 0xABDC74
		cell = &MapClass::InvalidCell; // 0xABDC50
	}
	return cell;
}

} // namespace

// gamemd 0x585930 RMG::MarkArea(MapClass &, CellStruct const *, bool) (?)
void RMG::MarkArea(MapClass & map, CellStruct const * start, bool water)
{
	// Two lists on the stack: the cells still to look round (growing by
	// 1,000) and every cell taken (growing by 100).
	DynamicVectorClass<CellStruct> open;
	open.CapacityIncrement = 1000;
	DynamicVectorClass<CellStruct> taken;
	taken.CapacityIncrement = 100;
	// Every record's +0x49 (taken) and +0x4A (near) cleared, from the last.
	for (int i = AStarClass::MapCellDimension * AStarClass::MapCellDimension - 1; i >= 0; --i) { // 0x89C2DC
		RMGCellDataStruct * const record = CellAt(i); // 0x58C2C0
		record->unknown_bool_49 = false;
		record->unknown_bool_4A = false;
	}
	open.AddItem(*start); // in line
	taken.AddItem(*start); // in line
	// The legality tests are MapClass::CoordinatesLegal in line, on `map`.
	if (map.CoordinatesLegal(*start)) {
		CellAt(*start)->unknown_bool_49 = true; // 0x58C2A0
	}
	int const level = CellOrInvalid(*start)->Level; // +0x11B
	while (open.Count != 0) {
		// The last cell taken off (RemoveItem in line).
		CellStruct const at = open.Items[open.Count - 1];
		--open.Count;
		for (int direction = 0; direction < 8; ++direction) {
			CellStruct const next = at + Unsorted::AdjacentCell[direction & 7]; // 0x89F688; 0x42D510
			if (!map.CoordinatesLegal(next)) {
				continue;
			}
			RMGCellDataStruct * const record = CellAt(next);
			CellClass const * const cell = CellOrInvalid(next);
			if (record->unknown_bool_49) {
				continue;
			}
			bool fits;
			if (water) {
				fits = cell->Tile_Is_Wet(); // 0x4865D0
			} else {
				fits = cell->Level == level && cell->Tile_Is_Blank(); // 0x486380
			}
			if (!fits) {
				continue;
			}
			open.AddItem(next); // in line
			taken.AddItem(next); // 0x589C50
			record->unknown_bool_49 = true;
		}
	}
	// Each taken cell's 3 x 3 square: +0x4A on the legal cells
	// (CoordinatesLegal called).
	for (int i = 0; i < taken.Count; ++i) {
		CellStruct const centre = taken.Items[i];
		for (int y = centre.Y - 1; y < centre.Y + 2; ++y) {
			for (int x = centre.X - 1; x < centre.X + 2; ++x) {
				CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
				if (map.CoordinatesLegal(cell)) { // 0x568300
					CellAt(cell)->unknown_bool_4A = true;
				}
			}
		}
	}
}
