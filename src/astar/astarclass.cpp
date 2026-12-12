#include "astar/astarclass.h"

#include "abstract/abstractclass.h"
#include "cell/cellclass.h"
#include "facing/facingclass.h"
#include "foot/footclass.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "locomotion/locomotionclass.h"
#include "map/mapclass.h"
#include "object/objectclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/structures.h"
#include "tube/tubeclass.h"
#include "types/technotypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <utility>

// gamemd 0x40AFA0 AStarClass::Instance initializer (?)
// gamemd 0x40AFC0 AStarClass::Instance exit routine (?)
AStarClass AStarClass::Instance; // 0x87E8B8
int AStarClass::MapCellDimension = 0;       // 0x89C2DC
int AStarClass::CellIndexOffsets[8] = {};   // 0x89A304
int AStarClass::PathLevels[2001] = {};      // 0x89A324

namespace {

// The cell 0x429730 zeroes at start-up (0x89C278): what
// MapClass::BridgeEndInZone answers when no bridge end is in the zone.
CellStruct const ZeroCell{InitialValues::g_89c278, InitialValues::g_89c27a};

bool SameCell(CellStruct const & left, CellStruct const & right)
{
	return left.X == right.X && left.Y == right.Y;
}

// The larger of the two axes' distances between two cells.
int AxisDistance(CellStruct const & left, CellStruct const & right)
{
	int const dx = left.X - right.X;
	int const dy = left.Y - right.Y;
	int const ax = dx < 0 ? -dx : dx;
	int const ay = dy < 0 ? -dy : dy;
	return ax > ay ? ax : ay;
}

// The cost of stepping into a subzone, by its PassabilityType (the floats
// at 0x7E3794).
constexpr float SubzoneStepCost[8] = {1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f};

// The zone-level search's node buffer: 160,000 bytes (0x27100).
constexpr int HierarchyBufferNodes = 10000;

// The highest address, which a fresh queue keeps as its lowest node.
template <typename T>
T * HighestAddress()
{
	return reinterpret_cast<T *>(~std::uintptr_t{0});
}

// (Not game functions.) What the executable has in line for the queues:
// emptying one (its pointers zeroed up to the count, the slot past them
// included), ...
template <typename Queue>
void EmptyQueue(Queue * queue)
{
	for (int i = 0; i <= queue->Count; ++i) {
		queue->Nodes[i] = nullptr;
	}
	queue->Count = 0;
}

// ... inserting a node of `score` into a queue (nothing when Count + 1
// reaches the capacity), ...
template <typename Queue, typename Node>
void Enqueue(Queue * queue, Node * node, float score)
{
	unsigned position = static_cast<unsigned>(queue->Count) + 1;
	if (position >= queue->Capacity) {
		return;
	}
	while (position > 1) {
		unsigned const parent = position >> 1;
		if (!(queue->Nodes[parent]->Score > score)) {
			break;
		}
		queue->Nodes[position] = queue->Nodes[parent];
		position = parent;
	}
	queue->Nodes[position] = node;
	++queue->Count;
	std::uintptr_t const address = reinterpret_cast<std::uintptr_t>(node);
	if (address > reinterpret_cast<std::uintptr_t>(queue->LMost)) {
		queue->LMost = node;
	}
	if (address < reinterpret_cast<std::uintptr_t>(queue->RMost)) {
		queue->RMost = node;
	}
}

// ... and taking its top (null when empty).
AStarHierarchicalNode * Dequeue(AStarHierarchicalQueue * queue)
{
	if (queue->Count == 0) {
		return nullptr;
	}
	AStarHierarchicalNode * const top = queue->Nodes[1];
	queue->Nodes[1] = queue->Nodes[queue->Count];
	queue->Nodes[queue->Count] = nullptr;
	--queue->Count;
	queue->SiftDown(1);
	return top;
}

// ... and for the cell-level queue, whose sift (as AStarHierarchicalQueue::
// SiftDown, 0x42DCA0) the executable has in line, ...
void SiftDownPathQueue(AStarPathQueue * queue, int index)
{
	int smallest = index;
	if (index * 2 <= queue->Count && queue->Nodes[index]->Score > queue->Nodes[index * 2]->Score) {
		smallest = index * 2;
	}
	if (index * 2 + 1 <= queue->Count && queue->Nodes[smallest]->Score > queue->Nodes[index * 2 + 1]->Score) {
		smallest = index * 2 + 1;
	}
	while (smallest != index) {
		std::swap(queue->Nodes[index], queue->Nodes[smallest]);
		index = smallest;
		int const left = index * 2;
		int const right = index * 2 + 1;
		if (left <= queue->Count && queue->Nodes[smallest]->Score > queue->Nodes[left]->Score) {
			smallest = left;
		}
		if (right <= queue->Count && queue->Nodes[smallest]->Score > queue->Nodes[right]->Score) {
			smallest = right;
		}
	}
}

// ... its top taken (null when empty) ...
AStarPathQueueNode * Dequeue(AStarPathQueue * queue)
{
	if (queue->Count == 0) {
		return nullptr;
	}
	AStarPathQueueNode * const top = queue->Nodes[1];
	queue->Nodes[1] = queue->Nodes[queue->Count];
	queue->Nodes[queue->Count] = nullptr;
	--queue->Count;
	SiftDownPathQueue(queue, 1);
	return top;
}

// ... and its top swapped for `node` when the top is no worse (the top is
// the answer then), else `node` itself.
AStarPathQueueNode * TakeBetter(AStarPathQueue * queue, AStarPathQueueNode * node)
{
	if (queue->Count == 0) {
		return node;
	}
	AStarPathQueueNode * const top = queue->Nodes[1];
	if (top->Score > node->Score) {
		return node;
	}
	queue->Nodes[1] = node;
	SiftDownPathQueue(queue, 1);
	return top;
}

int AbsoluteValue(int value)
{
	return value < 0 ? -value : value;
}

// The facing from one cell to a neighbour by the step between them, at
// 3 * dy + dx + 4: with the step taken as the first cell less the second
// (0x818760, centred; BuildPath) and as the second less the first
// (0x7E3760, centred; StepCost). -1 for the cell itself.
constexpr int FacingFromStep[9] = {3, 4, 5, 2, -1, 6, 1, 0, 7};
constexpr int FacingOfStep[9] = {7, 0, 1, 6, -1, 2, 5, 4, 3};

// The step in MapClass::Cells.Items to each of the eight neighbours, from
// north clockwise (0x7E3774).
constexpr int CellItemSteps[8] = {-512, -511, 1, 513, 512, 511, -1, -513};

// What a step costs by slot 107's answer (0x81870C), and the tie-break by
// facing the cell-level search adds (0x81872C), one after the other as in
// the executable.
constexpr float CostTables[16] = {
	1.0f, 1000.0f, 1.0f, 1.0f, 60.0f, 20.0f, 8.0f, 10000.0f,
	0.001f, 0.005f, 0.002f, 0.006f, 0.003f, 0.007f, 0.004f, 0.008f,
};
constexpr float const * MoveCost = CostTables;
constexpr float const * FacingCost = CostTables + 8;

// The cells to either side of a bridge cell by facing, as steps in
// MapClass::Cells.Items: for a bridge without CellFlag::BridgeDir
// (0x7E3710) and with it (0x7E3730).
constexpr int BridgeSides[8] = {-2, -2, 0, 1, 1, 1, 0, -2};
constexpr int BridgeSidesTurned[8] = {0, -1024, -1024, -1024, 0, 512, 512, 512};

// The empty slot the tunnel step reads when the cell has no tube
// (0x89C2E0).
CellClass * NoCellThere = nullptr;

bool HasFlag(CellClass const * cell, CellFlag flag)
{
	return (cell->Flags & static_cast<unsigned>(flag)) != 0;
}

// The facing of `facing` in eight steps (the rounding the executable
// writes out each time).
int EightWay(FacingClass const & facing)
{
	return static_cast<int>((((static_cast<unsigned>(facing.Current().Raw) >> 12) + 1) >> 1) & 7);
}

bool IsFoot(ObjectClass const * object)
{
	return (object->AbstractFlags & static_cast<unsigned char>(AbstractFlag::Foot)) != 0;
}

// (Not game functions.) The entry of MapClass::Cells.Items at `index`, or
// the empty slot (NoCellThere) for an index outside the vector, which the
// executable reads past ...
CellClass ** CellSlotAt(int index)
{
	MapClass & map = MapClass::Instance;
	if (map.Cells.Items == nullptr || index < 0 || index >= map.Cells.Capacity) {
		return &NoCellThere;
	}
	return &map.Cells.Items[index];
}

// ... the entry `step` entries from `slot` ...
CellClass ** StepSlot(CellClass ** slot, int step)
{
	if (slot == &NoCellThere) {
		return &NoCellThere;
	}
	return CellSlotAt(static_cast<int>(slot - MapClass::Instance.Cells.Items) + step);
}

// ... the entry of a cell position ...
CellClass ** SlotOf(CellStruct const & cell)
{
	return CellSlotAt(cell.Y * 0x200 + cell.X);
}

// ... `cell` one step along `face` through StepFace (8 through a tunnel) ...
CellStruct FaceStep(CellStruct const & cell, int face)
{
	CellStruct result{0, 0};
	AStarClass::StepFace(&result, cell, face);
	return result;
}

// ... `cell` one step along `face & 7`, as the executable's in-line steps
// that mask the facing (a tunnel step 8 goes north there) ...
CellStruct MaskedStep(CellStruct const & cell, int face)
{
	CellStruct const & step = Unsorted::AdjacentCell[face & 7];
	return CellStruct{static_cast<short>(cell.X + step.X), static_cast<short>(cell.Y + step.Y)};
}

// ... a cell's CellFlag::Tube flipped ...
void ToggleTube(CellClass * cell)
{
	cell->Flags ^= static_cast<unsigned>(CellFlag::Tube);
}

// ... the level a step onto `cell` arrives at from `level` (CutCorner and
// TryStraightLine): the bridge's deck when `level` is four above the cell
// of a bridge head, else the cell's own ...
int LevelOnto(int level, CellClass const * cell)
{
	int const ground = cell->Level;
	if (level - ground == 4 && HasFlag(cell, CellFlag::BridgeHead)) {
		return ground + 4;
	}
	return ground;
}

// ... and a pair of subzones as the blocked lists keep them, the smaller
// number in the high word.
unsigned PairKey(unsigned first, unsigned second)
{
	return first < second ? (first << 16 | second) : (second << 16 | first);
}

// One table of `count` zeroed words. operator new of `count * 4` bytes in
// the executable, then a fill from the last word down, skipped for a count
// of zero or less. Modelling: a negative count is a request for gigabytes
// that a 32-bit process never gets, so it gives no table here without
// asking the host (which might grant it).
template <typename T>
T * New_Zeroed_Table(int count)
{
	T * const table = count < 0 ? nullptr : new (std::nothrow) T[static_cast<unsigned>(count)];
	if constexpr (Fixes::Enabled) {
		// FIX AStarLevelTableNoMemory: the executable fills a table whose
		// allocation failed (null): a fault; this leaves no table.
		if (table == nullptr) {
			return nullptr;
		}
	}
	for (int i = count - 1; i >= 0; --i) {
		table[i] = T(); // through null when the allocation failed
	}
	return table;
}

} // namespace

