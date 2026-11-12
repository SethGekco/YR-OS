// AStarClass: the path finder's set-up and its zone-level search (wave
// 11b, lower range).
// VERIFIES 0x42A6D0 (AStarClass::AStarClass)
// VERIFIES 0x42AC00 (AStarClass::SetMapDimensions (?))
// VERIFIES 0x42A5B0 (AStarClass::ResetSearch (?))
// VERIFIES 0x42DCA0 (AStarHierarchicalQueue::SiftDown (?))
// VERIFIES 0x42C290 (AStarClass::FindHierarchicalPath (?))
// VERIFIES 0x42D170 (AStarClass::AttemptPath)
// VERIFIES 0x4DC760 (FootClass::GetThreatAvoidance (?))
//
// Expected values by hand from the disassembly, except the step costs that
// carry the 0.001 of a flagged neighbour: their model is the converted FPU
// helpers (runtime/fpu.cpp, separately verified) in the order of the x87
// code. The zone threat (MapClass 0x585F40) is a pending seam whose
// handler records the calls. The subzone graph is built by hand on the 16
// x 16 world and lent to the map for each case.
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "runtime/fpu.h"
#include "team/teamclass.h"
#include "team/teamtypeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdint>
#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

// ---- the zone threat seam ---------------------------------------------

struct ThreatCall
{
	HouseClass * House;
	int Level;
	unsigned From;
	unsigned To;
};
std::vector<ThreatCall> threatCalls;

// 10 for a step into subzone 2 of level 0, nothing elsewhere.
int ZoneThreat(MapClass *, HouseClass * house, int level, unsigned from, unsigned to)
{
	threatCalls.push_back(ThreatCall{house, level, from, to});
	return level == 0 && to == 2 ? 10 : 0;
}

bool Called(int level, unsigned from, unsigned to)
{
	for (ThreatCall const & call : threatCalls) {
		if (call.Level == level && call.From == from && call.To == to) {
			return true;
		}
	}
	return false;
}

// ---- the subzone graph ------------------------------------------------

// Level 2: one subzone. Level 1: 0 -> 1. Level 0, seven subzones:
//   0 (parent 0, passable): to 1, 2, 5, 6
//   1 (parent 0, passable): to 0, 3
//   2 (parent 2, crushable): to 0, 3 (flagged)
//   3 (parent 1, passable): to 4
//   4 (parent 1, passable): to 3
//   5 (parent 0, water)    6 (parent 2, passable)
// The start cell (3, 3) lies in 0 / 0 / 0, the end (8, 8) in 4 / 1 / 0.
struct Graph
{
	Graph()
		: Lent0(Map().SubzoneTracking[0], Level0, 7), Lent1(Map().SubzoneTracking[1], Level1, 2),
		  Lent2(Map().SubzoneTracking[2], Level2, 1)
	{
		Set(Level0[0], 0, 0, {{1, 0}, {2, 0}, {5, 0}, {6, 0}});
		Set(Level0[1], 0, 0, {{0, 0}, {3, 0}});
		Set(Level0[2], 2, 1, {{0, 0}, {3, 1}});
		Set(Level0[3], 1, 0, {{4, 0}});
		Set(Level0[4], 1, 0, {{3, 0}});
		Set(Level0[5], 0, 4, {});
		Set(Level0[6], 2, 0, {});
		Set(Level1[0], 0, 0, {{1, 0}});
		Set(Level1[1], 0, 0, {{0, 0}});
		Set(Level2[0], 0, 0, {});
		Place(3, 3, 0, 0, 0);
		Place(8, 8, 4, 1, 0);
	}
	~Graph()
	{
		for (int y = 0; y < World::Side; ++y) {
			for (int x = 0; x < World::Side; ++x) {
				world.SubEntry(x, y) = LevelAndPassabilityStruct2{};
			}
		}
	}
	static void Set(SubzoneTrackingStruct & zone, unsigned short parent, unsigned type,
		std::initializer_list<SubzoneConnectionStruct> links)
	{
		zone.unknown_word_18 = parent;
		zone.unknown_dword_1C = type;
		for (SubzoneConnectionStruct const & link : links) {
			zone.SubzoneConnections.AddItem(link);
		}
	}
	static void Place(int x, int y, short level0, short level1, short level2)
	{
		LevelAndPassabilityStruct2 & entry = world.SubEntry(x, y);
		entry.word_0[0] = level0;
		entry.word_0[1] = level1;
		entry.word_0[2] = level2;
	}
	SubzoneTrackingStruct Level0[7];
	SubzoneTrackingStruct Level1[2];
	SubzoneTrackingStruct Level2[1];
	LentArray<SubzoneTrackingStruct> Lent0;
	LentArray<SubzoneTrackingStruct> Lent1;
	LentArray<SubzoneTrackingStruct> Lent2;
};

