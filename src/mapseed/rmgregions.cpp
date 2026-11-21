#include "mapseed/rmgcells.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/randomizer.h"

#include <cmath>

// The random-map generator's regions (wave 20a): the flood fill that
// grows a region from a cell over the cells of its level and kind, the
// border of a region, and the passes that cover the map with regions.
// Ghidra FUN_ functions of the generator's code, named by behavior.

int RMG::DefaultLevel = 0; // 0xABE2E4: nothing in the executable writes it

namespace {

int RecordIndex(CellStruct const & cell)
{
	return cell.Y * AStarClass::MapCellDimension + cell.X; // 0x89C2DC
}

// Wet or green (CellClass::Tile_Is_Wet, Tile_Is_Green): the kind a region
// keeps to.
bool WetOrGreen(CellClass const * cell)
{
	return cell->Tile_Is_Wet() || cell->Tile_Is_Green(); // 0x4865D0, 0x4867B0
}

// Every map cell whose record's region is `from` goes to region `to`
// (unknown_bool_4B false), without a tile (index 0, cell 0) at `level`
// (DefaultLevel's low byte for -1). The two small-area paths of
// GrowRegion, in line there.
void MergeCells(int from, int to, int level)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		RMGCellDataStruct & record = RMG::Cells[RecordIndex(cell->MapCoords)]; // 0xABED10; +0x24
		if (record.MapRegionIndex == from) { // +0x38
			record.MapRegionIndex = to;
			record.unknown_bool_4B = false;   // +0x4B
			cell->IsoTileTypeIndex = 0;       // +0x38
			cell->SubTileIndex = 0;           // +0x11A
			cell->Level = static_cast<char>(level != -1 ? level : RMG::DefaultLevel); // +0x11B
		}
	}
}

} // namespace

// gamemd 0x5A0700 MapSeedClass::RegionBorder(int) const (?)
DynamicVectorClass<CellStruct> * MapSeedClass::RegionBorder(int region) const
{
	// operator new (0x18 bytes); an empty list whose growth is the product
	// of +0x180 and +0x184 (with a product of 0 or less nothing can be
	// added: the list starts with no room).
	DynamicVectorClass<CellStruct> * const border = new DynamicVectorClass<CellStruct>();
	border->CapacityIncrement = unknown_184 * unknown_180; // +0x184, +0x180
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		CellStruct const at = RMG::Cells[i].Coords; // 0xABED10, read before the null test below
		if (at.X == 0 && at.Y == 0) {
			continue;
		}
		if (RMG::Region(at) != region) { // in line
			continue;
		}
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const near{static_cast<short>(at.X + Unsorted::AdjacentCell[facing].X),
				static_cast<short>(Unsorted::AdjacentCell[facing].Y + at.Y)}; // 0x89F688
			if (RMG::IsInsideMap(near) && RMG::Region(near) != region) { // in line
				border->AddItem(at); // in line
				break;
			}
		}
	}
	return border;
}

// gamemd 0x58C800 RMG::GrowRegion(CellClass *) (?)
MapRegionClass * RMG::GrowRegion(CellClass * start)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int id = MapRegionClass::NextIndex; // 0xABED14
	// The cells still to look at, a stack (the last one first) growing by
	// 50000; the start cell first (AddItem in line).
	DynamicVectorClass<CellStruct> open(0, nullptr); // 0x42FCB0
	open.CapacityIncrement = 50000;
	open.AddItem(start->MapCoords); // +0x24
	bool const kind = WetOrGreen(start);
	int const level = start->Level; // +0x11B, sign extended
	int popped = 0;
	if (open.Count != 0) {
		do {
			CellStruct const cell = open.Items[open.Count - 1];
			open.RemoveItem(open.Count - 1); // in line
			// +0x3C is written without a test for the grid (every caller
			// has one); the region with it.
			Cells[RecordIndex(cell)].unknown_3C = id; // 0xABED10
			if (Cells != nullptr) {
				Cells[RecordIndex(cell)].MapRegionIndex = id;
			}
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = cell + Unsorted::AdjacentCell[facing & 7]; // 0x42D510; 0x89F688
				RMGCellDataStruct & record = Cells[RecordIndex(near)];
				if (!IsInsideMap(near) || record.MapRegionIndex != -1 || record.unknown_3C == id) { // in line
					continue;
				}
				record.unknown_3C = id;
				if (map.GetCellAt(near)->Level != level) { // 0x5657A0
					continue;
				}
				if (WetOrGreen(map.GetCellAt(near)) == kind) { // the cell looked up for each test
					open.AddItem(near); // in line
				}
			}
			++popped;
		} while (open.Count != 0);
		if (popped > 74) {
			goto make;
		}
	}
	if (!kind) {
		// A small dry area is given to a neighbouring region.
		if (id == 0) {
			// The first region: a random cell of region 0's border
			// (MapSeedClass::RegionBorder, a raw draw scaled over the
			// count as MapSeed_RandomRanged does, in line; an empty border
			// would read past the list in the original).
			DynamicVectorClass<CellStruct> * const border = MapSeedClass::Instance.RegionBorder(0); // 0xABDFD8
			unsigned const last = static_cast<unsigned>(border->Count - 1);
			double const range = static_cast<double>(static_cast<unsigned>(border->Count));
			unsigned pick;
			do {
				double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890; 0x65C780
				pick = static_cast<unsigned>(FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(draw, range), 2.3283064370807974e-10))); // 0x7ED898; 0x7C5F00
			} while (pick > last);
			CellStruct const chosen = border->Items[pick];
			bool merged = false;
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = chosen + Unsorted::AdjacentCell[facing & 7];
				if (!IsInsideMap(near)) {
					continue;
				}
				if (map.GetCellAt(near)->Level == map.GetCellAt(chosen)->Level || map.GetCellAt(near)->Tile_Is_Wet()) {
					continue;
				}
				// Region 0's cells go back to no region at that
				// neighbour's level.
				MergeCells(0, -1, map.GetCellAt(near)->Level);
				merged = true;
				break;
			}
			delete border; // slot 0, flag 1
			if (merged) {
				return nullptr;
			}
			goto make;
		}
		// Another region: the one at (X - 1, Y), or (X, Y - 1) when that
		// is outside the generator's map; outside too, a region is made
		// after all.
		CellStruct near{static_cast<short>(start->MapCoords.X - 1), start->MapCoords.Y};
		if (!IsInsideMap(near)) {
			near = CellStruct{start->MapCoords.X, static_cast<short>(start->MapCoords.Y - 1)};
		}
		if (IsInsideMap(near)) {
			int const target = Cells == nullptr ? -1 : Cells[RecordIndex(near)].MapRegionIndex;
			MergeCells(id, target, map.GetCellAt(near)->Level);
			return nullptr;
		}
	}
