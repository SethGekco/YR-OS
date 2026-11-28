// The lobby's start cells (wave 21a, lobby pass): the pick of one cell
// (0x5EE6F0) and the hand-out to every house (0x5EE9D0).
//
// Expected values by hand from the disassembly. Distances are the game's
// square roots truncated: one diagonal step of the test cells is 2.83 -> 2,
// two 5.66 -> 5, three 8.49 -> 8, four 11.31 -> 11, five 14.14 -> 14. The
// scenario's Random is forced: Random() answers Table[Next1] ^
// Table[Next2], and RandomRanged masks that to the bits of its range, so
// with Next1 0, Next2 1 and Table[1] 0 the draw is Table[0] & mask.
#include "w10a_world.h"

#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/netsharestarts.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <vector>

using namespace W10a;

namespace {

World * worldPointer = nullptr;
#define world (*worldPointer)

bool Same(CellStruct const & a, CellStruct const & b)
{
	return a.X == b.X && a.Y == b.Y;
}

void Force(unsigned value)
{
	Randomizer & random = ScenarioClass::Instance->Random;
	random.Disabled = false;
	random.Next1 = 0;
	random.Next2 = 1;
	random.Table[0] = value;
	random.Table[1] = 0;
}

void ClearIndices()
{
	for (int & index : ScenarioClass::Instance->HouseIndices) {
		index = -1;
	}
}

struct Cells
{
	explicit Cells(std::vector<CellStruct> const & list)
	{
		for (CellStruct const & cell : list) {
			Vector.AddItem(cell);
		}
	}
	DynamicVectorClass<CellStruct> Vector;
	unsigned char Taken[16] = {};
};

// --- 0x5EE6F0 ---------------------------------------------------------------

void TestPick()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	CellStruct out{-7, -7};

	{
		// None taken, first: RandomRanged(0, 4), mask 7; 4 drawn. Had the
		// bound been Count - 3 (mask 3) it would be 0.
		ClearIndices();
		Cells c({{1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}});
		Force(4);
		CellStruct * const r = NetShare::Pick_Starting_Cell(&out, 9, &c.Vector, c.Taken, true);
		Check("pick: the result pointer returned", r == &out);
		Check("pick: none taken, first: the drawn cell", Same(out, CellStruct{5, 5}));
		Check("pick: marked taken", c.Taken[4] == 1 && c.Taken[0] == 0);
		CheckIs("pick: its house recorded", scenario.HouseIndices[4], 9);
		CheckIs("pick: one draw", scenario.Random.Next1, 1);
	}
	{
		// None taken, not first: the farthest rule, every sum 0, so the
		// first cell; nothing drawn.
		ClearIndices();
		Cells c({{1, 1}, {2, 2}, {3, 3}});
		Force(2);
		NetShare::Pick_Starting_Cell(&out, 3, &c.Vector, c.Taken, false);
		Check("pick: none taken, not first: the first cell", Same(out, CellStruct{1, 1}) && c.Taken[0] == 1);
		CheckIs("pick: no draw", scenario.Random.Next1, 0);
	}
	{
		// Two taken, not first: RandomRanged(0, 2) (mask 3), 2 drawn: the
		// third free cell (free are 2, 3, 4).
		ClearIndices();
		Cells c({{1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}});
		c.Taken[0] = 1;
		c.Taken[1] = 1;
		Force(2);
		NetShare::Pick_Starting_Cell(&out, 6, &c.Vector, c.Taken, false);
		Check("pick: two taken: the (r + 1)th free cell", Same(out, CellStruct{5, 5}) && c.Taken[4] == 1);
		CheckIs("pick: two taken: recorded", scenario.HouseIndices[4], 6);
		// 1 drawn: the second free cell.
		Cells d({{1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}});
		d.Taken[0] = 1;
		d.Taken[2] = 1;
		Force(1);
		NetShare::Pick_Starting_Cell(&out, 6, &d.Vector, d.Taken, false);
		Check("pick: two taken, 1 drawn: the second free cell", Same(out, CellStruct{4, 4}) && d.Taken[3] == 1);
	}
	{
		// Two taken with first: no draw, the farthest free cell. Taken
		// (1,1) and (3,3); free (2,2) 1 + 1 = 2, (6,6) 7 + 4 = 11, (4,4)
		// 4 + 1 = 5 (a step of one cell diagonally is 1.41 -> 1).
		ClearIndices();
		Cells c({{1, 1}, {2, 2}, {3, 3}, {6, 6}, {4, 4}});
		c.Taken[0] = 1;
		c.Taken[2] = 1;
		Force(1);
		NetShare::Pick_Starting_Cell(&out, 2, &c.Vector, c.Taken, true);
		Check("pick: two taken, first: the farthest", Same(out, CellStruct{6, 6}) && c.Taken[3] == 1);
		CheckIs("pick: two taken, first: no draw", scenario.Random.Next1, 0);
	}
	{
		// One taken: the nearest. (0,0) taken; (10,0) 10, (3,4) 5, (0,5)
		// 5: the first of the tie.
		ClearIndices();
		Cells c({{0, 0}, {10, 0}, {3, 4}, {0, 5}});
		c.Taken[0] = 1;
		NetShare::Pick_Starting_Cell(&out, 1, &c.Vector, c.Taken, false);
		Check("pick: one taken: the nearest, the first of a tie", Same(out, CellStruct{3, 4}) && c.Taken[2] == 1
			&& c.Taken[3] == 0);
		// The truncation decides: (2,2) is 2.83 -> 2 and (0,2) is 2, so
		// the first wins (by exact distances it would be the second).
		Cells d({{0, 0}, {2, 2}, {0, 2}});
		d.Taken[0] = 1;
		NetShare::Pick_Starting_Cell(&out, 1, &d.Vector, d.Taken, true);
		Check("pick: one taken: truncated distances tie", Same(out, CellStruct{2, 2}) && d.Taken[1] == 1);
	}
	{
		// Three taken: the farthest. Taken (0,0), (10,0), (0,10):
		// (5,5) 7 + 7 + 7 = 21, (20,20) 28 + 22 + 22 = 72, (-5,-5)
		// 7 + 15 + 15 = 37.
		ClearIndices();
		Cells c({{0, 0}, {10, 0}, {0, 10}, {5, 5}, {20, 20}, {-5, -5}});
		c.Taken[0] = c.Taken[1] = c.Taken[2] = 1;
		NetShare::Pick_Starting_Cell(&out, 4, &c.Vector, c.Taken, false);
		Check("pick: three taken: the farthest", Same(out, CellStruct{20, 20}) && c.Taken[4] == 1);
		CheckIs("pick: three taken: recorded", scenario.HouseIndices[4], 4);
	}
	if constexpr (Fixes::Enabled) {
		// No free cell: the executable writes before both arrays; under
		// the fix nothing is written. (Two taken of two, not first: the
		// draw RandomRanged(0, -1) is made, then the farthest rule finds
		// none.)
		ClearIndices();
		Cells c({{1, 1}, {2, 2}});
		c.Taken[0] = c.Taken[1] = 1;
		Force(0);
		out = CellStruct{-7, -7};
		NetShare::Pick_Starting_Cell(&out, 4, &c.Vector, c.Taken, false);
		Check("pick: no free cell: nothing written (fix)", Same(out, CellStruct{-7, -7}));
		CheckIs("pick: no free cell: the draw made (fix)", scenario.Random.Next1, 1);
	}
	ClearIndices();
}

