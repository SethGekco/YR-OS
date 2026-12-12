// AStarClass: the cell-level path search, its smoothing, the planned-path
// marks and the blocked subzone connections; FootClass::FindPath (wave
// 11b, lower range).
// VERIFIES 0x42D490 (AStarClass::StepFace (?))
// VERIFIES 0x42A460 (AStarClass::NewNode (?))
// VERIFIES 0x429830 (AStarClass::StepCost (?))
// VERIFIES 0x42AA90 (AStarClass::BuildPath (?))
// VERIFIES 0x42B080 (AStarClass::FindArrivingFoot (?))
// VERIFIES 0x42ACF0 (AStarClass::MarkPlannedPaths (?))
// VERIFIES 0x42B210 (AStarClass::CutCorners (?))
// VERIFIES 0x42B420 (AStarClass::CutCorner (?))
// VERIFIES 0x42B7F0 (AStarClass::StraightenPath (?))
// VERIFIES 0x42BCA0 (AStarClass::FindBend (?))
// VERIFIES 0x42BE20 (AStarClass::TryStraightLine (?))
// VERIFIES 0x42CEB0 (AStarClass::IsConnectionBlocked (?))
// VERIFIES 0x42CF10 (AStarClass::BlockConnection (?))
// VERIFIES 0x42CF80 (AStarClass::BlockConnectionsAt (?))
// VERIFIES 0x42CCD0 (AStarClass::BlockFailedConnections (?))
// VERIFIES 0x429A90 (AStarClass::FindPathRegular (?))
// VERIFIES 0x42C900 (AStarClass::FindPath)
// VERIFIES 0x4CBBA0 (FootClass::FindPath)
// VERIFIES 0x4D3920 (FootClass::UpdatePathfinding)
//
// Expected values by hand from the disassembly: the facings, cells, levels
// and flags, and the order in which the search takes its cells (traced by
// hand with the costs of the facing tie-break, 0.001 to 0.008). The node
// costs and scores are modelled with the converted FPU helpers and
// Math::sqrt (runtime/fpu.cpp, runtime/math.cpp, separately verified) in
// the order of the x87 code. MapClass::FloodSubzone 0x5840C0 (converted
// in wave 12a) asks the unit about the eight cells around each cell of
// the subzone it floods, with no source cell; the tests check what it
// blocks and count those questions. The searches run on the 16 x 16 world
// with a unit that answers 7 (no way) for the rim and the cells a test
// blocks, 0 elsewhere.
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"

#include "astar/astarclass.h"
#include "game/game.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "infantry/infantryclass.h"
#include "locomotion/locomotionclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "tube/tubeclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

MapClass & Map() { return MapClass::Instance; }

CellStruct Cell(int x, int y) { return CellStruct{static_cast<short>(x), static_cast<short>(y)}; }

bool Is(CellStruct const & cell, int x, int y) { return cell.X == x && cell.Y == y; }

CoordStruct Centre(int x, int y) { return CoordStruct{x * 256 + 128, y * 256 + 128, 0}; }

bool HasTube(int x, int y) { return (world.At(x, y).Flags & static_cast<unsigned>(CellFlag::Tube)) != 0; }

// The fields the tests change, back to bare ground (the subzones are kept).
void Tidy()
{
	for (int y = 0; y < World::Side; ++y) {
		for (int x = 0; x < World::Side; ++x) {
			CellClass & cell = world.At(x, y);
			cell.Level = 0;
			cell.Flags = 0;
			cell.TubeIndex = -1;
			cell.FirstObject = nullptr;
			cell.AltObject = nullptr;
			cell.OccupationFlags = 0;
			cell.BlockedNeighbours = 0;
		}
	}
}

// A vehicle that answers slot 107 itself: 7 for the rim and the cells in
// Blocked, 0 elsewhere; every question is recorded. With FloodsApart a
// question without a source cell (the floods of MapClass::FloodSubzone in
// the tests that set it) is answered from FloodBlocked instead.
struct Asked
{
	CellStruct At;
	int Facing;
	int Level;
	CellClass * Source;
	bool Alt;
};

class Walker : public FakeUnit
{
public:
	int IsCellOccupied(CellClass * destination, FacingType facing, int level, CellClass * source, bool alt) const override
	{
		CellStruct const at = destination->MapCoords;
		Questions.push_back(Asked{at, static_cast<int>(facing), level, source, alt});
		if (at.X <= 0 || at.Y <= 0 || at.X >= World::Side - 1 || at.Y >= World::Side - 1) {
			return 7;
		}
		if (FloodsApart && source == nullptr) {
			return FloodBlocked[at.Y][at.X];
		}
		return Blocked[at.Y][at.X];
	}
	void Put(int x, int y)
	{
		Location = Centre(x, y);
		CurrentMapCoords = Cell(x, y);
	}
	// Slot 336: the copy of the path UpdatePathfinding found.
	void vt_entry_540(PathFinderData const * path) override
	{
		++Copies;
		Copied = *path;
	}
	int Blocked[World::Side][World::Side] = {};
	bool FloodsApart = false;
	int FloodBlocked[World::Side][World::Side] = {};
	mutable std::vector<Asked> Questions;
	int Copies = 0;
	PathFinderData Copied{};
};

HouseClass * house = nullptr;
UnitTypeClass * fastType = nullptr;
UnitTypeClass * slowType = nullptr;

void Prepare(Walker & unit, int x, int y)
{
	unit.Type = fastType;
	unit.Owner = house;
	unit.ThreatAvoidanceCoefficient = 0.0;
	unit.IsInPlayfield = false;
	unit.Put(x, y);
}

// A locomotor that answers slot 40 as told and records the coordinates.
class Arriving : public FakeLocomotion
{
public:
	bool OPENYR_SYSTEM_CALL Is_Moving_Here(CoordStruct to) override
	{
		Asked.push_back(to);
		return Answer;
	}
	bool Answer = false;
	std::vector<CoordStruct> Asked;
};

// A path finder of its own, sized for the world: a side of 16 and the
// subzone counts the world's rebuild left.
AStarClass * NewFinder()
{
	AStarClass * const astar = new AStarClass; // leaked, as the executable's one
	astar->SetMapDimensions(Map().MapRect);
	astar->AllocateLevelTables();
	return astar;
}

// ---- the floods ---------------------------------------------------------

// The subzone of a cell on a level, as the world's rebuild numbered it.
unsigned SubzoneAt(int x, int y, int level)
{
	return static_cast<unsigned short>(world.SubEntry(x, y).word_0[level]);
}

// The questions without a source cell asked so far (the floods').
int FloodQuestions(Walker const & unit)
{
	int count = 0;
	for (Asked const & asked : unit.Questions) {
		count += asked.Source == nullptr ? 1 : 0;
	}
	return count;
}

// The first of them.
Asked const * FirstFloodQuestion(Walker const & unit)
{
	for (Asked const & asked : unit.Questions) {
		if (asked.Source == nullptr) {
			return &asked;
		}
	}
	return nullptr;
}

unsigned Key(unsigned a, unsigned b) { return a < b ? (a << 16 | b) : (b << 16 | a); }

bool HasPair(AStarClass const * astar, int level, unsigned a, unsigned b)
{
	DynamicVectorClass<unsigned int> const & blocked = astar->ZoneIndices[level];
	for (int i = 0; i < blocked.Count; ++i) {
		if (blocked.Items[i] == Key(a, b)) {
			return true;
		}
	}
	return false;
}

// ---- the tests --------------------------------------------------------

void Test_StepFace()
{
	Tidy();
	CellStruct result{};
	Check("step: east", Is(*AStarClass::StepFace(&result, Cell(5, 5), 2), 6, 5));
	Check("step: north-west", Is(*AStarClass::StepFace(&result, Cell(5, 5), 7), 4, 4));
	Check("step: a tunnel without a tube goes to 0,0", Is(*AStarClass::StepFace(&result, Cell(5, 5), 8), 0, 0));
	CellStruct const entrance = Cell(5, 5);
	TubeClass * const tube = new TubeClass(&entrance, 2); // kept in the array
	tube->ExitCell = Cell(9, 10);
	Check("step: the tube's index on the cell", world.At(5, 5).TubeIndex == TubeClass::Array.Count - 1);
	Check("step: through the tube", Is(*AStarClass::StepFace(&result, Cell(5, 5), 8), 9, 10));
	if constexpr (Fixes::Enabled) {
		// A facing past the eight reads past the offsets in the
		// executable (not run in the default build); FIX
		// AStarStepFaceBound moves nowhere.
		result = Cell(1, 1);
		Check("step: a facing past the eight moves nowhere (fixed)", Is(*AStarClass::StepFace(&result, Cell(5, 5), 9), 5, 5));
	}
	Tidy();
}