// A path finder of its own, its per-level tables sized for 8 subzones.
struct Finder
{
	Finder()
	{
		Counts[0] = Map().unknown_74;
		Counts[1] = Map().unknown_78;
		Counts[2] = Map().unknown_7C;
		Map().unknown_74 = Map().unknown_78 = Map().unknown_7C = 8;
		AStar = new AStarClass;
		AStar->AllocateLevelTables();
		AStar->SearchID = 7;
	}
	~Finder()
	{
		Map().unknown_74 = Counts[0];
		Map().unknown_78 = Counts[1];
		Map().unknown_7C = Counts[2];
	}
	// The level tables wiped for another search.
	void Clean()
	{
		for (int level = 0; level < 3; ++level) {
			for (int i = 0; i < 8; ++i) {
				AStar->LevelVisitedMarkers[level][i] = 0;
				AStar->OpenSetMarkers[level][i] = 0;
				AStar->GCostArray[level][i] = 0.0f;
			}
		}
	}
	bool Path(std::initializer_list<int> subzones) const
	{
		int i = 0;
		for (int subzone : subzones) {
			if (AStar->PassabilityData[i] != subzone) {
				return false;
			}
			++i;
		}
		return AStar->PassabilityCounts[0] == i;
	}
	AStarClass * AStar; // leaked: the executable never frees its one either
	int Counts[3];
};

// ---- the tests --------------------------------------------------------

void Test_Constructor()
{
	AStarClass * const astar = new AStarClass;
	Check("ctor: the flags", astar->unknown_byte_0 == 0 && !astar->FindBridgeDir && astar->unknown_byte_2 == 0
		&& astar->CanFindPath && astar->IsAlt && astar->IsSearching);
	Check("ctor: cost factor 1.0, numbers -1", astar->PathCostFactor == 1.0f && astar->SearchID == -1
		&& astar->FinderSpeedType == -1 && astar->PathLength == -1 && astar->FindMode == 0);
	Check("ctor: no per-cell tables", astar->VisitCounts == nullptr && astar->AltVisitCounts == nullptr
		&& astar->Distances == nullptr && astar->AltDistances == nullptr);
	AStarPathQueue const * const cells = astar->PathQueue;
	Check("ctor: the cell queue", cells != nullptr && cells->Count == 0 && cells->Capacity == 0x10000
		&& cells->Nodes[0] == nullptr && cells->Nodes[0x10000] == nullptr && cells->LMost == nullptr
		&& reinterpret_cast<std::uintptr_t>(cells->RMost) == ~std::uintptr_t{0});
	AStarHierarchicalQueue const * const zones = astar->HierarchyQueue;
	Check("ctor: the zone queue", zones != nullptr && zones->Count == 0 && zones->Capacity == 10000
		&& zones->Nodes[10000] == nullptr && zones->LMost == nullptr
		&& reinterpret_cast<std::uintptr_t>(zones->RMost) == ~std::uintptr_t{0});
	Check("ctor: the node buffers", astar->PathQueueBuffer != nullptr && astar->PathQueueBuffer->Count == 0
		&& astar->PathQueueBuffer->Nodes[0xFFFF].Cost == 0.0f && astar->PathQueueBuffer->Nodes[3].Depth == 0
		&& astar->PathNodeBuffer != nullptr && astar->PathNodeBuffer->Count == 0 && astar->HierarchyBuffer != nullptr);
	bool levels = true;
	for (int level = 0; level < 3; ++level) {
		levels = levels && astar->LevelVisitedMarkers[level] == nullptr && astar->OpenSetMarkers[level] == nullptr
			&& astar->GCostArray[level] == nullptr && astar->PassabilityCounts[level] == 0
			&& astar->ZoneIndices[level].Count == 0 && astar->ZoneIndices[level].CapacityIncrement == 10
			&& astar->PassabilityData[level * 500 + 499] == 0;
	}
	Check("ctor: the levels empty", levels);
}

