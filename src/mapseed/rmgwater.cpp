#include "mapseed/mapseedclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "game/initialvalues.h"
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
#include "shell/msengine.h" // the rectangle comparison DynamicVectorClass<RectangleStruct> needs

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <vector>

// The random-map generator's water (wave 20b, middle range): the layouts of
// MapType 0 .. 2, which carve land out of a map of water (GrowLand), the
// lakes and seas of MapType 3 and 4 (SeedLake, SeedSea), and the region
// rings they use (SpreadRegion, ShrinkRegion). Ghidra FUN_ functions of the
// generator's code, named by behavior (?).

namespace {

double const Scale = 2.3283064370807974e-10; // 0x7ED898, 1 / (2^32 - 1)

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

// The pop the water passes inline: the top node, the last one moved up to
// its place (its slot cleared, Count one less) and sunk with SiftDown(1)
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

// The heap the water passes make (operator new, 0x14 bytes): no LMost, an
// RMost of -1, nothing counted, `capacity` and its slot block (capacity * 4
// + 4 bytes in the executable: capacity + 1 slots of 4 bytes; sized here
// by the host's pointer), every slot cleared.
PriorityQueueClass * NewQueue(int capacity)
{
	auto * const queue = new PriorityQueueClass;
	queue->LMost = nullptr;
	queue->RMost = reinterpret_cast<PriorityQueueNode *>(~static_cast<std::uintptr_t>(0));
	queue->Count = 0;
	queue->Capacity = capacity;
	queue->Nodes = static_cast<PriorityQueueNode **>(
		::operator new((static_cast<std::size_t>(capacity) + 1) * sizeof(PriorityQueueNode *)));
	for (int i = 0; i <= queue->Capacity; ++i) {
		queue->Nodes[i] = nullptr;
	}
	return queue;
}

// Clears every map cell's +0x3C mark (the walk over MapClass's cells, in
// line in each caller).
void ClearMarks(MapClass & map)
{
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		Record(cell->MapCoords).unknown_3C = 0; // +0x3C
	}
}

bool IsNoRect(RectangleStruct const & rect)
{
	// NoRect (0xABE2F0 .. 0xABE2FC), zeroed by its static initializer and
	// never written.
	return rect.X == InitialValues::g_abe2f0 && rect.Y == InitialValues::g_abe2f4
		&& rect.Width == InitialValues::g_abe2f8 && rect.Height == InitialValues::g_abe2fc;
}

// A rectangle's centre cell (in line in the layouts; rmgcells.h).
int CentreX(RectangleStruct const & rect)
{
	return rect.Width / 2 + rect.Height / 2 + rect.X + 1 + rect.Y;
}

int CentreY(RectangleStruct const & rect)
{
	return rect.Height / 2 - rect.Width / 2 - rect.X + MapClass::Instance.MapRect.Width + rect.Y; // 0x87F8DC
}

// The cells of `region`'s cells (by the grid) back to what they were
// before a failed water body: no region, +0x4B clear, `tile` (0 for clear
// ground, WaterSet for water), cell 0 of it and `level`.
void TakeBack(MapClass & map, int region, int tile, int level)
{
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		RMGCellDataStruct & record = Record(cell->MapCoords);
		if (record.MapRegionIndex == region) { // +0x38
			record.MapRegionIndex = 0;
			record.unknown_bool_4B = false; // +0x4B
			cell->IsoTileTypeIndex = tile; // +0x38
			cell->SubTileIndex = 0; // +0x11A
			cell->Level = static_cast<char>(level); // +0x11B
		}
	}
}

// The cells of `region` (by the grid, -1 without one) without a tile
// (0 or 0xFFFF) turn green (0xAA0E18): the ring a lake of its own and a
// sea get.
void GreenRing(MapClass & map, int region)
{
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		int const owner = RMG::Region(cell->MapCoords); // in line: -1 without a grid
		if (owner == region && (cell->IsoTileTypeIndex == 0 || cell->IsoTileTypeIndex == 0xFFFF)) {
			cell->IsoTileTypeIndex = IsometricTileTypeClass::GreenTile;
		}
	}
}

// A Gaussian draw between `lo` and `hi` (in line in SeedLake and SeedSea):
// when mean - spread lies above `hi` or mean + spread below `lo` (or is
// not a number), the spread becomes half the range and the mean its
// middle; draws outside [lo, hi] are repeated.
double GaussBetween(double mean, double spread, double lo, double hi)
{
	if (FPU::Chop_Subtract(mean, spread) > hi || !(FPU::Chop_Add(mean, spread) >= lo)) {
		spread = FPU::Chop_Multiply(FPU::Chop_Subtract(hi, lo), 0.5); // 0x7E1738
		mean = FPU::Chop_Add(spread, lo);
	}
	double drawn;
	do {
		drawn = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), spread), mean); // 0xABDFB8, 0x5980C0
	} while (!(drawn >= lo) || drawn > hi);
	return drawn;
}

} // namespace

// gamemd 0x59BAB0 RMG::InLayoutRect(CellStruct const *, RectangleStruct const *, bool, double, double) (?)
bool RMG::InLayoutRect(CellStruct const * cell, RectangleStruct const * rect, bool ellipse,
	double inverseWidth2, double inverseHeight2)
{
	if (IsNoRect(*rect)) {
		return true;
	}
	if (ellipse) {
		int const width = MapClass::Instance.MapRect.Width; // 0x87F8DC
		// The cell's place in the screen frame less twice the rectangle's
		// corner, halved, less half the rectangle: its offset from the
		// centre (the halvings are exact).
		int const across = cell->X - rect->X * 2 - cell->Y + width - 1;
		int const down = cell->X - rect->Y * 2 - width + cell->Y - 1;
		double const dx = FPU::Chop_Subtract(across * 0.5, rect->Width * 0.5); // 0x7E1738
		double const dy = FPU::Chop_Subtract(down * 0.5, rect->Height * 0.5);
		double const sum = FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(dy, dy), inverseHeight2),
			FPU::Chop_Multiply(FPU::Chop_Multiply(dx, dx), inverseWidth2));
		return sum < 1.0; // 0x7E1718
	}
	return cell->X >= rect->X && cell->X < rect->X + rect->Width && cell->Y >= rect->Y
		&& cell->Y < rect->Height + rect->Y;
}