void Test_NewNode()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	astar->ResetSearch();
	CellClass ** const items = Map().Cells.Items;
	CellStruct const destination = Cell(8, 9);
	astar->StartLevel = 2;
	AStarPathQueueNode * const root = astar->NewNode(nullptr, &items[5 * 0x200 + 5], &destination, 7.0f);
	Check("node: the first of each buffer", root == &astar->PathQueueBuffer->Nodes[0]
		&& root->Node == &astar->PathNodeBuffer->Nodes[0] && astar->PathQueueBuffer->Count == 1
		&& astar->PathNodeBuffer->Count == 1);
	Check("node: the start at StartLevel, no parent", root->Node->Level == 2 && root->Node->Parent == nullptr
		&& root->Node->CellSlot == &items[5 * 0x200 + 5]);
	Check("node: the start costs 0, one deep", root->Cost == 0.0f && root->Depth == 1);
	Check("node: its score the distance left", root->Score == 5.0f);

	world.At(6, 5).Level = 1;
	AStarPathQueueNode * const next = astar->NewNode(root, &items[5 * 0x200 + 6], &destination, 1.5f);
	Check("node: the cell's level, the parent's node", next->Node->Level == 1 && next->Node->Parent == root->Node);
	Check("node: cost and depth added", next->Cost == 1.5f && next->Depth == 2);
	Check("node: the score (model: chopped sum with the game's sqrt)",
		next->Score == FPU::Chop_To_Float(FPU::Chop_Add(Math::sqrt(20.0), 1.5)));

	// A bridge cell reached from the ground three levels up: on its deck.
	world.At(7, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	astar->StartLevel = 3;
	AStarPathQueueNode * const ground = astar->NewNode(nullptr, &items[5 * 0x200 + 4], &destination, 0.0f);
	AStarPathQueueNode * const deck = astar->NewNode(ground, &items[5 * 0x200 + 7], &destination, 1.0f);
	Check("bridge: from the ground three up, the deck", deck->Node->Level == 4);
	// Five levels up: under the bridge.
	astar->StartLevel = 5;
	AStarPathQueueNode * const high = astar->NewNode(nullptr, &items[5 * 0x200 + 4], &destination, 0.0f);
	Check("bridge: from five up, the ground", astar->NewNode(high, &items[5 * 0x200 + 7], &destination, 1.0f)->Node->Level == 0);
	// From a bridge cell's deck onto the next bridge cell: the deck; from
	// under it: the ground.
	world.At(8, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("bridge: deck to deck", astar->NewNode(deck, &items[5 * 0x200 + 8], &destination, 1.0f)->Node->Level == 4);
	AStarPathQueueNode * const under = astar->NewNode(high, &items[5 * 0x200 + 7], &destination, 1.0f);
	Check("bridge: under to under", astar->NewNode(under, &items[5 * 0x200 + 8], &destination, 1.0f)->Node->Level == 0);

	if constexpr (Fixes::Enabled) {
		// A full queue buffer: the executable writes the entry over the
		// count and past the block (not run in the default build); FIX
		// AStarPathBufferFull gives no node.
		astar->PathQueueBuffer->Count = 0x10000;
		Check("node: none past the buffer (fixed)", astar->NewNode(root, &items[5 * 0x200 + 6], &destination, 1.0f) == nullptr);
		astar->PathQueueBuffer->Count = 0;
	}
	Tidy();
}

void Test_StepCost()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	CellClass ** const items = Map().Cells.Items;
	CellClass ** const from = &items[5 * 0x200 + 5];
	CellClass ** const east = &items[5 * 0x200 + 6];
	Walker unit;
	Prepare(unit, 5, 5);
	Check("cost: open", astar->StepCost(from, east, false, 0, &unit) == 1.0);
	Check("cost: 4 is 60", astar->StepCost(from, east, false, 4, &unit) == 60.0);
	Check("cost: 7 is 10,000", astar->StepCost(from, east, false, 7, &unit) == 10000.0);
	Check("cost: 1 is 1,000", astar->StepCost(from, east, false, 1, &unit) == 1000.0);
	astar->FindMode = 1;
	Check("moving block: mode 1, 4", astar->StepCost(from, east, false, 2, &unit) == 4.0);
	astar->FindMode = 2;
	Check("moving block: mode 2, 1,000", astar->StepCost(from, east, false, 2, &unit) == 1000.0);
	astar->FindMode = 0;
	Check("moving block: nobody there, 1", astar->StepCost(from, east, false, 2, &unit) == 1.0);

	// Something that is not a foot.
	FakeObject thing;
	world.At(6, 5).FirstObject = &thing;
	Check("moving block: not a foot, 4", astar->StepCost(from, east, false, 2, &unit) == 4.0);
	Check("moving block: the bridge's deck is empty", astar->StepCost(from, east, true, 2, &unit) == 1.0);

	// A unit standing there with no path keeps the cost.
	Walker a;
	Prepare(a, 6, 5);
	a.SpeedPercentage = 0.0;
	a.PathDirections[0] = -1;
	world.At(6, 5).FirstObject = &a;
	Check("moving block: stopped, no path, 1", astar->StepCost(from, east, false, 2, &unit) == 1.0);
	// Its path east leads to an empty cell.
	a.PathDirections[0] = 2;
	Check("moving block: its path to an empty cell, 1", astar->StepCost(from, east, false, 2, &unit) == 1.0);
	// The one there faces back: round and round, ten cells, 4.
	Walker b;
	Prepare(b, 7, 5);
	b.SpeedPercentage = 0.0;
	b.PathDirections[0] = 6;
	world.At(7, 5).FirstObject = &b;
	Check("moving block: a ring, 4", astar->StepCost(from, east, false, 2, &unit) == 4.0);
	// Moving south (its facing, not its path): an empty cell.
	a.SpeedPercentage = 0.5;
	a.PrimaryFacing.SetCurrent(DirStruct{0x8000, 0});
	Check("moving block: moving south to an empty cell, 1", astar->StepCost(from, east, false, 2, &unit) == 1.0);
	world.At(6, 5).FirstObject = nullptr;
	world.At(7, 5).FirstObject = nullptr;

	// Marked as on another's path: four times.
	world.At(6, 5).Flags = static_cast<unsigned>(CellFlag::Tube);
	Check("planned: four times", astar->StepCost(from, east, false, 4, &unit) == 240.0);
	world.At(6, 5).Flags = 0;

	// Bridge directions, stepping north from 6,6 onto 6,5: the sides are
	// 4,5 and 7,5 (0x7E3710: -2 and +1 entries).
	CellClass ** const south = &items[6 * 0x200 + 6];
	astar->FindBridgeDir = true;
	Check("bridge dir: only on the deck", astar->StepCost(south, east, false, 0, &unit) == 1.0);
	Check("bridge dir: no bridge beside, ten times", astar->StepCost(south, east, true, 0, &unit) == 10.0);
	world.At(4, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("bridge dir: one side, as is", astar->StepCost(south, east, true, 0, &unit) == 1.0);
	world.At(7, 5).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("bridge dir: both sides, twice", astar->StepCost(south, east, true, 4, &unit) == 120.0);
	// Turned (BridgeDir on the cell): 0x7E3730, the cell itself both ways
	// for a step north.
	world.At(6, 5).Flags = static_cast<unsigned>(CellFlag::BridgeDir);
	Check("bridge dir: turned, the cell itself no bridge", astar->StepCost(south, east, true, 0, &unit) == 10.0);
	world.At(6, 5).Flags = static_cast<unsigned>(CellFlag::BridgeDir) | static_cast<unsigned>(CellFlag::BridgeHead);
	Check("bridge dir: turned, the cell itself a bridge", astar->StepCost(south, east, true, 0, &unit) == 2.0);
	astar->FindBridgeDir = false;
	Tidy();
}

void Test_BuildPath()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	astar->ResetSearch();
	CellClass ** const items = Map().Cells.Items;
	CellStruct const destination = Cell(10, 9);
	astar->StartLevel = 0;
	world.At(4, 8).Level = 1;
	AStarPathQueueNode * node = astar->NewNode(nullptr, &items[8 * 0x200 + 3], &destination, 0.0f);
	node = astar->NewNode(node, &items[8 * 0x200 + 4], &destination, 1.0f);
	node = astar->NewNode(node, &items[7 * 0x200 + 5], &destination, 1.0f);
	node = astar->NewNode(node, &items[9 * 0x200 + 9], &destination, 1.0f); // through a tunnel
	node = astar->NewNode(node, &items[9 * 0x200 + 10], &destination, 1.0f);
	int directions[8] = {9, 9, 9, 9, 9, 9, 9, 9};
	PathFinderData * const path = astar->BuildPath(node, directions);
	Check("build: the facings, 8 for the jump, -1 behind", directions[0] == 2 && directions[1] == 1 && directions[2] == 8
		&& directions[3] == 2 && directions[4] == -1 && directions[5] == 9);
	Check("build: the levels of all cells but the last", path->Levels == AStarClass::PathLevels
		&& AStarClass::PathLevels[0] == 0 && AStarClass::PathLevels[1] == 1 && AStarClass::PathLevels[2] == 0
		&& AStarClass::PathLevels[3] == 0);
	Check("build: start, length, buffer", Is(path->StartCell, 3, 8) && path->PathLength == 5 && path->Directions == directions);
	Check("build: the distance is the last score truncated", path->TotalDistance == 4 && path->unknown_int_10 == 0
		&& Is(path->unknown_cellstruct_18, 0, 0));
	// One shared answer.
	AStarPathQueueNode * const lone = astar->NewNode(nullptr, &items[9 * 0x200 + 10], &destination, 0.0f);
	Check("build: the same object", astar->BuildPath(lone, directions) == path);
	Check("build: a path of one, distance at least 1", path->TotalDistance == 1 && path->PathLength == 1
		&& directions[0] == -1 && Is(path->StartCell, 10, 9));
	Tidy();
}