void Test_SetMapDimensions()
{
	AStarClass * const astar = new AStarClass;
	int const saved = AStarClass::MapCellDimension;
	astar->SetMapDimensions(RectangleStruct{0, 0, 5, 3});
	Check("dimensions: width + height + 1", AStarClass::MapCellDimension == 9);
	int const * const offsets = AStarClass::CellIndexOffsets;
	Check("dimensions: the neighbours' steps", offsets[0] == -9 && offsets[1] == -8 && offsets[2] == 1 && offsets[3] == 10
		&& offsets[4] == 9 && offsets[5] == 8 && offsets[6] == -1 && offsets[7] == -10);
	Check("dimensions: four tables", astar->VisitCounts != nullptr && astar->AltVisitCounts != nullptr
		&& astar->Distances != nullptr && astar->AltDistances != nullptr);
	// Made anew on a second call (the last word of 81 can be written).
	astar->SetMapDimensions(RectangleStruct{0, 0, 4, 4});
	astar->VisitCounts[80] = 1;
	Check("dimensions: again", AStarClass::MapCellDimension == 9 && astar->VisitCounts[80] == 1);
	AStarClass::MapCellDimension = saved;
}

void Test_ResetSearch()
{
	Finder finder;
	AStarClass * const astar = finder.AStar;
	int const saved = AStarClass::MapCellDimension;
	astar->SetMapDimensions(RectangleStruct{0, 0, 1, 1}); // a side of 3: nine cells
	AStarHierarchicalNode node{};
	AStarPathQueueNode cell{};
	astar->PathNodeBuffer->Count = 5;
	astar->PathQueueBuffer->Count = 3;
	astar->PathQueue->Count = 2;
	for (int i = 0; i < 4; ++i) {
		astar->PathQueue->Nodes[i] = &cell;
		astar->HierarchyQueue->Nodes[i] = &node;
	}
	astar->HierarchyQueue->Count = 1;
	astar->SearchID = 4;
	astar->LevelVisitedMarkers[1][2] = 4;

	astar->ResetSearch();

	Check("reset: the buffers emptied", astar->PathNodeBuffer->Count == 0 && astar->PathQueueBuffer->Count == 0);
	Check("reset: the cell queue's pointers up to its count", astar->PathQueue->Count == 0
		&& astar->PathQueue->Nodes[2] == nullptr && astar->PathQueue->Nodes[3] == &cell);
	Check("reset: the zone queue's", astar->HierarchyQueue->Count == 0 && astar->HierarchyQueue->Nodes[1] == nullptr
		&& astar->HierarchyQueue->Nodes[2] == &node);
	Check("reset: the next search", astar->SearchID == 5 && astar->LevelVisitedMarkers[1][2] == 4);

	// The number wraps: the tables are wiped and it starts again at 1.
	for (int i = 0; i < 9; ++i) {
		astar->VisitCounts[i] = 3;
		astar->AltVisitCounts[i] = 3;
	}
	for (int level = 0; level < 3; ++level) {
		for (int i = 0; i < 8; ++i) {
			astar->LevelVisitedMarkers[level][i] = 3;
			astar->OpenSetMarkers[level][i] = 3;
			astar->GCostArray[level][i] = 3.0f;
		}
	}
	astar->SearchID = -1;
	astar->ResetSearch();
	bool cells = true;
	for (int i = 0; i < 9; ++i) {
		cells = cells && astar->VisitCounts[i] == 0 && astar->AltVisitCounts[i] == 0;
	}
	bool levels = true;
	for (int level = 0; level < 3; ++level) {
		for (int i = 0; i < 8; ++i) {
			levels = levels && astar->LevelVisitedMarkers[level][i] == 0 && astar->OpenSetMarkers[level][i] == 0
				&& astar->GCostArray[level][i] == 0.0f;
		}
	}
	Check("wrap: the cells' marks wiped", cells);
	Check("wrap: the levels' tables wiped", levels);
	Check("wrap: the number starts at 1", astar->SearchID == 1);
	AStarClass::MapCellDimension = saved;
}

