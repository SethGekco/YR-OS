#include "mapseed/mapseedclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/priorityqueue.h"
#include "runtime/randomizer.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

// The random-map generator's LATs, rocks and trees (wave 20a): the chances
// of rough, sand and green patches per record, the patches laid by
// distance from a cell, then the trees in clumps and the rocks (overlays)
// scattered. Ghidra FUN_ functions of the generator's code, named by
// behavior.

namespace {

RMGCellDataStruct & Record(CellStruct const & cell)
{
	return RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X]; // 0xABED10, 0x89C2DC
}

CellStruct NodeCell(PriorityQueueNode const * node)
{
	CellStruct cell;
	std::memcpy(&cell, &node->Unknown00, sizeof(cell));
	return cell;
}

void SetNodeCell(PriorityQueueNode * node, CellStruct const & cell)
{
	std::memcpy(&node->Unknown00, &cell, sizeof(cell));
}

// A node's key: its straight-line distance from `from` plus a draw of
// 0 .. 5 (0x65C780 times 5.0 times 2^-32, 0x7ED808 / 0x7ED800, 0x7ED898),
// as a float.
float PatchKey(CellStruct const & from, CellStruct const & cell)
{
	int const dx = from.X - cell.X;
	int const dy = from.Y - cell.Y;
	double const line = Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
	double const jitter = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 5.0),
		2.3283064370807974e-10);
	return FPU::Chop_To_Float(FPU::Chop_Add(jitter, line));
}

// The heap the patches build in line (0x14 bytes from operator new): no
// left or right node yet, `capacity` slots (and slot 0) cleared, emptied.
PriorityQueueClass * NewQueue(int capacity)
{
	auto * const queue = new PriorityQueueClass;
	queue->LMost = nullptr;
	queue->RMost = reinterpret_cast<PriorityQueueNode *>(~static_cast<std::uintptr_t>(0));
	queue->Count = 0;
	queue->Capacity = capacity;
	// capacity * 4 + 4 bytes in the executable: capacity + 1 slots of 4
	// bytes; sized here by the host's pointer.
	queue->Nodes = static_cast<PriorityQueueNode **>(
		::operator new((static_cast<std::size_t>(capacity) + 1) * sizeof(PriorityQueueNode *)));
	for (int i = 0; i <= queue->Capacity; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->Clear(); // in line
	return queue;
}

// The pop the patches inline: the top node, the last one moved up to its
// place (its slot cleared, Count one less) and sunk with SiftDown(1)
// (0x5AD870); null for an empty heap.
PriorityQueueNode * PopTop(PriorityQueueClass & queue)
{
	if (queue.Count == 0) {
		return nullptr;
	}
	PriorityQueueNode * const top = queue.Nodes[1];
	queue.Nodes[1] = queue.Nodes[queue.Count];
	queue.Nodes[queue.Count] = nullptr;
	--queue.Count;
	queue.SiftDown(1);
	return top;
}

// A Gaussian deviate (MapSeedGaussian, 0xABDFB8) times `spread` plus
// `middle`, drawn again until it lies within `low` .. `high` (below `low`
// first, then above `high`, the in-line loops' order). The low test is
// fcomp's C0, set for a NaN too: a NaN is drawn again.
double DrawWithin(double spread, double middle, double low, double high)
{
	double value;
	do {
		do {
			value = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), spread), middle); // 0x5980C0
		} while (!(value >= low));
	} while (value > high);
	return value;
}

// The chance rolls: fcomp of the draw against the chance testing C0
// ("below"), which a NaN chance sets too: a NaN chance always passes.
bool RollBelow(double roll, double chance)
{
	return !(roll >= chance);
}

// The size of a LAT patch round a mean of `mean` (20 .. 40 from the
// caller): a deviate of 20 round it (38 round 42 when the mean is out of
// range, which a mean from 20 .. 40 never is) within 4 .. 80.
int PatchSize(int mean)
{
	double middle = static_cast<double>(mean);
	double spread = 20.0; // 0x7E44C8
	if (FPU::Chop_Subtract(middle, 20.0) > 80.0 || FPU::Chop_Add(middle, 20.0) < 4.0) { // 0x7EDAC8, 0x7E3CC8
		spread = 38.0;
		middle = 42.0;
	}
	return FPU::Ftol(DrawWithin(spread, middle, 4.0, 80.0)); // 0x7C5F00
}