// gamemd 0x42C1C0 AStarClass::AllocateLevelTables() (?)
void AStarClass::AllocateLevelTables()
{
	// The counts are the three ints at MapClass +0x74, +0x78, +0x7C, read
	// again after each allocation.
	int const * const counts[3] = {
		&MapClass::Instance.unknown_74,
		&MapClass::Instance.unknown_78,
		&MapClass::Instance.unknown_7C,
	};
	for (int level = 0; level < 3; ++level) {
		if (LevelVisitedMarkers[level] != nullptr) {
			delete[] LevelVisitedMarkers[level];
		}
		LevelVisitedMarkers[level] = New_Zeroed_Table<int>(*counts[level]);

		if (OpenSetMarkers[level] != nullptr) {
			delete[] OpenSetMarkers[level];
		}
		OpenSetMarkers[level] = New_Zeroed_Table<int>(*counts[level]);

		// Filled with zero words like the other two (0.0f).
		if (GCostArray[level] != nullptr) {
			delete[] GCostArray[level];
		}
		GCostArray[level] = New_Zeroed_Table<float>(*counts[level]);
	}
}

// gamemd 0x429780 AStarClass::FollowFaces(CellStruct *, CellStruct const &, int, int const *) (?)
CellStruct * AStarClass::FollowFaces(CellStruct * result, CellStruct const & start, int count, int const * faces)
{
	CellStruct cell = start;
	for (int i = 0; i < count; ++i) {
		int const face = faces[i];
		if (face == 8) {
			// Through the tunnel under the cell: the tube's far end. The
			// tube index is not checked against the array.
			int tube = MapClass::Instance.GetCellAt(cell)->TubeIndex;
			if constexpr (Fixes::Enabled) {
				// FIX AStarFollowFacesTubeBound: the executable reads the
				// tube array at any index a cell holds (past the tubes the
				// map has); this takes one the array does not have as no
				// tube.
				if (tube < 0 || tube >= TubeClass::Array.Count) {
					tube = -1;
				}
			}
			if (tube != -1) {
				cell = TubeClass::Array.Items[tube]->ExitCell;
			} else {
				cell = CellStruct{0, 0};
			}
			continue;
		}
		// Any other face reads past the eight offsets (0x89F688).
		if constexpr (Fixes::Enabled) {
			// FIX AStarFollowFacesBound: the executable reads the offset
			// of a face past 8 (or below 0) from the data after (before)
			// the eight offsets; this moves nowhere for it.
			if (face < 0 || face >= 8) {
				continue;
			}
		}
		cell.X = static_cast<short>(cell.X + Unsorted::AdjacentCell[face].X);
		cell.Y = static_cast<short>(cell.Y + Unsorted::AdjacentCell[face].Y);
	}
	*result = cell;
	return result;
}

// gamemd 0x42A6D0 AStarClass::AStarClass()
AStarClass::AStarClass()
{
	unknown_byte_0 = 0;
	FindBridgeDir = false;
	unknown_byte_2 = 0;
	CanFindPath = true;
	PathCostFactor = 1.0f;
	IsAlt = true;
	VisitCounts = nullptr;
	AltVisitCounts = nullptr;
	AltDistances = nullptr;
	Distances = nullptr;
	SearchID = -1;
	FinderSpeedType = -1;
	IsSearching = true;
	FindMode = 0;
	PathLength = -1;
	CellStructBuffer = CellStruct{0, 0};
	// (The three blocked-connection lists are built empty, a step of 10.)

	// The two queues: the cell-level one of 0x10000 nodes, the zone-level
	// one of 10,000, their pointers zeroed (the slot past them included).
	PathQueue = new (std::nothrow) AStarPathQueue;
	if (PathQueue != nullptr) {
		PathQueue->LMost = nullptr;
		PathQueue->RMost = HighestAddress<AStarPathQueueNode>();
		PathQueue->Count = 0;
		PathQueue->Capacity = 0x10000;
		PathQueue->Nodes = new (std::nothrow) AStarPathQueueNode *[0x10001];
		if (PathQueue->Nodes != nullptr) {
			for (unsigned i = 0; i <= PathQueue->Capacity; ++i) {
				PathQueue->Nodes[i] = nullptr;
			}
		}
	}
	HierarchyQueue = new (std::nothrow) AStarHierarchicalQueue;
	if (HierarchyQueue != nullptr) {
		HierarchyQueue->LMost = nullptr;
		HierarchyQueue->RMost = HighestAddress<AStarHierarchicalNode>();
		HierarchyQueue->Count = 0;
		HierarchyQueue->Capacity = 10000; // 0x2710
		HierarchyQueue->Nodes = new (std::nothrow) AStarHierarchicalNode *[10001];
		if (HierarchyQueue->Nodes != nullptr) {
			for (unsigned i = 0; i <= HierarchyQueue->Capacity; ++i) {
				HierarchyQueue->Nodes[i] = nullptr;
			}
		}
	}

	// The node buffers: the queue buffer's nodes zeroed but for their
	// first word, both counts zero.
	PathQueueBuffer = new (std::nothrow) AStarPathQueueBuffer;
	if (PathQueueBuffer != nullptr) {
		for (AStarPathQueueNode & node : PathQueueBuffer->Nodes) {
			node.Depth = 0;
			node.Score = 0.0f;
			node.Cost = 0.0f;
		}
		PathQueueBuffer->Count = 0;
	}
	PathNodeBuffer = new (std::nothrow) AStarPathNodeBuffer;
	// The executable writes both counts again, and empties both queues,
	// through whatever pointer it got (null after a failed allocation).
	if (PathNodeBuffer != nullptr) {
		PathNodeBuffer->Count = 0;
	}
	if (PathQueueBuffer != nullptr) {
		PathQueueBuffer->Count = 0;
	}
	if (PathQueue != nullptr && PathQueue->Nodes != nullptr) {
		EmptyQueue(PathQueue);
	}
	if (HierarchyQueue != nullptr && HierarchyQueue->Nodes != nullptr) {
		EmptyQueue(HierarchyQueue);
	}

	for (int level = 0; level < 3; ++level) {
		LevelVisitedMarkers[level] = nullptr;
		OpenSetMarkers[level] = nullptr;
		GCostArray[level] = nullptr;
		ZoneIndices[level].Clear(); // slot 3
		for (int i = 0; i < 500; ++i) {
			PassabilityData[level * 500 + i] = 0;
		}
		PassabilityCounts[level] = 0;
	}
	// 160,000 bytes, not cleared.
	HierarchyBuffer = new (std::nothrow) AStarHierarchicalNode[HierarchyBufferNodes];
}

// gamemd 0x42AC00 AStarClass::SetMapDimensions(RectangleStruct const &) (?)
void AStarClass::SetMapDimensions(RectangleStruct const & rect)
{
	delete[] VisitCounts;
	VisitCounts = nullptr;
	delete[] AltVisitCounts;
	AltVisitCounts = nullptr;
	delete[] Distances;
	Distances = nullptr;
	delete[] AltDistances;
	AltDistances = nullptr;

	int const side = rect.Height + rect.Width + 1; // +0x0C, +0x08
	MapCellDimension = side;
	// side * side words each, not cleared (a size the executable's
	// operator new refuses gives no table here).
	std::size_t const count = static_cast<std::size_t>(static_cast<unsigned>(side * side));
	AltVisitCounts = new (std::nothrow) int[count];
	VisitCounts = new (std::nothrow) int[count];
	Distances = new (std::nothrow) float[count];
	AltDistances = new (std::nothrow) float[count];

	// The eight neighbours, from north clockwise.
	CellIndexOffsets[0] = -side;
	CellIndexOffsets[3] = side + 1;
	CellIndexOffsets[1] = 1 - side;
	CellIndexOffsets[2] = 1;
	CellIndexOffsets[4] = side;
	CellIndexOffsets[5] = side - 1;
	CellIndexOffsets[6] = -1;
	CellIndexOffsets[7] = -1 - side;
}

