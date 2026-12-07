#include "mapseed/mapregionclass.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/priorityqueue.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"

#include <cstdint>
#include <cstring>
#include <new>

// The random-map generator's region split (wave 20a): a cut grown through
// a region with a heap of cells, then the pieces made new regions and
// given a level or merged into a neighbour.

namespace {

int RecordIndex(CellStruct const & cell)
{
	return cell.Y * AStarClass::MapCellDimension + cell.X; // 0x89C2DC
}

// A heap node of the cut: the cell's four bytes in Unknown00 (X low, Y
// high), the cost in Key.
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

// The pop the function inlines: the top node, the last one moved up to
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

// Every map cell of region `region` moved `delta` levels (the byte at
// +0x11B, wrapping as a char).
void MoveLevels(int region, int delta)
{
	MapClass & map = MapClass::Instance; // 0x87F7E8
	map.CellIteratorReset(); // 0x578350
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) { // 0x578290
		if (RMG::Region(cell->MapCoords) == region) { // 0x58D0A0; +0x24
			cell->Level = static_cast<char>(cell->Level + static_cast<char>(delta)); // +0x11B
		}
	}
}

} // namespace

// gamemd 0x58D620 MapRegionClass::Split() (?)
bool MapRegionClass::Split()
{
	if (unknown_bool_1A) { // +0x1A
		return false;
	}
	MapClass & map = MapClass::Instance; // 0x87F7E8
	int const room = NumValidCells * 2 + 10; // +0x0C
	PriorityQueueNode * const nodes = new PriorityQueueNode[room](); // operator new (room * 8)
	// The heap (operator new 0x14): no nodes, `room` slots and one more,
	// LMost 0, RMost -1; its entries cleared, then cleared again as the
	// queue's Clear does (inline).
	PriorityQueueClass * const queue = new PriorityQueueClass;
	queue->Count = 0;
	queue->Capacity = room;
	// room * 4 + 4 bytes in the executable: room + 1 slots of 4 bytes;
	// sized here by the host's pointer so the slot loop below stays inside.
	queue->Nodes = static_cast<PriorityQueueNode **>(
		::operator new((static_cast<std::size_t>(room) + 1) * sizeof(PriorityQueueNode *)));
	queue->LMost = nullptr;
	queue->RMost = reinterpret_cast<PriorityQueueNode *>(~static_cast<std::uintptr_t>(0));
	for (int i = 0; i <= room; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->Clear(); // in line

	int const records = AStarClass::MapCellDimension * AStarClass::MapCellDimension;
	for (int i = 0; i < records; ++i) {
		RMG::Cells[i].unknown_3C = -1; // 0xABED10; +0x3C
	}
	for (int i = Cells.Count - 1; i >= 0; --i) { // +0x38
		RMG::Cells[RecordIndex(Cells.Items[i])].MapRegionIndex = -2; // +0x2C; +0x38
	}

	// The cut's length, then its start (both MapSeed_RandomRanged, in line).
	int const steps = MapSeed_RandomRanged(NumValidCells / 8, NumValidCells / 3); // 0x598030
	int const pick = MapSeed_RandomRanged(0, Cells.Count - 1);
	CellStruct const start = Cells.Items[pick];
	int used = 1;
	SetNodeCell(&nodes[0], start);
	nodes[0].Key = 0.0f;
	RMG::Cells[RecordIndex(start)].unknown_3C = -3;
	queue->Insert(&nodes[0]); // in line

	PriorityQueueNode * top = PopTop(*queue);
	// The heading: a raw draw times 2 pi / (2^32 - 1) (0x7ED8A8).
	double heading = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(MapSeedRandomizer.Random())),
		1.4629180796077717e-09); // 0xABE890; 0x65C780
	int taken = 0;
	while (top != nullptr && taken < steps) {
		CellStruct const at = NodeCell(top);
		if (RMG::Cells != nullptr) {
			RMG::Cells[RecordIndex(at)].MapRegionIndex = -3;
		}
		int const base = at.Y * AStarClass::MapCellDimension + at.X;
		// North, east, south and west (facings 0, 2, 4, 6).
		for (int facing = 0; facing < 8; facing += 2) {
			CellStruct const near = at + Unsorted::AdjacentCell[facing & 7]; // 0x42D510; 0x89F688
			if (!RMG::IsInsideMap(near) || RMG::Cells == nullptr) { // in line
				continue;
			}
			RMGCellDataStruct const & record = RMG::Cells[RecordIndex(near)];
			if (record.MapRegionIndex != -2 || record.unknown_3C == -3) {
				continue;
			}
			if (!map.GetCellAt(near)->Tile_Is_Blank()) { // 0x5657A0; 0x486380
				continue;
			}
			PriorityQueueNode * const node = &nodes[used];
			SetNodeCell(node, near);
			node->Key = FPU::Chop_To_Float(RMG::CutCost(&start, &near, heading)); // 0x58C6F0; fstp DWORD
			++used;
			// The mark goes through the per-cell step table (0x89A304).
			RMG::Cells[base + AStarClass::CellIndexOffsets[facing]].unknown_3C = -3;
			queue->Insert(node); // in line
		}
		++taken;
		heading = FPU::Chop_Add(FPU::Chop_Multiply(MapSeedGaussian.Next(), 0.39269908169872414), heading); // 0xABDFB8; 0x5980C0; 0x7ED8A0
		if (queue->Count == 0) {
			break;
		}
		top = PopTop(*queue);
	}
	// The node taken when the steps ran out stays -2.

	for (int i = 0; i < records; ++i) {
		RMG::Cells[i].unknown_3C = -1;
	}
	// The cells still in the heap join the cut.
	for (PriorityQueueNode * left = PopTop(*queue); left != nullptr;) {
		RMG::Cells[RecordIndex(NodeCell(left))].MapRegionIndex = -3;
		if (queue->Count == 0) {
			break;
		}
		left = PopTop(*queue);
	}
	// A list on the frame (VectorClass(0, null), growth 10) that is never
	// used is made here and destroyed at the end.
	delete[] nodes;   // 0x7C8B3D
	delete queue;     // the slot block, then the queue

	// Each connected group of the cut (-3) or of the rest (-2) becomes a
	// new region (operator new 0x50; 0x58BF70), grown by a stack (growth
	// 100000) over the eight neighbours, from the region's last cell to
	// its first.
	DynamicVectorClass<MapRegionClass *> pieces(0, nullptr); // 0x5AD740; growth 10
	for (int i = Cells.Count - 1; i >= 0; --i) {
		CellStruct const cell = Cells.Items[i];
		int const mark = RMG::Cells[RecordIndex(cell)].MapRegionIndex;
		if (mark >= -1) {
			continue;
		}
		MapRegionClass * const piece = new MapRegionClass(cell);
		piece->Cells.AddItem(cell); // in line
		++piece->NumValidCells;
		pieces.AddItem(piece); // in line
		RMG::Cells[RecordIndex(cell)].MapRegionIndex = piece->ArrayIndex;
		DynamicVectorClass<CellStruct> open(0, nullptr); // 0x42FCB0
		open.CapacityIncrement = 100000;
		open.AddItem(cell);
		while (open.Count != 0) {
			CellStruct const from = open.Items[open.Count - 1];
			open.RemoveItem(open.Count - 1); // in line
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = from + Unsorted::AdjacentCell[facing & 7];
				if (!RMG::IsInsideMap(near)) {
					continue;
				}
				RMGCellDataStruct & record = RMG::Cells[RecordIndex(near)];
				if (record.MapRegionIndex != mark) {
					continue;
				}
				piece->Cells.AddItem(near);
				++piece->NumValidCells;
				record.MapRegionIndex = piece->ArrayIndex;
				open.AddItem(near);
			}
		}
		// open's block freed (0x42F7C0)
	}

	MapSeedClass const & seed = MapSeedClass::Instance; // 0xABDFD8
	for (int p = pieces.Count - 1; p >= 0; --p) {
		MapRegionClass * const piece = pieces.Items[p];
		if (piece->unknown_24) {
			continue;
		}
		// The regions beside the piece (EdgeCells, 0x58E5D0), flagged by
		// index in a byte per region number so far (operator new).
		DynamicVectorClass<CellStruct> * const edge = piece->EdgeCells();
		int const numbers = NextIndex; // 0xABED14
		bool * const beside = new bool[static_cast<std::size_t>(numbers > 0 ? numbers : 0)]();
		for (int e = edge->Count - 1; e >= 0; --e) {
			for (int facing = 0; facing < 8; ++facing) {
				CellStruct const near = edge->Items[e] + Unsorted::AdjacentCell[facing & 7];
				if (!RMG::IsInsideMap(near)) {
					continue;
				}
				int const owner = RMG::Cells[RecordIndex(near)].MapRegionIndex;
				if (owner >= 0 && owner != piece->ArrayIndex) {
					beside[owner] = true;
				}
			}
		}
		delete edge; // slot 0, flag 1

		MapRegionClass * largest = nullptr;
		int largestLevel = -1;
		int largestCount = -1;
		int lowest = -1;
		int highest = -1;
		for (int number = 0; number < NextIndex; ++number) {
			if (!beside[number]) {
				continue;
			}
			MapRegionClass * other = nullptr;
			for (int k = 0; k < Array.Count; ++k) {
				if (Array.Items[k]->ArrayIndex == number) {
					other = Array.Items[k];
					break;
				}
			}
			if (other == nullptr) {
				// The original reads +0x24 of address 0 here; every number
				// a record carries belongs to a listed region.
				continue;
			}
			if (other->unknown_24) {
				continue;
			}
			if (largestCount < other->NumValidCells && !other->Wet) {
				largest = other;
				largestLevel = other->Level;
				largestCount = other->NumValidCells;
			}
			if (lowest == -1) {
				lowest = other->Level;
				highest = lowest;
			} else {
				if (highest < other->Level) {
					highest = other->Level;
				}
				if (other->Level < lowest) {
					lowest = other->Level;
				}
			}
		}

		// The levels the piece may take (a DynamicVectorClass<int> on the
		// frame, VectorClass(0, null), growth 10).
		DynamicVectorClass<int> levels(0, nullptr); // 0x477BE0
		if (highest == lowest) {
			if (lowest > 3) {
				levels.AddItem(lowest - 4);
			}
			if (highest < 8) {
				levels.AddItem(highest + 4);
			}
		} else if (highest - lowest == 4) {
			levels.AddItem(highest);
			levels.AddItem(lowest);
		} else if (highest - lowest == 8) {
			levels.AddItem((highest + lowest) / 2);
		}
		if (seed.MapType == 3 || seed.MapType == 4) { // 0xABE014
			for (int k = levels.Count - 1; k >= 0; --k) {
				if (levels.Items[k] == 0) {
					levels.RemoveItem(k); // in line
				}
			}
		}
		delete[] beside;

		if (piece->NumValidCells <= 100) {
			if (largest != nullptr) {
				int const old = piece->Level;
				piece->Level = largestLevel;
				MoveLevels(piece->ArrayIndex, largestLevel - old);
				for (int c = piece->Cells.Count - 1; c >= 0; --c) {
					CellStruct const cell = piece->Cells.Items[c];
					largest->Cells.AddItem(cell);
					++largest->NumValidCells;
					RMG::Cells[RecordIndex(cell)].MapRegionIndex = largest->ArrayIndex;
				}
				piece->unknown_24 = true;
			}
		} else {
			int const old = piece->Level;
			int const chosen = MapSeed_RandomRanged(0, levels.Count - 1); // in line
			// An empty list is read all the same: a block left by removed
			// zeros still holds the 0 that was first in it; without a block
			// the read is of address 0 (a fault).
			bool readable = true;
			if constexpr (Fixes::Enabled) {
				// FIX RegionSplitNoLevels: the executable reads the chosen
				// level of an empty list unchecked, through null when the
				// list has no block (a fault); this keeps the level then.
				readable = chosen < levels.Count || levels.Items != nullptr;
			}
			if (readable) {
				int const level = levels.Items[chosen];
				piece->Level = level;
				MoveLevels(piece->ArrayIndex, level - old);
			}
		}
		// levels' block freed (0x477D20)
	}

	for (int k = Array.Count - 1; k >= 0; --k) {
		MapRegionClass * const other = Array.Items[k];
		if (other != this && other->unknown_24 && other != nullptr) {
			delete other; // 0x58C070, 0x7C8B3D
		}
	}
	++unknown_1C; // +0x1C
	return true;
}