void Test_SiftDown()
{
	AStarHierarchicalNode nodes[6] = {};
	float const scores[6] = {0.0f, 5.0f, 1.0f, 2.0f, 7.0f, 0.5f};
	AStarHierarchicalNode * slots[8] = {};
	for (int i = 1; i < 6; ++i) {
		nodes[i].Score = scores[i];
		slots[i] = &nodes[i];
	}
	AStarHierarchicalQueue queue{5, 8, slots, nullptr, nullptr};
	queue.SiftDown(1);
	Check("sift: down the smaller child each time", slots[1] == &nodes[2] && slots[2] == &nodes[5]
		&& slots[3] == &nodes[3] && slots[4] == &nodes[4] && slots[5] == &nodes[1]);

	// Equal children: the left one.
	AStarHierarchicalNode tie[4] = {};
	tie[1].Score = 3.0f;
	tie[2].Score = 1.0f;
	tie[3].Score = 1.0f;
	AStarHierarchicalNode * tieSlots[4] = {nullptr, &tie[1], &tie[2], &tie[3]};
	AStarHierarchicalQueue tied{3, 4, tieSlots, nullptr, nullptr};
	tied.SiftDown(1);
	Check("sift: the left child on a tie", tieSlots[1] == &tie[2] && tieSlots[2] == &tie[1] && tieSlots[3] == &tie[3]);
	// A node no larger than its children stays.
	tied.SiftDown(1);
	Check("sift: in order already", tieSlots[1] == &tie[2] && tieSlots[2] == &tie[1]);
}

void Test_ThreatAvoidance()
{
	FakeUnit unit;
	unit.ThreatAvoidanceCoefficient = 0.25;
	Check("avoidance: the unit's own", unit.FootClass::GetThreatAvoidance() == 0.25);
	// Kept (their destructors take them out of the game's lists).
	TeamTypeClass * const type = new TeamTypeClass;
	TeamClass * const team = new TeamClass;
	team->Type = type;
	unit.Team = team;
	Check("avoidance: a team that does not avoid threats", unit.FootClass::GetThreatAvoidance() == 0.25);
	type->AvoidThreats = true;
	Check("avoidance: a team that avoids threats", unit.FootClass::GetThreatAvoidance() == 1.0);
	unit.Team = nullptr;
}

// The step costs of the flagged route: 0 into the crushable 2, then
// 1 + 0.001 into 3, then 1 into 4 (model: the chopped x87 sums).
float FlaggedStep(float before)
{
	return FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Add(1.0, before), 0.0), 0.001));
}
float PlainStep(float before)
{
	return FPU::Chop_To_Float(FPU::Chop_Add(FPU::Chop_Add(FPU::Chop_Add(1.0, before), 0.0), 0.0));
}