// gamemd 0x42A5B0 AStarClass::ResetSearch() (?)
void AStarClass::ResetSearch()
{
	PathNodeBuffer->Count = 0;  // +0x0C; +0x180000
	PathQueueBuffer->Count = 0; // +0x10; +0x100000
	EmptyQueue(PathQueue);      // +0x14
	EmptyQueue(HierarchyQueue); // +0x68
	if (++SearchID != 0) {      // +0x28
		return;
	}
	// The number wrapped: every mark of an older search is wiped, and the
	// number starts again at 1.
	for (int i = MapCellDimension * MapCellDimension - 1; i >= 0; --i) { // 0x89C2DC
		VisitCounts[i] = 0;    // +0x18
		AltVisitCounts[i] = 0; // +0x1C
	}
	int const * const counts[3] = {
		&MapClass::Instance.unknown_74,
		&MapClass::Instance.unknown_78,
		&MapClass::Instance.unknown_7C,
	};
	for (int level = 0; level < 3; ++level) {
		for (int i = *counts[level] - 1; i >= 0; --i) {
			LevelVisitedMarkers[level][i] = 0;
			OpenSetMarkers[level][i] = 0;
			GCostArray[level][i] = 0.0f;
		}
	}
	++SearchID;
}

// gamemd 0x42DCA0 AStarHierarchicalQueue::SiftDown(int) (?)
void AStarHierarchicalQueue::SiftDown(int index)
{
	int smallest = index;
	if (index * 2 <= Count && Nodes[index]->Score > Nodes[index * 2]->Score) {
		smallest = index * 2;
	}
	if (index * 2 + 1 <= Count && Nodes[smallest]->Score > Nodes[index * 2 + 1]->Score) {
		smallest = index * 2 + 1;
	}
	while (smallest != index) {
		std::swap(Nodes[index], Nodes[smallest]);
		index = smallest;
		int const left = index * 2;
		int const right = index * 2 + 1;
		if (left <= Count && Nodes[smallest]->Score > Nodes[left]->Score) {
			smallest = left;
		}
		if (right <= Count && Nodes[smallest]->Score > Nodes[right]->Score) {
			smallest = right;
		}
	}
}

// gamemd 0x42C290 AStarClass::FindHierarchicalPath(CellStruct const *, CellStruct const *, MovementZone, FootClass *) (?)
bool AStarClass::FindHierarchicalPath(CellStruct const * from, CellStruct const * to, MovementZone zone, FootClass * foot)
{
	int const * const adjust = MapClass::MovementAdjustArray[static_cast<int>(zone)]; // 0x82A594
	HouseClass * house = nullptr;
	double avoidance = 0.0;
	bool avoid = false;
	if (foot != nullptr) {
		avoidance = foot->GetThreatAvoidance(); // 0x4DC760
		house = foot->Owner;                    // +0x21C
		avoid = avoidance > 1e-05;              // 0x7E3810
	}

	MapClass & map = MapClass::Instance;
	for (int level = 2; level >= 0; --level) {
		AStarHierarchicalQueue * const queue = HierarchyQueue; // +0x68
		EmptyQueue(queue);
		// The subzones of the two cells on this level (sign-extended
		// words of the map's +0x70 entries).
		unsigned const start = static_cast<unsigned>(static_cast<int>(
			map.LevelAndPassabilityStruct2pointer_70[map.GetLevelAndPassabilityIndex(*from)].word_0[level]));
		unsigned const end = static_cast<unsigned>(static_cast<int>(
			map.LevelAndPassabilityStruct2pointer_70[map.GetLevelAndPassabilityIndex(*to)].word_0[level]));
		bool const topLevel = level == 2;
		int const * const above = topLevel ? nullptr : LevelVisitedMarkers[level + 1];
		int * const open = OpenSetMarkers[level];
		int * const visited = LevelVisitedMarkers[level];
		float * const cost = GCostArray[level];
		visited[start] = SearchID;
		visited[end] = SearchID;

		if (start == end) {
			// A path of one subzone.
			if (level == 0) {
				HierarchyBuffer[0].Depth = 0;
				HierarchyBuffer[0].Subzone = start;
			}
			PassabilityData[level * 500] = static_cast<unsigned short>(start);
			PassabilityCounts[level] = 1;
			continue;
		}

		AStarHierarchicalNode * const first = HierarchyBuffer; // +0x64
		first->Parent = -1;
		first->Subzone = start;
		first->Score = 0.0f;
		first->Depth = 0;
		Enqueue(queue, first, 0.0f); // compared with the float 0.0 at 0x7E1748
		int used = 1;
		open[start] = SearchID;
		cost[start] = 0.0f;
		AStarHierarchicalNode * current = Dequeue(queue); // 0x42DCA0 sifts

		DynamicVectorClass<unsigned int> const & blocked = ZoneIndices[level]; // +0x74
		bool const noneBlocked = blocked.Count == 0;
		DynamicVectorClass<SubzoneTrackingStruct> const & subzones = map.SubzoneTracking[level]; // +0x8C
		for (;;) {
			if (current == nullptr) {
				return false;
			}
			unsigned const here = current->Subzone;
			if (here == end) {
				break;
			}
			SubzoneTrackingStruct const & tracking = subzones.Items[here];
			SubzoneConnectionStruct const * link = tracking.SubzoneConnections.Items;
			for (int remaining = tracking.SubzoneConnections.Count; remaining > 0; --remaining, ++link) {
				unsigned const next = link->unknown_dword_0;
				SubzoneTrackingStruct const & neighbour = subzones.Items[next];
				unsigned const parent = neighbour.unknown_word_18;
				unsigned const type = neighbour.unknown_dword_1C;
				int threat = 0;
				if (avoid) {
					int const posed = map.ZoneThreat(house, level, here, next); // 0x585F40
					threat = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(posed), avoidance));
				}
				double const flagged = link->unknown_byte_4 != 0 ? 0.001 : 0.0; // 0x7E3818, 0x7E2800
				float const score = FPU::Chop_To_Float(FPU::Chop_Add(
					FPU::Chop_Add(FPU::Chop_Add(SubzoneStepCost[type], current->Score), static_cast<double>(threat)),
					flagged));

				// Queued already at no higher cost: passed over.
				if (open[next] == SearchID && !(cost[next] > score)) {
					continue;
				}
				// Below the top level only inside the path a level up,
				// unless crushable.
				if (!topLevel && above[parent] != SearchID && type != 1) {
					continue;
				}
				if (adjust[type] != 1) {
					continue;
				}
				if (!noneBlocked) {
					unsigned const low = next & 0xFFFF;
					unsigned const high = here & 0xFFFF;
					unsigned const key = low < high ? (low << 16 | high) : (high << 16 | low);
					bool crossing = false;
					for (int i = blocked.Count - 1; i >= 0; --i) {
						if (blocked.Items[i] == key) {
							crossing = true;
							break;
						}
					}
					if (crossing) {
						continue;
					}
				}
				// The executable writes past its 10,000 nodes when a
				// search needs more.
				if constexpr (Fixes::Enabled) {
					// FIX AStarHierarchyBufferFull: the executable writes
					// the 10,001st node and on past the hierarchy buffer's
					// block; this drops those neighbours.
					if (used >= HierarchyBufferNodes) {
						continue;
					}
				}
				AStarHierarchicalNode * const node = HierarchyBuffer + used;
				node->Subzone = next;
				node->Parent = static_cast<int>(current - HierarchyBuffer);
				node->Score = score;
				node->Depth = current->Depth + 1;
				Enqueue(queue, node, score);
				open[next] = SearchID;
				cost[next] = score;
				++used;
			}
			current = Dequeue(queue); // the sift in line here
		}

		// The path, marked on the level (but its first subzone) and
		// written out from the start.
		for (AStarHierarchicalNode const * node = current; node->Parent != -1; node = HierarchyBuffer + node->Parent) {
			visited[node->Subzone] = SearchID;
		}
		int const depth = current->Depth;
		PassabilityCounts[level] = depth + 1;
		AStarHierarchicalNode const * node = current;
		for (int i = depth; i > 0; --i) {
			// A path longer than 500 runs on into the next level's words;
			// past the last level's the executable writes on into the
			// counts and past the object.
			int const at = level * 500 + i;
			if constexpr (Fixes::Enabled) {
				// FIX AStarPassabilityDataBound: the executable writes the
				// subzones of a path past the last level's 500 words into
				// PassabilityCounts and on past the object; this leaves
				// them out.
				if (at >= 3 * 500) {
					node = HierarchyBuffer + node->Parent;
					continue;
				}
			}
			unsigned short const subzone = static_cast<unsigned short>(node->Subzone);
			std::memcpy(reinterpret_cast<unsigned char *>(PassabilityData) + at * 2, &subzone, sizeof(subzone));
			node = HierarchyBuffer + node->Parent;
		}
		PassabilityData[level * 500] = static_cast<unsigned short>(node->Subzone);
	}
	return true;
}