// The number of trees: (Width * 0.1 + 0.7) * Vegetation % of MaxTrees.
int TreeCount(MapSeedClass const & seed)
{
	double const scale = FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(seed.Width), 0.1), 0.7); // +0x64; 0x7E3860, 0x7EDAC0
	double const share = FPU::Chop_Multiply(static_cast<double>(seed.Vegetation), 0.01); // +0x5C; 0x7E3808
	return FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(scale, share), static_cast<double>(seed.MaxTrees))); // +0x2FC
}

// The clumps of trees both LAT passes end with: up to 100 clumps until
// `count` trees stand, each round a random blank cell of the grid (the
// record's cell drawn by `drawIndex`, a record other than (0, 0); (0, 0)
// after 200 records), its density a deviate of 0.1 round 0.2 within
// 0.05 .. 0.4 and its size one of 10 round 25 within 10 .. 35.
template<class DrawIndex>
void PlantClumps(MapSeedClass & seed, int count, DrawIndex drawIndex)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	for (int clumps = 0; count > 0 && clumps < 100; ++clumps) {
		CellStruct at;
		int records = 0;
		for (;;) {
			int index;
			do {
				index = drawIndex();
			} while (RMG::Cells[index].Coords == CellStruct{0, 0}); // 0x42D470, 0x50E470
			++records;
			at = RMG::Cells[index].Coords;
			if (records > 200) {
				at = CellStruct{0, 0};
				break;
			}
			if (map.GetCellAt(at)->Tile_Is_Blank()) { // 0x5657A0, 0x486380
				break;
			}
		}
		double const density = DrawWithin(0.1, 0.2, 0.05, 0.4); // 0x7E3860, 0x7E3548, 0x7E8AE8, 0x7E3550
		double const size = DrawWithin(10.0, 25.0, 10.0, 35.0); // 0x7E44A8, 0x7EDAB8, 0x7EDA10
		count -= seed.PlaceTreePatch(map.GetCellAt(at), FPU::Ftol(size), density); // 0x5A45E0
	}
}

} // namespace

// gamemd 0x5A38C0 MapSeedClass::SetPatchChances() (?)
void MapSeedClass::SetPatchChances()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	CellClass * cell = map.CellIteratorNext(); // 0x578290
	double const vegetation = FPU::Chop_Multiply(static_cast<double>(Vegetation), 0.01); // +0x5C; 0x7E3808
	for (; cell != nullptr; cell = map.CellIteratorNext()) {
		RMGCellDataStruct & record = Record(cell->MapCoords);
		if (!cell->Tile_Is_Shore()) { // 0x4865B0
			// fcomp against 0.0 (0x7E2800) testing C3: equal, or a NaN.
			if (record.unknown_28 == 0.0 || record.unknown_28 != record.unknown_28) {
				record.unknown_28 = 0.005; // 0x7ED7D8
				record.unknown_18 = FPU::Chop_Multiply(vegetation, 0.02); // 0x7ED7E0
				record.unknown_20 = 0.005; // 0x7ED7E8
			}
			continue;
		}
		// Quirk: the 5 by 5 square round a shore cell is walked, but each of
		// its cells inside the generator's map writes the shore cell's own
		// record (the record is not looked up again), so only that record
		// changes: once one of the 25 is inside, ten times the rough chance,
		// no green.
		for (int x = cell->MapCoords.X - 2; x < cell->MapCoords.X + 3; ++x) {
			for (int y = cell->MapCoords.Y - 2; y < cell->MapCoords.Y + 3; ++y) {
				if (RMG::IsInsideMap(CellStruct{static_cast<short>(x), static_cast<short>(y)})) { // in line
					record.unknown_28 = 0.005;
					record.unknown_20 = 0.0;
					record.unknown_18 = FPU::Chop_Multiply(FPU::Chop_Multiply(0.02, vegetation), 10.0); // 0x7E44A8
				}
			}
		}
	}
}