// gamemd 0x59B940 RMG::LandCost(CellStruct const *, CellStruct const *, RectangleStruct const *, CellStruct const *, float, float) (?)
double RMG::LandCost(CellStruct const * drift, CellStruct const * cell, RectangleStruct const * rect,
	CellStruct const * centre, float across, float along)
{
	if (IsNoRect(*rect)) {
		int const dy = drift->Y - cell->Y;
		int const dx = drift->X - cell->X;
		return Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
	}
	// The direction from `centre` to `cell` in the screen frame (halved
	// with arithmetic shifts), in absolute values.
	int const u = std::abs(((cell->X - cell->Y) >> 1) - ((centre->X - centre->Y) >> 1));
	int const v = std::abs(((cell->X + cell->Y) >> 1) - ((centre->X + centre->Y) >> 1));
	if (u == 0 && v == 0) {
		return 0.0; // 0x7E1748 (a float 0)
	}
	double const length = Math::sqrt(static_cast<double>(v * v + u * u));
	double const acrossPart = FPU::Chop_Divide(static_cast<double>(u), length);
	double const alongPart = FPU::Chop_Divide(static_cast<double>(v), length);
	int const dy = std::abs(drift->Y - cell->Y);
	int const dx = std::abs(drift->X - cell->X);
	int const most = dx > dy ? dx : dy;
	double const weight = FPU::Chop_Add(FPU::Chop_Multiply(alongPart, static_cast<double>(along)),
		FPU::Chop_Multiply(static_cast<double>(across), acrossPart));
	return FPU::Chop_Multiply(static_cast<double>(most), weight);
}

// gamemd 0x59A8F0 RMG::SplitArea(DynamicVectorClass<RectangleStruct> &, int, RectangleStruct const *) (?)
void RMG::SplitArea(DynamicVectorClass<RectangleStruct> & rects, int count, RectangleStruct const * area)
{
	int const root = FPU::Ftol(Math::sqrt(static_cast<double>(count))); // 0x4CAC40, 0x7C5F00
	int const columns = root * root == count ? root : root + 1;
	int const rows = columns * root < count ? columns : root;
	// The slot sizes and the steps along a row and from row to row: rows
	// run down (a column of slots each) or across, half the time each.
	int width = area->Width / columns;
	int height = area->Height / columns;
	int rowStepX = 0;
	int rowStepY = 0;
	int stepX = 0;
	int stepY = 0;
	if (MapSeed_Uniform() < 0.5) { // 0xABE890, 0x7ED898; 0x7E1738
		width = area->Width / rows;
		stepY = height;
		rowStepX = width;
	} else {
		height = area->Height / rows;
		stepX = width;
		rowStepY = height;
	}
	int const extra = rows * columns - count;
	int x = area->X;
	int y = area->Y;
	// The slots of each row, and the rows still allowed to lose one; the
	// two lists are DynamicVectorClass<int> on the stack (0x477BE0, growth
	// 10, AddItem and RemoveItem in line).
	DynamicVectorClass<int> perRow(0, nullptr);
	DynamicVectorClass<int> full(0, nullptr);
	for (int row = 0; row < rows; ++row) {
		perRow.AddItem(columns);
		full.AddItem(row);
	}
	// `extra` is below `rows` for every count of 1 or more, so the list of
	// rows never runs dry.
	for (int i = extra; i > 0; --i) {
		int const pick = MapSeed_DrawIndex(full.Count);
		perRow.Items[full.Items[pick]] = root;
		full.RemoveItem(pick);
	}
	for (int row = 0; row < rows; ++row) {
		int const slots = perRow.Items[row];
		if (slots < columns) {
			// A short row starts half a slot on.
			if (stepX > 0) {
				x += width / 2;
			} else {
				y += height / 2;
			}
		}
		for (int slot = slots; slot > 0; --slot) {
			rects.AddItem(RectangleStruct{x + 2, y + 2, width - 4, height - 4}); // in line
			x += stepX;
			y += stepY;
		}
		x += rowStepX;
		y += rowStepY;
		if (stepX > 0) {
			x = area->X;
		} else {
			y = area->Y;
		}
	}
}

