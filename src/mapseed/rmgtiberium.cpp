#include "mapseed/mapseedclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/priorityqueue.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "terrain/terrainclass.h"
#include "terraintype/terraintypeclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <vector>

// The random-map generator's ore and gems (wave 20a): a patch at each
// region's spare start spot and one at each start. Ghidra FUN_ functions
// of the generator's code, named by behavior.

namespace {

RMGCellDataStruct & Record(CellStruct const & cell)
{
	return RMG::Cells[cell.Y * AStarClass::MapCellDimension + cell.X]; // 0xABED10, 0x89C2DC
}

double Distance(CellStruct const & from, int x, int y)
{
	int const dx = from.X - x;
	int const dy = from.Y - y;
	return Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
}

CellStruct NodeCell(PriorityQueueNode const * node)
{
	CellStruct cell;
	std::memcpy(&cell, &node->Unknown00, sizeof(cell));
	return cell;
}

// The pop the patch inlines: the top node, the last one moved up to its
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

} // namespace

// gamemd 0x5A28C0 MapSeedClass::PlaceTiberiumPatch(CellStruct const *, int, int, bool) (?)
void MapSeedClass::PlaceTiberiumPatch(CellStruct const * at, int amount, int mark, bool gems)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	// The heap's nodes (amount * 10, 0x50 bytes each ten) and the heap
	// (capacity amount * 10, the node list cleared). A node is written for
	// every cell queued, past the block when more are queued.
	int const capacity = amount * 10;
	std::vector<PriorityQueueNode> nodes(static_cast<std::size_t>(capacity)); // operator new, one block
	std::deque<PriorityQueueNode> moreNodes; // only under the fix
	auto const nodeAt = [&](int index) -> PriorityQueueNode * {
		if constexpr (Fixes::Enabled) {
			// FIX MapSeedTiberiumNodeBound: the executable writes the nodes
			// past its block once more cells are queued than it holds (a
			// write outside the block); this adds them as needed where they
			// never move, so whatever stays inside the block is unchanged.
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
	queue->Capacity = amount * 10;
	// amount * 40 + 4 bytes in the executable: amount * 10 + 1 slots of 4
	// bytes; sized here by the host's pointer.
	queue->Nodes = static_cast<PriorityQueueNode **>(
		::operator new((static_cast<std::size_t>(queue->Capacity) + 1) * sizeof(PriorityQueueNode *)));
	for (int i = 0; i <= queue->Capacity; ++i) {
		queue->Nodes[i] = nullptr;
	}
	CellStruct origin = *at;
	bool seeded = false;
	int used = 0;
	int const overlay = gems ? 0x1B : 0x66; // GEM01 .. GEM12, TIB01 .. TIB12
	int placed = 0;
	int restarts = 0;
	queue->Clear(); // in line
	PriorityQueueNode * current = nullptr;
	while (amount > 0 && restarts < 10) {
		if (current == nullptr) {
			// From `at` again: the marks cleared, `at` queued alone.
			queue->Clear(); // in line
			map.CellIteratorReset(); // 0x578350
			for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
				Record(cell->MapCoords).unknown_3C = 0; // +0x3C
			}
			used = 1;
			PriorityQueueNode * const first = nodeAt(0);
			std::memcpy(&first->Unknown00, at, sizeof(*at));
			first->Key = 0.0f;
			Record(*at).unknown_3C = mark;
			queue->Insert(first); // in line
			current = PopTop(*queue);
			++restarts;
			origin = *at;
			seeded = false;
		}
		CellStruct const here = NodeCell(current);
		CellClass * const cell = map.GetCellAt(here); // 0x5657A0
		if (!Record(here).unknown_bool_45) { // +0x45: not kept clear for a start
			if (!seeded) {
				// The first such cell starts the patch afresh: the heap
				// emptied, its nodes reused, and (for ore) a blossom tree.
				origin = here;
				seeded = true;
				queue->Clear(); // in line
				used = 0;
				if (!gems) {
					int const kind = MapSeed_DrawScaled(6.984919311242392e-10, 1.0, 3); // 3 / (2^32 - 1): 1 .. 3, 0x7ED8C0, 0x7E1718
					char name[24];
					std::snprintf(name, sizeof(name), "TIBTRE0%d", kind % 10); // 0x7C8EF4, 0x82C090
					// 0xE0 bytes; 0x71BB90 (only when operator new answers)
					new TerrainClass(TerrainTypeClass::Array.Items[TerrainTypeClass::FindIndex(name)], origin); // 0xA8E31C
				}
			}
			if (cell->OverlayTypeIndex == -1) { // +0x44
				cell->OverlayTypeIndex = MapSeed_DrawScaled(2.793967724496957e-09, 0.0, 11) + overlay; // 12 / (2^32 - 1), 0x7EDA90
				++placed;
			} else if (cell->OverlayData < 11) { // +0x11E; any overlay (quirk)
				++cell->OverlayData;
				++placed;
			}
		}
		// The neighbours in the usable area that are blank and either
		// without overlay and not met yet, or ore or gems not yet full
		// (met or not), queued by their distance from the patch's origin
		// plus a draw of 0 .. 5.
		for (int facing = 0; facing < 8; ++facing) {
			CellStruct const step = here + Unsorted::AdjacentCell[facing & 7]; // 0x89F688
			if (!map.IsWithinUsableArea(step, true)) { // 0x578460
				continue;
			}
			CellClass * const near = map.GetCellAt(step);
			if (!near->Tile_Is_Blank()) { // 0x486380
				continue;
			}
			bool const fresh = near->OverlayTypeIndex == -1 && Record(step).unknown_3C != mark;
			if (!fresh && (near->OverlayData >= 11 || near->GetContainedTiberiumIndex() == -1)) { // 0x485010
				continue;
			}
			PriorityQueueNode * const node = nodeAt(used);
			std::memcpy(&node->Unknown00, &step, sizeof(step));
			double const line = Distance(origin, step.X, step.Y);
			double const jitter = FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())), 5.0),
				2.3283064370807974e-10); // 0x65C780; 0x7ED7C0, 0x7ED898
			node->Key = FPU::Chop_To_Float(FPU::Chop_Add(jitter, line));
			Record(step).unknown_3C = mark;
			++used;
			queue->Insert(node); // in line
		}
		current = PopTop(*queue);
		if (placed >= amount) {
			break;
		}
	}
	delete queue; // the node list, then the heap (operator delete)
}