void Test_FindArrivingFoot()
{
	Tidy();
	Check("arriving: none", AStarClass::FindArrivingFoot(&world.At(5, 5).MapCoords, 0) == nullptr);
	Walker a;
	Walker b;
	Walker c;
	Arriving engineA;
	Arriving engineB;
	a.Locomotor = &engineA;
	b.Locomotor = &engineB;
	engineA.Answer = true;
	engineB.Answer = true;
	// a south-west of the cell, b north-east: by rows from the north, b
	// first; c (no locomotor) before it in b's cell is passed over.
	world.At(4, 6).FirstObject = &a;
	world.At(6, 4).FirstObject = &c;
	c.NextObject = &b;
	Check("arriving: the first by rows", AStarClass::FindArrivingFoot(&world.At(5, 5).MapCoords, 2) == &b);
	CoordStruct const asked = engineB.Asked.back();
	Check("arriving: asked for the cell's centre at the level's height", asked.X == 5 * 256 + 128
		&& asked.Y == 5 * 256 + 128 && asked.Z == InitialValues::g_89c2d8 * 2);
	engineB.Answer = false;
	Check("arriving: the next one moving there", AStarClass::FindArrivingFoot(&world.At(5, 5).MapCoords, 2) == &a);
	// Not a foot: passed over.
	FakeObject thing;
	thing.NextObject = &a;
	world.At(4, 6).FirstObject = &thing;
	Check("arriving: past something that is not a foot", AStarClass::FindArrivingFoot(&world.At(5, 5).MapCoords, 0) == &a);
	// On a bridge cell more than two levels from `level`: its deck.
	world.At(4, 6).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("arriving: a bridge cell's deck is empty", AStarClass::FindArrivingFoot(&world.At(5, 5).MapCoords, 4) == nullptr);
	world.At(4, 6).AltObject = &a;
	Check("arriving: on the deck", AStarClass::FindArrivingFoot(&world.At(5, 5).MapCoords, 4) == &a);
	Check("arriving: two levels away, the ground", AStarClass::FindArrivingFoot(&world.At(5, 5).MapCoords, 2) == &a
		&& world.At(4, 6).FirstObject == &thing);
	c.NextObject = nullptr;
	thing.NextObject = nullptr;
	a.Locomotor = nullptr;
	b.Locomotor = nullptr;
	Tidy();
}

void Test_MarkPlannedPaths()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker foot;
	Prepare(foot, 5, 5); // facing north: the cell ahead is 5,4
	fastType->Speed = 6;
	slowType->Speed = 4;
	Walker ahead;
	Prepare(ahead, 5, 4);
	ahead.Type = slowType;
	ahead.PathDirections[0] = 2;
	ahead.PathDirections[1] = 2;
	ahead.PathDirections[2] = -1;
	world.At(5, 4).FirstObject = &ahead;
	world.At(5, 4).OccupationFlags = 0x20;  // toggled twice: off
	world.At(5, 5).OccupationFlags = 0x20;  // foot's own: left
	world.At(3, 2).OccupationFlags = 0x40;  // toggled
	world.At(7, 6).OccupationFlags = 0x100; // nothing in the low byte
	world.At(8, 4).OccupationFlags = 0x20;  // outside the five by five

	astar->FindMode = 1;
	astar->MarkPlannedPaths(&foot);
	Check("planned: the slower unit's path marked", HasTube(6, 4) && HasTube(7, 4) && !HasTube(8, 4));
	Check("planned: the occupied cells around, the cell ahead twice", HasTube(3, 2) && !HasTube(5, 4) && !HasTube(5, 5)
		&& !HasTube(7, 6));
	Check("planned: the mode kept", astar->FindMode == 1);
	astar->MarkPlannedPaths(&foot);
	Check("planned: a second run undoes it", !HasTube(6, 4) && !HasTube(7, 4) && !HasTube(3, 2) && !HasTube(5, 4));

	// Mode 1, the same type: nothing followed, the mode drops to 0.
	ahead.Type = fastType;
	astar->MarkPlannedPaths(&foot);
	Check("planned: none slower, mode 0, nothing marked", astar->FindMode == 0 && !HasTube(6, 4) && !HasTube(3, 2)
		&& !HasTube(5, 4));
	// Mode 2 follows it all the same.
	astar->FindMode = 2;
	astar->MarkPlannedPaths(&foot);
	Check("planned: mode 2, any type", HasTube(6, 4) && HasTube(7, 4) && HasTube(3, 2));
	astar->MarkPlannedPaths(&foot);
	// A path of one facing is no plan; in mode 2 the cells are toggled.
	ahead.PathDirections[1] = -1;
	astar->MarkPlannedPaths(&foot);
	Check("planned: one facing is no plan", !HasTube(6, 4) && HasTube(3, 2));
	astar->MarkPlannedPaths(&foot);
	ahead.PathDirections[1] = 2;

	// Nothing in the cell ahead: a foot arriving there is looked for.
	world.At(5, 4).FirstObject = nullptr;
	Arriving engine;
	engine.Answer = true;
	ahead.Locomotor = &engine;
	Prepare(ahead, 6, 3);
	ahead.Type = slowType;
	world.At(6, 3).FirstObject = &ahead;
	astar->FindMode = 1;
	astar->MarkPlannedPaths(&foot);
	Check("planned: the one arriving followed", HasTube(7, 3) && HasTube(8, 3) && astar->FindMode == 1);
	astar->MarkPlannedPaths(&foot);
	ahead.Locomotor = nullptr;

	// Without CanFindPath nothing.
	astar->CanFindPath = false;
	astar->MarkPlannedPaths(&foot);
	Check("planned: CanFindPath clear", !HasTube(7, 3) && !HasTube(3, 2));
	Tidy();
}

// A path by hand: its facings (then -1) from `start`, levels 0.
struct Path
{
	Path(int x, int y, std::initializer_list<int> faces)
	{
		int i = 0;
		for (int face : faces) {
			Directions[i++] = face;
		}
		Directions[i] = -1;
		for (int j = i + 1; j < 32; ++j) {
			Directions[j] = 9;
		}
		Data.StartCell = Cell(x, y);
		Data.PathLength = i + 1;
		Data.Directions = Directions;
		Data.Levels = Levels;
	}
	bool Has(std::initializer_list<int> faces) const
	{
		int i = 0;
		for (int face : faces) {
			if (Directions[i++] != face) {
				return false;
			}
		}
		return true;
	}
	int Directions[32];
	int Levels[32] = {};
	PathFinderData Data{};
};