// gamemd 0x42D170 AStarClass::AttemptPath(CellStruct*, CellStruct*, FootClass*, bool, bool, MovementZone)
int AStarClass::AttemptPath(CellStruct * from, CellStruct * to, FootClass * foot, bool fromAlt, bool toAlt, MovementZone zone)
{
	IsSearching = true; // +0x38
	ResetSearch();
	for (DynamicVectorClass<unsigned int> & blocked : ZoneIndices) {
		blocked.Clear(); // slot 3
	}
	MapClass & map = MapClass::Instance;
	CellClass * const fromCell = map.GetCellAt(*from);
	CellClass * const toCell = map.GetCellAt(*to);
	CellStruct temporary;
	CellStruct const fromExit = *map.BridgeExitFor(&temporary, fromCell, fromAlt); // 0x583180
	CellStruct const toExit = *map.BridgeExitFor(&temporary, toCell, toAlt);
	if (static_cast<int>(zone) == -1) {
		zone = foot != nullptr ? static_cast<MovementZone>(foot->GetTechnoType()->MovementZone) // slot 33; +0x5B4
			: static_cast<MovementZone>(0);
	}
	if (!FindHierarchicalPath(&fromExit, &toExit, zone, foot)) {
		return 0x7FFFFFFF;
	}

	int const distance = AxisDistance(*from, *to);
	int const count = PassabilityCounts[0]; // +0xC74
	int estimate = count * 2 - 2;
	if (toAlt) {
		if (fromAlt) {
			// Both on bridges of one zone connection.
			int const toConnection = map.FindZoneConnection(*to, 3, 0);
			int const fromConnection = map.FindZoneConnection(*from, 3, 0);
			if (toConnection == fromConnection && toConnection != -1) {
				return distance;
			}
		}
		// The bridge end in the path's last subzone but one, or its last,
		// or failing both the cell where the unit leaves the bridge.
		CellStruct end = ZeroCell;
		if (count >= 4) {
			end = *map.BridgeEndInZone(&temporary, to, 0, PassabilityData[count - 2]); // 0x583820
		}
		if (count < 4 || SameCell(end, ZeroCell)) {
			end = *map.BridgeEndInZone(&temporary, to, 0, PassabilityData[count - 1]);
			if (SameCell(end, ZeroCell)) {
				end = toExit;
			}
		}
		if (!SameCell(end, ZeroCell)) {
			estimate += AxisDistance(*to, end);
		}
	}
	if (fromAlt) {
		// The same at the start: the path's second subzone, or its first.
		CellStruct end = ZeroCell;
		if (count >= 4) {
			end = *map.BridgeEndInZone(&temporary, from, 0, PassabilityData[1]);
		}
		if (count < 4 || SameCell(end, ZeroCell)) {
			end = *map.BridgeEndInZone(&temporary, from, 0, PassabilityData[0]);
			if (SameCell(end, ZeroCell)) {
				end = fromExit;
			}
		}
		if (!SameCell(end, ZeroCell)) {
			estimate += AxisDistance(*from, end);
		}
	}
	return estimate > distance ? estimate : distance;
}

// gamemd 0x42D490 AStarClass::StepFace(CellStruct *, CellStruct const &, int) (?)
CellStruct * AStarClass::StepFace(CellStruct * result, CellStruct const & from, int face)
{
	if (face == 8) {
		// Through the tunnel under the cell: the tube's far end, or 0,0
		// (0x42D470) without a tube. The index is unchecked.
		int tube = MapClass::Instance.GetCellAt(from)->TubeIndex; // +0x116
		if constexpr (Fixes::Enabled) {
			// FIX AStarStepFaceTubeBound: the executable reads the tube
			// array at any index a cell holds (past the tubes the map
			// has); this takes one the array does not have as no tube.
			if (tube < 0 || tube >= TubeClass::Array.Count) {
				tube = -1;
			}
		}
		if (tube != -1) {
			*result = TubeClass::Array.Items[tube]->ExitCell; // +0x28
		} else {
			*result = CellStruct{0, 0};
		}
		return result;
	}
	CellStruct cell = from;
	// Any other face reads past the eight offsets (0x89F688).
	if constexpr (Fixes::Enabled) {
		// FIX AStarStepFaceBound: the executable reads the offset of a
		// face past 8 (or below 0) from the data after (before) the eight
		// offsets; this moves nowhere for it.
		if (face < 0 || face >= 8) {
			*result = cell;
			return result;
		}
	}
	cell.X = static_cast<short>(cell.X + Unsorted::AdjacentCell[face].X);
	cell.Y = static_cast<short>(cell.Y + Unsorted::AdjacentCell[face].Y);
	*result = cell;
	return result;
}

// gamemd 0x42A460 AStarClass::NewNode(AStarPathQueueNode *, CellClass **, CellStruct const *, float) (?)
AStarPathQueueNode * AStarClass::NewNode(AStarPathQueueNode * parent, CellClass ** cellSlot, CellStruct const * destination,
	float cost)
{
	// The next node of each buffer, taken unchecked: past a full buffer
	// the executable writes on over the buffer's count and past its block.
	AStarPathQueueBuffer * const entries = PathQueueBuffer; // +0x10
	AStarPathNodeBuffer * const nodes = PathNodeBuffer;     // +0x0C
	if constexpr (Fixes::Enabled) {
		// FIX AStarPathBufferFull: the executable takes the entry and node
		// past a full buffer (0x10000 entries, 0x20000 nodes), writing
		// over the buffer's count and past its block; this gives no node.
		if (entries->Count >= 0x10000 || nodes->Count >= 0x20000) {
			return nullptr;
		}
	}
	AStarPathQueueNode * const entry = &entries->Nodes[entries->Count++];
	AStarPathNode * const node = &nodes->Nodes[nodes->Count++];
	node->CellSlot = cellSlot;
	CellClass * const cell = *cellSlot;

	if (parent != nullptr) {
		AStarPathNode * const from = parent->Node;
		CellClass const * const fromCell = *from->CellSlot;
		node->Parent = from;
		node->Level = cell->Level; // +0x11B
		if (HasFlag(cell, CellFlag::BridgeHead)) {
			if (HasFlag(fromCell, CellFlag::BridgeHead)) {
				// From the deck of a bridge cell onto the deck.
				if (from->Level == fromCell->Level + 4) {
					node->Level = cell->Level + 4;
				}
			} else if (AbsoluteValue(cell->Level - from->Level + 3) <= 1) {
				// From the ground two to four levels above the cell.
				node->Level += 4;
			}
		}
	} else {
		node->Parent = nullptr;
		node->Level = StartLevel; // +0x30
	}

	entry->Node = node;
	if (parent != nullptr) {
		entry->Cost = FPU::Chop_To_Float(FPU::Chop_Add(cost, parent->Cost));
		entry->Depth = parent->Depth + 1;
	} else {
		entry->Cost = 0.0f;
		entry->Depth = 1;
	}
	int const dx = AbsoluteValue(cell->MapCoords.X - destination->X);
	int const dy = AbsoluteValue(cell->MapCoords.Y - destination->Y);
	entry->Score = FPU::Chop_To_Float(FPU::Chop_Add(Math::sqrt(static_cast<double>(dy * dy + dx * dx)), entry->Cost));
	return entry;
}

// gamemd 0x429830 AStarClass::StepCost(CellClass **, CellClass **, bool, int, FootClass *) (?)
double AStarClass::StepCost(CellClass ** fromSlot, CellClass ** toSlot, bool alt, int move, FootClass * foot)
{
	(void)foot;
	CellClass const * const from = *fromSlot;
	CellClass const * const to = *toSlot;
	// The cost table (0x81870C) is indexed with the answer unchecked: an
	// answer past the eight reads on into the facing tie-break (0x81872C).
	float cost = 0.0f;
	if constexpr (Fixes::Enabled) {
		// FIX AStarStepCostMoveBound: the executable reads the cost of a
		// move answer outside the eight past its table (into the facing
		// tie-break and on); this costs it as one of 7.
		cost = move >= 0 && move < 8 ? MoveCost[move] : MoveCost[7];
	} else {
		cost = MoveCost[move];
	}

	if (move == 2) {
		if (FindMode == 0) { // +0x3C
			// Follow the units ahead, ten cells at most.
			ObjectClass * object = alt ? to->AltObject : to->FirstObject; // +0xE8, +0xE4
			int hops = 0;
			for (;;) {
				if (object == nullptr) {
					break; // an empty cell: the cost stays
				}
				if (!IsFoot(object)) {
					cost = 4.0f;
					break;
				}
				FootClass const * const ahead = static_cast<FootClass const *>(object);
				int facing;
				double const speed = ahead->SpeedPercentage; // +0x578
				if (!(speed < 0.0 || speed > 0.0)) {
					// Standing (a NaN counts): the first facing of its path.
					facing = ahead->PathDirections[0]; // +0x5E0
					if (facing == -1) {
						break; // no path: the cost stays
					}
				} else {
					facing = EightWay(ahead->PrimaryFacing); // +0x388
				}
				CellStruct coords;
				ahead->GetMapCoords(&coords); // slot 110
				CellClass * const next = MapClass::Instance.GetCellAt(MaskedStep(coords, facing));
				bool const deck = HasFlag(next, CellFlag::BridgeHead)
					&& (ahead->OnBridge || ahead->GetCell()->Level - next->Level > 2); // +0x8C; slot 111
				object = deck ? next->AltObject : next->FirstObject;
				if (++hops >= 10) {
					cost = 4.0f;
					break;
				}
			}
		} else {
			cost = 4.0f; // 0x40800000
		}
		if (FindMode == 2) {
			cost = 1000.0f; // 0x447A0000
		}
	}

	if (HasFlag(to, CellFlag::Tube)) {
		cost = FPU::Chop_To_Float(FPU::Chop_Multiply(cost, 4.0)); // 0x7E37BC
	}

	if (alt && FindBridgeDir) { // +0x01
		int const dy = static_cast<short>(to->MapCoords.Y - from->MapCoords.Y);
		int const dx = static_cast<short>(to->MapCoords.X - from->MapCoords.X);
		int const step = 3 * dy + dx + 4;
		// Cells that are not neighbours (or one cell, facing -1) read
		// outside the facing table (0x7E3760) and the side tables in the
		// executable.
		if constexpr (Fixes::Enabled) {
			// FIX AStarStepCostBridgeBound: the executable reads the
			// facing of two cells that are not neighbours (or are one)
			// outside its table, and the bridge sides with it; this leaves
			// the cost as it is then.
			if (step < 0 || step > 8 || FacingOfStep[step] < 0) {
				return cost;
			}
		}
		int const facing = FacingOfStep[step];
		int const * const sides = HasFlag(to, CellFlag::BridgeDir) ? BridgeSidesTurned : BridgeSides;
		CellClass const * const left = *StepSlot(toSlot, sides[facing]);
		CellClass const * const right = *StepSlot(toSlot, sides[(facing - 4) & 7]);
		// A side with no cell is read through in the executable (a
		// fault).
		if constexpr (Fixes::Enabled) {
			// FIX AStarStepCostNoSide: the executable reads the flags of a
			// missing side cell (null, a fault); this takes it as no
			// bridge.
			if (left == nullptr) {
				return 10.0 * cost; // 0x7E37B8
			}
		}
		if (!HasFlag(left, CellFlag::BridgeHead)) {
			return 10.0 * cost; // 0x7E37B8
		}
		bool bridge = false;
		if constexpr (Fixes::Enabled) {
			bridge = right != nullptr && HasFlag(right, CellFlag::BridgeHead); // FIX AStarStepCostNoSide
		} else {
			bridge = HasFlag(right, CellFlag::BridgeHead);
		}
		double const factor = bridge ? 2.0 : 1.0; // 0x7E37B4, 0x7E2AC8
		return factor * cost;
	}
	return cost;
}

