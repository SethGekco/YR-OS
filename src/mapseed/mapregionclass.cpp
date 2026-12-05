#include "mapseed/mapregionclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"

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

// gamemd 0x58C100 MapRegionClass::Delete_Regions() (?)
void MapRegionClass::Delete_Regions()
{
	NextIndex = 0; // 0xABED14, before the regions go
	// The count read once; each destructor takes its region out of the
	// list, so the index stays inside it.
	for (int i = Array.Count - 1; i >= 0; --i) { // 0xABDFA0
		MapRegionClass * const region = Array.Items[i]; // 0xABDF94
		if (region != nullptr) {
			delete region; // the destructor in line, then operator delete (0x7C8B3D)
		}
	}
}

// gamemd 0x58C320 MapRegionClass::Random_Cell(CellStruct *) const (?)
CellStruct * MapRegionClass::Random_Cell(CellStruct * result) const
{
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	RMGCellDataStruct const * record;
	do {
		record = &RMG::Cells[MapSeed_DrawIndex(count)]; // 0xABE890 (0x65C780), 0x7ED898; 0xABED10
	} while (record->MapRegionIndex != ArrayIndex || (record->Coords.X == 0 && record->Coords.Y == 0)); // +0x38, +0x08
	*result = record->Coords;
	return result;
}

// gamemd 0x58C3B0 MapRegionClass::Random_Blank_Cell(CellStruct *) const (?)
CellStruct * MapRegionClass::Random_Blank_Cell(CellStruct * result) const
{
	int tries = 0;
	for (;;) {
		CellStruct at;
		Random_Cell(&at); // its loop, in line
		if (++tries > 200) {
			*result = CellStruct{0, 0};
			return result;
		}
		if (MapClass::Instance.GetCellAt(at)->Tile_Is_Blank()) { // 0x87F7E8, 0x5657A0; 0x486380
			*result = at;
			return result;
		}
	}
}

// gamemd 0x58C4A0 MapRegionClass::Random_Inner_Cell(CellStruct *) const (?)
CellStruct * MapRegionClass::Random_Inner_Cell(CellStruct * result) const
{
	// Quirk kept: each drawn record is copied over the grid's first record
	// (the grid's address read once, at the start); the copy is looked at.
	RMGCellDataStruct * const first = RMG::Cells; // 0xABED10
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	int draws = 0;
	for (;;) {
		int const index = MapSeed_DrawIndex(count);
		*first = RMG::Cells[index]; // rep movs, 0x14 words
		if (++draws >= 100) {
			*result = CellStruct{0, 0};
			return result;
		}
		if (first->MapRegionIndex == ArrayIndex && (first->Coords.X != 0 || first->Coords.Y != 0) // +0x38
			&& first->unknown_bool_44 && MapClass::Instance.GetCellAt(first->Coords)->Tile_Is_Blank()) { // +0x44; 0x5657A0, 0x486380
			*result = first->Coords;
			return result;
		}
	}
}

// gamemd 0x58D120 MapRegionClass::Hand_Over(int, int) (?)
void MapRegionClass::Hand_Over(int region, int level)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		RMGCellDataStruct & record = RMG::Cells[i]; // 0xABED10, read again each step
		if (record.MapRegionIndex != ArrayIndex) { // +0x38; +0x08
			continue;
		}
		record.MapRegionIndex = region;
		record.unknown_bool_4B = false; // +0x4B
		CellClass * const cell = map.GetCellAt(record.Coords); // 0x5657A0
		cell->IsoTileTypeIndex = 0; // +0x38
		cell->SubTileIndex = 0;     // +0x11A
		if (level != -1) {
			cell->Level = static_cast<char>(level); // +0x11B
		}
	}
	NumValidCells = 0; // +0x0C
}