void Test_CutCorners()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker unit;
	Prepare(unit, 5, 8);

	// North-east twice, south-east twice: east four times.
	Path zigzag(5, 8, {1, 1, 3, 3});
	astar->CutCorners(&zigzag.Data, &unit);
	Check("corners: cut to the cardinal", zigzag.Has({2, 2, 2, 2, -1}) && zigzag.Data.PathLength == 5);
	Check("corners: the cells along the cardinal asked, facing east", unit.Questions.size() == 4
		&& Is(unit.Questions[0].At, 6, 8) && Is(unit.Questions[3].At, 9, 8) && unit.Questions[0].Facing == 2
		&& unit.Questions[0].Source == nullptr && unit.Questions[0].Alt);

	// 7,8 blocked: the corner is cut one step later.
	unit.Blocked[8][7] = 7;
	unit.Questions.clear();
	Path later(5, 8, {1, 1, 3, 3});
	astar->CutCorners(&later.Data, &unit);
	Check("corners: a narrower cut", later.Has({1, 2, 2, 3, -1}));
	Check("corners: the second row from 6,7", unit.Questions.size() == 4 && Is(unit.Questions[2].At, 7, 7)
		&& Is(unit.Questions[3].At, 8, 7));
	unit.Blocked[8][7] = 0;

	// Turned the other way (north-west then north-east): north.
	Path north(8, 8, {7, 7, 1, 1});
	astar->CutCorners(&north.Data, &unit);
	Check("corners: 7 and 1 make 0", north.Has({0, 0, 0, 0, -1}));

	// Cardinal runs and a 45 degree turn are left alone.
	Path plain(5, 8, {2, 2, 1, 1, 0});
	astar->CutCorners(&plain.Data, &unit);
	Check("corners: nothing to cut", plain.Has({2, 2, 1, 1, 0, -1}));
	Tidy();
}

void Test_CutCorner()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker unit;
	Prepare(unit, 5, 8);
	unit.ThreatAvoidanceCoefficient = 1.0;

	// QUIRK: the threat is read at the row's first cell. A threat in the
	// block of 8..11 / 8..11 (where the cut runs) blocks nothing ...
	house->ThreatPosedEstimates[8 / 4 + 1][8 / 4 + 1] = 5;
	int faces[4] = {1, 1, 3, 3};
	int levels[4] = {};
	CellStruct anchor = Cell(5, 8);
	Check("corner: cut with the threat ahead", astar->CutCorner(&unit, faces, levels, 2, 2, &anchor) == 0
		&& faces[0] == 2 && faces[3] == 2 && Is(anchor, 5, 8));
	// ... one at the row's cell blocks that width: the row 5,8 (block
	// 3,2) for the width of 2; the narrower cut from the row 6,7 (block
	// 2,2) goes through.
	house->ThreatPosedEstimates[8 / 4 + 1][8 / 4 + 1] = 0;
	house->ThreatPosedEstimates[8 / 4 + 1][5 / 4 + 1] = 1;
	int narrower[4] = {1, 1, 3, 3};
	anchor = Cell(5, 8);
	Check("corner: the threat at the first row, the narrower cut",
		astar->CutCorner(&unit, narrower, levels, 2, 2, &anchor) == 1 && narrower[0] == 1 && narrower[1] == 2
			&& narrower[2] == 2 && narrower[3] == 3 && Is(anchor, 6, 7));
	// Both rows threatened: the first run kept.
	house->ThreatPosedEstimates[7 / 4 + 1][6 / 4 + 1] = 1;
	int kept[4] = {1, 1, 3, 3};
	anchor = Cell(5, 8);
	int const runs = astar->CutCorner(&unit, kept, levels, 2, 2, &anchor);
	house->ThreatPosedEstimates[8 / 4 + 1][5 / 4 + 1] = 0;
	house->ThreatPosedEstimates[7 / 4 + 1][6 / 4 + 1] = 0;
	Check("corner: the threat at every row, the first run kept", runs == 2 && kept[0] == 1 && kept[1] == 1
		&& kept[2] == 3 && Is(anchor, 7, 6));

	// A longer first run: the row starts two steps on.
	int longer[5] = {3, 3, 3, 1, 1};
	anchor = Cell(3, 5);
	unit.Questions.clear();
	Check("corner: the run longer than the turn", astar->CutCorner(&unit, longer, levels, 3, 2, &anchor) == 1
		&& longer[0] == 3 && longer[1] == 2 && longer[4] == 2 && Is(anchor, 4, 6));
	Check("corner: the first cell asked", !unit.Questions.empty() && Is(unit.Questions[0].At, 5, 6));

	// Through a tunnel: both runs taken.
	int tunnel[3] = {8, 3, 3};
	anchor = Cell(5, 5);
	Check("corner: a tunnel step", astar->CutCorner(&unit, tunnel, levels, 1, 2, &anchor) == 3 && Is(anchor, 2, 2));
	Tidy();
}

void Test_StraightenPath()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker unit;
	Prepare(unit, 5, 5);

	// East, south, west: south.
	Path back(5, 5, {2, 4, 6});
	astar->StraightenPath(&back.Data, &unit);
	Check("straighten: one step south", back.Has({4, -1, -1, -1, -1}) && back.Directions[5] == 9
		&& back.Data.PathLength == 2);

	// The straight south blocked: the second try (south-east first) is not
	// either, the diagonal leg alone stays.
	unit.Blocked[6][5] = 7;
	Path blocked(5, 5, {2, 4, 6});
	astar->StraightenPath(&blocked.Data, &unit);
	Check("straighten: blocked, the first stretch only", blocked.Has({3, 6, -1, -1, -1}) && blocked.Data.PathLength == 3);
	unit.Blocked[6][5] = 0;

	// A straight path is left as it is.
	Path straight(5, 5, {2, 2, 2});
	astar->StraightenPath(&straight.Data, &unit);
	Check("straighten: straight", straight.Has({2, 2, 2, -1, -1}) && straight.Directions[5] == 9
		&& straight.Data.PathLength == 4);

	// -2s are dropped.
	Path marked(5, 5, {2, -2, 2});
	astar->StraightenPath(&marked.Data, &unit);
	Check("straighten: -2 dropped", marked.Has({2, 2, -1, -1, -1}) && marked.Data.PathLength == 3);
	Tidy();
}

void Test_FindBend()
{
	AStarClass * const astar = NewFinder();
	// Back from the last: west twice (growing), east (shrinking), west
	// (no growth), west again (growth after the shrink): the bend is the
	// facing after it, the cell before that step.
	int const faces[5] = {2, 2, 6, 2, 2};
	int bend = -5;
	CellStruct cell = Cell(10, 5);
	astar->FindBend(faces, 4, 0, &bend, &cell);
	Check("bend: after a shrink, growth", bend == 1 && Is(cell, 8, 5));
	// Never growing again: the start, the cell reached there.
	int const steady[4] = {2, 6, 2, 2};
	cell = Cell(10, 5);
	astar->FindBend(steady, 3, 0, &bend, &cell);
	Check("bend: none, the start", bend == 0 && Is(cell, 8, 5));
	// -2 skipped; an index below the start answers the start at once.
	int const marked[3] = {2, -2, 2};
	cell = Cell(10, 5);
	astar->FindBend(marked, 2, 0, &bend, &cell);
	Check("bend: -2 skipped", bend == 0 && Is(cell, 8, 5));
	cell = Cell(10, 5);
	astar->FindBend(marked, 0, 1, &bend, &cell);
	Check("bend: nothing to walk", bend == 1 && Is(cell, 10, 5));
}

void Test_TryStraightLine()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker unit;
	Prepare(unit, 5, 5);
	CellStruct const from = Cell(5, 5);

	// Two east, one south: south-east then east.
	int faces[4] = {9, 9, 9, 9};
	CellStruct delta = Cell(2, 1);
	Check("line: the diagonal first", astar->TryStraightLine(faces, 4, &from, &delta, &unit, 0, false)
		&& faces[0] == 3 && faces[1] == 2 && faces[2] == -2 && faces[3] == -2);
	// 6,6 blocked: east then south-east.
	unit.Blocked[6][6] = 7;
	int swapped[3] = {9, 9, 9};
	Check("line: the straight leg first", astar->TryStraightLine(swapped, 3, &from, &delta, &unit, 0, false)
		&& swapped[0] == 2 && swapped[1] == 3 && swapped[2] == -2);
	// 6,5 blocked too: no line, the facings untouched.
	unit.Blocked[5][6] = 7;
	int none[2] = {9, 9};
	Check("line: none", !astar->TryStraightLine(none, 2, &from, &delta, &unit, 0, false) && none[0] == 9 && none[1] == 9);
	unit.Blocked[6][6] = 0;
	unit.Blocked[5][6] = 0;

	// Straight north-west and west.
	int west[2] = {9, 9};
	delta = Cell(-2, -1);
	Check("line: north-west, west", astar->TryStraightLine(west, 2, &from, &delta, &unit, 0, false) && west[0] == 7
		&& west[1] == 6);

	// Threats: a unit that avoids them, one threatened cell on the way.
	unit.ThreatAvoidanceCoefficient = 1.0;
	house->ThreatPosedEstimates[5 / 4 + 1][6 / 4 + 1] = 1;
	delta = Cell(2, 0);
	int east[2] = {9, 9};
	Check("line: a threat refused", !astar->TryStraightLine(east, 2, &from, &delta, &unit, 0, false) && east[0] == 9);
	Check("line: a threat tolerated", astar->TryStraightLine(east, 2, &from, &delta, &unit, 0, true) && east[0] == 2
		&& east[1] == 2);
	// Below 0.01 it is no threat.
	unit.ThreatAvoidanceCoefficient = 0.009;
	Check("line: a threat too small", astar->TryStraightLine(east, 2, &from, &delta, &unit, 0, false));
	house->ThreatPosedEstimates[5 / 4 + 1][6 / 4 + 1] = 0;
	unit.ThreatAvoidanceCoefficient = 0.0;
	Tidy();
}

