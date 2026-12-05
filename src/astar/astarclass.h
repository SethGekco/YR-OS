#pragma once

#include "core/basicstructures.h"
#include "runtime/vectorclass.h"

class CellClass;
class FootClass;
enum class MovementZone : int;

// One node of the zone-level search (0x42C290), 16 bytes, in the buffer
// at AStarClass +0x64 (10,000 of them). Named by behavior.
struct AStarHierarchicalNode
{
	int Parent;       // +0x00  the index in the buffer of the node it was reached from; -1 for the start
	unsigned Subzone; // +0x04  the subzone of the level searched
	float Score;      // +0x08  the cost so far; the queue is ordered on it
	int Depth;        // +0x0C  the steps from the start
};

// A heap of node pointers, 1-based (Nodes[1] the top), ordered ascending
// on the nodes' Score: the instantiation of YRpp's PriorityQueueClass the
// zone-level search uses (AStarClass +0x68). The inserts (in line in the
// executable) raise LMost to the highest node address stored so far and
// lower RMost to the lowest, compared unsigned.
struct AStarHierarchicalQueue
{
	int Count;                          // +0x00
	unsigned Capacity;                  // +0x04  an insert needs Count + 1 below it
	AStarHierarchicalNode ** Nodes;     // +0x08  Capacity + 1 pointers
	AStarHierarchicalNode * LMost;      // +0x0C  YRpp's name
	AStarHierarchicalNode * RMost;      // +0x10  YRpp's name

	// (?) Moves the node at `index` down while a child has a smaller Score
	// (the smaller child, the left one on a tie). Named by behavior.
	void SiftDown(int index);
};

// The cell-level search's node buffers and queue (0x429A90), sized by the
// constructor. A cell reached is a node of 12 bytes in the node buffer
// (0x20000 of them) and an entry of 16 bytes in the queue buffer (0x10000);
// the queue orders the entries. Each buffer has its count of used nodes
// behind them. The names are by behavior (YRpp declares the buffers only).
struct AStarPathNode
{
	CellClass ** CellSlot;  // +0x00  the cell's entry in MapClass::CellItems
	int Level;              // +0x04  the cell's level, plus 4 on the bridge over it
	AStarPathNode * Parent; // +0x08  the node it was reached from; null for the start
};
struct AStarPathQueueNode
{
	AStarPathNode * Node; // +0x00
	float Cost;           // +0x04  the cost of the steps from the start
	float Score;          // +0x08  Cost plus the straight distance left; the queue is ordered on it
	int Depth;            // +0x0C  the cells from the start, the start included
};
struct AStarPathQueueBuffer
{
	AStarPathQueueNode Nodes[0x10000]; // +0x00
	int Count;                         // +0x100000
};
struct AStarPathNodeBuffer
{
	AStarPathNode Nodes[0x20000]; // +0x00
	int Count;                    // +0x180000
};
// The heap of the cell-level search (AStarClass +0x14), as
// AStarHierarchicalQueue.
struct AStarPathQueue
{
	int Count;                       // +0x00
	unsigned Capacity;               // +0x04
	AStarPathQueueNode ** Nodes;     // +0x08
	AStarPathQueueNode * LMost;      // +0x0C
	AStarPathQueueNode * RMost;      // +0x10
};

// A path found (YRpp PathFinderData, 0x20 bytes): where it starts, what it
// cost, and one facing per step in a buffer of the caller's, with the
// level of each cell beside it.
struct PathFinderData
{
	CellStruct StartCell;                 // +0x00
	int TotalDistance;                    // +0x04  the last cell's Score, truncated; at least 1
	int PathLength;                       // +0x08  the cells of the path, the start included
	int * Directions;                     // +0x0C  the caller's buffer: PathLength - 1 facings (0..7, 8 through a tunnel), then -1
	int unknown_int_10;                   // +0x10
	int * Levels;                         // +0x14  AStarClass::PathLevels
	CellStruct unknown_cellstruct_18;     // +0x18
	int unknown_int_1C;                   // +0x1C  not written
};

// The path finder (YRpp AStarClass.h; the one instance is at 0x87E8B8),
// 0xC80 bytes. The names are YRpp's unless marked.
class AStarClass
{
public:
	// The fresh finder: the flags (+0x03, +0x08, +0x38 set, the rest
	// clear), a cost factor of 1.0, the search number -1, the speed type -1,
	// the path length -1; the three blocked-connection lists empty (a step
	// of 10), the cell-level queue (0x10000 nodes) and the zone-level queue
	// (10,000) allocated, the node buffers allocated (the queue buffer's
	// nodes zeroed but for their first word) and emptied, every per-level
	// table pointer null, the paths of the three levels zeroed with their
	// counts, and the zone-level node buffer allocated (160,000 bytes, not
	// cleared). A failed allocation of a queue leaves it null; a failed node
	// buffer is written through in the executable and left null here.
	AStarClass();