make:
	{
		MapRegionClass * const region = new MapRegionClass(start->MapCoords); // operator new (0x50); 0x58BF70
		region->Level = level;      // +0x10
		region->Wet = kind;         // +0x14
		region->NumValidCells = 0;  // +0x0C
		int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension;
		for (int i = 0; i < count; ++i) {
			if (Cells[i].MapRegionIndex == region->ArrayIndex
				&& Cells[i].Coords != CellStruct{0, 0}) { // 0x5AC370
				++region->NumValidCells;
			}
		}
		return region;
	}
}

// gamemd 0x58CF90 RMG::GrowWetRegions() (?)
void RMG::GrowWetRegions()
{
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		// The grid is read again after each record (the fill below writes
		// through it).
		CellClass * const cell = MapClass::Instance.GetCellAt(Cells[i].Coords); // 0x5657A0
		if (Cells[i].MapRegionIndex == -1 && Cells[i].Coords != CellStruct{0, 0} && WetOrGreen(cell)) {
			GrowRegion(cell); // the region is not read
		}
	}
}

// gamemd 0x58D010 RMG::GrowAllRegions(bool) (?)
void RMG::GrowAllRegions(bool flag)
{
	int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = 0; i < count; ++i) {
		RMGCellDataStruct const & record = Cells[i]; // 0xABED10
		if (record.MapRegionIndex != -1 || (record.Coords.X == 0 && record.Coords.Y == 0)) {
			continue;
		}
		MapRegionClass * const region = GrowRegion(MapClass::Instance.GetCellAt(record.Coords));
		if (region != nullptr) {
			region->unknown_bool_1A = flag; // +0x1A
		}
	}
}

// gamemd 0x58C6F0 RMG::CutCost(CellStruct const *, CellStruct const *, double) (?)
double RMG::CutCost(CellStruct const * from, CellStruct const * to, double heading)
{
	int const dx = to->X - from->X;
	int const dy = to->Y - from->Y;
	double const distance = Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
	double angle;
	if (dx == 0) {
		angle = 1.5707963267948966; // 0x7E2820
	} else {
		angle = Math::atan(-FPU::Chop_Divide(static_cast<double>(dy), static_cast<double>(dx))); // 0x4CADE0
		if (dx < 0) {
			angle = FPU::Chop_Add(angle, 3.141592653589793); // 0x7E44D0
		}
	}
	angle = std::fabs(FPU::Chop_Subtract(angle, heading));
	// The value is stored back into `heading`'s slot after each test; the
	// result is the same.
	while (angle >= 6.283185307179586) { // 0x7E3CC0
		angle = FPU::Chop_Subtract(angle, 6.283185307179586);
	}
	if (angle > 3.141592653589793) {
		angle = FPU::Chop_Subtract(6.283185307179586, angle);
	}
	double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890; 0x65C780
	double const jitter = FPU::Chop_Multiply(FPU::Chop_Multiply(draw, 2.3283064370807974e-10), 2.5); // 0x7ED898, 0x7ED6A8
	double const turn = FPU::Chop_Multiply(1.5, angle);                                            // 0x7ED6B8
	return FPU::Chop_Add(FPU::Chop_Add(jitter, turn), FPU::Chop_Multiply(0.15, distance));            // 0x7ED6B0
}