void Test_Connections()
{
	AStarClass * const astar = NewFinder();
	// Subzones 7 and 9 of level 0 share 11 and 12 as neighbours.
	SubzoneTrackingStruct zones[13];
	zones[9].SubzoneConnections.AddItem(SubzoneConnectionStruct{7, 0});
	zones[9].SubzoneConnections.AddItem(SubzoneConnectionStruct{11, 0});
	zones[9].SubzoneConnections.AddItem(SubzoneConnectionStruct{12, 0});
	zones[7].SubzoneConnections.AddItem(SubzoneConnectionStruct{12, 0});
	zones[7].SubzoneConnections.AddItem(SubzoneConnectionStruct{3, 0});
	zones[7].SubzoneConnections.AddItem(SubzoneConnectionStruct{11, 0});
	LentArray<SubzoneTrackingStruct> lent(Map().SubzoneTracking[0], zones, 13);

	astar->PassabilityCounts[0] = 1;
	astar->IsSearching = true;
	astar->BlockConnectionsAt(5, 0);
	Check("block at: a path of one stops the search", !astar->IsSearching && astar->ZoneIndices[0].Count == 0);
	astar->PassabilityData[0] = 5;
	astar->PassabilityData[1] = 7;
	astar->PassabilityData[2] = 9;
	astar->PassabilityCounts[0] = 3;
	astar->IsSearching = true;
	astar->BlockConnectionsAt(4, 0);
	Check("block at: not on the path stops the search", !astar->IsSearching && astar->ZoneIndices[0].Count == 0);
	astar->IsSearching = true;
	astar->BlockConnectionsAt(7, 0);
	DynamicVectorClass<unsigned int> const & blocked = astar->ZoneIndices[0];
	Check("block at: the step out, then the shared neighbours from the last", astar->IsSearching && blocked.Count == 3
		&& blocked.Items[0] == Key(7, 9) && blocked.Items[1] == Key(7, 12) && blocked.Items[2] == Key(7, 11));
	astar->ZoneIndices[0].Clear();
	astar->BlockConnectionsAt(9, 0);
	Check("block at: the last subzone, the step into it", blocked.Count == 3 && blocked.Items[0] == Key(7, 9));
	Check("blocked: either order", astar->IsConnectionBlocked(9, 7, 0) && astar->IsConnectionBlocked(7, 12, 0)
		&& !astar->IsConnectionBlocked(7, 3, 0) && !astar->IsConnectionBlocked(7, 9, 1));
	astar->ZoneIndices[0].Clear();
	astar->BlockConnection(3, 3, 1);
	astar->BlockConnection(9, 4, 1);
	Check("block: one subzone nothing, a pair packed", astar->ZoneIndices[1].Count == 1
		&& astar->ZoneIndices[1].Items[0] == (4u << 16 | 9u));
	astar->ZoneIndices[1].Clear();
}

void Test_BlockFailedConnections()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker unit;
	Prepare(unit, 5, 5);

	// A wall at x 8 the zones know nothing of. From 6,7 the flood reaches
	// every cell of the subzone on each level (no block of 6,7 reaches x 8:
	// level 0's is 6..7 / 6..7, level 1's 4..7 / 4..7, level 2's 1..7 /
	// 1..7), meets every subzone around it but those past the wall, and
	// finds nothing split (the probes 6,8, 8,10 and 12,14 are in other
	// subzones). Each subzone past the wall is blocked from the cell's:
	// on level 0 the blocks 8..9 / 4..5, 6..7, 8..9; on level 1 8..11 /
	// 0..3, 4..7, 8..11; on level 2 8..14 / 1..7 and 8..14.
	for (int y = 1; y < World::Side - 1; ++y) {
		unit.Blocked[y][8] = 7;
	}
	astar->CellStructBuffer = Cell(6, 7);
	astar->IsSearching = true;
	astar->BlockFailedConnections(&unit);
	unsigned const s0 = SubzoneAt(6, 7, 0);
	unsigned const s1 = SubzoneAt(6, 7, 1);
	unsigned const s2 = SubzoneAt(6, 7, 2);
	Check("failed: level 0, the three past the wall", astar->ZoneIndices[0].Count == 3
		&& HasPair(astar, 0, SubzoneAt(8, 5, 0), s0) && HasPair(astar, 0, SubzoneAt(8, 7, 0), s0)
		&& HasPair(astar, 0, SubzoneAt(8, 9, 0), s0));
	Check("failed: level 1, the three past the wall", astar->ZoneIndices[1].Count == 3
		&& HasPair(astar, 1, SubzoneAt(8, 3, 1), s1) && HasPair(astar, 1, SubzoneAt(8, 7, 1), s1)
		&& HasPair(astar, 1, SubzoneAt(8, 11, 1), s1));
	Check("failed: level 2, the two past the wall", astar->ZoneIndices[2].Count == 2
		&& HasPair(astar, 2, SubzoneAt(8, 7, 2), s2) && HasPair(astar, 2, SubzoneAt(8, 8, 2), s2));
	Check("failed: the flood asked at the cell reached first, north, its level, no source", unit.Questions.size() > 0
		&& Is(unit.Questions[0].At, 6, 6) && unit.Questions[0].Facing == 0 && unit.Questions[0].Level == 0
		&& unit.Questions[0].Source == nullptr && unit.Questions[0].Alt);
	Check("failed: the search goes on", astar->IsSearching);

	// 7,7 blocked alone, from 6,6: level 0's probe is 6,6 itself, in the
	// subzone, and 7,7 is never reached: true, so the connections at the
	// subzone are blocked along level 0's path instead (a path of one: the
	// search stops). Levels 1 and 2 (probes 8,8 and 12,12, in other
	// subzones) answer false; the subzone diagonally past 7,7 is met only
	// from it and is blocked from the cell's.
	for (int level = 0; level < 3; ++level) {
		astar->ZoneIndices[level].Clear();
	}
	for (int y = 1; y < World::Side - 1; ++y) {
		unit.Blocked[y][8] = 0;
	}
	unit.Blocked[7][7] = 7;
	astar->CellStructBuffer = Cell(6, 6);
	astar->PassabilityCounts[0] = 1;
	astar->IsSearching = true;
	astar->BlockFailedConnections(&unit);
	Check("failed: a subzone not all reached, nothing blocked on its level, the search stopped",
		astar->ZoneIndices[0].Count == 0 && !astar->IsSearching);
	Check("failed: levels 1 and 2, the subzone past 7,7", astar->ZoneIndices[1].Count == 1
		&& HasPair(astar, 1, SubzoneAt(8, 8, 1), SubzoneAt(6, 6, 1)) && astar->ZoneIndices[2].Count == 1
		&& HasPair(astar, 2, SubzoneAt(8, 8, 2), SubzoneAt(6, 6, 2)));
	astar->PassabilityCounts[0] = 0;
	for (int level = 0; level < 3; ++level) {
		astar->ZoneIndices[level].Clear();
	}
	Tidy();
}