	// Frees what the constructor and the table makers allocated: each
	// queue's pointer array and the queue, the two node buffers, the four
	// per-cell tables, each level's three tables (every pointer cleared),
	// then the zone-level node buffer (its pointer kept); the three
	// blocked-connection lists are destroyed after.
	~AStarClass();

	// (?) Sizes the per-cell tables for a map whose playable square is
	// `rect` (its Width and Height): the four tables (VisitCounts,
	// AltVisitCounts, Distances, AltDistances) are freed and allocated anew
	// (not cleared) at MapCellDimension = Width + Height + 1 squared, and
	// CellIndexOffsets are set (north -D, then clockwise). Named by
	// behavior.
	void SetMapDimensions(RectangleStruct const & rect);

	// (?) Every search starts here: the node buffers and both queues are
	// emptied (each queue's pointers zeroed up to its count) and the search
	// number moves on; when it wraps to 0 the visit tables of every cell
	// (MapCellDimension squared, 0x89C2DC) and the per-level tables (the
	// counts at MapClass +0x74..+0x7C) are cleared and the number moves on
	// again, to 1. Named by behavior.
	void ResetSearch();

	// (?) The zone-level search, from the top level (2) down to 0: on each
	// level the subzones of `from` and `to` are looked up (MapClass +0x70)
	// and joined by a cheapest-first search over the subzones' neighbours
	// (MapClass::SubzoneTracking). A step costs the neighbour's
	// PassabilityType cost (1 or 0, the table at 0x7E3794), plus, for a
	// FootClass that avoids threats (more than 1e-05), the zone's threat to
	// its owner (MapClass 0x585F40) times that, truncated, plus 0.001 over a
	// neighbour flagged as such. A neighbour is taken only when the
	// MovementZone's row of MapClass::MovementAdjustArray has 1 for its
	// PassabilityType, when (below the top level) its parent subzone is on
	// the path found a level up or its type is Crushable, and when the
	// pair is not in that level's blocked list (ZoneIndices). The path is
	// marked on the level's visited table (but its first subzone) and
	// written to the level's PassabilityData with its count; the same
	// subzone at both ends is a path of one. False as soon as a level has
	// no path. Named by behavior.
	bool FindHierarchicalPath(CellStruct const * from, CellStruct const * to, MovementZone zone, FootClass * foot);

	// The estimate of a path's length between two cells: 0x7FFFFFFF when
	// the zone-level search finds none (from the cells where a unit on
	// each would leave a bridge, `fromAlt` and `toAlt` saying it is on
	// one; MovementZone -1 takes `foot`'s type's, or Normal without one).
	// Otherwise the larger of the straight distance (the larger of the two
	// axes) and twice the count of the level-0 path less two, plus, for an
	// end on a bridge, its distance to the bridge end in the path's second
	// (or first) subzone, or failing both to its bridge exit cell. Two
	// ends on bridges in the same zone connection are the straight
	// distance.
	int AttemptPath(CellStruct * from, CellStruct * to, FootClass * foot, bool fromAlt, bool toAlt, MovementZone zone);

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

	// The path `foot` would take from `start` to `end` (YRpp's name), its
	// facings written to `directions`; null when there is none. Mode
	// (FindMode) 0 is the plain search; 1 and 2 first mark the cells on
	// the planned paths of the slower units ahead (MarkPlannedPaths, 2
	// for every unit there, at a cost of 1000 a cell to push through). A
	// MovementZone of -1 takes `foot`'s type's. Unless `foot`'s type is a
	// train, it is in the playfield, slot 200 says no and both ends (where
	// a unit there would leave a bridge) are in the usable area, the
	// zone-level search goes first (with MovementZone 7 for a jumpjet
	// infantry): no path there is no path, and the cell-level search keeps
	// to the subzones it found. Two ends in different zones of the
	// MovementZone are no path then; without that search they are tried
	// anyway. A failed cell-level search after a zone-level one blocks the
	// subzone connections that failed (BlockFailedConnections) and tries
	// again, five times in all (once with a step limit), the zone-level
	// search first each time while IsSearching stays set. The executable's
	// debug prints (0x4068E0) are compiled out. A jumpjet infantry's
	// locomotor is asked for its class id through IPersist and the answer
	// thrown away (the executable raises a COM error for one without a
	// locomotor; here nothing is asked).
	PathFinderData * FindPath(CellStruct * start, CellStruct * end, FootClass * foot, int * directions, int maxSteps, MovementZone zone, int mode);