// gamemd 0x42A690 AStarClass::IsVisited(int, bool, int) const (?)
bool AStarClass::IsVisited(int unused, bool ground, int index) const
{
	(void)unused;
	if (ground) {
		return VisitCounts[index] == SearchID; // +0x18, +0x28
	}
	return AltVisitCounts[index] == SearchID; // +0x1C
}

// gamemd 0x42AA40 AStarClass::StepDirection(CellStruct const &, CellStruct const &) (?)
int AStarClass::StepDirection(CellStruct const & child, CellStruct const & parent)
{
	int const dy = parent.Y - child.Y;
	if (AbsoluteValue(dy) < 2) {
		int const dx = parent.X - child.X;
		if (AbsoluteValue(dx) < 2) {
			return FacingFromStep[3 * dy + dx + 4]; // 0x818760, centred
		}
	}
	return 8;
}

// gamemd 0x42AA90 AStarClass::BuildPath(AStarPathQueueNode const *, int *) (?)
PathFinderData * AStarClass::BuildPath(AStarPathQueueNode const * end, int * directions)
{
	// One PathFinderData for every path (0x89A2D8; its guard 0x89A300, its
	// registered destructor 0x42ABF0 does nothing).
	// gamemd 0x42ABF0 AStarClass::BuildPath path exit routine (?)
	static PathFinderData path;
	path.TotalDistance = FPU::Ftol(end->Score);
	path.PathLength = end->Depth;
	path.unknown_int_10 = 0;
	path.unknown_cellstruct_18 = CellStruct{0, 0};
	path.Directions = directions;
	path.Levels = PathLevels;

	AStarPathNode const * child = end->Node;
	AStarPathNode const * parent = child->Parent;
	for (int i = end->Depth - 2; i >= 0; --i) {
		if constexpr (Fixes::Enabled) {
			// FIX AStarBuildPathNoParent: the executable steps on to the
			// parent of a missing parent (null, a path shorter than its
			// depth: a fault); this ends the walk there.
			if (parent == nullptr) {
				break;
			}
		}
		if (parent != nullptr) { // the executable's own check
			if constexpr (Fixes::Enabled) {
				// FIX AStarPathLevelsBound: the executable writes the level
				// of each cell of a path longer than 2,001 on past
				// PathLevels (0x89C268 and after); this drops the levels
				// past the end.
				if (i < 2001) {
					PathLevels[i] = parent->Level;
				}
			} else {
				PathLevels[i] = parent->Level;
			}
			CellStruct const & p = (*parent->CellSlot)->MapCoords;
			CellStruct const & c = (*child->CellSlot)->MapCoords;
			int const dy = p.Y - c.Y;
			int const dx = p.X - c.X;
			directions[i] = AbsoluteValue(dy) <= 1 && AbsoluteValue(dx) <= 1 ? FacingFromStep[3 * dy + dx + 4] : 8;
		}
		child = child->Parent;
		parent = parent->Parent; // through a missing parent in the executable (a fault)
	}
	directions[end->Depth - 1] = -1;
	path.StartCell = (*child->CellSlot)->MapCoords;
	if (path.TotalDistance == 0) {
		path.TotalDistance = 1;
	}
	return &path;
}

// gamemd 0x42B080 AStarClass::FindArrivingFoot(CellStruct const *, int) (?)
FootClass * AStarClass::FindArrivingFoot(CellStruct const * cell, int level)
{
	MapClass & map = MapClass::Instance;
	CoordStruct const target{cell->X * 256 + 128, cell->Y * 256 + 128, InitialValues::g_89c2d8 * level};
	for (int dy = -2; dy < 3; ++dy) {
		for (int dx = -2; dx < 3; ++dx) {
			CellStruct const at{static_cast<short>(cell->X + dx), static_cast<short>(cell->Y + dy)};
			CellClass * const near = map.GetCellAt(at);
			ObjectClass * object = HasFlag(near, CellFlag::BridgeHead) && AbsoluteValue(near->Level - level) > 2
				? near->AltObject
				: near->FirstObject;
			for (; object != nullptr; object = object->NextObject) { // +0x30
				if (!IsFoot(object)) {
					continue;
				}
				FootClass * const foot = static_cast<FootClass *>(object);
				// The executable raises a COM error (E_POINTER) for a foot
				// without a locomotor; it is passed over here.
				if (foot->Locomotor == nullptr) { // +0x674
					continue;
				}
				if (foot->Locomotor->Is_Moving_Here(target)) { // slot 40
					return foot;
				}
			}
		}
	}
	return nullptr;
}

// gamemd 0x42ACF0 AStarClass::MarkPlannedPaths(FootClass *) (?)
void AStarClass::MarkPlannedPaths(FootClass * foot)
{
	if (!CanFindPath) { // +0x03
		return;
	}
	MapClass & map = MapClass::Instance;
	CellStruct here;
	foot->GetMapCoords(&here); // slot 110
	CellClass const * const hereCell = map.GetCellAt(here);
	CellClass * const aheadCell = map.GetCellAt(MaskedStep(here, EightWay(foot->PrimaryFacing)));

	// The units in the cell faced, on the bridge's deck when it is more
	// than three levels away or `foot` is on a bridge.
	ObjectClass * object;
	bool deck = false;
	if (HasFlag(aheadCell, CellFlag::BridgeHead)
		&& (AbsoluteValue(hereCell->Level - aheadCell->Level) > 3 || foot->OnBridge)) {
		object = aheadCell->AltObject;
		deck = true;
	} else {
		object = aheadCell->FirstObject;
	}
	if (object == nullptr) {
		object = FindArrivingFoot(&aheadCell->MapCoords, aheadCell->Level + (deck ? 4 : 0));
	}

	bool found = false;
	TechnoTypeClass const * const ownType = foot->GetTechnoType(); // slot 33
	for (; object != nullptr; object = object->NextObject) {
		AbstractType const kind = object->WhatAmI();
		if (kind != AbstractType::Unit && kind != AbstractType::Infantry) {
			continue;
		}
		FootClass const * const other = static_cast<FootClass const *>(object);
		CellStruct cell = other->CurrentMapCoords; // +0x558
		TechnoTypeClass const * const otherType = other->GetTechnoType();
		if (FindMode != 2) {
			// Only a slower one of another type in the usable area.
			if (ownType == otherType || ownType->Speed <= otherType->Speed // +0x678
				|| !map.IsWithinUsableArea(cell, true)) {
				continue;
			}
		}
		int const * const faces = other->PathDirections; // +0x5E0
		bool const planned = kind == AbstractType::Unit ? faces[0] != -1 && faces[1] != -1
			: faces[0] != -1 && faces[1] != -1 && faces[2] != -1;
		if (!planned) {
			continue;
		}
		found = true;
		for (int i = 0; i < 24; ++i) {
			cell = FaceStep(cell, faces[i]);
			ToggleTube(map.GetCellAt(cell));
			// (The executable reads the word past the 24 before it stops.)
			if (i + 1 >= 24 || faces[i + 1] == -1) {
				break;
			}
		}
	}

	if (!found && FindMode == 1) {
		FindMode = 0;
		return;
	}
	// The occupied cells around the cell faced (by columns from the
	// north-west) but `foot`'s, then that cell.
	for (int dx = -2; dx < 3; ++dx) {
		for (int dy = -2; dy < 3; ++dy) {
			CellStruct const at{static_cast<short>(aheadCell->MapCoords.X + dx), static_cast<short>(aheadCell->MapCoords.Y + dy)};
			CellClass * const cell = map.GetCellAt(at);
			if ((cell->OccupationFlags & 0xFF) != 0 && !SameCell(cell->MapCoords, here)) { // +0x124
				ToggleTube(cell);
			}
		}
	}
	ToggleTube(aheadCell);
}