// gamemd 0x5A3AE0 MapSeedClass::CreateTemperateLATs() (?)
void MapSeedClass::CreateTemperateLATs()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		Record(cell->MapCoords).unknown_3C = 0; // +0x3C
	}
	map.CellIteratorReset();
	CellClass * cell = map.CellIteratorNext();
	// The mean patch sizes of rough, sand and green ground: 20 .. 40 each
	// (21 / (2^32 - 1) plus 20, 0x7EDAD0, 0x7E44C8).
	int const roughMean = MapSeed_DrawScaled(4.8894435178696745e-09, 20.0, 40);
	int const sandMean = MapSeed_DrawScaled(4.8894435178696745e-09, 20.0, 40);
	int const greenMean = MapSeed_DrawScaled(4.8894435178696745e-09, 20.0, 40);
	// Each clear flat cell without overlay, object or start area: by its
	// record's chances (+0x18 rough, then +0x28 sand, then +0x20 green), a
	// patch of that ground from it, its cells marked with the cell's own
	// number (Y * 512 + X).
	for (; cell != nullptr; cell = map.CellIteratorNext()) {
		RMGCellDataStruct const & record = Record(cell->MapCoords);
		if (!cell->Tile_Is_Blank() || cell->SlopeIndex != 0 || cell->OverlayTypeIndex != -1 // 0x486380; +0x11C, +0x44
			|| cell->FirstObject != nullptr || record.unknown_bool_45) { // +0xE4, +0x45
			continue;
		}
		int const mark = cell->MapCoords.Y * 512 + cell->MapCoords.X;
		auto const roll = [] {
			return FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 2.3283064370807974e-10); // 0x65C780, 0x7ED898
		};
		if (RollBelow(roll(), record.unknown_18)) {
			int const size = PatchSize(roughMean);
			LayTilePatch(cell, IsometricTileTypeClass::RoughTile, size, mark, false); // 0xABC2B8, 0x5A4B60
		} else if (RollBelow(roll(), record.unknown_28)) {
			int const size = PatchSize(sandMean);
			LayTilePatch(cell, IsometricTileTypeClass::SandTile, size, mark, false); // 0xABB104
		} else if (RollBelow(roll(), record.unknown_20)) {
			int const size = PatchSize(greenMean);
			LayTilePatch(cell, IsometricTileTypeClass::GreenTile, size, mark, false); // 0xAA0E18
		}
	}
	map.CellIteratorReset();
	for (cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		cell->SetupLAT(); // 0x47CA80
	}
	// The trees (the record drawn with MapSeed_RandomRanged, 0x598030).
	int const dimension = AStarClass::MapCellDimension; // 0x89C2DC
	PlantClumps(*this, TreeCount(*this), [dimension] {
		return MapSeed_RandomRanged(0, dimension * dimension - 1);
	});
	// The rocks: 0 .. a two-hundredth of the map's surface cells, each
	// tried up to five times on a random record's cell (other than (0, 0))
	// without overlay: on clear-to-sand ground one of the five overlays
	// from 0xA8, on clear or green ground one of the five from 0xAD.
	// Quirk: a cell of other ground counts as a rock placed too.
	int const fifth = SurfaceDataCount() / 200; // 0x42B1F0
	int const rocks = MapSeed_DrawIndex(fifth + 1);
	int placed = 0;
	for (int tries = 0; tries < rocks * 5 && placed < rocks; ++tries) {
		int index;
		do {
			index = MapSeed_DrawIndex(dimension * dimension);
		} while (RMG::Cells[index].Coords == CellStruct{0, 0}); // 0x42D470, 0x50E470
		CellClass * const at = map.GetCellAt(RMG::Cells[index].Coords); // 0x5657A0
		if (at->OverlayTypeIndex != -1) {
			continue;
		}
		if (at->Tile_Is_ClearToSandLAT()) { // 0x486790
			at->OverlayTypeIndex = MapSeed_DrawScaled(1.1641532185403987e-09, 0.0, 4) + 0xA8; // 5 / (2^32 - 1), 0x7EDAB0
		} else if (at->Tile_Is_Blank() || at->Tile_Is_Green()) { // 0x486380, 0x4867B0
			at->OverlayTypeIndex = MapSeed_DrawScaled(1.1641532185403987e-09, 0.0, 4) + 0xAD;
		}
		at->OverlayData = 0; // +0x11E
		at->RecalcAttributes(-1); // 0x47D2B0
		++placed;
	}
}