void Test_Search()
{
	Pending::Handler threat{0x585F40, &ZoneThreat};
	Graph graph;
	Finder finder;
	AStarClass * const astar = finder.AStar;
	CellStruct const from{3, 3};
	CellStruct const to{8, 8};
	MovementZone const crusher = static_cast<MovementZone>(1);

	// No unit: the cheapest route, through the crushable subzone and the
	// flagged step.
	bool const found = astar->FindHierarchicalPath(&from, &to, crusher, nullptr);
	Check("search: found", found);
	Check("search: level 2, one subzone", astar->PassabilityCounts[2] == 1 && astar->PassabilityData[1000] == 0);
	Check("search: level 1, 0 then 1", astar->PassabilityCounts[1] == 2 && astar->PassabilityData[500] == 0
		&& astar->PassabilityData[501] == 1);
	Check("search: level 0 through the crushable and the flagged step", finder.Path({0, 2, 3, 4}));
	int const id = astar->SearchID;
	int const * const visited = astar->LevelVisitedMarkers[0];
	int const * const open = astar->OpenSetMarkers[0];
	float const * const cost = astar->GCostArray[0];
	Check("search: the path marked visited", visited[0] == id && visited[2] == id && visited[3] == id
		&& visited[4] == id && visited[1] == 0);
	Check("search: 1 queued, water and off-path subzones never", open[1] == id && open[5] == 0 && open[6] == 0);
	float const three = FlaggedStep(0.0f);
	Check("search: the flagged step costs 0.001 more", cost[3] == three && cost[3] != 1.0f);
	Check("search: the end's cost", cost[4] == PlainStep(three) && cost[1] == 1.0f && cost[2] == 0.0f);
	Check("search: no threats asked without a unit", threatCalls.empty());
	Check("search: level 1's path marked", astar->LevelVisitedMarkers[1][1] == id && astar->LevelVisitedMarkers[2][0] == id);

	// A unit that avoids threats: subzone 2 costs 10 * 0.5 more.
	finder.Clean();
	HouseClass house;
	FakeUnit unit;
	unit.Owner = &house;
	unit.ThreatAvoidanceCoefficient = 0.5;
	threatCalls.clear();
	Check("threat: found", astar->FindHierarchicalPath(&from, &to, crusher, &unit));
	Check("threat: around subzone 2", finder.Path({0, 1, 3, 4}));
	Check("threat: 2 queued at 5", open[2] == id && cost[2] == 5.0f && visited[2] == 0);
	Check("threat: asked for every neighbour looked at, excluded ones too", threatCalls.size() == 8
		&& Called(1, 0, 1) && Called(0, 0, 2) && Called(0, 0, 5) && Called(0, 0, 6) && Called(0, 1, 3)
		&& Called(0, 3, 4) && threatCalls[0].House == &house);
	threatCalls.clear();

	// A threat avoidance of 1e-05 or less asks for none.
	finder.Clean();
	unit.ThreatAvoidanceCoefficient = 1e-05;
	astar->FindHierarchicalPath(&from, &to, crusher, &unit);
	Check("threat: 1e-05 is no avoidance", threatCalls.empty() && finder.Path({0, 2, 3, 4}));

	// The pair 2 / 3 blocked on level 0 (the smaller number high).
	finder.Clean();
	astar->ZoneIndices[0].AddItem(2u << 16 | 3u);
	astar->FindHierarchicalPath(&from, &to, crusher, nullptr);
	Check("blocked: around the pair", finder.Path({0, 1, 3, 4}));
	astar->ZoneIndices[0].Clear();
	finder.Clean();
	astar->ZoneIndices[0].AddItem(3u << 16 | 2u);
	astar->FindHierarchicalPath(&from, &to, crusher, nullptr);
	Check("blocked: the other order blocks nothing", finder.Path({0, 2, 3, 4}));
	astar->ZoneIndices[0].Clear();

	// Normal movement does not cross the crushable subzone.
	finder.Clean();
	astar->FindHierarchicalPath(&from, &to, static_cast<MovementZone>(0), nullptr);
	Check("normal: around the crushable subzone", finder.Path({0, 1, 3, 4}));

	// An end in a subzone off the path a level up: none.
	finder.Clean();
	Graph::Place(8, 8, 6, 1, 0);
	Check("no path: false", !astar->FindHierarchicalPath(&from, &to, crusher, nullptr));
	Check("no path: the end marked all the same", visited[6] == id);

	// Both cells in one subzone of level 0: a path of one, noted in the
	// first node.
	finder.Clean();
	Graph::Place(8, 8, 0, 0, 0);
	astar->HierarchyBuffer[0].Subzone = 9;
	astar->HierarchyBuffer[0].Depth = 9;
	Check("same subzone: found", astar->FindHierarchicalPath(&from, &to, crusher, nullptr));
	Check("same subzone: a path of one", finder.Path({0}) && astar->PassabilityCounts[1] == 1
		&& astar->HierarchyBuffer[0].Subzone == 0 && astar->HierarchyBuffer[0].Depth == 0);
}

