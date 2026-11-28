#include "mapseed/mapseedclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "display/displayclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/priorityqueue.h"
#include "runtime/randomizer.h"
#include "runtime/structures.h"
#include "runtime/vectorclass.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>

// The random-map generator's sea cliffs (wave 20b, middle range): a step
// down across a sea's course, the water before it raised a cliff level
// with a band of its banks and waterfalls laid where it drops (SeaCliff),
// and the band itself (GrowBand). Ghidra FUN_ functions of the generator's
// code, named by behavior (?).

namespace {

double const Pi = 3.141592653589793;           // 0x7E44D0
double const TwoPi = 6.283185307179586;        // 0x7E3CC0
double const HalfPi = 1.5707963267948966;      // 0x7E2820
double const ThreeHalvesPi = 4.71238898038469; // an immediate (0x4012D97C7F3321D2)

RMGCellDataStruct & Record(CellStruct const & cell)
{
	return RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X]; // 0xABED10, 0x89C2DC
}

CellStruct At(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

CellStruct NodeCell(PriorityQueueNode const * node)
{
	CellStruct cell;
	std::memcpy(&cell, &node->Unknown00, sizeof(cell));
	return cell;
}

// The pop the band inlines (four times): the top node, the last one moved
// up to its place (its slot cleared, Count one less) and sunk with
// SiftDown(1) (0x5AD870); null for an empty heap.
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

bool InRect(CellStruct const & cell, RectangleStruct const & rect)
{
	return cell.X >= rect.X && cell.X < rect.X + rect.Width && cell.Y >= rect.Y && cell.Y < rect.Y + rect.Height;
}

// The band's key of `cell` (in line twice): how far the heading from
// `from` to the cell (atan of -dy / dx, so +Y is -pi / 2; a quirk: a cell
// straight along Y from `from` is pi / 2 either way) turns from `heading`,
// folded into 0 .. pi, times 1.5, plus a draw of 0 .. 2.
float BandKey(CellStruct const & cell, CellStruct const & from, double heading)
{
	int const dx = cell.X - from.X;
	int const dy = cell.Y - from.Y;
	double angle;
	if (dx == 0) {
		angle = HalfPi;
	} else {
		angle = Math::atan(-FPU::Chop_Divide(static_cast<double>(dy), static_cast<double>(dx))); // 0x4CADE0
		if (dx < 0) {
			angle = FPU::Chop_Add(angle, Pi);
		}
	}
	double turn = std::fabs(FPU::Chop_Subtract(angle, heading));
	while (turn >= TwoPi) {
		turn = FPU::Chop_Subtract(turn, TwoPi);
	}
	if (turn > Pi) {
		turn = FPU::Chop_Subtract(TwoPi, turn);
	}
	double const draw = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())),
		2.3283064370807974e-10); // 0xABE890, 0x65C780; 0x7ED898
	return FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Multiply(turn, 1.5), FPU::Chop_Multiply(draw, 2.0))); // 0x7ED798, 0x7ED790
}

// The cliff's water (in line twice): each cell of `rect` inside the
// generator's map, rows outer, gets a water tile (WaterSet + 0 .. 5), a
// sub-tile 0 .. 3 and, with a grid, region `region`.
void LayWater(MapClass & map, RectangleStruct const & rect, int region)
{
	int const bottom = rect.Y + rect.Height;
	int const right = rect.X + rect.Width;
	for (int y = rect.Y; y < bottom; ++y) {
		for (int x = rect.X; x < right; ++x) {
			CellStruct const cell = At(x, y);
			if (!RMG::IsInsideMap(cell)) { // in line
				continue;
			}
			int const tile = MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5); // 6 / (2^32 - 1), 0x7EDA40
			map.GetCellAt(cell)->IsoTileTypeIndex = IsometricTileTypeClass::WaterSet + tile; // 0xAA0738; +0x38
			int const sub = MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3); // 4 / (2^32 - 1), 0x7EDA38
			map.GetCellAt(cell)->SubTileIndex = static_cast<char>(sub); // +0x11A
			RMG::SetRegion(cell, region); // in line
		}
	}
}