	// (?) The cell-level search (the "regular findpath" of the executable's
	// debug text): cheapest first from `start`, over the eight neighbours
	// and a tunnel's far end, to `end` on EndLevel. Named by behavior.
	// Each step asks `foot` (slot 107) what entering the cell means: 7 or
	// more is no way in (a train's answers below 7 count as 0); the step
	// costs StepCost times PathCostFactor plus a tie-break by facing (the
	// floats at 0x81872C), or the straight distance through a tunnel. A
	// cell is reached once per search on the ground and once on a bridge
	// (VisitCounts / AltVisitCounts), never again. With `hierarchical`,
	// ground cells outside the subzones the zone-level search found are
	// left out unless a terrain object stands next to them. A train cannot
	// turn back: the three cells behind it are taken as reached. The
	// search ends on the end cell, next to it when it is blocked (not for
	// a passive unit, and on a level within one), when the queue runs dry,
	// or after `maxSteps` cells (no limit below 0: 0xFFF7); it fails after
	// exactly 10,000 or `maxSteps` cells or with a path of one cell. A
	// path found is built (BuildPath) into `directions` and smoothed
	// (CutCorners, StraightenPath). In FindMode 1 and 2 the planned paths
	// of others are marked before and unmarked after (MarkPlannedPaths).
	// Null for a start or end off the map, or for a start that is the
	// end. StartLevel follows the cell taken from the queue.
	PathFinderData * FindPathRegular(CellStruct * start, CellStruct * end, FootClass * foot, int * directions, int maxSteps, bool hierarchical);

	// (?) A node of the cell-level search for the cell in `cellSlot`,
	// reached from `parent` (null for the start) at `cost`: its level is
	// the cell's, plus 4 on the bridge over it (from a node on the bridge
	// of a bridge cell, or from the ground two to four levels above the
	// cell's), StartLevel for the start. Its Cost is the parent's plus
	// `cost` (0 for the start), its Depth one more (1), its Score Cost plus
	// the straight distance to `destination`. Named by behavior.
	AStarPathQueueNode * NewNode(AStarPathQueueNode * parent, CellClass ** cellSlot, CellStruct const * destination, float cost);

	// (?) What stepping from the cell in `fromSlot` into the cell in
	// `toSlot` costs before PathCostFactor, `move` being what the unit
	// said of entering it (slot 107; the floats at 0x81870C: 1 for OK and
	// a moving block, 1000 for a cloaked one, 60, 20, 8 and 10,000 for the
	// rest). A moving block (2) costs 4 in FindMode 1 and 1000 in FindMode
	// 2; in FindMode 0 the chain of units ahead is followed (the cell each
	// faces, or the first facing of its path when it stands still, ten
	// cells at most): it keeps the cost when it ends on an empty cell or a
	// stopped unit with no path, and costs 4 when it ends on something
	// that is not a foot or runs on. A cell marked as on another's path (CellFlag::Tube)
	// costs four times as much. With FindBridgeDir, a step onto a bridge
	// costs ten times as much when the cell on one side across the
	// bridge's direction (CellFlag::BridgeDir) is no bridge, twice as much
	// when the cell on the other side is one. `foot` is not read. Named by
	// behavior.
	double StepCost(CellClass ** fromSlot, CellClass ** toSlot, bool alt, int move, FootClass * foot);

	// (?) The path ending in `end` as the executable's one PathFinderData
	// (0x89A2D8, also the answer): the facings from each cell to the next
	// into `directions` (8 for cells not next to each other), -1 behind
	// them, the level of each cell but the last into PathLevels. Named by
	// behavior.
	PathFinderData * BuildPath(AStarPathQueueNode const * end, int * directions);

	// (?) Toggles CellFlag::Tube on the cells the units ahead of `foot`
	// plan to cross, run before and after the cell-level search in
	// FindMode 1 and 2 (so that the two runs cancel out). The units are
	// those in the cell `foot` faces (on the bridge when it is more than
	// three levels away or `foot` is on a bridge), or else the first foot
	// within two cells moving into it (FindArrivingFoot). A vehicle or
	// infantry among them whose path has two (infantry: three) facings
	// marks the cells along its path from its cell, 24 at most; in
	// FindMode 1 only one of another type with a lower Speed in the usable
	// area. When none does, FindMode 1 falls back to 0 and nothing is
	// toggled; otherwise the cells within two of the cell faced that are
	// occupied (OccupationFlags) and not `foot`'s are toggled, and the cell
	// faced once more. Nothing without CanFindPath. Named by behavior.
	void MarkPlannedPaths(FootClass * foot);