// gamemd 0x59BBC0 MapSeedClass::GrowLand(int, RectangleStruct const *, int const *, bool, CellStruct const *, double, bool) (?)
int MapSeedClass::GrowLand(int size, RectangleStruct const * rect, int const * start, bool ellipse,
	CellStruct const * centre, double drift, bool directional)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	if (size <= 400) {
		size = 400;
	}
	int capacity = size * 8 + 2;
	if (capacity <= 100) {
		capacity = 100;
	}
	// The nodes (capacity of them, 8 bytes each) and the heap of the same
	// capacity. A node is only written while fewer than `capacity` are
	// used, so the block never overflows.
	std::vector<PriorityQueueNode> nodes(static_cast<std::size_t>(capacity));
	PriorityQueueClass * const queue = NewQueue(capacity);
	auto const release = [&]() {
		::operator delete(queue->Nodes); // 0x7C8B3D
		queue->Nodes = nullptr;
		delete queue;
	};
	CellStruct at;
	if (start[0] == 0 && start[1] == 0) {
		// A random wet cell of no region: X and Y across the map's
		// rectangle, turned into a cell (16-bit sums).
		int tries = 0;
		for (;;) {
			int const width = map.MapRect.Width; // 0x87F8DC
			int const x = MapSeed_DrawIndex(width);
			int const y = MapSeed_DrawIndex(map.MapRect.Height); // 0x87F8E0
			at = CellStruct{static_cast<short>(x + 1 + y), static_cast<short>(width - x + y)};
			if (++tries >= 200) {
				// The original returns here with its node block and heap
				// still allocated; they are freed (nothing observable
				// changes).
				release();
				return 0;
			}
			if (RMG::Cells == nullptr || Record(at).MapRegionIndex != 0) {
				continue;
			}
			if (map.GetCellAt(at)->Tile_Is_Wet()) { // 0x5657A0, 0x4865D0
				break;
			}
		}
	} else {
		at = CellStruct{static_cast<short>(start[0]), static_cast<short>(start[1])};
	}
	// The weights of the directional cost: the longer side of the
	// rectangle costs more along the other one.
	float across = 0.0f;
	float along = 0.0f;
	if (!IsNoRect(*rect)) {
		int const width = rect->Width;
		int const height = rect->Height;
		if (width > height) {
			across = 1.0f;
			along = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Divide(width, height), 1.2)); // 0x7E5190
		} else {
			along = 1.0f;
			across = FPU::Chop_To_Float(FPU::Chop_Multiply(FPU::Chop_Divide(height, width), 1.2));
		}
	}
	double driftX = at.X;
	double driftY = at.Y;
	queue->Clear(); // in line
	int used = 1;
	SetNodeCell(&nodes[0], at);
	nodes[0].Key = 0.0f;
	Record(at).unknown_3C = unknown_308; // +0x3C, +0x308
	queue->Insert(&nodes[0]); // in line
	PriorityQueueNode * current = PopTop(*queue);
	double const halfWidth = rect->Width * 0.5;
	double const halfHeight = rect->Height * 0.5;
	double const inverseWidth2 = FPU::Chop_Divide(1.0, FPU::Chop_Multiply(halfWidth, halfWidth));
	double const inverseHeight2 = FPU::Chop_Divide(1.0, FPU::Chop_Multiply(halfHeight, halfHeight));
	int steps = 0;
	if (size > 0) {
		while (current != nullptr) {
			CellStruct const here = NodeCell(current);
			if (RMG::Cells != nullptr) {
				Record(here).MapRegionIndex = unknown_308;
			}
			map.GetCellAt(here)->IsoTileTypeIndex = 0; // +0x38: clear ground
			for (int facing = 0; facing < 8; facing += 2) {
				CellStruct const near = here + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
				if (!RMG::IsInsideMap(near)) { // in line
					continue;
				}
				RMGCellDataStruct & record = Record(near);
				if (record.MapRegionIndex != 0 || record.unknown_3C == unknown_308) {
					continue;
				}
				if (!map.GetCellAt(near)->Tile_Is_Wet() || used >= capacity) {
					continue;
				}
				if (!RMG::InLayoutRect(&near, rect, ellipse, inverseWidth2, inverseHeight2)) { // 0x59BAB0
					continue;
				}
				PriorityQueueNode * const node = &nodes[static_cast<std::size_t>(used)];
				SetNodeCell(node, near);
				CellStruct const point{static_cast<short>(FPU::Ftol(FPU::Chop_Add(driftX, 0.5))),
					static_cast<short>(FPU::Ftol(FPU::Chop_Add(driftY, 0.5)))};
				double cost;
				if (directional) {
					cost = RMG::LandCost(&point, &near, rect, centre, across, along); // 0x59B940
				} else {
					int const dx = near.X - point.X;
					int const dy = near.Y - point.Y;
					double const distance = Math::sqrt(static_cast<double>(dx * dx + dy * dy)); // 0x4CAC40
					double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890
					cost = FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(draw, 5.0), Scale), distance); // 0x7ED808
				}
				node->Key = FPU::Chop_To_Float(cost);
				++used;
				record.unknown_3C = unknown_308;
				queue->Insert(node); // in line
			}
			driftX = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), drift), driftX); // 0xABDFB8; 0x5980C0
			driftY = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), drift), driftY);
			++steps;
			// Quirk: the node taken here when the count is reached is
			// dropped: neither land nor taken below.
			current = PopTop(*queue);
			if (steps >= size) {
				break;
			}
		}
	}
	// The cells still queued join too.
	if (queue->Count != 0) {
		for (PriorityQueueNode * node = PopTop(*queue); node != nullptr; node = PopTop(*queue)) {
			CellStruct const here = NodeCell(node);
			CellClass * const cell = map.GetCellAt(here);
			RMGCellDataStruct & record = Record(here);
			if (record.MapRegionIndex == 0 && cell->Tile_Is_Wet()) {
				cell->IsoTileTypeIndex = 0;
				record.MapRegionIndex = unknown_308;
			}
			++steps;
		}
	}
	release();
	// Whether the shores fit round it; the pieces are taken out again (the
	// generator lays them for good later).
	bool const fits = RMG::BuildShores(map, unknown_308, true); // 0x57A0C0
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		int const tile = cell->IsoTileTypeIndex;
		if (tile >= IsometricTileTypeClass::ShorePieces && tile < IsometricTileTypeClass::ShorePieces + 42) { // 0xABAD28
			cell->IsoTileTypeIndex = 0;
			cell->SubTileIndex = 0; // +0x11A
		}
	}
	if (fits) {
		++unknown_308;
		return steps;
	}
	TakeBack(map, unknown_308, IsometricTileTypeClass::WaterSet, Level); // 0xAA0738, +0x30C
	return 0;
}

// gamemd 0x59C530 MapSeedClass::Clear_Shore_Tiles() (?)
// gamemd 0x59C540 MapSeedClass::Clear_Shore_Tiles() (?) (no function starts there: part of 0x59C530)
void MapSeedClass::Clear_Shore_Tiles()
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	// 0x59C540 on: the loop.
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		int const shore = IsometricTileTypeClass::ShorePieces; // 0xABAD28, read each time
		if (cell->IsoTileTypeIndex >= shore && cell->IsoTileTypeIndex < shore + 42) { // +0x38
			cell->IsoTileTypeIndex = 0;
			cell->SubTileIndex = 0; // +0x11A
		}
	}
}

// gamemd 0x59AD10 MapSeedClass::WaterLayout0() (?)
void MapSeedClass::WaterLayout0()
{
	MapClass & map = MapClass::Instance;
	unknown_308 = 1; // +0x308
	// A DynamicVectorClass<RectangleStruct> on the stack (0x5ADA40, vtable
	// 0x7ED99C, growth 10).
	DynamicVectorClass<RectangleStruct> rects(0, nullptr);
	int const half = NumPlayers / 2; // +0x50
	int const most = half < 2 ? 2 : half;
	int const more = MapSeed_RandomRanged(1, most); // in line
	RectangleStruct const area = map.VisibleRect; // 0x87F8E4
	RMG::SplitArea(rects, NumPlayers + more, &area); // 0x59A8F0
	ClearMarks(map);
	while (rects.Count > 0) {
		RectangleStruct const rect = rects.Items[0];
		// 0.45 .. 0.5 of twice the rectangle's surface.
		double const share = FPU::Chop_Add(FPU::Chop_Multiply(MapSeed_Uniform(), 0.05), 0.45); // 0x7E8AE8, 0x7ED990
		int const size = FPU::Ftol(FPU::Chop_Multiply(share, static_cast<double>(rect.Height * rect.Width * 2)));
		int const start[2] = {CentreX(rect), CentreY(rect)};
		for (int tries = 0; tries < 10; ++tries) {
			CellStruct const centre{static_cast<short>(start[0]), static_cast<short>(start[1])};
			if (GrowLand(size, &rect, start, true, &centre, 0.25, false) != 0) { // 0x59BBC0
				break;
			}
			++unknown_308;
		}
		rects.RemoveItem(0); // in line
	}
}