// --- 0x5EE9D0 ---------------------------------------------------------------

// Seven houses of indices 0 .. 6, lent to HouseClass's array.
struct Seven
{
	Seven()
	{
		for (int i = 0; i < 7; ++i) {
			House[i].Type = &Country[i];
			House[i].ArrayIndex = i;
			House[i].BaseSpawnCell = CellStruct{77, 77};
			Items[i] = &House[i];
		}
		SavedItems = HouseClass::ArrayItems;
		SavedCount = HouseClass::ArrayCount;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = 7;
	}
	~Seven()
	{
		HouseClass::ArrayItems = SavedItems;
		HouseClass::ArrayCount = SavedCount;
		Unsorted::ScenarioInit = 0;
	}
	HouseTypeClass Country[7];
	HouseClass House[7];
	HouseClass * Items[7];
	HouseClass ** SavedItems;
	int SavedCount;
};

void TestAssign()
{
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.ClearWaypoints();
	// Six start waypoints on a diagonal, no lobby players, no AI players:
	// six cells (StartingCells, converted).
	std::vector<CellStruct> const starts{{1, 1}, {3, 3}, {5, 5}, {7, 7}, {9, 9}, {11, 11}};
	for (std::size_t i = 0; i < starts.size(); ++i) {
		scenario.Waypoints[i] = starts[i];
	}
	NodeNameType::Array.Clear();
	SessionClass::Instance.Config.AIPlayers = 0;
	ClearIndices();
	// House 5 already holds positions 0 and 2 (the last one counts); both
	// are taken.
	scenario.HouseIndices[0] = 5;
	scenario.HouseIndices[2] = 5;

	Seven seven;
	HouseClass * const h = seven.House;
	seven.Country[3].MultiplayPassive = true;
	seven.Country[6].MultiplayPassive = true;
	h[1].IsHumanPlayer = true;
	h[5].IsHumanPlayer = true;
	h[6].IsHumanPlayer = true; // passive: skipped although human
	NetShare::Assign_Starting_Points(true);

	// Humans: house 1 picks with `first` the farthest from 0 and 2 (cell 1
	// 2 + 2, cell 3 8 + 2, cell 4 11 + 5, cell 5 14 + 8): cell 5. House 5
	// keeps position 2. Computers: house 0 from 0, 2, 5 (cell 1 2 + 2 + 11,
	// cell 3 8 + 2 + 5, cell 4 11 + 5 + 2): cell 4; house 2 from 0, 2, 4, 5
	// (cell 1 2 + 2 + 8 + 11, cell 3 8 + 2 + 2 + 5): cell 1; house 4 the
	// last free one, cell 3.
	Check("assign: house 1 (human) at the farthest", Same(h[1].BaseSpawnCell, starts[5]));
	Check("assign: house 5 (human) at its last recorded position", Same(h[5].BaseSpawnCell, starts[2]));
	Check("assign: house 0", Same(h[0].BaseSpawnCell, starts[4]));
	Check("assign: house 2", Same(h[2].BaseSpawnCell, starts[1]));
	Check("assign: house 4", Same(h[4].BaseSpawnCell, starts[3]));
	Check("assign: the passive houses untouched", Same(h[3].BaseSpawnCell, CellStruct{77, 77})
		&& Same(h[6].BaseSpawnCell, CellStruct{77, 77}));
	int const expected[16] = {5, 2, 5, 4, 0, 1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
	bool same = true;
	for (int i = 0; i < 16; ++i) {
		same = same && scenario.HouseIndices[i] == expected[i];
	}
	Check("assign: the positions recorded", same);
	ClearIndices();
	scenario.ClearWaypoints();
}

} // namespace

int main()
{
	static World theWorld;
	worldPointer = &theWorld;
	// VERIFIES 0x5EE6F0
	TestPick();
	// VERIFIES 0x5EE9D0
	TestAssign();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