	// (?) The first foot within two cells of `cell` (by rows from the
	// north-west) whose locomotor says it is moving to the centre of
	// `cell` at `level`'s height (ILocomotion slot 40), looking on a
	// bridge's deck when it is more than two levels from `level`; null
	// when none is. A foot without a locomotor is passed over (the
	// executable raises a COM error). Not a member in the executable.
	// Named by behavior.
	static FootClass * FindArrivingFoot(CellStruct const * cell, int level);

	// (?) Smooths the zigzags of `path`: a run of one diagonal facing
	// followed by a run of the diagonal 90 degrees from it becomes the
	// cardinal between them where CutCorner finds the way clear. Named by
	// behavior.
	void CutCorners(PathFinderData * path, FootClass * foot);

	// (?) One corner of CutCorners: `runLength` steps of `directions[0]`
	// then `turnLength` of `directions[runLength]` from `*anchor`. The
	// widest k up to the shorter run for which the 2k cells along the
	// cardinal between them (from k steps before the turn) are all open
	// (slot 107 answers 0, no CellFlag::Tube, and the threat at the row's
	// first cell times GetThreatAvoidance below 1) has those 2k facings
	// written over the corner; the answer is the steps before them,
	// `*anchor` moved along them. With no such k (or a tunnel step), all
	// of the first run (both runs through a tunnel) is the answer. The
	// cardinal of facings 7 and 1 comes out as 0 (north). Named by
	// behavior.
	int CutCorner(FootClass * foot, int * directions, int * levels, int runLength, int turnLength, CellStruct * anchor);

	// (?) Straightens `path` over its first 20 facings: where the path
	// wanders (its displacement stops growing), the stretch since the bend
	// FindBend finds is tried as one diagonal leg and one straight one
	// (TryStraightLine), the facings no longer needed marked -2; then the
	// facings are packed, -1 behind them, and PathLength set to their
	// count plus one. A tunnel step resets the tracking (and moves the
	// tracked cell north, not through the tunnel). Named by behavior.
	void StraightenPath(PathFinderData * path, FootClass * foot);

	// (?) Walks the facings back from `index` to `start` (skipping -2s)
	// and answers in `*bend` and `*cell` the step after the first point
	// where the displacement from `*cell` stopped growing and then grew
	// again, with the cell there; `start` and the cell reached there when
	// it never does. `this` is not read. Named by behavior.
	void FindBend(int const * directions, int index, int start, int * bend, CellStruct * cell);

	// (?) Whether the `count` steps at `directions` can be replaced by a
	// diagonal leg and a straight leg covering `*delta` from `*from`: the
	// diagonal first, then (if that fails) the straight first. A leg is
	// clear when slot 107 answers 0, no cell has CellFlag::Tube and, for a
	// unit that avoids threats, at most three cells (none without
	// `tolerateThreat`) have a threat that matters (times
	// GetThreatAvoidance, 0.01 or more). On success the legs are written
	// and the rest of the `count` facings marked -2. Named by behavior.
	bool TryStraightLine(int * directions, int count, CellStruct const * from, CellStruct const * delta, FootClass * foot, int level, bool tolerateThreat);

	// (?) After a failed cell-level search: on each level, the subzones
	// the search could not leave from the subzone of the farthest cell it
	// reached on the zone-level path (CellStructBuffer) are blocked from
	// it (ZoneIndices), as MapClass 0x5840C0 finds them; when that answers
	// true, BlockConnectionsAt instead. Named by behavior.
	void BlockFailedConnections(FootClass * foot);

	// (?) Blocks the step of `level`'s zone-level path at `subzone` (the
	// one into it for the last subzone, out of it for the others) and the
	// steps from its first subzone to the neighbours it shares with the
	// second. IsSearching is cleared for a path of less than two subzones
	// or one without `subzone`. Named by behavior.
	void BlockConnectionsAt(unsigned short subzone, int level);

	// (?) Whether the step between subzones `first` and `second` of
	// `level` is in that level's blocked list (ZoneIndices). No caller in
	// the executable. Named by behavior.
	bool IsConnectionBlocked(unsigned short first, unsigned short second, int level) const;