// gamemd 0x58EBC0 MapRegionClass::SplitAll() (?)
void MapRegionClass::SplitAll()
{
	for (int i = 0; i < Array.Count; ++i) { // 0xABDF90
		MapRegionClass * const region = Array.Items[i];
		region->Cells.Clear(); // slot 3
		region->NumValidCells = 0;
		region->unknown_40 = 9999;
		region->unknown_44 = 9999;
		region->unknown_48 = 0;
		region->unknown_4C = 0;
	}
	int const records = AStarClass::MapCellDimension * AStarClass::MapCellDimension; // 0x89C2DC
	for (int i = records - 1; i >= 0; --i) {
		RMGCellDataStruct const & record = RMG::Cells[i]; // 0xABED10
		CellStruct const cell = record.Coords;
		if (!RMG::IsInsideMap(cell)) { // in line
			continue;
		}
		int const number = record.MapRegionIndex; // +0x38
		if (number < 0 || number >= Array.Count) {
			continue;
		}
		// The region at that position of Array (not looked up by its
		// ArrayIndex).
		MapRegionClass * const region = Array.Items[number];
		++region->NumValidCells;
		region->Cells.AddItem(cell); // in line
		int const x = cell.X;
		int const y = cell.Y;
		if (region->unknown_48 == 0) {
			region->unknown_40 = x;
			region->unknown_44 = y;
			region->unknown_48 = 1;
			region->unknown_4C = 1;
		}
		int const left = region->unknown_40;
		if (left + region->unknown_48 <= x) {
			region->unknown_48 = x - left + 1;
		}
		if (x < left) {
			region->unknown_40 = x;
			region->unknown_48 += left - x;
		}
		int const top = region->unknown_44;
		if (top + region->unknown_4C <= y) {
			region->unknown_4C = y - top + 1;
		}
		if (y < top) {
			region->unknown_44 = y;
			region->unknown_4C += top - y;
		}
	}
	MapSeedClass const & seed = MapSeedClass::Instance; // 0xABDFD8
	double size = FPU::Chop_Add(FPU::Chop_Multiply(static_cast<double>(seed.RegionSize), 0.005), 0.05); // +0x70; 0x7E44E8, 0x7E8AE8
	size = FPU::Chop_Multiply(size, static_cast<double>(seed.unknown_184)); // +0x184
	size = FPU::Chop_Multiply(size, static_cast<double>(seed.unknown_180)); // +0x180
	int const largest = FPU::Ftol(size + size); // 0x7C5F00
	bool again = true;
	while (again) {
		again = false;
		for (int i = 0; i < Array.Count; ++i) {
			MapRegionClass * const region = Array.Items[i];
			if (region->unknown_bool_1A || region->Wet) { // +0x1A, +0x14
				continue;
			}
			if (largest < region->NumValidCells) {
				if (region->Split()) { // 0x58D620
					delete region; // in line: SpareStarts deleted, unlisted, Cells freed
					again = true;
					break;
				}
			} else {
				region->unknown_bool_1A = true;
			}
		}
	}
}
