#include "mapseed/mapregionclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "mapseed/rmgcells.h"

// The random-map generator's region members (wave 17b, middle range).

// gamemd 0x58BC30 MapRegionClass::Array initializer (?)
// gamemd 0x58BC70 MapRegionClass::Array exit routine (?)
DynamicVectorClass<MapRegionClass *> MapRegionClass::Array; // 0xABDF90: empty, growing by 10
int MapRegionClass::NextIndex = 0; // 0xABED14

// gamemd 0x58BF70 MapRegionClass::MapRegionClass(CellStruct)
MapRegionClass::MapRegionClass(CellStruct cell)
{
	MapClass const & map = MapClass::Instance; // 0x87F7E8
	ArrayIndex = NextIndex;                              // +0x08; 0xABED14
	Level = map.GetCellAt(cell)->Level;                  // +0x10; 0x5657A0, +0x11B sign extended
	Wet = map.GetCellAt(cell)->Tile_Is_Wet();            // +0x14; the cell is looked up again; 0x4865D0
	// GreenTile (+0x15) is not written by the original (whatever the
	// allocation held); here it keeps its default, false.
	BaseCellCoords = cell;                               // +0x16
	unknown_bool_1A = false;                             // +0x1A
	unknown_bool_1B = true;                              // +0x1B
	// Cells: an empty DynamicVectorClass (initialized, not allocated, no
	// count), its increment 10 and then 100000.
	Cells.CapacityIncrement = 100000;                    // +0x3C
	++NextIndex;
	Array.AddItem(this); // in line: nothing when full and it may not grow
}

// gamemd 0x58C070 MapRegionClass::~MapRegionClass()
// gamemd 0x5AC290 MapRegionClass::~MapRegionClass() (deleting)
MapRegionClass::~MapRegionClass()
{
	if (SpareStarts != nullptr) { // +0x00
		delete SpareStarts;       // slot 0, flag 1
		SpareStarts = nullptr;
	}
	// The first entry that is this region (FindItemIndex through the
	// vtable, slot 4), the ones after it moved down.
	int const index = Array.FindItemIndex(this);
	if (index != -1) {
		Array.RemoveItem(index);
	}
	// Then Cells' destructor (VectorClass's, in line): its block freed when
	// it owns one.
}

// gamemd 0x58CE90 MapRegionClass::DeleteAll() (?)
void MapRegionClass::DeleteAll()
{
	if (RMG::Cells != nullptr) { // 0xABED10
		int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
		for (int i = 0; i < count; ++i) {
			RMG::Cells[i].MapRegionIndex = -1; // +0x38
			RMG::Cells[i].unknown_3C = -1;     // +0x3C
		}
	}
	// From the count read before the regions go; each destructor takes its
	// region out of the list, so the index stays inside it.
	for (int i = Array.Count - 1; i >= 0; --i) { // +0x10
		MapRegionClass * const region = Array.Items[i];
		if (region != nullptr) {
			delete region; // the destructor in line, then operator delete (0x7C8B3D)
		}
	}
	NextIndex = 0;
}

// gamemd 0x58C2D0 MapRegionClass::Count_Cells() (?)
void MapRegionClass::Count_Cells()
{
	NumValidCells = 0; // +0x0C
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		RMGCellDataStruct const & record = RMG::Cells[i]; // 0xABED10, re-read after each count
		if (record.MapRegionIndex == ArrayIndex && (record.Coords.X != 0 || record.Coords.Y != 0)) { // +0x38; +0x08
			++NumValidCells;
		}
	}
}

// gamemd 0x58D5A0 MapRegionClass::Raise_Cells(char) (?)
void MapRegionClass::Raise_Cells(char amount)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset();   // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (RMG::Region(cell->MapCoords) == ArrayIndex) { // in line; +0x24, +0x08
			cell->Level = static_cast<char>(cell->Level + amount); // +0x11B
		}
	}
}