// gamemd 0x59AFA0 MapSeedClass::WaterLayout1() (?)
void MapSeedClass::WaterLayout1()
{
	MapClass & map = MapClass::Instance;
	unknown_308 = 1;
	double const total = SurfaceDataCount(); // 0x42B1F0
	int done = 0;
	int tries = 0;
	double fraction = 0.0;
	// (100 - WaterAmount) % of the way from 0.45 to 0.5.
	double const target = FPU::Chop_Add(
		FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(WaterAmount, 0.01)), FPU::Chop_Subtract(0.5, 0.45)),
		0.45); // +0x4C; 0x7E3808, 0x7ED728, 0x7ED720
	int const chunk = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(total, 0.03), target)); // 0x7ED730
	int const middleY = map.MapRect.Height / 2 + map.MapRect.Width / 2; // 0x87F8E0, 0x87F8DC
	int const middleX = middleY + 1;
	int start[2] = {middleX, middleY};
	ClearMarks(map);
	RectangleStruct const rect{map.VisibleRect.X + 1, map.VisibleRect.Y + 1, map.VisibleRect.Width - 2,
		map.VisibleRect.Height - 2};
	if (!(0.0 < target)) {
		return;
	}
	do {
		if (tries >= 100) {
			return;
		}
		int size = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(target, fraction), total));
		if (size >= chunk) {
			size = chunk;
		}
		CellStruct const centre{static_cast<short>(middleX), static_cast<short>(middleY)};
		done += GrowLand(size, &rect, start, true, &centre, 0.75, true); // 0x59BBC0
		++tries;
		fraction = FPU::Chop_Divide(done, total);
		// The next try starts from the cell no land reached that is nearest
		// the centre ((0, 0) when there is none: a random start).
		CellStruct best{0, 0};
		int nearest = 50000;
		map.CellIteratorReset();
		for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
			if (Record(cell->MapCoords).unknown_3C != 0) {
				continue;
			}
			int const distance = std::abs(cell->MapCoords.Y - middleY) + std::abs(cell->MapCoords.X - middleX);
			if (distance < nearest) {
				best = cell->MapCoords;
				nearest = distance;
			}
		}
		start[0] = best.X;
		start[1] = best.Y;
	} while (fraction < target);
}

// gamemd 0x59B200 MapSeedClass::WaterLayout2() (?)
void MapSeedClass::WaterLayout2()
{
	MapClass & map = MapClass::Instance;
	unknown_308 = 1;
	double const total = SurfaceDataCount(); // 0x42B1F0
	// Quirk: one count of tries for both halves.
	int tries = 0;
	double const target = FPU::Chop_Add(
		FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, FPU::Chop_Multiply(WaterAmount, 0.01)), FPU::Chop_Subtract(0.2, 0.15)),
		0.15); // 0x7ED748, 0x7ED740
	int const chunk = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Multiply(total, 0.06), target)); // 0x7ED750
	ClearMarks(map);
	RectangleStruct const & visible = map.VisibleRect; // 0x87F8E4
	RectangleStruct halves[2];
	if (MapSeed_Uniform() < 0.5) {
		int const half = visible.Width / 2;
		halves[0] = RectangleStruct{visible.X, visible.Y, half - 1, visible.Height};
		halves[1] = RectangleStruct{half + 1 + visible.X, visible.Y, half - 1, visible.Height};
	} else {
		int const half = visible.Height / 2;
		halves[0] = RectangleStruct{visible.X, visible.Y, visible.Width, half - 1};
		halves[1] = RectangleStruct{visible.X, half + 1 + visible.Y, visible.Width, half - 1};
	}
	for (RectangleStruct const & rect : halves) {
		int done = 0;
		double fraction = 0.0;
		int const middleX = CentreX(rect);
		int const middleY = CentreY(rect);
		int start[2] = {middleX, middleY};
		// The weights of the nearest-cell score: the longer side counts
		// less (the other weight 1.2 times the ratio).
		double weightY;
		double weightX;
		if (rect.Height > rect.Width) {
			weightY = 1.0;
			weightX = FPU::Chop_Multiply(FPU::Chop_Divide(rect.Height, rect.Width), 1.2); // 0x7E5190
		} else {
			weightX = 1.0;
			weightY = FPU::Chop_Multiply(FPU::Chop_Divide(rect.Width, rect.Height), 1.2);
		}
		double const halfWidth = rect.Width * 0.5;
		double const halfHeight = rect.Height * 0.5;
		double const inverseWidth2 = FPU::Chop_Divide(1.0, FPU::Chop_Multiply(halfWidth, halfWidth));
		double const inverseHeight2 = FPU::Chop_Divide(1.0, FPU::Chop_Multiply(halfHeight, halfHeight));
		if (!(0.0 < target)) {
			continue;
		}
		do {
			if (tries >= 100) {
				break;
			}
			int size = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(target, fraction), total));
			if (size >= chunk) {
				size = chunk;
			}
			CellStruct const centre{static_cast<short>(middleX), static_cast<short>(middleY)};
			done += GrowLand(size, &rect, start, true, &centre, 0.75, true); // 0x59BBC0
			fraction = FPU::Chop_Divide(done, total);
			++tries;
			// The next start: of the grid's records inside the half's
			// screen box (X + Y and X - Y bounds) and its ellipse that no
			// land reached, the lowest weighted distance from the centre.
			int const width = map.MapRect.Width; // 0x87F8DC
			int const lowD = rect.X * 2 - width + 1;
			int const highD = lowD + 2 + rect.Width * 2;
			int const lowS = width + 1 + rect.Y * 2;
			int const highS = lowS + 2 + rect.Height * 2;
			CellStruct best{0, 0};
			int nearest = 50000;
			int const count = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
			for (int i = 0; i < count; ++i) {
				RMGCellDataStruct const & record = RMG::Cells[i];
				int const x = record.Coords.X;
				int const y = record.Coords.Y;
				int const sum = x + y;
				int const difference = x - y;
				if (sum < lowS || sum > highS || difference < lowD || difference > highD || record.unknown_3C != 0) {
					continue;
				}
				if (!RMG::InLayoutRect(&record.Coords, &rect, true, inverseWidth2, inverseHeight2)) { // 0x59BAB0
					continue;
				}
				int const score = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(std::abs(y - middleY), weightY),
					FPU::Chop_Multiply(std::abs(x - middleX), weightX)));
				if (score < nearest) {
					nearest = score;
					best = record.Coords;
				}
			}
			start[0] = best.X;
			start[1] = best.Y;
		} while (fraction < target);
	}
}