// gamemd 0x42B210 AStarClass::CutCorners(PathFinderData *, FootClass *) (?)
void AStarClass::CutCorners(PathFinderData * path, FootClass * foot)
{
	int const last = path->PathLength - 1;
	int * const directions = path->Directions;
	int * const levels = path->Levels;
	int previous = -1; // the facing of the run, -1 unless a diagonal
	int runStart = 0;
	int runLength = 0;
	bool turning = false;
	int turnFacing = -1;
	int turnStart = 0;
	int turnLength = 0;
	CellStruct anchor = path->StartCell; // where the run starts
	CellStruct cell = path->StartCell;
	if (last <= 0) {
		return;
	}
	for (;;) {
		if (turnStart + turnLength >= last) {
			break;
		}
		if (!turning) {
			int const index = runStart + runLength;
			int const facing = directions[index];
			int const turn = (facing - previous) & 7;
			if (facing == previous) {
				++runLength;
			} else if ((turn == 2 || turn == 6) && previous != -1 && previous != 8 && facing != 8) {
				// The diagonal 90 degrees from the run's.
				turning = true;
				turnFacing = facing;
				turnLength = 1;
				turnStart = index;
			} else {
				runStart = index;
				runLength = 1;
				previous = (facing & 1) != 0 ? facing : -1;
				anchor = cell;
			}
			cell = FaceStep(cell, facing);
		} else if (directions[turnStart + turnLength] == turnFacing) {
			++turnLength;
		} else {
			runStart += CutCorner(foot, &directions[runStart], &levels[runStart], runLength, turnLength, &anchor);
			runLength = 1;
			turning = false;
			// A tunnel step goes north here (the facing masked).
			cell = MaskedStep(anchor, directions[runStart]);
			previous = directions[runStart];
		}
		if (runStart + runLength >= last) {
			break;
		}
	}
	if (turning) {
		CutCorner(foot, &directions[runStart], &levels[runStart], runLength, turnLength, &anchor);
	}
}

// gamemd 0x42B420 AStarClass::CutCorner(FootClass *, int *, int *, int, int, CellStruct *) (?)
int AStarClass::CutCorner(FootClass * foot, int * directions, int * levels, int runLength, int turnLength, CellStruct * anchor)
{
	int const first = directions[0];
	int const second = directions[runLength];
	// The cardinal between the two diagonals (0 for 7 and 1).
	int middle = (first + second) >> 1;
	if (middle + 1 != second && middle + 1 != first) {
		middle = 0;
	}

	if (first == 8 || second == 8) {
		// Through a tunnel: both runs are taken as they are.
		int const total = runLength + turnLength;
		CellStruct cell = *anchor;
		for (int i = 0; i < total; ++i) {
			cell = FaceStep(cell, directions[i]);
		}
		*anchor = cell;
		return total;
	}

	MapClass & map = MapClass::Instance;
	int width = runLength < turnLength ? runLength : turnLength;
	// The row starts `width` steps before the turn.
	CellStruct row = *anchor;
	for (int i = 0; i < runLength - width; ++i) {
		row = FaceStep(row, directions[i]);
	}
	double const avoidance = foot->GetThreatAvoidance(); // 0x4DC760
	HouseClass * const house = foot->Owner;              // +0x21C
	CellStruct const across = Unsorted::AdjacentCell[middle & 7];

	for (; width > 0; --width) {
		CellStruct probe{static_cast<short>(row.X + across.X), static_cast<short>(row.Y + across.Y)};
		int level = levels[runLength - width];
		CellClass * cell = map.GetCellAt(probe);
		bool blocked = false;
		for (int steps = 2 * width; steps > 0;) {
			// QUIRK: the threat is the row's first cell's, for each cell.
			blocked = !(foot->IsCellOccupied(cell, static_cast<FacingType>(middle), level, nullptr, true) == 0 // slot 107
				&& !HasFlag(cell, CellFlag::Tube)
				&& !(FPU::Chop_Multiply(static_cast<int>(map.GetThreatPosed(row, house)), avoidance) >= 1.0)); // 0x7E1718
			--steps;
			probe = CellStruct{static_cast<short>(probe.X + across.X), static_cast<short>(probe.Y + across.Y)};
			cell = map.GetCellAt(probe);
			level = LevelOnto(level, cell);
			if (blocked) {
				break;
			}
		}
		if (!blocked) {
			for (int i = runLength - width; i < runLength + width; ++i) {
				directions[i] = middle;
			}
			CellStruct at = *anchor;
			for (int i = 0; i < runLength - width; ++i) {
				at = FaceStep(at, directions[i]);
			}
			*anchor = at;
			return runLength - width;
		}
		row = MaskedStep(row, first);
	}

	// No corner cut: the first run is kept.
	CellStruct at = *anchor;
	for (int i = 0; i < runLength; ++i) {
		at = FaceStep(at, directions[i]);
	}
	*anchor = at;
	return runLength;
}

// gamemd 0x42B7F0 AStarClass::StraightenPath(PathFinderData *, FootClass *) (?)
void AStarClass::StraightenPath(PathFinderData * path, FootClass * foot)
{
	int const last = path->PathLength - 1;
	int * const directions = path->Directions;
	int const * const levels = path->Levels;
	CellStruct current = path->StartCell;
	CellStruct sinceBend{0, 0};  // the displacement the current stretch is judged by
	CellStruct sinceReset{0, 0}; // the displacement since the tracking last restarted
	CellStruct origin{0, 0};     // the cell where it restarted (0,0: not yet)
	int widestX = 0;
	int widestY = 0;
	int span = 0;  // the largest displacement of the stretch
	int mark = 0;  // the facing where the tracking restarted
	int start = 0; // the first facing FindBend may go back to
	int i = 0;

	if (last > 0) {
		do {
			if (i >= 20) {
				break;
			}
			int const facing = directions[i];
			if (facing == 8) {
				// QUIRK: through a tunnel the tracked cell moves north.
				current = MaskedStep(current, 0);
				sinceBend = CellStruct{0, 0};
				++i;
				sinceReset = CellStruct{0, 0};
				origin = CellStruct{0, 0};
				start = i;
				span = 0;
				widestX = 0;
				widestY = 0;
				mark = i;
			} else if (facing == -2) {
				++i;
			} else {
				CellStruct const & step = Unsorted::AdjacentCell[facing & 7];
				CellStruct const bend{static_cast<short>(sinceBend.X + step.X), static_cast<short>(sinceBend.Y + step.Y)};
				CellStruct const reset{static_cast<short>(sinceReset.X + step.X), static_cast<short>(sinceReset.Y + step.Y)};
				int const resetX = AbsoluteValue(reset.X);
				int const resetY = AbsoluteValue(reset.Y);
				if (resetX < widestX || resetY < widestY) {
					// The path turned back: restart the tracking here (the
					// facing is looked at again).
					if (origin.X == 0 && origin.Y == 0) {
						widestX = 0;
						widestY = 0;
						sinceReset = CellStruct{0, 0};
					} else {
						start = mark;
						sinceBend = CellStruct{static_cast<short>(origin.X - current.X), static_cast<short>(origin.Y - current.Y)};
						widestX = 0;
						widestY = 0;
						sinceReset = CellStruct{0, 0};
						int const bendX = AbsoluteValue(sinceBend.X);
						int const bendY = AbsoluteValue(sinceBend.Y);
						span = bendX > bendY ? bendX : bendY;
					}
					origin = current;
					mark = i;
				} else {
					widestY = resetY;
					sinceReset = reset;
					widestX = resetX;
					int const bendX = AbsoluteValue(bend.X);
					int const bendY = AbsoluteValue(bend.Y);
					int const reach = bendX > bendY ? bendX : bendY;
					current = CellStruct{static_cast<short>(current.X + step.X), static_cast<short>(current.Y + step.Y)};
					if (span < reach) {
						span = reach;
					} else {
						// The stretch stopped getting farther: try it straight.
						int bendAt = 0;
						CellStruct bendCell = current;
						FindBend(directions, i, start, &bendAt, &bendCell);
						CellStruct const delta{static_cast<short>(current.X - bendCell.X), static_cast<short>(current.Y - bendCell.Y)};
						TryStraightLine(&directions[bendAt], i - bendAt + 1, &bendCell, &delta, foot, levels[bendAt], false);
					}
					sinceBend = bend;
					++i;
				}
			}
		} while (i < last);

		if (!(origin.X == 0 && origin.Y == 0)) {
			// A wandering tail since the last restart, longer than the
			// distance it covers: tried straight, threats tolerated.
			int const dy = AbsoluteValue(static_cast<short>(current.Y - origin.Y));
			int const dx = AbsoluteValue(static_cast<short>(current.X - origin.X));
			int const reach = dx > dy ? dx : dy;
			if (i - mark - 1 > reach) {
				int bendAt = 0;
				CellStruct bendCell = current;
				FindBend(directions, i - 1, mark, &bendAt, &bendCell);
				CellStruct const delta{static_cast<short>(current.X - bendCell.X), static_cast<short>(current.Y - bendCell.Y)};
				TryStraightLine(&directions[bendAt], i - bendAt, &bendCell, &delta, foot, levels[bendAt], true);
			}
		}
	}

	// The facings packed, the -2s dropped, -1 behind them (QUIRK: up to
	// and including the word at the old PathLength, one past the old -1).
	int count = 0;
	for (int j = 0; directions[j] != -1 && j < last; ++j) {
		if (directions[j] != -2) {
			directions[count++] = directions[j];
		}
	}
	for (int j = count; j < path->PathLength + 1; ++j) {
		directions[j] = -1;
	}
	path->PathLength = count + 1;
}