// gamemd 0x5A23A0 MapSeedClass::CreateTiberium() (?)
void MapSeedClass::CreateTiberium()
{
	ScenarioClass * const scenario = ScenarioClass::Instance; // 0xA8B230
	// Whether the spare spot nearest the region's starts (their mean
	// cell, or a random cell of the region without starts) is told apart.
	bool nearest;
	switch (MapType) { // +0x3C
	case 0:
		nearest = Resources == 3; // +0x40
		break;
	case 1:
	case 3:
	case 4:
		nearest = Resources != 3;
		break;
	case 2:
		nearest = true;
		break;
	default:
		nearest = false;
		break;
	}
	int first = 0;
	for (int r = 0; r < MapRegionClass::Array.Count; ++r) { // 0xABDFA0
		MapRegionClass * const region = MapRegionClass::Array.Items[r];
		DynamicVectorClass<CellStruct> * const spots = region->SpareStarts; // +0x00
		if (spots == nullptr) {
			continue;
		}
		int const starts = region->unknown_20; // +0x20
		int closest = -1;
		if (nearest) {
			short x;
			short y;
			if (starts > 0) {
				short sumX = 0;
				short sumY = 0;
				for (int i = 0; i < starts; ++i) {
					CellStruct waypoint;
					scenario->GetWaypointCoords(&waypoint, first + i); // 0x68BCC0
					sumX = static_cast<short>(sumX + waypoint.X);
					sumY = static_cast<short>(sumY + waypoint.Y);
				}
				x = static_cast<short>(sumX / starts);
				y = static_cast<short>(sumY / starts);
			} else {
				CellStruct const cell = region->Cells.Items[MapSeed_DrawIndex(region->Cells.Count)]; // +0x2C, +0x38
				x = cell.X;
				y = cell.Y;
			}
			int best = 500000;
			for (int i = 0; i < spots->Count; ++i) {
				double const line = Distance(spots->Items[i], x, y);
				if (line < static_cast<double>(best)) {
					best = FPU::Ftol(line); // 0x7C5F00
					closest = i;
				}
			}
		}
		// The ore of the region: Tiberium % of the way from the rules'
		// minimum to their maximum, times the starts (at least half).
		int const low = RMGMinimumTiberium; // +0x2BC
		int const high = RMGMaximumTiberium; // +0x2C0
		int const amount = FPU::Ftol(FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(static_cast<double>(Tiberium), 0.01),
			static_cast<double>(high - low)), static_cast<double>(low))); // +0x54; 0x7E3808
		double factor = static_cast<double>(starts);
		if (0.5 > factor) { // 0x7E1738
			factor = 0.5;
		}
		int const total = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(amount), factor));
		int const count = spots->Count;
		if (count == 0 || total == 0) {
			continue;
		}
		// A patch at each spare spot: its part, give or take a deviate
		// times 50 within -100 .. 100.
		int const part = total / count;
		for (int i = 0; i < count; ++i) {
			double deviate;
			do {
				deviate = FPU::Chop_Multiply(MapSeedGaussian.Next(), 50.0); // 0xABDFB8, 0x5980C0; 0x7E4F50
			} while (deviate < -100.0 || !(deviate <= 100.0)); // 0x7EDA88, 0x7E2AC0
			int const size = FPU::Ftol(FPU::Chop_Add(static_cast<double>(part), deviate));
			if (size >= 0) {
				PlaceTiberiumPatch(&spots->Items[i], size, first + i + 1, i == closest); // 0x5A28C0
			}
		}
		// A patch at each start: 500 cells and 15 more for each cell its
		// mean distance to the spare spots exceeds the smallest such mean.
		DynamicVectorClass<double> means(0, nullptr); // 0x5ADAB0, vtable 0x7EDA6C, growth 10
		for (int s = 0; s < starts; ++s) {
			double sum = 0.0;
			CellStruct waypoint;
			scenario->GetWaypointCoords(&waypoint, s + first);
			for (int i = 0; i < spots->Count; ++i) {
				sum = FPU::Chop_Add(Distance(spots->Items[i], waypoint.X, waypoint.Y), sum);
			}
			double const mean = FPU::Chop_Divide(sum, static_cast<double>(spots->Count));
			means.AddItem(mean); // in line
		}
		double lowest = 9999999.0;
		for (int s = 0; s < starts; ++s) {
			if (means.Items[s] < lowest) {
				lowest = means.Items[s];
			}
		}
		bool const gems = Resources == 3 && (MapType == 1 || MapType == 3 || MapType == 4);
		for (int s = 0; s < starts; ++s) {
			int const size = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(means.Items[s], lowest), 15.0)) + 500; // 0x7ED7B0
			CellStruct waypoint;
			scenario->GetWaypointCoords(&waypoint, first + s);
			PlaceTiberiumPatch(&waypoint, size, first + s + 1, gems);
		}
		first += starts;
	}
}

// gamemd 0x5A2ED0 RMG::Tiberium_Patch_Cost(CellStruct const *, CellStruct const *) (?)
double RMG::Tiberium_Patch_Cost(CellStruct const * from, CellStruct const * cell)
{
	int const dy = from->Y - cell->Y;
	int const dx = from->X - cell->X;
	double const line = Math::sqrt(static_cast<double>(dy * dy + dx * dx)); // 0x4CAC40
	double const draw = static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())); // 0xABE890; 0x65C780
	return FPU::Chop_Add(FPU::Chop_Multiply(FPU::Chop_Multiply(draw, 5.0), 2.3283064370807974e-10), line); // 0x7ED7C0, 0x7ED898
}