// gamemd 0x5A0160 MapSeedClass::SpreadRegion(int, int, RectangleStruct, bool, char) const (?)
bool MapSeedClass::SpreadRegion(int region, int steps, RectangleStruct rect, bool merge, char level) const
{
	MapClass & map = MapClass::Instance;
	DynamicVectorClass<CellStruct> * ring = RegionBorder(region); // 0x5A0700
	for (int step = 0; step < steps; ++step) {
		// operator new (0x18 bytes): a list growing by three times the
		// ring's count (0x42FCB0, vtable 0x7E3890).
		auto * const next = new DynamicVectorClass<CellStruct>(0, nullptr);
		next->CapacityIncrement = ring->Count * 3;
		for (int i = 0; i < ring->Count; ++i) {
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = ring->Items[i] + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
				if (!RMG::IsInsideMap(near)) { // in line
					continue;
				}
				if (near.X < rect.X || near.X >= rect.X + rect.Width || near.Y < rect.Y
					|| near.Y >= rect.Y + rect.Height) {
					continue;
				}
				RMGCellDataStruct & record = Record(near);
				int const owner = record.MapRegionIndex; // +0x38
				bool const below = merge && owner == region - 1;
				CellClass * const cell = map.GetCellAt(near); // 0x5657A0
				if ((owner == 0 || below) && (cell->Tile_Is_Blank() || (below && cell->Tile_Is_Wet()))) { // 0x486380, 0x4865D0
					next->AddItem(near); // in line
					record.MapRegionIndex = region;
					if (merge && cell->Tile_Is_Blank()) {
						map.GetCellAt(near)->Level = level; // +0x11B
					}
				} else if (owner != region) {
					delete ring; // slot 0, deleting
					delete next;
					return false;
				}
			}
		}
		delete ring;
		ring = next;
	}
	delete ring;
	return true;
}

// gamemd 0x5A0410 MapSeedClass::ShrinkRegion(int, int, int) (?)
bool MapSeedClass::ShrinkRegion(int region, int steps, int into)
{
	MapClass & map = MapClass::Instance;
	DynamicVectorClass<CellStruct> * ring = RegionBorder(region); // 0x5A0700
	if (steps > 1) {
		ClearMarks(map);
	}
	for (int step = 0; step < steps; ++step) {
		// The ring, last cell first, becomes clear ground at Level in
		// `into`.
		for (int i = ring->Count - 1; i >= 0; --i) {
			CellStruct const at = ring->Items[i];
			if (RMG::Cells != nullptr) {
				Record(at).MapRegionIndex = into;
			}
			CellClass * const cell = map.GetCellAt(at);
			cell->IsoTileTypeIndex = 0;
			cell->SubTileIndex = 0;
			cell->Level = static_cast<char>(Level); // +0x30C
		}
		if (step < steps - 1) {
			// The next ring: the region's cells beside this one, each once
			// (+0x3C the ring's number).
			auto * const next = new DynamicVectorClass<CellStruct>(0, nullptr); // 0x42FCB0
			next->CapacityIncrement = ring->Count;
			for (int i = ring->Count - 1; i >= 0; --i) {
				CellStruct const at = ring->Items[i];
				for (int facing = 0; facing < 8; ++facing) {
					CellStruct const near = at + Unsorted::AdjacentCell[facing & 7];
					if (!RMG::IsInsideMap(near)) {
						continue;
					}
					RMGCellDataStruct & record = Record(near);
					if (record.MapRegionIndex != region || record.unknown_3C == step + 1) {
						continue;
					}
					next->AddItem(near);
					record.unknown_3C = step + 1;
				}
			}
			delete ring;
			ring = next;
		}
	}
	delete ring;
	if (steps > 1) {
		ClearMarks(map);
	}
	return true;
}