// An end of the waterfall row (in line eight times): a cell inside the
// generator's map loses its tile, goes up a cliff level, takes sub-tile 0
// and, with a grid, region `region` (three lookups of the cell in the
// original).
void ClearEnd(MapClass & map, CellStruct const & cell, int region)
{
	if (!RMG::IsInsideMap(cell)) { // in line
		return;
	}
	CellClass * const there = map.GetCellAt(cell); // 0x5657A0
	there->IsoTileTypeIndex = 0xFFFF;
	there->Level = static_cast<char>(there->Level + 4); // +0x11B
	there->SubTileIndex = 0;
	RMG::SetRegion(cell, region);
}

} // namespace

// gamemd 0x5A08D0 MapSeedClass::GrowBand(int, float, RectangleStruct const *, CellStruct const *, bool) (?)
bool MapSeedClass::GrowBand(int region, float rate, RectangleStruct const * rect, CellStruct const * from, bool drain)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The heap's nodes and the heap, both of twice unknown_180 times
	// unknown_184, at least 100. A node is written for every cell queued,
	// past the block when more are queued (the heap itself stops taking
	// them at its capacity).
	int capacity = unknown_180 * unknown_184 * 2; // +0x180, +0x184
	if (capacity <= 100) {
		capacity = 100;
	}
	std::vector<PriorityQueueNode> nodes(static_cast<std::size_t>(capacity)); // operator new, one block
	std::deque<PriorityQueueNode> moreNodes; // only under the fix
	auto const nodeAt = [&](int index) -> PriorityQueueNode * {
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedBandNodeBound: the executable writes the nodes past
			// its block once more cells are queued than it holds (a write
			// outside the block); this adds them as needed where they never
			// move, so whatever stays inside the block is unchanged.
			if (index >= capacity) {
				while (moreNodes.size() <= static_cast<std::size_t>(index - capacity)) {
					moreNodes.emplace_back();
				}
				return &moreNodes[static_cast<std::size_t>(index - capacity)];
			}
		}
		return nodes.data() + index; // unchecked, past the block as in the executable
	};
	auto * const queue = new PriorityQueueClass;
	queue->LMost = nullptr;
	queue->RMost = reinterpret_cast<PriorityQueueNode *>(~static_cast<std::uintptr_t>(0));
	queue->Count = 0;
	queue->Capacity = capacity;
	// capacity * 4 + 4 bytes in the executable: capacity + 1 slots of 4
	// bytes; sized here by the host's pointer.
	queue->Nodes = static_cast<PriorityQueueNode **>(
		::operator new((static_cast<std::size_t>(queue->Capacity) + 1) * sizeof(PriorityQueueNode *)));
	for (int i = 0; i <= queue->Capacity; ++i) {
		queue->Nodes[i] = nullptr;
	}
	int used = 0;
	bool ok = true;
	// The band's heading, from where `rect` lies on the map: towards -X
	// (pi) for a rect at the left edge that is not the full width, else
	// +X (0); then towards +Y (3 pi / 2) for a rect not at the top, or
	// towards -Y (pi / 2) for one at the top that is not the full height.
	double heading = 0.0;
	if (rect->X == 0 && rect->Width != 0x200) {
		heading = Pi;
	}
	if (rect->Y != 0) {
		heading = ThreeHalvesPi;
	} else if (rect->Height != 0x200) {
		heading = HalfPi;
	}
	// Every cell's mark cleared (the grid is not checked).
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		Record(cell->MapCoords).unknown_3C = 0; // +0x24; +0x3C
	}
	// The region's border cells inside `rect` queued (not marked).
	DynamicVectorClass<CellStruct> * const border = RegionBorder(region); // 0x5A0700
	int const count = border->Count;
	for (int i = 0; i < count; ++i) {
		CellStruct const cell = border->Items[i];
		if (!InRect(cell, *rect)) {
			continue;
		}
		PriorityQueueNode * const node = nodeAt(used);
		std::memcpy(&node->Unknown00, &cell, sizeof(cell));
		node->Key = BandKey(cell, *from, heading);
		++used;
		queue->Insert(node); // in line
	}
	delete border; // the deleting destructor (slot 0, flag 1)
	// The band's length: 0.5 / (rate / max(ln(count), 1)), give or take
	// a draw of 0 .. half of it. fldln2 and fyl2x give ln(count) at the
	// x87's full precision; the C library's log stands in (a last-bit
	// difference could move the length by one only when the quotient is
	// within an ulp of a whole number). No border cells: ln(0) is -inf,
	// so 1.
	double length = std::log(static_cast<double>(count));
	if (1.0 > length) { // 0x7E1718; a NaN would be kept
		length = 1.0;
	}
	int const base = FPU::Ftol(FPU::Chop_Multiply(
		FPU::Chop_Divide(1.0, FPU::Chop_Multiply(FPU::Chop_Divide(1.0, length), static_cast<double>(rate))), 0.5)); // 0x7E2AC8, 0x7E5168
	int const half = base / 2;
	int const total = base + MapSeed_DrawIndex(half + 1); // in line
	// The band: each step takes the cell with the smallest key (a blank
	// cell of no region joins the region, marked +0x4B) and queues its
	// four straight neighbours inside the generator's map that are of no
	// region, not marked, inside `rect` and blank (marking them +0x3C);
	// a neighbour of another region spoils the band. The heading turns a
	// deviate times pi / 4 a step. The cell taken at the end of the last
	// step is dropped (a quirk): it neither joins nor drains.
	PriorityQueueNode * current = PopTop(*queue);
	int steps = 0;
	while (steps < total && ok && current != nullptr) {
		CellStruct const here = NodeCell(current);
		RMGCellDataStruct & record = Record(here); // the grid is not checked
		if (record.MapRegionIndex == 0 && map.GetCellAt(here)->Tile_Is_Blank()) { // +0x38; 0x5657A0, 0x486380
			record.unknown_bool_4B = true;
			record.MapRegionIndex = region;
		}
		for (int facing = 0; facing < 8; facing += 2) {
			CellStruct const near = here + Unsorted::AdjacentCell[facing & 7]; // 0x89F688, 0x42D510
			if (!RMG::IsInsideMap(near)) { // in line
				continue;
			}
			if (RMG::Cells == nullptr) {
				if (region != -1) { // the region without a grid
					ok = false;
				}
				continue;
			}
			RMGCellDataStruct & other = Record(near);
			if (other.MapRegionIndex == 0 && other.unknown_3C != region && InRect(near, *rect)
				&& map.GetCellAt(near)->Tile_Is_Blank()) {
				PriorityQueueNode * const node = nodeAt(used);
				std::memcpy(&node->Unknown00, &near, sizeof(near));
				node->Key = BandKey(near, *from, heading);
				other.unknown_3C = region;
				++used;
				queue->Insert(node); // in line
			} else if (other.MapRegionIndex != 0 && other.MapRegionIndex != region) {
				ok = false;
			}
		}
		++steps;
		heading = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), 0.7853981633974483), heading); // 0xABDFB8, 0x5980C0; 0x7E3D88
		current = PopTop(*queue);
	}
	// With `drain`, while the band is sound, the cells still queued join
	// it too (blank or not, without the +0x4B mark); one of another
	// region (or any without a grid, unless `region` is -1) spoils it and
	// ends the drain.
	if (drain && queue->Count != 0) {
		PriorityQueueNode * node = PopTop(*queue);
		while (node != nullptr && ok) {
			CellStruct const cell = NodeCell(node);
			if (RMG::Cells != nullptr) {
				RMGCellDataStruct & record = Record(cell);
				if (record.MapRegionIndex == 0) {
					record.MapRegionIndex = region;
				} else if (record.MapRegionIndex != region) {
					ok = false;
				}
			} else if (region != -1) {
				ok = false;
			}
			if (queue->Count == 0) {
				break;
			}
			node = PopTop(*queue);
		}
	}
	// The nodes (operator delete, 0x7C8B3D; here the vector), then the heap
	// (0x5AC340: the slot block, then the heap).
	delete queue;
	return ok;
}