// gamemd 0x42BCA0 AStarClass::FindBend(int const *, int, int, int *, CellStruct *) (?)
void AStarClass::FindBend(int const * directions, int index, int start, int * bend, CellStruct * cell)
{
	short dx = 0;
	short dy = 0;
	int best = 0;
	bool shrank = false;
	CellStruct at = *cell;
	for (int j = index; j >= start; --j) {
		int const facing = directions[j];
		if (facing == -2) {
			continue;
		}
		int const back = (facing - 4) & 7;
		CellStruct const & step = Unsorted::AdjacentCell[back];
		dx = static_cast<short>(dx + step.X);
		dy = static_cast<short>(dy + step.Y);
		at = CellStruct{static_cast<short>(at.X + step.X), static_cast<short>(at.Y + step.Y)};
		int const ax = AbsoluteValue(dx);
		int const ay = AbsoluteValue(dy);
		int const reach = ax > ay ? ax : ay;
		if (reach > best) {
			if (shrank) {
				// The cell before this step (the step undone).
				CellStruct const & undo = Unsorted::AdjacentCell[(back - 4) & 7];
				*bend = j + 1;
				*cell = CellStruct{static_cast<short>(at.X + undo.X), static_cast<short>(at.Y + undo.Y)};
				return;
			}
			best = reach;
		} else {
			shrank = true;
		}
	}
	*bend = start;
	*cell = at;
}

// gamemd 0x42BE20 AStarClass::TryStraightLine(int *, int, CellStruct const *, CellStruct const *, FootClass *, int, bool) (?)
bool AStarClass::TryStraightLine(int * directions, int count, CellStruct const * from, CellStruct const * delta, FootClass * foot,
	int level, bool tolerateThreat)
{
	int const dx = delta->X;
	int const dy = delta->Y;
	// The diagonal toward the end, and the cardinal nearest it.
	int firstFacing = dx < 0 ? (dy >= 0 ? 5 : 7) : (dy >= 0 ? 3 : 1);
	int secondFacing = dx - dy > 0 ? (dx + dy <= 0 ? 0 : 2) : (dx + dy <= 0 ? 6 : 4);
	int const ax = AbsoluteValue(dx);
	int const ay = AbsoluteValue(dy);
	int firstCount = ax < ay ? ax : ay;
	int secondCount = (ax > ay ? ax : ay) - firstCount;
	double const avoidance = foot->GetThreatAvoidance(); // 0x4DC760
	bool const useThreat = avoidance > 1e-05;            // 0x7E3810
	HouseClass * const house = foot->Owner;              // +0x21C
	MapClass & map = MapClass::Instance;

	for (int attempt = 0; attempt < 2; ++attempt) {
		int threats = 0;
		if (firstCount != 0) {
			CellStruct probe = *from;
			int at = level;
			bool blocked = false;
			auto leg = [&](int facing, int steps) {
				for (; steps > 0 && !blocked; --steps) {
					probe = MaskedStep(probe, facing);
					CellClass * const cell = map.GetCellAt(probe);
					if (useThreat
						&& FPU::Chop_Multiply(static_cast<int>(map.GetThreatPosed(probe, house)), avoidance) >= 0.01) { // 0x7E3808
						++threats;
					}
					blocked = !(foot->IsCellOccupied(cell, static_cast<FacingType>(facing), at, nullptr, true) == 0 // slot 107
						&& !HasFlag(cell, CellFlag::Tube) && threats <= 3 && (tolerateThreat || threats <= 0));
					at = LevelOnto(at, cell);
				}
			};
			leg(firstFacing, firstCount);
			if (secondCount > 0 && !blocked) {
				leg(secondFacing, secondCount);
			}
			if (!blocked) {
				for (int i = 0; i < firstCount; ++i) {
					directions[i] = firstFacing;
				}
				for (int i = 0; i < secondCount; ++i) {
					directions[firstCount + i] = secondFacing;
				}
				for (int i = firstCount + secondCount; i < count; ++i) {
					directions[i] = -2;
				}
				return true;
			}
		}
		// The other leg first.
		std::swap(firstFacing, secondFacing);
		std::swap(firstCount, secondCount);
	}
	return false;
}

// gamemd 0x42CEB0 AStarClass::IsConnectionBlocked(unsigned short, unsigned short, int) const (?)
bool AStarClass::IsConnectionBlocked(unsigned short first, unsigned short second, int level) const
{
	unsigned const key = PairKey(first, second);
	DynamicVectorClass<unsigned int> const & blocked = ZoneIndices[level]; // +0x74
	for (int i = blocked.Count - 1; i >= 0; --i) {
		if (blocked.Items[i] == key) {
			return true;
		}
	}
	return false;
}

// gamemd 0x42CF10 AStarClass::BlockConnection(unsigned, unsigned, int) (?)
void AStarClass::BlockConnection(unsigned first, unsigned second, int level)
{
	if (first == second) {
		return;
	}
	ZoneIndices[level].AddItem(PairKey(first, second)); // in line
}

// gamemd 0x42CF80 AStarClass::BlockConnectionsAt(unsigned short, int) (?)
void AStarClass::BlockConnectionsAt(unsigned short subzone, int level)
{
	int const count = PassabilityCounts[level]; // +0xC74
	if (count <= 1) {
		IsSearching = false;
		return;
	}
	// A path running past the last level's words reads on into the
	// counts in the executable; those words read 0 here.
	auto pathAt = [&](int i) -> unsigned {
		int const at = level * 500 + i;
		return at >= 0 && at < 3 * 500 ? PassabilityData[at] : 0u;
	};
	int index = -1;
	for (int i = 0; i < count; ++i) {
		if (pathAt(i) == subzone) {
			index = i;
			break;
		}
	}
	if (index == -1) {
		IsSearching = false;
		return;
	}
	// The step into the last subzone, or out of any other.
	unsigned first;
	unsigned second;
	if (index == count - 1) {
		second = pathAt(index);
		first = pathAt(index - 1);
	} else {
		first = pathAt(index);
		second = pathAt(index + 1);
	}
	if (first != second) {
		ZoneIndices[level].AddItem(PairKey(first, second)); // 0x42D830
	}
	// And from the first to every neighbour it shares with the second.
	DynamicVectorClass<SubzoneTrackingStruct> const & tracking = MapClass::Instance.SubzoneTracking[level]; // +0x8C
	DynamicVectorClass<SubzoneConnectionStruct> const & secondLinks = tracking.Items[second].SubzoneConnections;
	DynamicVectorClass<SubzoneConnectionStruct> const & firstLinks = tracking.Items[first].SubzoneConnections;
	for (int j = secondLinks.Count - 1; j >= 0; --j) {
		unsigned const shared = secondLinks.Items[j].unknown_dword_0 & 0xFFFF;
		if (shared == (first & 0xFFFF)) {
			continue;
		}
		for (int k = firstLinks.Count - 1; k >= 0; --k) {
			if (firstLinks.Items[k].unknown_dword_0 == shared && shared != first) {
				ZoneIndices[level].AddItem(PairKey(shared, first)); // in line
			}
		}
	}
}

// gamemd 0x42CCD0 AStarClass::BlockFailedConnections(FootClass *) (?)
void AStarClass::BlockFailedConnections(FootClass * foot)
{
	MapClass & map = MapClass::Instance;
	LevelAndPassabilityStruct2 const * const reached =
		&map.LevelAndPassabilityStruct2pointer_70[map.GetLevelAndPassabilityIndex(CellStructBuffer)]; // +0x70
	for (int level = 0; level < 3; ++level) {
		unsigned const subzone = static_cast<unsigned short>(reached->word_0[level]);
		DynamicVectorClass<unsigned short> neighbours; // 0x42DD60, a step of 10
		if (map.FloodSubzone(map.GetCellAt(CellStructBuffer), level, neighbours, foot)) { // 0x5840C0
			unsigned short const again = static_cast<unsigned short>(
				map.LevelAndPassabilityStruct2pointer_70[map.GetLevelAndPassabilityIndex(CellStructBuffer)].word_0[level]);
			BlockConnectionsAt(again, level);
		} else {
			for (int j = neighbours.Count - 1; j >= 0; --j) {
				unsigned const other = neighbours.Items[j];
				if (other != subzone) {
					ZoneIndices[level].AddItem(PairKey(other, subzone)); // in line
				}
			}
		}
	}
}