// gamemd 0x59C920 MapSeedClass::SeedLake(CellStruct *) (?)
bool MapSeedClass::SeedLake(CellStruct * at)
{
	MapClass & map = MapClass::Instance;
	bool ok = true;
	// The water the map is owed: WaterAmount % of 0.8 % of the generator's
	// cells, plus 100; the lake may use what the seas left of it.
	int owed = 0;
	if (WaterAmount != 0) { // +0x4C
		double const cells = FPU::Chop_Multiply(static_cast<double>(unknown_184), static_cast<double>(unknown_180)); // fimull
		owed = FPU::Ftol(FPU::Chop_Add(
			FPU::Chop_Multiply(FPU::Chop_Multiply(cells, static_cast<double>(WaterAmount)), 0.008), 100.0)); // 0x7ED9F8, 0x7E2AC0
	}
	int const room = owed - unknown_304; // +0x304
	if (room <= 75) {
		return false;
	}
	int const capacity = room * 2 + 2 > 100 ? room * 2 + 2 : 100;
	// The nodes and the heap: a node is written for every cell queued into
	// a block of `capacity`, past it when more are queued.
	std::vector<PriorityQueueNode> nodes(static_cast<std::size_t>(capacity)); // operator new, one block
	std::deque<PriorityQueueNode> moreNodes; // only under the fix
	auto const nodeAt = [&](int index) -> PriorityQueueNode * {
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedLakeNodeBound: the executable writes the nodes past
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
	PriorityQueueClass * const queue = NewQueue(capacity);
	auto const release = [&]() {
		::operator delete(queue->Nodes); // 0x7C8B3D
		queue->Nodes = nullptr;
		delete queue;
	};
	ClearMarks(map);
	int const records = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	bool const random = at->X == 0 && at->Y == 0;
	if (random) {
		// Keep two cells off the land's border: the border of region 0 worn
		// down two rings into -2 (clear ground at Level), the lake allowed
		// only on region 0 and its own (+0x44), the -2 cells back in
		// region 0.
		for (int i = 0; i < records; ++i) {
			RMG::Cells[i].unknown_bool_44 = false; // +0x44
		}
		ShrinkRegion(0, 2, -2); // 0x5A0410
		for (int i = 0; i < records; ++i) {
			RMGCellDataStruct & record = RMG::Cells[i];
			int const owner = record.MapRegionIndex;
			if (owner == 0 || owner == unknown_308) {
				record.unknown_bool_44 = true;
			} else if (owner == -2) {
				record.MapRegionIndex = 0;
			}
		}
	} else {
		for (int i = 0; i < records; ++i) {
			RMG::Cells[i].unknown_bool_44 = true;
		}
	}
	CellStruct origin;
	if (random) {
		int tries = 0;
		for (;;) {
			int const width = map.MapRect.Width; // 0x87F8DC
			int const x = MapSeed_DrawIndex(width);
			int const y = MapSeed_DrawIndex(map.MapRect.Height); // 0x87F8E0
			origin = CellStruct{static_cast<short>(x + 1 + y), static_cast<short>(width - x + y)};
			if (++tries >= 200) {
				// As GrowLand's: the original leaves its blocks allocated.
				release();
				return false;
			}
			if (RMG::Cells == nullptr || Record(origin).MapRegionIndex != 0) {
				continue;
			}
			if (map.GetCellAt(origin)->Tile_Is_Blank() && Record(origin).unknown_bool_44) {
				break;
			}
		}
	} else {
		origin = *at;
	}
	// The lake's size: a Gaussian draw between 75 and the room, round a
	// third of it (spread a sixth), or round the middle of that range when
	// a third does not fit.
	int const largest = room < 76 ? 76 : room;
	double const most = largest;
	double spread = room / 6;
	double mean = room / 3;
	int const count = FPU::Ftol(GaussBetween(mean, spread, 75.0, most)); // 0x7ED9F0
	queue->Clear(); // in line
	int used = 1;
	SetNodeCell(nodeAt(0), origin);
	nodeAt(0)->Key = 0.0f;
	Record(origin).unknown_3C = unknown_308;
	queue->Insert(nodeAt(0)); // in line
	PriorityQueueNode * current = PopTop(*queue);
	int steps = 0;
	if (count > 0) {
		while (current != nullptr && ok) {
			CellStruct const here = NodeCell(current);
			if (RMG::Cells != nullptr) {
				Record(here).MapRegionIndex = unknown_308;
			}
			CellClass * const cell = map.GetCellAt(here);
			cell->IsoTileTypeIndex = IsometricTileTypeClass::WaterSet; // 0xAA0738
			cell->SubTileIndex = 0;
			for (int facing = 0; facing < 8; facing += 2) {
				CellStruct const near = here + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
				if (!RMG::IsInsideMap(near)) {
					continue;
				}
				RMGCellDataStruct & record = Record(near);
				if (record.MapRegionIndex == 0 && record.unknown_3C != unknown_308
					&& map.GetCellAt(near)->Tile_Is_Blank() && record.unknown_bool_44) {
					PriorityQueueNode * const node = nodeAt(used);
					SetNodeCell(node, near);
					int const dx = origin.X - near.X;
					int const dy = origin.Y - near.Y;
					float const distance = FPU::Chop_To_Float(Math::sqrt(static_cast<double>(dy * dy + dx * dx))); // 0x4CAC40
					double const draw = FPU::Chop_Multiply(
						static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), Scale); // 0xABE890
					// distance * 0.5 + 10 * draw - 0.02 * steps, the constants
					// floats (0x7ED764, 0x7ED768, 0x7ED76C).
					double const sum = FPU::Chop_Add(FPU::Chop_Multiply(distance, 0.5f),
						FPU::Chop_Multiply(10.0f, draw));
					node->Key = FPU::Chop_To_Float(FPU::Chop_Subtract(sum,
						FPU::Chop_Multiply(static_cast<double>(steps), static_cast<double>(0.02f))));
					++used;
					record.unknown_3C = unknown_308;
					queue->Insert(node); // in line
				} else if (record.MapRegionIndex != 0 && record.MapRegionIndex != unknown_308) {
					ok = false;
				}
			}
			++steps;
			current = PopTop(*queue);
			if (steps >= count) {
				break;
			}
		}
	}
	// The cells still queued join while the lake holds.
	if (queue->Count != 0) {
		for (PriorityQueueNode * node = PopTop(*queue); node != nullptr;) {
			if (!ok) {
				break;
			}
			CellStruct const here = NodeCell(node);
			CellClass * const cell = map.GetCellAt(here);
			RMGCellDataStruct & record = Record(here);
			if (record.MapRegionIndex == 0 && cell->Tile_Is_Blank() && record.unknown_bool_44) {
				cell->IsoTileTypeIndex = IsometricTileTypeClass::WaterSet;
				cell->SubTileIndex = 0;
				record.MapRegionIndex = unknown_308;
			} else {
				ok = false;
			}
			node = PopTop(*queue);
			++steps;
		}
	}
	if (ok) {
		if (steps <= 75 || steps <= count / 4) {
			ok = false;
		} else if (random) {
			// A lake of its own gets its shores and a green ring.
			ok = RMG::BuildShores(map, unknown_308, false); // 0x57A0C0
			if (ok) {
				ok = SpreadRegion(unknown_308, 1, RectangleStruct{0, 0, 0x200, 0x200}, false, 0); // 0x5A0160
				if (ok) {
					GreenRing(map, unknown_308);
					ok = true;
				}
			}
		}
	}
	release();
	if (ok) {
		unknown_304 += steps;
		return true;
	}
	TakeBack(map, unknown_308, 0, Level); // +0x30C
	return false;
}

// gamemd 0x59C800 MapSeedClass::Green_Ring(int) (?)
bool MapSeedClass::Green_Ring(int region)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (RMG::Region(cell->MapCoords) == region // in line: -1 without a grid
			&& (cell->IsoTileTypeIndex == 0 || cell->IsoTileTypeIndex == 0xFFFF)) { // +0x38
			cell->IsoTileTypeIndex = IsometricTileTypeClass::GreenTile; // 0xAA0E18
		}
	}
	return true;
}

// gamemd 0x59C880 MapSeedClass::Take_Back(int, int, int, int) (?)
void MapSeedClass::Take_Back(int region, int newRegion, int level, int tile)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		RMGCellDataStruct * const record = RMG::CellAt(cell->MapCoords); // 0xABED10, not checked
		if (record->MapRegionIndex == region) { // +0x38
			record->MapRegionIndex = newRegion;
			record->unknown_bool_4B = false; // +0x4B
			cell->IsoTileTypeIndex = tile; // +0x38
			cell->SubTileIndex = 0;        // +0x11A
			cell->Level = static_cast<char>(level == -1 ? Level : level); // +0x11B; +0x30C, its low byte
		}
	}
}