// gamemd 0x59E740 MapSeedClass::SeaCliff(int, CellStruct *, CellStruct *, int, bool *, double *, double *) (?)
bool MapSeedClass::SeaCliff(int region, CellStruct * from, CellStruct * to, int direction, bool * placed,
	double * x, double * y)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	DisplayClass & display = DisplayClass::Instance; // the same object
	*placed = false;
	// The ground the cliff needs (`check`), the 4 cells of water against
	// the cliff line (`nearWater`, raised with the course before it), the
	// 8 cells of water beyond (`farWater`, laid after the raise), the side
	// of the map that is raised (`side`) and where its band is measured
	// from (`start`). Direction 0 heads -Y, 2 +X, 4 +Y, 6 -X; `from` and
	// `to` end the cliff line across the course (`from` the smaller X or
	// Y for 0 and 2, `to` for 4 and 6).
	RectangleStruct check(0, 0, 0, 0);
	RectangleStruct nearWater(0, 0, 0, 0);
	RectangleStruct farWater(0, 0, 0, 0);
	RectangleStruct side(0, 0, 0, 0);
	// Modelling: for any other direction the executable leaves this cell
	// unset; with `side` empty the band queues nothing and never reads it,
	// so the zero cell here is seen by nothing.
	CellStruct start{0, 0};
	int const fromX = from->X;
	int const fromY = from->Y;
	int const toX = to->X;
	int const toY = to->Y;
	switch (direction) { // 0x5A0050
	case 0:
		check = RectangleStruct(fromX - 2, fromY - 12, toX - fromX + 5, 12);
		nearWater = RectangleStruct(fromX, fromY - 4, toX - fromX + 1, 4);
		farWater = RectangleStruct(fromX, fromY - 12, toX - fromX + 1, 8);
		side = RectangleStruct(0, fromY - 4, 0x200, 0x200 - (fromY - 4));
		start = At(fromX, fromY - 4);
		break;
	case 2:
		check = RectangleStruct(fromX + 1, fromY - 2, 12, toY - fromY + 5);
		nearWater = RectangleStruct(fromX + 1, fromY, 4, toY - fromY + 1);
		farWater = RectangleStruct(fromX + 5, fromY, 8, toY - fromY + 1);
		side = RectangleStruct(0, 0, fromX + 4, 0x200);
		start = At(fromX + 5, fromY);
		break;
	case 4:
		check = RectangleStruct(toX - 2, toY + 1, fromX - toX + 5, 12);
		nearWater = RectangleStruct(toX, toY + 1, fromX - toX + 1, 4);
		farWater = RectangleStruct(toX, toY + 5, fromX - toX + 1, 8);
		side = RectangleStruct(0, 0, 0x200, toY + 4);
		start = At(toX, toY + 1);
		break;
	case 6:
		check = RectangleStruct(toX - 12, toY - 2, 12, fromY - toY + 5);
		nearWater = RectangleStruct(toX - 4, toY, 4, fromY - toY + 1);
		farWater = RectangleStruct(toX - 12, toY, 8, fromY - toY + 1);
		side = RectangleStruct(toX - 4, 0, 0x200 - (toX - 4), 0x200);
		start = At(toX - 4, toY);
		break;
	default:
		break;
	}
	// Any cell of `check` inside the generator's map that has a region or
	// a tile (or any such cell without a grid): no cliff, true with
	// `placed` false and nothing changed.
	for (int row = check.Y; row < check.Y + check.Height; ++row) {
		for (int column = check.X; column < check.X + check.Width; ++column) {
			CellStruct const cell = At(column, row);
			if (!RMG::IsInsideMap(cell)) { // in line
				continue;
			}
			if (RMG::Cells == nullptr || Record(cell).MapRegionIndex != 0 || !map.GetCellAt(cell)->Tile_Is_Blank()) { // 0x486380
				return true;
			}
		}
	}
	LayWater(map, nearWater, region);
	// The raised side: a band of region unknown_308 grown from its border
	// inside `side` (0.003, no drain), the shores, two more rings of the
	// region inside `side`; then every cell of the region a cliff level
	// up.
	bool sound = false;
	bool ok = GrowBand(unknown_308, 0.003f, &side, &start, false); // +0x308; 0x5A08D0, 0x3B449BA6
	if (ok) {
		sound = RMG::BuildShores(map, unknown_308, false); // 0x57A0C0
		if (sound) {
			sound = SpreadRegion(unknown_308, 2, side, false, 0); // 0x5A0160
		}
		if (sound) {
			int const raised = unknown_308;
			map.CellIteratorReset(); // 0x578350
			for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
				if (RMG::Region(cell->MapCoords) == raised) { // in line; +0x24
					cell->Level = static_cast<char>(cell->Level + 4);
				}
			}
			LayWater(map, farWater, region);
			// The waterfalls, at the level of the ground beside the row's
			// first end: an end piece (set + 0), the other end (set + 3),
			// the cells beyond both ends cleared and raised (ClearEnd),
			// for 0 and 6 a strip along the row a level down, and the row
			// between in pieces of one (set + 1, the row's remaining
			// length odd) or two cells (set + 2). LayTile's answers are
			// not read; the pieces stay the tile being placed.
			bool laid = true;
			auto const pick = [&](int tile) {
				display.CurrentBuildingType = IsometricTileTypeClass::Array.Items[tile]; // 0xA8ED2C; +0x11A8 (0x880990)
			};
			auto const moveTo = [&](CellStruct const & cell) {
				CellStruct previous;
				display.SetCursorPos(&previous, &cell); // 0x4A91B0
			};
			auto const lay = [&](int level) {
				RMG::LayTile(map, 0, 0x10000, level, unknown_308, &laid, false); // 0x57B440
			};
			short const nearX = static_cast<short>(nearWater.X);
			short const nearY = static_cast<short>(nearWater.Y);
			short const farX = static_cast<short>(farWater.X);
			short const farY = static_cast<short>(farWater.Y);
			short const farWidth = static_cast<short>(farWater.Width);
			short const farHeight = static_cast<short>(farWater.Height);
			switch (direction) { // 0x5A006C
			case 2: {
				int const set = IsometricTileTypeClass::WaterfallEast; // 0xAA073C
				CellStruct const first = At(farX, farY + farHeight);
				int const level = static_cast<signed char>(map.GetCellAt(At(first.X + 2, first.Y))->Level); // +0x11B
				pick(set);
				moveTo(first);
				lay(level);
				pick(set + 3);
				moveTo(At(first.X, first.Y - (farHeight + 2)));
				lay(level);
				ClearEnd(map, At(first.X, first.Y + 2), unknown_308);
				ClearEnd(map, At(first.X, first.Y - (farHeight + 3)), unknown_308);
				int remaining = farWater.Height;
				for (int i = 0; i < farWater.Height;) {
					if (remaining % 2 != 0) {
						moveTo(At(first.X, first.Y - (i + 1)));
						pick(set + 1);
						i += 1;
						remaining -= 1;
					} else {
						moveTo(At(first.X, first.Y - (i + 2)));
						pick(set + 2);
						i += 2;
						remaining -= 2;
					}
					lay(level);
				}
				break;
			}
			case 6: {
				int const set = IsometricTileTypeClass::WaterfallWest; // 0xABB110
				CellStruct const first = At(nearX - 2, farY + farHeight);
				int const level = static_cast<signed char>(map.GetCellAt(At(first.X - 2, first.Y))->Level);
				pick(set);
				moveTo(first);
				lay(level);
				pick(set + 3);
				moveTo(At(first.X, first.Y - (farHeight + 2)));
				lay(level);
				// Not checked against the map. A quirk kept: the second
				// cell is the far band's width (8) plus 2 on in +Y, where
				// the other end piece went the row's length plus 2 on in
				// -Y.
				map.GetCellAt(At(first.X, first.Y - 1))->IsoTileTypeIndex = 0xFFFF;
				map.GetCellAt(At(first.X, first.Y + (farWidth + 2)))->IsoTileTypeIndex = 0xFFFF;
				for (int i = 0; i < farWater.Height + 2; ++i) {
					CellClass * const cell = map.GetCellAt(At(first.X, first.Y - i));
					cell->Level = static_cast<char>(cell->Level - 4);
				}
				ClearEnd(map, At(first.X + 1, first.Y + 2), unknown_308);
				ClearEnd(map, At(first.X + 1, first.Y - (farHeight + 3)), unknown_308);
				int remaining = farWater.Height;
				for (int i = 0; i < farWater.Height;) {
					if (remaining % 2 != 0) {
						moveTo(At(first.X + 1, first.Y - (i + 1)));
						pick(set + 1);
						i += 1;
						remaining -= 1;
					} else {
						moveTo(At(first.X + 1, first.Y - (i + 2)));
						pick(set + 2);
						i += 2;
						remaining -= 2;
					}
					lay(level);
				}
				break;
			}
			case 4: {
				int const set = IsometricTileTypeClass::WaterfallSouth; // 0xAA1050
				CellStruct const first = At(farX - 2, farY);
				int const level = static_cast<signed char>(map.GetCellAt(At(farX - 2, farY + 2))->Level);
				pick(set);
				moveTo(first);
				lay(level);
				pick(set + 3);
				moveTo(At(first.X + farWidth + 2, first.Y));
				lay(level);
				ClearEnd(map, At(first.X - 1, first.Y), unknown_308);
				ClearEnd(map, At(first.X + farWidth + 4, first.Y), unknown_308);
				int remaining = farWater.Width;
				for (int i = 0; i < farWater.Width;) {
					moveTo(At(first.X + i + 2, first.Y));
					if (remaining % 2 != 0) {
						pick(set + 1);
						i += 1;
						remaining -= 1;
					} else {
						pick(set + 2);
						i += 2;
						remaining -= 2;
					}
					lay(level);
				}
				break;
			}
			case 0: {
				int const set = IsometricTileTypeClass::WaterfallNorth; // 0xAA10A0
				CellStruct const first = At(nearX - 2, nearY - 2);
				int const level = static_cast<signed char>(map.GetCellAt(At(first.X, first.Y - 2))->Level);
				pick(set);
				moveTo(first);
				lay(level);
				pick(set + 3);
				moveTo(At(first.X + farWidth + 2, first.Y));
				lay(level);
				// Not checked against the map.
				map.GetCellAt(At(first.X + 1, first.Y))->IsoTileTypeIndex = 0xFFFF;
				map.GetCellAt(At(first.X + farWidth + 2, first.Y))->IsoTileTypeIndex = 0xFFFF;
				for (int i = 0; i < farWater.Width + 2; ++i) {
					CellClass * const cell = map.GetCellAt(At(first.X + i + 1, first.Y));
					cell->Level = static_cast<char>(cell->Level - 4);
				}
				ClearEnd(map, At(first.X - 1, first.Y + 1), unknown_308);
				ClearEnd(map, At(first.X + farWidth + 4, first.Y + 1), unknown_308);
				int remaining = farWater.Width;
				for (int i = 0; i < farWater.Width;) {
					moveTo(At(first.X + i + 2, first.Y + 1));
					if (remaining % 2 != 0) {
						pick(set + 1);
						i += 1;
						remaining -= 1;
					} else {
						pick(set + 2);
						i += 2;
						remaining -= 2;
					}
					lay(level);
				}
				break;
			}
			default:
				break;
			}
		}
		ok = sound;
	}
	// A cliff that went in moves the course's position 12 cells on in its
	// direction (0: -Y, 2: +X, 4: +Y, 6: -X), read from two tables of the
	// stack unchecked.
	if (ok) {
		static int const stepX[4] = {0, 12, 0, -12};
		static int const stepY[4] = {-12, 0, 12, 0};
		int const index = direction / 2;
		bool step = true;
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedCliffStepBound: for a direction outside 0 .. 7 the
			// executable reads past its two tables (other locals: garbage
			// C++ cannot reproduce); this adds nothing then.
			step = index >= 0 && index < 4;
		}
		if (step) {
			*x = FPU::Chop_Add(static_cast<double>(stepX[index]), *x);
			*y = FPU::Chop_Add(static_cast<double>(stepY[index]), *y);
		}
	}
	*placed = ok;
	return ok;
}
