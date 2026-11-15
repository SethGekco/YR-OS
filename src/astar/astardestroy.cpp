// AStarClass's destructor (wave 18, lower range).

#include "astar/astarclass.h"

// gamemd 0x42A900 AStarClass::~AStarClass()
AStarClass::~AStarClass()
{
	if (PathQueue != nullptr) { // +0x14
		delete[] PathQueue->Nodes; // +0x08; 0x7C8B3D
		delete PathQueue;
	}
	PathQueue = nullptr;
	if (HierarchyQueue != nullptr) { // +0x68
		delete[] HierarchyQueue->Nodes;
		delete HierarchyQueue;
	}
	HierarchyQueue = nullptr;
	delete PathQueueBuffer; // +0x10
	PathQueueBuffer = nullptr;
	delete PathNodeBuffer; // +0x0C
	PathNodeBuffer = nullptr;
	delete[] VisitCounts; // +0x18
	VisitCounts = nullptr;
	delete[] AltVisitCounts; // +0x1C
	AltVisitCounts = nullptr;
	delete[] Distances; // +0x24
	Distances = nullptr;
	delete[] AltDistances; // +0x20
	AltDistances = nullptr;
	for (int level = 0; level < 3; ++level) {
		delete[] LevelVisitedMarkers[level]; // +0x40
		LevelVisitedMarkers[level] = nullptr;
		delete[] OpenSetMarkers[level]; // +0x4C
		OpenSetMarkers[level] = nullptr;
		delete[] GCostArray[level]; // +0x58
		GCostArray[level] = nullptr;
	}
	delete[] HierarchyBuffer; // +0x64, not cleared
	// ZoneIndices[2], [1], [0] (+0xA4, +0x8C, +0x74): VectorClass's
	// destructor in line, the storage freed when the list owns it.
}