// gamemd 0x5A4280 MapSeedClass::CreateRockPatches() (?)
void MapSeedClass::CreateRockPatches()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		Record(cell->MapCoords).unknown_3C = 0; // +0x3C
	}
	// Each clear flat cell outside the start areas: by its record's +0x28,
	// a patch of rough ground from it, of a deviate of 15 round 20 within
	// 4 .. 60 cells.
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		RMGCellDataStruct const & record = Record(cell->MapCoords);
		if (!cell->Tile_Is_Blank() || cell->SlopeIndex != 0 || record.unknown_bool_45) { // 0x486380; +0x11C, +0x45
			continue;
		}
		int const mark = cell->MapCoords.Y * 512 + cell->MapCoords.X;
		double const roll = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 2.3283064370807974e-10); // 0x65C780, 0x7ED898
		if (RollBelow(roll, record.unknown_28)) {
			double const size = DrawWithin(15.0, 20.0, 4.0, 60.0); // 0x7ECE60, 0x7E44C8, 0x7E3CC8, 0x7E1728
			LayTilePatch(cell, IsometricTileTypeClass::RoughTile, FPU::Ftol(size), mark, false); // 0xABC2B8, 0x5A4B60
		}
	}
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		cell->SetupLAT(); // 0x47CA80
	}
	// The trees (the record drawn as an index of Dim * Dim, in line).
	int const dimension = AStarClass::MapCellDimension; // 0x89C2DC
	PlantClumps(*this, TreeCount(*this), [dimension] {
		return MapSeed_DrawIndex(dimension * dimension);
	});
}

// gamemd 0x5A45E0 MapSeedClass::PlaceTreePatch(CellClass *, int, double) (?)
int MapSeedClass::PlaceTreePatch(CellClass * start, int count, double density)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The nodes (count * 25, operator new) and a heap of as many; the walk
	// stops when they are used up, so it never writes past them.
	int const capacity = count * 25;
	std::vector<PriorityQueueNode> nodes(static_cast<std::size_t>(std::max(capacity, 1))); // one at least: see LayTilePatch
	PriorityQueueClass * const queue = NewQueue(capacity);
	int used = 1;
	CellStruct const origin = start->MapCoords; // +0x24
	SetNodeCell(&nodes[0], origin);
	nodes[0].Key = 0.0f;
	Record(origin).unknown_bool_47 = true; // +0x47: met by a tree patch (never cleared)
	queue->Insert(&nodes[0]); // in line
	PriorityQueueNode * current = PopTop(*queue);
	int planted = 0;
	// From `start` by distance (plus a draw of 0 .. 5): each clear cell
	// without object, overlay or rock ground gets a tree (TREE01 .. TREE25)
	// with chance `density`, until `count` trees stand.
	if (count > 0) {
		do {
			if (current == nullptr || used >= capacity) {
				break;
			}
			CellClass * const cell = map.GetCellAt(NodeCell(current)); // 0x5657A0
			if (cell->Tile_Is_Blank() && cell->FirstObject == nullptr && cell->OverlayTypeIndex == -1 // 0x486380; +0xE4, +0x44
				&& cell->Land != LandType::Rock) { // +0xEC
				double const roll = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 2.3283064370807974e-10); // 0x65C780, 0x7ED898
				if (RollBelow(roll, density)) {
					int const kind = MapSeed_DrawScaled(5.8207660927019934e-09, 1.0, 25); // 25 / (2^32 - 1): 1 .. 25, 0x7EDAD8, 0x7E1718
					char name[24];
					std::snprintf(name, sizeof(name), "TREE%d%d", kind / 10, kind % 10); // 0x7C8EF4, 0x82C09C
					// 0xE0 bytes; 0x71BB90 (only when operator new answers)
					new TerrainClass(TerrainTypeClass::Array.Items[TerrainTypeClass::FindIndex(name)], cell->MapCoords); // 0xA8E31C
					++planted;
				}
			}
			CellStruct const here = NodeCell(current);
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const step = here + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
				if (!RMG::IsInsideMap(step)) { // in line
					continue;
				}
				RMGCellDataStruct & near = Record(step);
				if (near.unknown_bool_47 || near.unknown_bool_45 || used >= capacity) {
					continue;
				}
				PriorityQueueNode * const node = &nodes[static_cast<std::size_t>(used)];
				SetNodeCell(node, step);
				node->Key = PatchKey(origin, step);
				++used;
				near.unknown_bool_47 = true;
				queue->Insert(node); // in line
			}
			current = PopTop(*queue);
		} while (planted < count);
	}
	delete queue; // 0x5AC340 (1): the slots, then the heap
	return planted;
}

