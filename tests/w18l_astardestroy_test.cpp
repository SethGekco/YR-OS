// AStarClass's destructor (wave 18, lower range).
//
// Expected values by hand from the disassembly: the path finder is built
// in storage of the test's, given its tables, and destroyed in place; the
// words it leaves behind are read from that storage afterwards (every
// pointer cleared but the zone-level node buffer's).
// VERIFIES 0x42A900
#include "astar/astarclass.h"
#include "core/basicstructures.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

alignas(AStarClass) unsigned char storage[sizeof(AStarClass)];

void TestDestroy()
{
	AStarClass * const astar = new (storage) AStarClass;
	Check("made: the queues and buffers", astar->PathQueue != nullptr && astar->HierarchyQueue != nullptr
		&& astar->PathQueueBuffer != nullptr && astar->PathNodeBuffer != nullptr && astar->HierarchyBuffer != nullptr);
	RectangleStruct const rect{0, 0, 4, 3};
	astar->SetMapDimensions(rect);
	for (int level = 0; level < 3; ++level) {
		astar->LevelVisitedMarkers[level] = new int[2];
		astar->OpenSetMarkers[level] = new int[2];
		astar->GCostArray[level] = new float[2];
	}
	astar->ZoneIndices[1].AddItem(0x10002);
	AStarHierarchicalNode * const hierarchy = astar->HierarchyBuffer;
	astar->~AStarClass();
	// The words left in the storage.
	AStarClass const * const left = reinterpret_cast<AStarClass const *>(storage);
	Check("destroyed: the queues cleared", left->PathQueue == nullptr && left->HierarchyQueue == nullptr);
	Check("destroyed: the node buffers cleared", left->PathQueueBuffer == nullptr && left->PathNodeBuffer == nullptr);
	Check("destroyed: the per-cell tables cleared", left->VisitCounts == nullptr && left->AltVisitCounts == nullptr
		&& left->Distances == nullptr && left->AltDistances == nullptr);
	bool levels = true;
	for (int level = 0; level < 3; ++level) {
		levels = levels && left->LevelVisitedMarkers[level] == nullptr && left->OpenSetMarkers[level] == nullptr
			&& left->GCostArray[level] == nullptr;
	}
	Check("destroyed: the level tables cleared", levels);
	Check("destroyed: the zone-level node buffer's pointer kept", left->HierarchyBuffer == hierarchy);

	// A finder whose tables were never made: nothing to free there.
	AStarClass * const bare = new (storage) AStarClass;
	bare->~AStarClass();
	Check("bare: destroyed", left->VisitCounts == nullptr && left->PathQueue == nullptr);
}

} // namespace

int main()
{
	TestDestroy();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w18l_astardestroy: all passed\n");
	return 0;
}