// gamemd 0x58D410 MapRegionClass::BorderCells() const (?)
DynamicVectorClass<CellStruct> * MapRegionClass::BorderCells() const
{
	// operator new (0x18 bytes); VectorClass(0, null), then the dynamic
	// vector's vtable, a growth of 10 and no count.
	DynamicVectorClass<CellStruct> * const border = new DynamicVectorClass<CellStruct>();
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (RMG::Region(cell->MapCoords) != ArrayIndex) { // in line; +0x24; +0x08
			continue;
		}
		bool edge = false;
		for (int facing = 0; facing < 8; ++facing) {
			CellClass const * const near = cell->GetNeighbourCell(static_cast<FacingType>(facing)); // 0x481810
			if (RMG::IsInsideMap(near->MapCoords) && RMG::Region(near->MapCoords) != ArrayIndex) { // in line
				edge = true;
			}
		}
		if (edge) {
			border->AddItem(cell->MapCoords); // in line
		}
	}
	return border;
}

namespace {

CellStruct Next(CellStruct const & cell, int facing)
{
	CellStruct const & step = Unsorted::AdjacentCell[facing & 7]; // 0x89F688
	return CellStruct{static_cast<short>(cell.X + step.X), static_cast<short>(step.Y + cell.Y)};
}

int RecordIndex(CellStruct const & cell)
{
	return cell.Y * AStarClass::MapCellDimension + cell.X; // 0x89C2DC
}

} // namespace

// gamemd 0x58E5D0 MapRegionClass::EdgeCells() const (?)
DynamicVectorClass<CellStruct> * MapRegionClass::EdgeCells() const
{
	DynamicVectorClass<CellStruct> * const edge = new DynamicVectorClass<CellStruct>(); // operator new (0x18)
	int const half = NumValidCells / 2; // +0x0C
	edge->CapacityIncrement = half < 10 ? 10 : half;
	for (int i = Cells.Count - 1; i >= 0; --i) { // +0x38
		CellStruct const cell = Cells.Items[i]; // +0x2C
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const near = Next(cell, facing);
			if (RMG::IsInsideMap(near) && RMG::Region(near) != ArrayIndex) { // in line
				edge->AddItem(cell); // in line
				break;
			}
		}
	}
	return edge;
}

// gamemd 0x58E740 MapRegionClass::Spread(int) (?)
bool MapRegionClass::Spread(int steps)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	DynamicVectorClass<CellStruct> * round = BorderCells(); // 0x58D410
	for (int step = 0; step < steps; ++step) {
		DynamicVectorClass<CellStruct> * const next = new DynamicVectorClass<CellStruct>();
		next->CapacityIncrement = round->Count * 3;
		for (int i = 0; i < round->Count; ++i) {
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = Next(round->Items[i], facing);
				if (!RMG::IsInsideMap(near) || map.GetCellAt(near)->Level != Level) { // in line; +0x10
					continue;
				}
				RMGCellDataStruct & record = RMG::Cells[RecordIndex(near)]; // 0xABED10
				int const owner = record.MapRegionIndex;
				if (owner == -1 && (map.GetCellAt(near)->Tile_Is_Blank() || map.GetCellAt(near)->Tile_Is_Green())) {
					next->AddItem(near); // in line
					record.MapRegionIndex = ArrayIndex;             // +0x08
					map.GetCellAt(near)->Level = static_cast<char>(Level);
				} else if (owner != ArrayIndex) {
					delete round; // slot 0, flag 1
					delete next;
					return false;
				}
			}
		}
		delete round;
		round = next;
	}
	delete round;
	return true;
}

// gamemd 0x58E9B0 MapRegionClass::Flood() (?)
bool MapRegionClass::Flood()
{
	DynamicVectorClass<CellStruct> * const border = BorderCells(); // 0x58D410
	// A stack on the frame (VectorClass(0, null)) that grows by 50000 (its
	// SetCapacity called directly, 0x42F860).
	DynamicVectorClass<CellStruct> open(0, nullptr);
	open.CapacityIncrement = 50000;
	for (int i = 0; i < border->Count; ++i) {
		open.AddItem(border->Items[i]); // in line
	}
	delete border;
	while (open.Count > 0) {
		CellStruct const cell = open.Items[open.Count - 1];
		--open.Count; // the last taken off (RemoveItem in line)
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const near = Next(cell, facing);
			if (!RMG::IsInsideMap(near)) { // in line
				continue;
			}
			RMGCellDataStruct & record = RMG::Cells[RecordIndex(near)]; // 0xABED10
			if (record.MapRegionIndex == -1 && record.unknown_bool_4B) { // +0x38, +0x4B
				record.MapRegionIndex = ArrayIndex;
				open.AddItem(near);
			}
		}
	}
	// The stack's block freed when it owns one (the destructor).
	return true;
}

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
