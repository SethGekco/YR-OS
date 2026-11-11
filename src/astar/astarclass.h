#pragma once

#include "core/basicstructures.h"

// The path finder (YRpp AStarClass.h; the one instance is at 0x87E8B8),
// 0xC80 bytes. Only the fields the converted functions touch are declared,
// with their original offsets; the names are YRpp's.
class AStarClass
{
public:
	// (?) Makes the three per-level tables anew, for each of the three
	// levels: whatever table was there is freed and one of
	// MapClass::Instance.unknown_74 / unknown_78 / unknown_7C words (the
	// count of the level) is allocated and zero-filled, the three tables of
	// a level one after the other. A count below zero leaves a null table
	// (the allocation fails in the executable), as does a failed
	// allocation. Named by behavior.
	void AllocateLevelTables();

	// (?) The cell a path ends on: from `start`, `count` steps along
	// `faces`. A face 0..7 moves one cell that way (AdjacentCell); face 8
	// goes through the tunnel of the cell stood on, to the tube's exit cell
	// (TubeClass::ExitCell), or to the cell 0,0 when the cell has no tube.
	// With no steps the answer is `start`. Not a member in the executable
	// (the result arrives in ECX, the start cell in EDX); named by
	// behavior. FootClass::FindPath and the zone code (0x582D70) call it.
	static CellStruct * FollowFaces(CellStruct * result, CellStruct const & start, int count, int const * faces);

	// The one path finder (YRpp AStarClass::Instance, 0x87E8B8).
	static AStarClass Instance;

	int * LevelVisitedMarkers[3] = {}; // +0x40  one table per level
	int * OpenSetMarkers[3] = {};      // +0x4C
	float * GCostArray[3] = {};        // +0x58
};