void Test_FindPathRegular()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker unit;
	Prepare(unit, 3, 8);
	int directions[64];
	CellStruct start = Cell(3, 8);
	CellStruct end = Cell(8, 8);

	// Open ground: straight east.
	astar->ResetSearch();
	PathFinderData * path = astar->FindPathRegular(&start, &end, &unit, directions, -1, false);
	Check("regular: found", path != nullptr);
	Check("regular: east five times", path != nullptr && path->PathLength == 6 && directions[0] == 2 && directions[4] == 2
		&& directions[5] == -1 && directions[6] == -1 && Is(path->StartCell, 3, 8) && path->TotalDistance == 5);
	Check("regular: the levels set", astar->StartLevel == 0 && astar->EndLevel == 0 && astar->FinderSpeedType == fastType->SpeedType);
	Check("regular: the first question from the start, north, its level, the start as source",
		!unit.Questions.empty() && Is(unit.Questions[0].At, 3, 7) && unit.Questions[0].Facing == 0
		&& unit.Questions[0].Level == 0 && unit.Questions[0].Source == &world.At(3, 8) && unit.Questions[0].Alt);

	// 5,8 blocked: round it by the north (the cheaper tie-break), traced by
	// hand: 3,8 4,8 4,7 4,9 5,7 6,8 7,8 8,8 taken in that order.
	unit.Blocked[8][5] = 7;
	astar->ResetSearch();
	path = astar->FindPathRegular(&start, &end, &unit, directions, -1, false);
	Check("regular: round the block", path != nullptr && path->PathLength == 6 && directions[0] == 2 && directions[1] == 1
		&& directions[2] == 3 && directions[3] == 2 && directions[4] == 2 && directions[5] == -1);
	unit.Blocked[8][5] = 0;

	// The end blocked: the path stops next to it.
	unit.Blocked[8][8] = 7;
	astar->ResetSearch();
	path = astar->FindPathRegular(&start, &end, &unit, directions, -1, false);
	Check("regular: next to a blocked end", path != nullptr && path->PathLength == 5 && directions[3] == 2
		&& directions[4] == -1 && path->TotalDistance == 5);
	unit.Blocked[8][8] = 0;

	// The step limit reached: none.
	astar->ResetSearch();
	Check("regular: the limit", astar->FindPathRegular(&start, &end, &unit, directions, 3, false) == nullptr);
	astar->ResetSearch();
	Check("regular: a limit of 0", astar->FindPathRegular(&start, &end, &unit, directions, 0, false) == nullptr);

	// The start is the end: none, after the bookkeeping.
	astar->ResetSearch();
	astar->PathLength = 9;
	Check("regular: start is end", astar->FindPathRegular(&start, &start, &unit, directions, -1, false) == nullptr
		&& astar->PathLength == 0 && Is(astar->CellStructBuffer, 3, 8) && astar->PathQueueBuffer->Count == 1);

	// Walled in: the queue runs dry.
	for (int y = 1; y < World::Side - 1; ++y) {
		unit.Blocked[y][6] = 7;
	}
	astar->ResetSearch();
	Check("regular: no way through", astar->FindPathRegular(&start, &end, &unit, directions, -1, false) == nullptr);
	for (int y = 1; y < World::Side - 1; ++y) {
		unit.Blocked[y][6] = 0;
	}

	// On a bridge: the start on the deck.
	unit.OnBridge = true;
	unit.Questions.clear();
	astar->ResetSearch();
	path = astar->FindPathRegular(&start, &end, &unit, directions, -1, false);
	Check("regular: from a bridge's deck, the first cells asked at its level", path != nullptr
		&& !unit.Questions.empty() && unit.Questions[0].Level == 4 && unit.Questions.back().Level == 0);
	Check("regular: the deck the path's first level, the ground the last", AStarClass::PathLevels[0] == 4
		&& astar->StartLevel == 0);
	unit.OnBridge = false;

	// FindMode 1 with nobody ahead: back to 0, nothing marked.
	astar->FindMode = 1;
	astar->ResetSearch();
	path = astar->FindPathRegular(&start, &end, &unit, directions, -1, false);
	Check("regular: mode 1 with nobody to follow", path != nullptr && astar->FindMode == 0 && !HasTube(3, 7));
	Tidy();
}

// The subzone graph of the world as the zone-level search needs it: each
// subzone's parent the subzone a level up that holds its cells (the world's
// rebuild leaves the parents 0), and every link of levels 0 and 1 flagged
// (0.001 dearer) but those of the path 34 35 36 37 on level 0 and 9 10 11
// on level 1, which makes that the one cheapest zone path from 3,8 to 8,8.
// Level 0's subzones are blocks of 2 x 2 cells (34 is 2..3 / 8..9), level
// 1's of 4 x 4 and level 2's of 7 x 7 (3 is 1..7 / 8..14, 4 is 8..14 /
// 8..14), all of the passable type.
struct ZoneGraph
{
	ZoneGraph()
	{
		for (int level = 0; level < 3; ++level) {
			DynamicVectorClass<SubzoneTrackingStruct> & zones = Map().SubzoneTracking[level];
			for (int i = 0; i < zones.Count; ++i) {
				Parents[level].push_back(zones.Items[i].unknown_word_18);
				for (int j = 0; j < zones.Items[i].SubzoneConnections.Count; ++j) {
					Flags[level].push_back(zones.Items[i].SubzoneConnections.Items[j].unknown_byte_4);
				}
			}
		}
		for (int y = 1; y < World::Side - 1; ++y) {
			for (int x = 1; x < World::Side - 1; ++x) {
				LevelAndPassabilityStruct2 const & entry = world.SubEntry(x, y);
				for (int level = 0; level < 2; ++level) {
					Map().SubzoneTracking[level].Items[entry.word_0[level]].unknown_word_18 =
						static_cast<unsigned short>(entry.word_0[level + 1]);
				}
			}
		}
		unsigned const kept[2][3][2] = {{{34, 35}, {35, 36}, {36, 37}}, {{9, 10}, {10, 11}, {0, 0}}};
		for (int level = 0; level < 2; ++level) {
			DynamicVectorClass<SubzoneTrackingStruct> & zones = Map().SubzoneTracking[level];
			for (int i = 0; i < zones.Count; ++i) {
				DynamicVectorClass<SubzoneConnectionStruct> & links = zones.Items[i].SubzoneConnections;
				for (int j = 0; j < links.Count; ++j) {
					bool cheap = false;
					for (auto const & pair : kept[level]) {
						cheap = cheap || (pair[0] == static_cast<unsigned>(i) && pair[1] == links.Items[j].unknown_dword_0);
					}
					links.Items[j].unknown_byte_4 = cheap ? 0 : 1;
				}
			}
		}
	}
	~ZoneGraph()
	{
		for (int level = 0; level < 3; ++level) {
			DynamicVectorClass<SubzoneTrackingStruct> & zones = Map().SubzoneTracking[level];
			std::size_t flag = 0;
			for (int i = 0; i < zones.Count; ++i) {
				zones.Items[i].unknown_word_18 = Parents[level][static_cast<std::size_t>(i)];
				for (int j = 0; j < zones.Items[i].SubzoneConnections.Count; ++j) {
					zones.Items[i].SubzoneConnections.Items[j].unknown_byte_4 = Flags[level][flag++];
				}
			}
		}
	}
	std::vector<unsigned short> Parents[3];
	std::vector<unsigned char> Flags[3];
};

bool ZonePath(AStarClass const * astar, int level, std::initializer_list<unsigned> subzones)
{
	int i = 0;
	for (unsigned subzone : subzones) {
		if (astar->PassabilityData[level * 500 + i] != subzone) {
			return false;
		}
		++i;
	}
	return astar->PassabilityCounts[level] == i;
}

// Every cell asked about inside x 2..9, y 8..9 (the cells of level 0's
// subzones 34 to 37).
bool AskedInsideZonePath(Walker const & unit)
{
	for (Asked const & asked : unit.Questions) {
		if (asked.At.X < 2 || asked.At.X > 9 || asked.At.Y < 8 || asked.At.Y > 9) {
			return false;
		}
	}
	return !unit.Questions.empty();
}

