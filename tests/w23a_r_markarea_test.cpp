// Wave 23a: RMG::MarkArea (0x585930) on the W10a world (legal cells 4 <
// x + y <= 26, x and y less than 4 apart) with the wave 20a grid of
// records. Expected values by hand: every cell blank at level 0, a wall of
// level 1 along x + y == 14 and 15 (two thick: a diagonal step crosses a
// wall of one), so the area from (5, 5) is the legal cells with x + y < 14
// and the cells near it the legal ones with x + y <= 15 (a cell of sum 15
// touches one of sum 13 across a corner).
// VERIFIES 0x585930
#include "w10a_world.h"
#include "w20r_common.h"

#include "cell/cellclass.h"
#include "map/mapclass.h"
#include "mapseed/rmgcells.h"

#include <cstdio>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Inside;
using W10a::Check;

bool Marked(W20r::Grid & grid, bool taken(int x, int y), bool near(int x, int y))
{
	bool ok = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			RMGCellDataStruct const & record = grid(x, y);
			if (record.unknown_bool_49 != taken(x, y) || record.unknown_bool_4A != near(x, y)) {
				std::printf("  (%d, %d): +0x49 %d +0x4A %d\n", x, y, record.unknown_bool_49, record.unknown_bool_4A);
				ok = false;
			}
		}
	}
	return ok;
}

} // namespace

int main()
{
	static W10a::World world;
	W20r::Grid grid;
	MapClass & map = MapClass::Instance;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			Cell(x, y)->Level = x + y == 14 || x + y == 15 ? 1 : 0; // two thick: the eight neighbours cross a diagonal wall of one
			// Old marks everywhere: cleared first.
			grid(x, y).unknown_bool_49 = true;
			grid(x, y).unknown_bool_4A = true;
		}
	}

	CellStruct const start = At(5, 5);
	RMG::MarkArea(map, &start, false);
	Check("MarkArea: the blank cells of the start's level behind the wall, and the cells next to them",
		Marked(grid, [](int x, int y) { return Inside(x, y) && x + y < 14; },
			[](int x, int y) { return Inside(x, y) && x + y <= 15; }));

	// With `water`: no cell is wet, so only the start is taken; its 3 x 3
	// square is legal.
	RMG::MarkArea(map, &start, true);
	Check("MarkArea: water, nothing wet: the start and its square",
		Marked(grid, [](int x, int y) { return x == 5 && y == 5; },
			[](int x, int y) { return x >= 4 && x <= 6 && y >= 4 && y <= 6; }));

	// A start outside the legal cells with no legal cell round it: nothing
	// marked (the old marks are still cleared).
	CellStruct const corner = At(1, 1);
	RMG::MarkArea(map, &corner, false);
	Check("MarkArea: an illegal start with no legal neighbour marks nothing",
		Marked(grid, [](int, int) { return false; }, [](int, int) { return false; }));

	// A start beside the legal area: (2, 2) is not legal (sum 4), but its
	// neighbours (3, 2), (2, 3) and (3, 3) are; level 0 and blank, the
	// whole area behind the wall is reached from it.
	CellStruct const edge = At(2, 2);
	RMG::MarkArea(map, &edge, false);
	Check("MarkArea: from an illegal start next to the area (the start itself not taken)",
		Marked(grid, [](int x, int y) { return Inside(x, y) && x + y < 14; },
			[](int x, int y) { return Inside(x, y) && x + y <= 15; }));

	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