	// (?) Adds the step between subzones `first` and `second` of `level`
	// to that level's blocked list (nothing for one subzone). The pair is
	// packed from the whole words (a number above 0xFFFF spills into the
	// other half, kept). No caller in the executable. Named by behavior.
	void BlockConnection(unsigned first, unsigned second, int level);

	// (?) The cell one step from `from` along facing `face`: 8 goes
	// through the tunnel of the cell to the tube's exit cell, or to 0,0
	// when the cell has no tube. Not a member in the executable (the
	// result arrives in ECX, `from` in EDX). Named by behavior.
	static CellStruct * StepFace(CellStruct * result, CellStruct const & from, int face);

	// (?) Whether cell `index` was seen by the current search: its visit
	// number (VisitCounts, or AltVisitCounts on a bridge deck when
	// `ground` is false) is SearchID. The first argument is not read. No
	// caller in the executable. Named by behavior.
	bool IsVisited(int unused, bool ground, int index) const;

	// (?) The facing BuildPath records for the step from `child` to its
	// neighbour `parent` (the table at 0x818760 at 3 * dy + dx, the step
	// taken as parent less child), 8 for cells not next to each other.
	// Not a member in the executable (`child` arrives in ECX, `parent` in
	// EDX). No caller. Named by behavior.
	static int StepDirection(CellStruct const & child, CellStruct const & parent);

	// The one path finder (YRpp AStarClass::Instance, 0x87E8B8).
	static AStarClass Instance;

	unsigned char unknown_byte_0 = 0;              // +0x00
	bool FindBridgeDir = false;                    // +0x01
	unsigned char unknown_byte_2 = 0;              // +0x02
	bool CanFindPath = true;                       // +0x03
	float PathCostFactor = 1.0f;                   // +0x04
	bool IsAlt = true;                             // +0x08
	AStarPathNodeBuffer * PathNodeBuffer = nullptr;   // +0x0C
	AStarPathQueueBuffer * PathQueueBuffer = nullptr; // +0x10
	AStarPathQueue * PathQueue = nullptr;          // +0x14
	int * VisitCounts = nullptr;                   // +0x18  one per cell, the search number that last saw it
	int * AltVisitCounts = nullptr;                // +0x1C  the same on bridges
	float * AltDistances = nullptr;                // +0x20
	float * Distances = nullptr;                   // +0x24
	int SearchID = -1;                             // +0x28  the number of the current search
	int FinderSpeedType = -1;                      // +0x2C  YRpp SpeedType
	int StartLevel = 0;                            // +0x30  the start cell's level (plus 4 on a bridge), then that of the cell taken from the queue
	int EndLevel = 0;                              // +0x34  the end cell's level (plus 4 on a bridge, but for an aircraft)
	bool IsSearching = true;                       // +0x38
	int FindMode = 0;                              // +0x3C
	int * LevelVisitedMarkers[3] = {};             // +0x40  one table per level: the search number of each subzone on the path
	int * OpenSetMarkers[3] = {};                  // +0x4C  the search number of each subzone queued
	float * GCostArray[3] = {};                    // +0x58  the cost each queued subzone was reached at
	AStarHierarchicalNode * HierarchyBuffer = nullptr; // +0x64
	AStarHierarchicalQueue * HierarchyQueue = nullptr; // +0x68
	int PathLength = -1;                           // +0x6C  how far along level 0's zone-level path the cell-level search got
	CellStruct CellStructBuffer{0, 0};             // +0x70  the cell where it got there (the start at first)
	// Per level, the subzone pairs not to cross (the smaller number in the
	// high word, the larger in the low).
	DynamicVectorClass<unsigned int> ZoneIndices[3]; // +0x74
	// Per level, the subzones of the path found, from the start (YRpp
	// AStarClass_PassabilityData: 500 words each, level L's at L * 500;
	// one flat array, as a path longer than 500 runs on into the next
	// level's words in the executable), and their counts.
	unsigned short PassabilityData[3 * 500] = {}; // +0xBC
	int PassabilityCounts[3] = {};                 // +0xC74

	// The cells across a map's playable square (its width plus height
	// plus one), the side of the per-cell tables (YRpp: none; 0x89C2DC).
	static int MapCellDimension;
	// The step in a per-cell table to the neighbour in each of the eight
	// facings (0x89A304), set with MapCellDimension.
	static int CellIndexOffsets[8];
	// The levels of the cells of the last path built (0x89A324, up to
	// 0x89C268), PathFinderData::Levels. A longer path writes past them in
	// the executable; here the levels past the end are dropped.
	static int PathLevels[2001];
};