void Test_FindPath()
{
	Tidy();
	AStarClass * const astar = NewFinder();
	Walker unit;
	Prepare(unit, 3, 8);
	int directions[64];
	CellStruct start = Cell(3, 8);
	CellStruct end = Cell(8, 8);
	ZoneGraph graph;

	// Off the playfield: the cell-level search alone (it asks about 3,7
	// first); the blocked lists are emptied first.
	astar->ZoneIndices[1].AddItem(5);
	astar->FindMode = 2;
	PathFinderData * path = astar->FindPath(&start, &end, &unit, directions, -1, static_cast<MovementZone>(-1), 0);
	Check("find: off the playfield, found", path != nullptr && path->PathLength == 6 && directions[0] == 2
		&& directions[4] == 2 && directions[5] == -1);
	Check("find: the lists emptied, the mode set, no zone path", astar->ZoneIndices[1].Count == 0 && astar->FindMode == 0
		&& astar->PassabilityCounts[0] == 0 && astar->PassabilityCounts[2] == 0);
	Check("find: off the playfield, the cells outside asked", !AskedInsideZonePath(unit) && Is(unit.Questions[0].At, 3, 7));

	// On the playfield: the zone-level search first, then the cells of
	// level 0's zone path alone.
	unit.IsInPlayfield = true;
	unit.Questions.clear();
	path = astar->FindPath(&start, &end, &unit, directions, -1, static_cast<MovementZone>(-1), 0);
	Check("find: on the playfield, the zone paths", ZonePath(astar, 2, {3, 4}) && ZonePath(astar, 1, {9, 10, 11})
		&& ZonePath(astar, 0, {34, 35, 36, 37}));
	Check("find: on the playfield, the cells along them", path != nullptr && path->PathLength == 6 && directions[0] == 2
		&& directions[4] == 2 && directions[5] == -1 && AskedInsideZonePath(unit));

	// A wall at x 6 the unit cannot cross, which the zones know nothing of
	// and the floods do not see (they find open ground, so every zone link
	// stays and every try fails alike): the search dries up having reached
	// subzone 35 first at 4,8; five tries, the flood run on each level
	// there after each. A run asks eight questions for each cell of the
	// subzone: 4 cells on level 0 (35, 4..5 / 8..9), 16 on level 1 (10,
	// 4..7 / 8..11), 49 on level 2 (3, 1..7 / 8..14), 552 in all; nothing
	// is blocked (every neighbour met, nothing split: the probes are 4,8
	// itself twice and 8,8, in subzone 4).
	for (int y = 1; y < World::Side - 1; ++y) {
		unit.Blocked[y][6] = 7;
	}
	unit.FloodsApart = true;
	unit.Questions.clear();
	path = astar->FindPath(&start, &end, &unit, directions, -1, static_cast<MovementZone>(-1), 0);
	Check("find: walled, none after five tries", path == nullptr && FloodQuestions(unit) == 5 * 552 && astar->IsSearching);
	Asked const * first = FirstFloodQuestion(unit);
	Check("find: the flood at the cell reached, from its north", first != nullptr && Is(first->At, 4, 7) && first->Facing == 0
		&& first->Level == 0 && first->Alt);
	Check("find: nothing blocked", astar->ZoneIndices[0].Count == 0 && astar->ZoneIndices[1].Count == 0
		&& astar->ZoneIndices[2].Count == 0);
	// With a step limit, one try.
	unit.Questions.clear();
	path = astar->FindPath(&start, &end, &unit, directions, 500, static_cast<MovementZone>(-1), 0);
	first = FirstFloodQuestion(unit);
	Check("find: a step limit, one try", path == nullptr && FloodQuestions(unit) == 552 && first != nullptr
		&& Is(first->At, 4, 7));
	// The floods finding 5,9 blocked: subzone 35 split on level 0 (the
	// probe 4,8 is 35's, 5,9 never reached) and 10 on level 1 (likewise);
	// the zone paths' steps out of 35 and 10 are blocked there. Level 2
	// (probe 8,8) meets all its neighbours. The run asks about 3 + 15 + 48
	// cells, 528 questions; one try (the step limit).
	unit.FloodBlocked[9][5] = 7;
	unit.Questions.clear();
	path = astar->FindPath(&start, &end, &unit, directions, 500, static_cast<MovementZone>(-1), 0);
	unit.FloodBlocked[9][5] = 0;
	Check("find: a split subzone, its step blocked", path == nullptr && FloodQuestions(unit) == 528
		&& astar->ZoneIndices[0].Count >= 1 && astar->ZoneIndices[0].Items[0] == Key(35, 36)
		&& astar->ZoneIndices[1].Count >= 1 && astar->ZoneIndices[1].Items[0] == Key(10, 11)
		&& astar->ZoneIndices[2].Count == 0);
	// Off the playfield the failure is final at once.
	unit.IsInPlayfield = false;
	unit.Questions.clear();
	path = astar->FindPath(&start, &end, &unit, directions, -1, static_cast<MovementZone>(-1), 0);
	Check("find: no zone path, no retry", path == nullptr && FloodQuestions(unit) == 0);
	Tidy();
}

void Test_FootFindPath()
{
	Tidy();
	AStarClass::Instance.SetMapDimensions(Map().MapRect);
	AStarClass::Instance.AllocateLevelTables();
	Walker unit;
	Prepare(unit, 3, 8);
	LentLocomotor lent(unit); // FindPath asks its destination
	unit.PathDirections[0] = 2;
	unit.PathDirections[1] = -1;
	int directions[64];
	CellStruct end = Cell(8, 8);
	// From one facing along its path (4,8).
	PathFinderData * const path = unit.FootClass::FindPath(&end, directions, 0, 0, 1, 0);
	Check("foot: from the cell its path leads to", path != nullptr && Is(path->StartCell, 4, 8) && path->PathLength == 5
		&& directions[0] == 2 && directions[3] == 2 && directions[4] == -1);
	// From its own cell.
	PathFinderData * const own = unit.FootClass::FindPath(&end, directions, 0, 0, 0, 0);
	Check("foot: from its own cell", own != nullptr && Is(own->StartCell, 3, 8) && own->PathLength == 6);
	Check("foot: no buffer, none", unit.FootClass::FindPath(&end, nullptr, 0, 0, 0, 0) == nullptr);
	Tidy();
}


bool Facings(int const * faces, std::initializer_list<int> expected)
{
	int i = 0;
	for (int face : expected) {
		if (faces[i++] != face) {
			return false;
		}
	}
	return true;
}