void Test_AttemptPath()
{
	Pending::Handler threat{0x585F40, &ZoneThreat};
	Graph graph;
	Finder finder;
	AStarClass * const astar = finder.AStar;
	int const saved = AStarClass::MapCellDimension;
	astar->SetMapDimensions(RectangleStruct{0, 0, 4, 11});
	CellStruct from{3, 3};
	CellStruct to{8, 8};
	UnitTypeClass type;
	type.MovementZone = 1; // Crusher
	FakeUnit unit;
	unit.Type = &type;

	// The unit's own movement zone: four subzones, 4 * 2 - 2 = 6 against a
	// straight distance of 5.
	astar->ZoneIndices[0].AddItem(2u << 16 | 3u);
	astar->IsSearching = false;
	int const id = astar->SearchID;
	int const estimate = astar->AttemptPath(&from, &to, &unit, false, false, static_cast<MovementZone>(-1));
	Check("attempt: the path's estimate", estimate == 6);
	Check("attempt: a new search, the blocked lists emptied", astar->SearchID == id + 1 && astar->IsSearching
		&& astar->ZoneIndices[0].Count == 0 && finder.Path({0, 2, 3, 4}));

	// Normal movement without a unit: also four subzones.
	finder.Clean();
	Check("attempt: normal", astar->AttemptPath(&from, &to, nullptr, false, false, static_cast<MovementZone>(0)) == 6
		&& finder.Path({0, 1, 3, 4}));

	// A longer straight distance wins.
	finder.Clean();
	CellStruct far{12, 3};
	Graph::Place(12, 3, 4, 1, 0);
	Check("attempt: the straight distance", astar->AttemptPath(&from, &far, &unit, false, false, static_cast<MovementZone>(-1)) == 9);

	// No path.
	finder.Clean();
	Graph::Place(8, 8, 6, 1, 0);
	Check("attempt: none", astar->AttemptPath(&from, &to, &unit, false, false, static_cast<MovementZone>(-1)) == 0x7FFFFFFF);
	Graph::Place(8, 8, 4, 1, 0);

	// Ends said to be on bridges but standing on none: each is its own
	// bridge end, nothing added.
	finder.Clean();
	Check("attempt: no bridge, nothing added", astar->AttemptPath(&from, &to, &unit, true, false, static_cast<MovementZone>(-1)) == 6
		&& astar->AttemptPath(&from, &to, &unit, false, true, static_cast<MovementZone>(-1)) == 6);

	// Both on one zone connection (FindZoneConnection, tolerance 3): the
	// straight distance, however long the path.
	finder.Clean();
	ZoneConnectionClass connection(CellStruct{5, 2}, CellStruct{5, 9}, false, nullptr);
	LentArray<ZoneConnectionClass> lent(Map().ZoneConnections, &connection, 1);
	Check("attempt: one connection, the straight distance",
		astar->AttemptPath(&from, &to, &unit, true, true, static_cast<MovementZone>(-1)) == 5);
	// Only one end said to be on a bridge: the path's estimate.
	Check("attempt: one end alone, the estimate",
		astar->AttemptPath(&from, &to, &unit, false, true, static_cast<MovementZone>(-1)) == 6);
	AStarClass::MapCellDimension = saved;
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	Test_Constructor();
	Test_SetMapDimensions();
	Test_ResetSearch();
	Test_SiftDown();
	Test_ThreatAvoidance();
	Test_Search();
	Test_AttemptPath();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