// gamemd 0x429A90 AStarClass::FindPathRegular(CellStruct *, CellStruct *, FootClass *, int *, int, bool) (?)
PathFinderData * AStarClass::FindPathRegular(CellStruct * start, CellStruct * end, FootClass * foot, int * directions, int maxSteps,
	bool hierarchical)
{
	MapClass & map = MapClass::Instance;
	CellClass ** const destinationSlot = SlotOf(*end);
	CellClass ** const startSlot = SlotOf(*start);
	CellClass * const endCell = *destinationSlot;
	CellClass * const startCell = *startSlot;
	int iterations = 0;
	if (startCell == nullptr || endCell == nullptr) {
		return nullptr;
	}

	// The levels: on the bridge's deck for a bridge end (not an aircraft)
	// and for a start on a bridge.
	EndLevel = foot->WhatAmI() != AbstractType::Aircraft && HasFlag(endCell, CellFlag::BridgeHead) ? endCell->Level + 4
		: endCell->Level;
	StartLevel = foot->WhatAmI() != AbstractType::Aircraft && foot->OnBridge ? startCell->Level + 4 : startCell->Level;
	if (foot->GetTechnoType()->IsTrain && HasFlag(startCell, CellFlag::BridgeHead)) {
		// A train high above a bridge cell is on its deck.
		int const height = foot->Location.Z / InitialValues::g_89c2d8; // +0xA4
		if (AbsoluteValue(height - StartLevel) > 2) {
			StartLevel += 4;
		}
	}
	FinderSpeedType = foot->GetTechnoType()->SpeedType; // +0x67C
	int const * const pathSubzones = LevelVisitedMarkers[0];
	PathLength = 0;
	CellStructBuffer = *start;

	AStarPathQueueNode * current = NewNode(nullptr, startSlot, end, 0.0f);
	if (start->X == end->X && start->Y == end->Y && StartLevel == EndLevel) {
		return nullptr;
	}
	if (FindMode != 0) {
		MarkPlannedPaths(foot);
	}

	int const side = MapCellDimension;
	auto markReached = [&](CellClass const * cell, bool deck) {
		int const index = cell->MapCoords.Y * side + cell->MapCoords.X;
		if (deck) {
			AltVisitCounts[index] = SearchID;
			AltDistances[index] = 0.0f;
		} else {
			VisitCounts[index] = SearchID;
			Distances[index] = 0.0f;
		}
	};
	markReached(startCell, StartLevel > startCell->Level);
	bool const isTrain = foot->GetTechnoType()->IsTrain; // +0xC94
	if (isTrain) {
		// A train cannot turn back: the three cells behind it count as
		// reached.
		for (int i = 0; i < 8; ++i) {
			int const turn = AbsoluteValue(EightWay(foot->PrimaryFacing) - i);
			if (turn <= 2 || turn >= 6) {
				continue;
			}
			CellClass const * const behind = *StepSlot(startSlot, CellItemSteps[i]);
			// (Read through when missing in the executable.)
			if (behind != nullptr) {
				markReached(behind, StartLevel > behind->Level + 1);
			}
		}
	}
	bool passive = false;
	if (foot->WhatAmI() == AbstractType::Unit) {
		passive = static_cast<UnitClass *>(foot)->Type->Passive; // +0x6C4, +0xE0C
	}
	if (maxSteps < 0) {
		maxSteps = 0xFFF7;
	}

	while (current != nullptr) {
		if (iterations >= maxSteps) {
			break;
		}
		CellClass ** const currentSlot = current->Node->CellSlot;
		if (currentSlot == destinationSlot && current->Node->Level == EndLevel) {
			break;
		}
		AStarPathQueueNode * best = nullptr;
		CellClass * const here = *currentSlot;
		int const hereIndex = here->MapCoords.Y * side + here->MapCoords.X;
		bool finished = false;
		for (int dir = 0; dir < 9; ++dir) {
			CellClass ** nextSlot;
			if (dir == 8) {
				// Through the tunnel under the cell (an index the array
				// does not have is "no tube" here).
				int const tube = here->TubeIndex;
				if (tube != -1 && tube >= 0 && tube < TubeClass::Array.Count) {
					nextSlot = SlotOf(TubeClass::Array.Items[tube]->ExitCell);
				} else {
					nextSlot = &NoCellThere;
				}
			} else {
				nextSlot = StepSlot(currentSlot, CellItemSteps[dir]);
			}
			CellClass * const next = *nextSlot;
			if (next == nullptr) {
				continue;
			}
			CellStruct const & nextCoords = next->MapCoords;
			int const nextIndex = dir == 8 ? nextCoords.Y * side + nextCoords.X : hereIndex + CellIndexOffsets[dir];
			bool const ground = !HasFlag(next, CellFlag::BridgeHead) || AbsoluteValue(StartLevel - next->Level) <= 1;
			int const subzone = map.LevelAndPassabilityStruct2pointer_70[map.GetLevelAndPassabilityIndex(nextCoords)].word_0[0];
			// Outside the zone-level path, unless next to a terrain object.
			if (pathSubzones[subzone] != SearchID && ground && next->BlockedNeighbours == 0 && hierarchical) { // +0x122
				continue;
			}
			int * const visits = ground ? VisitCounts : AltVisitCounts;
			float * const distances = ground ? Distances : AltDistances;
			if (visits[nextIndex] == SearchID
				&& !(distances[nextIndex] >= FPU::Chop_Add(current->Cost, 1.009))) { // 0x7E37C0
				continue;
			}
			int move = foot->IsCellOccupied(next, static_cast<FacingType>(dir), StartLevel, *currentSlot, IsAlt); // slot 107
			if (isTrain && move < 7) {
				move = 0;
			}
			float cost;
			if (dir != 8) {
				double const step = StepCost(currentSlot, nextSlot, !ground, move, foot);
				cost = FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Multiply(step, PathCostFactor), FacingCost[dir]));
			} else {
				int const dy = AbsoluteValue(here->MapCoords.Y - nextCoords.Y);
				int const dx = AbsoluteValue(here->MapCoords.X - nextCoords.X);
				cost = static_cast<float>(dx > dy ? dx : dy);
			}

			if (move < 7) {
				if (visits[nextIndex] == SearchID) {
					continue;
				}
				AStarPathQueueNode * const node = NewNode(current, nextSlot, end, cost);
				if (node == nullptr) {
					continue; // the buffers are full (see NewNode)
				}
				// The cheapest of this round is kept aside, the others
				// queued.
				if (best == nullptr) {
					best = node;
				} else if (!(node->Score >= best->Score)) {
					Enqueue(PathQueue, best, best->Score);
					best = node;
				} else {
					Enqueue(PathQueue, node, node->Score);
				}
				visits[nextIndex] = SearchID;
				distances[nextIndex] = node->Cost;
				// One more subzone along the zone-level path reached.
				int const along = PathLength + 1;
				if (along < 3 * 500 && subzone == static_cast<int>(PassabilityData[along])) {
					PathLength = along;
					CellStructBuffer = nextCoords;
				}
			} else if (nextSlot == destinationSlot && !passive && AbsoluteValue(StartLevel - EndLevel) <= 1) {
				// Next to a blocked end: as close as it gets.
				finished = true;
				break;
			}
		}
		if (finished) {
			break;
		}
		current = best != nullptr ? TakeBetter(PathQueue, best) : Dequeue(PathQueue);
		if (current != nullptr) {
			StartLevel = current->Node->Level;
		}
		++iterations;
	}

	if (iterations != 10000 && current != nullptr && iterations != maxSteps && current->Depth >= 2) {
		PathFinderData * const path = BuildPath(current, directions);
		CutCorners(path, foot);
		StraightenPath(path, foot);
		if (FindMode != 0) {
			MarkPlannedPaths(foot);
		}
		return path;
	}
	if (FindMode != 0) {
		MarkPlannedPaths(foot);
	}
	return nullptr;
}

// gamemd 0x42C900 AStarClass::FindPath(CellStruct *, CellStruct *, FootClass *, int *, int, MovementZone, int)
PathFinderData * AStarClass::FindPath(CellStruct * start, CellStruct * end, FootClass * foot, int * directions, int maxSteps,
	MovementZone zone, int mode)
{
	IsSearching = true; // +0x38
	ResetSearch();
	for (DynamicVectorClass<unsigned int> & blocked : ZoneIndices) {
		blocked.Clear(); // slot 3
	}
	FindMode = mode; // +0x3C
	MapClass & map = MapClass::Instance;
	CellClass * const fromCell = map.GetCellAt(*start);
	CellClass * const toCell = map.GetCellAt(*end);
	auto zoneOf = [&]() {
		return static_cast<int>(zone) != -1 ? zone : static_cast<MovementZone>(foot->GetTechnoType()->MovementZone); // +0x5B4
	};
	int const fromZone = map.GetMovementZoneType(*start, zoneOf(), foot->OnBridge);
	int const toZone = map.GetMovementZoneType(*end, zoneOf(), HasFlag(map.GetCellAt(*end), CellFlag::BridgeHead));
	// Where a unit on each end would leave a bridge.
	CellStruct temporary;
	CellStruct const fromExit = *map.BridgeExitFor(&temporary, fromCell, foot->OnBridge); // 0x583180
	CellStruct const toExit = *map.BridgeExitFor(&temporary, toCell, HasFlag(toCell, CellFlag::BridgeHead));

	MovementZone searchZone = zoneOf();
	if (foot->WhatAmI() == AbstractType::Infantry && static_cast<InfantryClass *>(foot)->Type->JumpJet) { // +0x6C0; +0xD94
		searchZone = static_cast<MovementZone>(7);
		// The locomotor's class id through IPersist, thrown away. The
		// executable raises a COM error when there is no answer; nothing
		// is asked or raised here then.
		if (LocomotionClass * const locomotor = foot->Locomotor) {
			void * answer = nullptr;
			long const result = locomotor->QueryInterface(LocomotionClass::IID_IPersist, &answer); // 0x818858
			LocomotionClass * const persist = result < 0 ? nullptr : static_cast<LocomotionClass *>(answer);
			if (persist != nullptr) {
				ClassID id;
				persist->GetClassID(&id);
				persist->Release();
			}
		}
	}

	// The zone-level search first unless a train, off the playfield,
	// leaving the map (slot 200) or an end outside the usable area.
	bool hierarchical = !foot->GetTechnoType()->IsTrain && foot->IsInPlayfield && !foot->vt_entry_320()
		&& map.IsWithinUsableArea(fromExit, true) && map.IsWithinUsableArea(toExit, true);
	if (fromZone != toZone) {
		if (hierarchical) {
			return nullptr;
		}
	} else if (hierarchical && !FindHierarchicalPath(&fromExit, &toExit, searchZone, foot)) {
		hierarchical = false;
	}

	int const attempts = maxSteps != -1 ? 1 : 5;
	int tries = 0;
	for (;;) {
		PathFinderData * const path = FindPathRegular(start, end, foot, directions, maxSteps, hierarchical);
		if (path != nullptr || !hierarchical) {
			return path;
		}
		++tries;
		BlockFailedConnections(foot);
		ResetSearch();
		hierarchical = IsSearching;
		if (tries >= attempts) {
			return path;
		}
		if (hierarchical && !FindHierarchicalPath(&fromExit, &toExit, searchZone, foot)) {
			return path;
		}
	}
}