void Test_UpdatePathfinding()
{
	Tidy();
	AStarClass::Instance.SetMapDimensions(Map().MapRect);
	AStarClass::Instance.AllocateLevelTables();
	int const speedType = fastType->SpeedType;
	fastType->SpeedType = 2; // the world's clear ground is open to speed type 2
	CellStruct const end = Cell(8, 8);

	// Not in the destination's zone (asked for its centre at height 0):
	// the directions cleared, nothing else.
	// Each walker on a stand-in locomotor: FindPath asks its destination
	// (a COM error without one).
	Walker unit;
	Prepare(unit, 3, 8);
	LentLocomotor unitLegs(unit);
	unit.PathDirections[0] = 2;
	unit.SameZone = false;
	Check("update: another zone, false", !unit.UpdatePathfinding(end, 1, 0) && unit.PathDirections[0] == -1
		&& unit.LastSameZoneCoords.X == 8 * 256 + 128 && unit.LastSameZoneCoords.Y == 8 * 256 + 128
		&& unit.LastSameZoneCoords.Z == 0 && unit.Marks == 0 && unit.Copies == 0);

	// A path: east five times, copied into PathDirections; the object off
	// its cells meanwhile; the delay timer started with nothing left.
	unit.SameZone = true;
	unit.CurrentMapCoords = Cell(0, 0);
	unit.PathDelayTimer = CDTimerClass{};
	Check("update: a path, true", unit.UpdatePathfinding(end, 0, 0));
	Check("update: the facings", Facings(unit.PathDirections, {2, 2, 2, 2, 2, -1}));
	Check("update: the path passed on (slot 336)", unit.Copies == 1 && Is(unit.Copied.StartCell, 3, 8)
		&& unit.Copied.PathLength == 6 && unit.Copied.TotalDistance == 5);
	Check("update: up and down again", unit.Marks == 2 && unit.LastMark == MarkType::Down);
	Check("update: the timer, the cell", unit.PathDelayTimer.StartTime == Unsorted::CurrentFrame
		&& unit.PathDelayTimer.TimeLeft == 0 && Is(unit.CurrentMapCoords, 3, 8) && unit.DestinationsSet == 0);

	// Restarted: the first step kept, the path from the cell after it.
	unit.PathDirections[0] = 2;
	unit.PathDirections[1] = -1;
	Check("update: restarted", unit.UpdatePathfinding(end, 1, 0)
		&& Facings(unit.PathDirections, {2, 2, 2, 2, 2, -1}) && Is(unit.Copied.StartCell, 4, 8)
		&& unit.Copied.PathLength == 5);

	// No way through: false; the object stops; more than a cell away it
	// drops destination and target and, a computer player's in a campaign,
	// area-guards.
	for (int y = 1; y < World::Side - 1; ++y) {
		unit.Blocked[y][6] = 7;
	}
	unit.PathDelayTimer = CDTimerClass{};
	unit.LastDestinationSet = &world.At(1, 1);
	unit.LastTargetSet = &world.At(1, 1);
	RulesClass::Instance->PathDelay = 0.5; // +0x1760, minutes
	Check("update: no way, false", !unit.UpdatePathfinding(end, 0, 0) && unit.PathDirections[0] == -1);
	// Half a minute: 0.5 * 900 frames.
	Check("update: no way, the timer runs PathDelay", unit.PathDelayTimer.StartTime == Unsorted::CurrentFrame
		&& unit.PathDelayTimer.TimeLeft == 450);
	RulesClass::Instance->PathDelay = 0.0;
	Check("update: no way, destination and target dropped", unit.DestinationsSet == 1
		&& unit.LastDestinationSet == nullptr && unit.TargetsSet == 1 && unit.LastTargetSet == nullptr);
	Check("update: no way, area guard", unit.QueuedMission == Mission::Area_Guard);
	Walker human;
	Prepare(human, 3, 8);
	LentLocomotor humanLegs(human);
	human.SameZone = true;
	for (int y = 1; y < World::Side - 1; ++y) {
		human.Blocked[y][6] = 7;
	}
	house->IsHumanPlayer = true;
	Check("update: no way, a human player's guards", !human.UpdatePathfinding(end, 0, 0)
		&& human.QueuedMission == Mission::Guard && human.DestinationsSet == 1);
	house->IsHumanPlayer = false;
	for (int y = 1; y < World::Side - 1; ++y) {
		unit.Blocked[y][6] = 0;
	}

	// Beside a destination it cannot enter (7, no building there): no
	// path, and within a cell nothing more.
	Walker beside;
	Prepare(beside, 3, 8);
	LentLocomotor besideLegs(beside);
	beside.SameZone = true;
	beside.Blocked[8][4] = 7;
	Check("update: beside, false, kept", !beside.UpdatePathfinding(Cell(4, 8), 0, 0) && beside.DestinationsSet == 0
		&& beside.TargetsSet == 0 && beside.QueuedMission == Mission::None && beside.Copies == 0);
	// A bridge head there (and the object not on a bridge): dropped all
	// the same.
	world.At(4, 8).Flags = static_cast<unsigned>(CellFlag::BridgeHead);
	Check("update: beside a bridge head, dropped", !beside.UpdatePathfinding(Cell(4, 8), 0, 0)
		&& beside.DestinationsSet == 1 && beside.QueuedMission == Mission::Area_Guard);
	world.At(4, 8).Flags = 0;

	// A destination answering 6 that the map has occupied: the free cell
	// nearest the object of the first ring around it (7,8, by hand; the
	// converted NearByLocation, separately verified, as the model), whose
	// way from the destination (AttemptPath on the linked zones: 2) is
	// short.
	{
		ZoneGraph graph;
		Walker blocked;
		Prepare(blocked, 3, 8);
		LentLocomotor blockedLegs(blocked);
		blocked.SameZone = true;
		blocked.Blocked[8][8] = 6;
		world.At(8, 8).OccupationFlags = 0x20;
		CellStruct mine = Cell(3, 8);
		CellStruct model;
		Map().NearByLocation(model, end, 2, Map().GetMovementZoneType(mine, static_cast<MovementZone>(0), false),
			static_cast<MovementZone>(0), false, 1, 1, false, true, false, true, mine, false, false);
		Check("update: the model's free cell", Is(model, 7, 8));
		Check("update: 6, moved to the free cell", blocked.UpdatePathfinding(end, 0, 0) && blocked.DestinationsSet == 1
			&& blocked.LastDestinationSet == &world.At(7, 8) && Facings(blocked.PathDirections, {2, 2, 2, 2, -1}));
		// CloseEnough (+0x1718) at 2,000 leptons: 5 cells (1,280 leptons)
		// away is close enough, no free cell is looked for.
		RulesClass::Instance->CloseEnough = 2000;
		Walker patient;
		Prepare(patient, 3, 8);
		LentLocomotor patientLegs(patient);
		patient.SameZone = true;
		patient.Blocked[8][8] = 6;
		patient.UpdatePathfinding(end, 0, 0);
		Check("update: 6, within CloseEnough, no free cell looked for", patient.DestinationsSet == 0);
		RulesClass::Instance->CloseEnough = 0;
		// From 8,9 the free cell nearest it is its own, no nearer the
		// destination: kept.
		Walker close;
		Prepare(close, 8, 9);
		LentLocomotor closeLegs(close);
		close.SameZone = true;
		close.Blocked[8][8] = 6;
		Check("update: 6, no nearer cell", close.UpdatePathfinding(end, 0, 0) && close.DestinationsSet == 0
			&& Facings(close.PathDirections, {0, -1}));
		// On the destination's centre (no farther than CloseEnough, 0
		// here): not looked for.
		Walker there;
		Prepare(there, 8, 8);
		LentLocomotor thereLegs(there);
		there.SameZone = true;
		there.Blocked[8][8] = 6;
		Check("update: 6, not farther than CloseEnough", !there.UpdatePathfinding(end, 0, 0) && there.DestinationsSet == 0);

		// A building there (7): the free cell near it, however far.
		FakeObject building(AbstractType::Building);
		world.At(8, 8).FirstObject = &building;
		Game::IsActive = true;
		Walker held;
		Prepare(held, 3, 8);
		LentLocomotor heldLegs(held);
		held.SameZone = true;
		held.Blocked[8][8] = 7;
		Check("update: 7 with a building, moved", held.UpdatePathfinding(end, 0, 0) && held.DestinationsSet == 1
			&& held.LastDestinationSet == &world.At(7, 8) && Facings(held.PathDirections, {2, 2, 2, 2, -1}));
		// Not for a train: the path ends beside the building.
		UnitTypeClass train;
		train.IsTrain = true;
		train.SpeedType = 2;
		Walker engine;
		Prepare(engine, 3, 8);
		LentLocomotor engineLegs(engine);
		engine.Type = &train;
		engine.SameZone = true;
		engine.Blocked[8][8] = 7;
		Check("update: a train is not moved", engine.UpdatePathfinding(end, 0, 0) && engine.DestinationsSet == 0
			&& Facings(engine.PathDirections, {2, 2, 2, 2, -1}));
		Game::IsActive = false;
		world.At(8, 8).FirstObject = nullptr;
		world.At(8, 8).OccupationFlags = 0;
	}

	// Follower cars: each one sent a cell further back against the path's
	// last facing (east: 7,8 then 6,8), and given its own path there; a car
	// already heading for its cell is left alone.
	Walker head;
	Prepare(head, 3, 8);
	LentLocomotor headLegs(head);
	head.SameZone = true;
	Walker first;
	Prepare(first, 2, 8);
	LentLocomotor firstLegs(first);
	first.SameZone = true;
	first.IsFollowerCar = true;
	Walker second;
	Prepare(second, 1, 8);
	LentLocomotor secondLegs(second);
	second.SameZone = true;
	second.IsFollowerCar = true;
	head.FollowerCar = &first;
	first.FollowerCar = &second;
	Check("cars: the head's path", head.UpdatePathfinding(end, 0, 0));
	Check("cars: the first car to 7,8", first.QueuedMission == Mission::Move && first.DestinationsSet == 1
		&& first.LastDestinationSet == &world.At(7, 8) && Facings(first.PathDirections, {2, 2, 2, 2, 2, -1}));
	Check("cars: the second to 6,8", second.QueuedMission == Mission::Move && second.DestinationsSet == 1
		&& second.LastDestinationSet == &world.At(6, 8) && Facings(second.PathDirections, {2, 2, 2, 2, 2, -1}));
	first.Destination = &world.At(7, 8);
	second.Destination = &world.At(1, 1);
	Check("cars: again", head.UpdatePathfinding(end, 0, 0));
	Check("cars: one already heading there left alone", first.DestinationsSet == 1 && second.DestinationsSet == 2);
	// Not for a car itself.
	first.Destination = nullptr;
	first.FollowerCar = &second;
	Check("cars: a car does not send its followers", first.UpdatePathfinding(Cell(7, 8), 0, 0)
		&& second.DestinationsSet == 2);
	first.Destination = nullptr;
	second.Destination = nullptr;

	fastType->SpeedType = speedType;
	Tidy();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	house = new HouseClass;
	fastType = new UnitTypeClass;
	slowType = new UnitTypeClass;
	Test_StepFace();
	Test_NewNode();
	Test_StepCost();
	Test_BuildPath();
	Test_FindArrivingFoot();
	Test_MarkPlannedPaths();
	Test_CutCorners();
	Test_CutCorner();
	Test_StraightenPath();
	Test_FindBend();
	Test_TryStraightLine();
	Test_Connections();
	Test_BlockFailedConnections();
	Test_FindPathRegular();
	Test_FindPath();
	Test_FootFindPath();
	Test_UpdatePathfinding();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