// gamemd 0x5A4B60 MapSeedClass::LayTilePatch(CellClass *, int, int, int, bool) (?)
void MapSeedClass::LayTilePatch(CellClass * start, int tile, int size, int mark, bool paved)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The nodes (size * 10, operator new; a walk of `size` cells queues at
	// most 1 + 8 * size of them, so for a size of 1 or more they never run
	// out). The callers' sizes are drawn within 4 .. 80.
	std::size_t nodeCount = static_cast<std::size_t>(size * 10);
	if constexpr (Fixes::Enabled) {
		// FIX MapSeedPatchNoNodes: for a size of 0 or less the executable
		// writes the first node into an empty block (a write outside it);
		// this keeps one node, so the start is still marked and nothing is
		// laid.
		nodeCount = static_cast<std::size_t>(std::max(size * 10, 1));
	}
	std::vector<PriorityQueueNode> nodes(nodeCount);
	PriorityQueueClass * const queue = NewQueue(size * 10);
	int used = 1;
	CellStruct const origin = start->MapCoords; // +0x24
	SetNodeCell(&nodes[0], origin);
	nodes[0].Key = 0.0f;
	Record(origin).unknown_3C = mark; // +0x3C
	queue->Insert(&nodes[0]); // in line
	PriorityQueueNode * current = PopTop(*queue);
	// `size` cells from `start` by distance (plus a draw of 0 .. 5) get the
	// tile (its first cell's index only); the walk goes on through clear
	// cells (or, when `paved`, pavement) that are flat, without overlay or
	// object, and not met by this patch yet.
	for (int laid = 0; laid < size && current != nullptr; ++laid) {
		CellStruct const here = NodeCell(current);
		map.GetCellAt(here)->IsoTileTypeIndex = tile; // 0x5657A0; +0x38
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const step = here + Unsorted::AdjacentCell[facing & 7]; // 0x42D510, 0x89F688
			if (!RMG::IsInsideMap(step)) { // in line
				continue;
			}
			CellClass * const near = map.GetCellAt(step);
			bool const ground = near->Tile_Is_Blank() // 0x486380
				|| (paved && (near->Tile_Is_Pave() || near->Tile_Is_MiscPave())); // 0x486670, 0x486650
			if (!ground || Record(step).unknown_3C == mark || near->SlopeIndex != 0 // +0x11C
				|| near->OverlayTypeIndex != -1 || near->FirstObject != nullptr) { // +0x44, +0xE4
				continue;
			}
			PriorityQueueNode * const node = &nodes[static_cast<std::size_t>(used)];
			SetNodeCell(node, step);
			node->Key = PatchKey(origin, step);
			Record(step).unknown_3C = mark;
			++used;
			queue->Insert(node); // in line
		}
		current = queue->Pop(); // 0x5AC960
	}
	delete queue; // the nodes, the slots, then the heap (operator delete, in line)
}

// gamemd 0x5A4AE0 RMG::Tree_Patch_Cost(CellStruct const *, CellStruct const *) (?)
double RMG::Tree_Patch_Cost(CellStruct const * from, CellStruct const * cell)
{
	int const dy = from->Y - cell->Y;
	int const dx = from->X - cell->X;
	double const line = Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
	double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890; 0x65C780
	return FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(draw, 5.0), 2.3283064370807974e-10), line); // 0x7ED800, 0x7ED898
}

// gamemd 0x5A4FA0 RMG::Tile_Patch_Cost(CellStruct const *, CellStruct const *) (?)
double RMG::Tile_Patch_Cost(CellStruct const * from, CellStruct const * cell)
{
	int const dy = from->Y - cell->Y;
	int const dx = from->X - cell->X;
	double const line = Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
	double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890; 0x65C780
	return FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(draw, 5.0), 2.3283064370807974e-10), line); // 0x7ED808, 0x7ED898
}