// gamemd 0x59D440 MapSeedClass::Water_Owed() const (?)
int MapSeedClass::Water_Owed() const
{
	if (WaterAmount == 0) { // +0x4C
		return 0;
	}
	double const cells = FPU::Chop_Multiply(static_cast<double>(unknown_184), static_cast<double>(unknown_180)); // fimull
	return FPU::Ftol(FPU::Chop_Add(
		FPU::Chop_Multiply(FPU::Chop_Multiply(cells, static_cast<double>(WaterAmount)), 0.008), 100.0)); // 0x7ED9F8, 0x7E2AC0; 0x7C5F00
}

// gamemd 0x59D510 MapSeedClass::SeedSea(CellStruct *, double, bool) (?)
bool MapSeedClass::SeedSea(CellStruct * at, double heading, bool branch)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	bool const isBranch = branch; // the argument as passed; `branch` is set when a branch is made
	bool ok = true;
	int cliffs = 0;
	CellStruct start;
	if (at->X == 0 && at->Y == 0) {
		// A random cell on one of the map's four edges, the course heading
		// into the map (7 pi / 4 less a quarter turn a side, 0x7EDA30),
		// turned by a Gaussian draw within an eighth of a turn (spread
		// pi / 6, 0x7EDA28).
		int const width = map.MapRect.Width; // 0x87F8DC
		int const height = map.MapRect.Height; // 0x87F8E0
		int const side = MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3); // 0x7EDA38, 4 / (2^32 - 1)
		int const x = MapSeed_DrawIndex(width);
		int const y = MapSeed_DrawIndex(height);
		CellStruct const edges[4] = {
			{static_cast<short>(x + 1), static_cast<short>(width - x)},
			{static_cast<short>(width + height - 1 - y), static_cast<short>(height - y)},
			{static_cast<short>(width + height - 1 - x), static_cast<short>(height + x)},
			{static_cast<short>(y + 1), static_cast<short>(y + width)},
		};
		double const facing = FPU::Chop_Subtract(5.497787143782138,
			FPU::Chop_Multiply(static_cast<double>(side), 1.5707963267948966)); // 0x7E2820
		heading = GaussBetween(facing, 0.5235987755982988,
			FPU::Chop_Subtract(facing, 0.7853981633974483), FPU::Chop_Add(facing, 0.7853981633974483)); // 0x7E3D88
		start = edges[side];
	} else {
		start = *at;
	}
	if (!RMG::IsInsideMap(start)) {
		return false;
	}
	// The course's width: 1 .. WaterAmount * 0.07 (at least 1), kept within
	// half of it (rounded down) either way of the first width.
	double const widest = FPU::Chop_Multiply(static_cast<double>(WaterAmount), 0.07); // +0x4C, 0x7EDA20
	int const most = FPU::Ftol(1.0 <= widest ? widest : 1.0); // 0x7E1718
	double width = static_cast<double>(MapSeed_RandomRanged(1, most)); // in line
	int const half = FPU::Ftol(width) / 2;
	double const widthHi = FPU::Chop_Add(static_cast<double>(half), width);
	double const widthLo = FPU::Chop_Subtract(width, static_cast<double>(half));
	// No cliff before this many steps (35 .. 125, 0x7EDA18 = 91 / (2^32 - 1)).
	int const limit = MapSeed_DrawScaled(2.1187588577435256e-08, 35.0, 125); // 0x7EDA10
	double x = FPU::Chop_Add(static_cast<double>(start.X), 0.5); // 0x7E1738
	double y = FPU::Chop_Add(static_cast<double>(start.Y), 0.5);
	double course = heading;
	double const turnHi = FPU::Chop_Add(heading, 1.5707963267948966); // 0x7E2820
	double const turnLo = FPU::Chop_Subtract(heading, 1.5707963267948966);
	int steps = 0;
	// The loop ends at a draw below 0.005 or when the course leaves the map
	// or fails. (The original keeps the last draw on the FPU stack, 1.0
	// before the first, and tests it again after the loop: only a course
	// that ended at its draw gets the lake.)
	bool ranOut = false;
	for (;;) {
		CellStruct const here{static_cast<short>(FPU::Ftol(x)), static_cast<short>(FPU::Ftol(y))};
		if (!RMG::IsInsideMap(here) || !ok) {
			break;
		}
		double const cosine = Math::cos(course); // 0x4CAD00
		double const sine = Math::sin(course); // 0x4CACB0
		// A line of `count` cells across the course, centred on it, becomes
		// water of region unknown_308; a cell of another region (or not
		// blank) fails the sea. The two flags hold while the line stays in
		// one column (X) or one row (Y).
		int const count = FPU::Ftol(FPU::Chop_Add(width, 0.5));
		bool oneColumn = true;
		bool oneRow = true;
		double const backX = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(count - 1), sine), 0.5);
		double lineX = FPU::Chop_Subtract(x, backX);
		double const backY = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(count - 1), cosine), 0.5);
		double lineY = FPU::Chop_Subtract(y, backY);
		for (int i = count; i > 0; --i) {
			CellStruct const cell{static_cast<short>(FPU::Ftol(lineX)), static_cast<short>(FPU::Ftol(lineY))};
			if (RMG::IsInsideMap(cell)) {
				bool take = false;
				if (RMG::Cells != nullptr && Record(cell).MapRegionIndex == 0
					&& map.GetCellAt(cell)->Tile_Is_Blank()) { // 0x5657A0, 0x486380
					take = true;
				} else if (RMG::Region(cell) == unknown_308) { // in line: -1 without a grid
					take = true;
				}
				if (take) {
					if (RMG::Cells != nullptr) {
						Record(cell).MapRegionIndex = unknown_308;
					}
					CellClass * const target = map.GetCellAt(cell);
					target->SubTileIndex = 0; // +0x11A
					target->IsoTileTypeIndex = IsometricTileTypeClass::WaterSet; // 0xAA0738
				} else {
					ok = false;
				}
			}
			double const nextX = FPU::Chop_Add(lineX, sine);
			if (FPU::Ftol(nextX) != FPU::Ftol(lineX)) {
				oneColumn = false;
			}
			double const nextY = FPU::Chop_Add(lineY, cosine);
			if (FPU::Ftol(nextY) != FPU::Ftol(lineY)) {
				oneRow = false;
			}
			lineX = nextX;
			lineY = nextY;
		}
		// Only the flag of the course's main axis counts.
		if (std::fabs(sine) < std::fabs(cosine)) {
			oneRow = false;
		} else {
			oneColumn = false;
		}
		// One cliff a sea, on a straight line, when the course has turned
		// by less than pi / 4 and enough steps are behind it. Quirk: the
		// turn is truncated to a whole number before the test, so any turn
		// under one radian passes.
		if (!branch && (oneColumn || oneRow) && cliffs < 1
			&& static_cast<double>(std::abs(FPU::Ftol(FPU::Chop_Subtract(course, heading)))) < 0.7853981633974483 // 0x7E3D88
			&& unknown_bool_310 && steps > limit) { // +0x310
			int direction;
			if (oneColumn) {
				direction = cosine > 0.0 ? 2 : 6; // 0x7E2800
			} else {
				direction = sine > 0.0 ? 0 : 4;
			}
			bool placed = false;
			// The line's last cell and its first.
			CellStruct last{static_cast<short>(FPU::Ftol(FPU::Chop_Subtract(lineX, sine))),
				static_cast<short>(FPU::Ftol(FPU::Chop_Subtract(lineY, cosine)))};
			CellStruct first{static_cast<short>(FPU::Ftol(FPU::Chop_Subtract(x, backX))),
				static_cast<short>(FPU::Ftol(FPU::Chop_Subtract(y, backY)))};
			SeaCliff(unknown_308, &first, &last, direction, &placed, &x, &y); // 0x59E740 (its answer unused)
			if (placed) {
				++unknown_308;
				++cliffs;
			}
		}
		x = FPU::Chop_Add(cosine, x);
		y = FPU::Chop_Subtract(y, sine);
		// Now and then (a draw below 0.01) a branch from one past the line's
		// end, heading a quarter turn to the left (between pi / 6 and
		// 5 pi / 6 of the course, 0x7EDA08); only one, and none after a
		// cliff or from a branch.
		if (MapSeed_Uniform() < 0.01 && ok && !branch && cliffs == 0) { // 0x7E3808
			branch = true;
			double const turned = GaussBetween(FPU::Chop_Add(course, 1.5707963267948966), 0.5235987755982988,
				FPU::Chop_Add(course, 0.5235987755982988), FPU::Chop_Add(course, 2.6179938779914944));
			CellStruct fork{static_cast<short>(FPU::Ftol(lineX)), static_cast<short>(FPU::Ftol(lineY))};
			ok = SeedSea(&fork, turned, true);
		}
		// After 5 steps the course turns by a Gaussian draw (spread pi / 10,
		// 0x7E8AF0) that keeps it within a quarter turn of its heading.
		if (steps > 5) {
			double const turn = GaussBetween(0.0, 0.3141592653589793,
				FPU::Chop_Subtract(turnLo, course), FPU::Chop_Subtract(turnHi, course));
			course = FPU::Chop_Add(turn, course);
		}
		// The width changes by a Gaussian draw (spread 0.5) within its range.
		if (half > 0) {
			double const change = GaussBetween(0.0, 0.5,
				FPU::Chop_Subtract(widthLo, width), FPU::Chop_Subtract(widthHi, width));
			width = FPU::Chop_Add(change, width);
		}
		double const draw = MapSeed_Uniform();
		++steps;
		if (draw < 0.005) { // 0x7E44E8
			ranOut = true;
			break;
		}
	}
	if (steps < 40) {
		ok = false;
	}
	if (ranOut) {
		CellStruct end{static_cast<short>(FPU::Ftol(x)), static_cast<short>(FPU::Ftol(y))};
		if (RMG::IsInsideMap(end) && ok && !SeedLake(&end)) { // 0x59C920
			ok = false;
		}
	}
	RectangleStruct const all{0, 0, 0x200, 0x200};
	if (!isBranch && ok) {
		ok = RMG::BuildShores(map, unknown_308, false); // 0x57A0C0
		if (ok) {
			ok = SpreadRegion(unknown_308, 1, all, false, 0); // 0x5A0160
			// The green ring is laid whatever the spread answers.
			GreenRing(map, unknown_308);
		}
	}
	// On a map of Level 4, a sea without a cliff may (a draw below 0.7)
	// lower everything else: a band of the sea grown from its start
	// (GrowBand 0.01, the cells still queued joining), six rings more, then
	// every cell of another region Level + 4, and Level + 4 at the end.
	bool raised = false;
	if (cliffs == 0 && ok && Level == 4 && !isBranch && MapSeed_Uniform() < 0.7) { // +0x30C, 0x7ED778
		if (!GrowBand(unknown_308, 0.01f, &all, &start, true)) { // 0x5A08D0
			ok = false;
		} else {
			ok = SpreadRegion(unknown_308, 6, all, false, 0);
			if (ok) {
				map.CellIteratorReset(); // 0x578350
				for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
					if (RMG::Region(cell->MapCoords) != unknown_308) {
						cell->Level = static_cast<char>(cell->Level + 4); // +0x11B
					}
				}
				raised = true;
			}
		}
	}
	// Two rings more: at Level after a cliff (merging), plain for a sea
	// that was not lowered, none for a branch.
	if (ok) {
		if (cliffs > 0) {
			ok = SpreadRegion(unknown_308, 2, all, true, static_cast<char>(Level));
		} else if (!isBranch && !raised) {
			ok = SpreadRegion(unknown_308, 2, all, false, 0);
		}
	}
	if (ok) {
		if (raised) {
			Level += 4;
		}
		unknown_304 += steps; // +0x304
		return true;
	}
	// A failed sea goes back to clear ground at Level, the region before
	// the cliff's too.
	TakeBack(map, unknown_308, 0, Level);
	if (cliffs > 0) {
		TakeBack(map, unknown_308 - 1, 0, Level);
	}
	return false;
}

// gamemd 0x59D480 RMG::Lake_Cost(CellStruct const *, CellStruct const *, int) (?)
double RMG::Lake_Cost(CellStruct const * from, CellStruct const * cell, int steps)
{
	int const dy = from->Y - cell->Y;
	int const dx = from->X - cell->X;
	float const distance = FPU::Chop_To_Float(Math::sqrt(static_cast<double>(dy * dy + dx * dx))); // 0x4CAC40
	double const draw = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), Scale); // 0xABE890
	// The constants floats (0x7ED764, 0x7ED768, 0x7ED76C).
	double const sum = FPU::Chop_Add(FPU::Chop_Multiply(distance, 0.5f), FPU::Chop_Multiply(10.0f, draw));
	return FPU::Chop_Subtract(sum, FPU::Chop_Multiply(static_cast<double>(steps), static_cast<double>(0.02f)));
}