// gamemd 0x58D1C0 MapRegionClass::Mark_Rings(int, int) (?)
void MapRegionClass::Mark_Rings(int rings, int region)
{
	DynamicVectorClass<CellStruct> * ring = BorderCells(); // 0x58D410
	if (rings > 1) {
		int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
		for (int i = 0; i < count; ++i) {
			RMG::Cells[i].unknown_3C = -1; // +0x3C
		}
	}
	for (int step = 0; step < rings; ++step) {
		for (int i = ring->Count - 1; i >= 0; --i) { // +0x10
			CellStruct const cell = ring->Items[i];
			if (RMG::Cells != nullptr) { // 0xABED10
				RMG::Cells[RecordIndex(cell)].MapRegionIndex = region; // +0x38
			}
		}
		if (step >= rings - 1) {
			continue;
		}
		// The next ring: operator new(0x18), the vector constructed in line
		// (0x42FCB0, vtable 0x7E3890), its increment the ring's count.
		DynamicVectorClass<CellStruct> * const next = new DynamicVectorClass<CellStruct>();
		next->CapacityIncrement = ring->Count; // +0x14
		for (int i = ring->Count - 1; i >= 0; --i) {
			CellStruct const cell = ring->Items[i];
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = Next(cell, facing); // 0x89F688
				if (!RMG::IsInsideMap(near)) { // in line; 0xABED04, 0xABED08
					continue;
				}
				RMGCellDataStruct & record = RMG::Cells[RecordIndex(near)];
				if (record.MapRegionIndex == ArrayIndex && record.unknown_3C != step + 1) {
					next->AddItem(near); // in line
					record.unknown_3C = step + 1;
				}
			}
		}
		delete ring; // slot 0, flag 1
		ring = next;
	}
	delete ring;
	if (rings > 1) {
		int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension;
		for (int i = 0; i < count; ++i) {
			RMG::Cells[i].unknown_3C = -1;
		}
	}
}

// gamemd 0x58EEA0 MapRegionClass::Mark_Interior() (?)
void MapRegionClass::Mark_Interior()
{
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		RMG::Cells[i].unknown_bool_44 = false; // 0xABED10; +0x44
	}
	Mark_Rings(8, -2); // 0x58D1C0
	for (int i = 0; i < count; ++i) {
		RMGCellDataStruct & record = RMG::Cells[i];
		if (record.MapRegionIndex == ArrayIndex) { // +0x38; +0x08
			record.unknown_bool_44 = true;
		} else if (record.MapRegionIndex == -2) {
			record.MapRegionIndex = ArrayIndex;
		}
	}
}

// gamemd 0x594190 MapRegionClass::Give_Rect(RectangleStruct const *, int) (?)
void MapRegionClass::Give_Rect(RectangleStruct const * rect, int region)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	for (int y = rect->Y; y < rect->Height + rect->Y; ++y) {
		for (int x = rect->X; x < rect->Width + rect->X; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			if (!RMG::IsInsideMap(cell)) { // in line; 0xABED04, 0xABED08
				continue;
			}
			if (RMG::Cells != nullptr) { // 0xABED10
				RMG::Cells[RecordIndex(cell)].MapRegionIndex = region; // +0x38
			}
			CellClass * const target = map.GetCellAt(cell); // 0x5657A0
			MapRegionClass const * const owner = RMG::FindRegion(region); // 0x5943E0's loop, in line
			if constexpr (Fixes::Enabled) {
				// FIX RectRegionNone: with no region of that number the
				// executable reads the Level of a null region (address 0x10);
				// this leaves the cell's Level as it was.
				if (owner == nullptr) {
					continue;
				}
			}
			target->Level = static_cast<char>(owner->Level); // +0x11B; +0x10
		}
	}
}

// gamemd 0x5942F0 MapRegionClass::Take_Rect(RectangleStruct const *) const (?)
void MapRegionClass::Take_Rect(RectangleStruct const * rect) const
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	for (int y = rect->Y; y < rect->Height + rect->Y; ++y) {
		for (int x = rect->X; x < rect->Width + rect->X; ++x) {
			CellStruct const cell{static_cast<short>(x), static_cast<short>(y)};
			if (!RMG::IsInsideMap(cell)) { // in line
				continue;
			}
			if (RMG::Cells != nullptr) {
				RMG::Cells[RecordIndex(cell)].MapRegionIndex = ArrayIndex; // +0x38; +0x08
			}
			map.GetCellAt(cell)->Level = static_cast<char>(Level); // 0x5657A0; +0x11B; +0x10
		}
	}
}
