// The hills' corner smoothing (mapseed/rmgsmooth.h, wave 25a), tested on
// small corner grids. Expected values come from a Python model of the
// instructions (the two loops a row at a time, the unsigned absolute
// difference and height compares, the or into the byte at +0x04, the
// recursion), checked there to stay inside the grid. Covered: raising the
// lower corners (direction 1), lowering the higher ones (direction 0, a
// higher neighbour moved, a lower one passed over), a far lower neighbour
// visited and pulling its own neighbours down (the centre included),
// locked neighbours (failing with mode 0, passed over with mode 1, near
// enough), a failure deep in the recursion (stopping it with mode 0,
// passed over with mode 1). Under Fixes: a corner at the grid's corner.
// VERIFIES 0x7C6620
#include "mapseed/rmgsmooth.h"

#include "mapseed/rmgcells.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

RMGCornerStruct Grid[7 * 7];
int Size = 7;
int Base = 30;

unsigned char Flags(RMGCornerStruct const & corner)
{
	unsigned char flags;
	std::memcpy(&flags, &corner.Locked, 1);
	return flags;
}

struct Set
{
	int X;
	int Y;
	int Height;
	bool Locked;
};

// An n by n grid at `base`, the corners given set.
void Fresh(int n, int base, std::vector<Set> const & sets)
{
	Size = n;
	Base = base;
	for (RMGCornerStruct & corner : Grid) {
		corner.Height = base;
		corner.Locked = false;
		corner.Changed = false;
		corner.unknown_06 = false;
	}
	for (Set const & set : sets) {
		Grid[set.Y * n + set.X].Height = set.Height;
		Grid[set.Y * n + set.X].Locked = set.Locked;
	}
	RMG::Corners = Grid;
	RMG::CornerColumns = n;
	RMG::CornerRows = n;
}

struct Cell
{
	int X;
	int Y;
	int Height;
	unsigned char Flags;
};

// Exactly these corners differ from the base (height and the +0x04 byte),
// and no corner's +0x05 byte was touched.
bool Cells(std::vector<Cell> const & want)
{
	std::vector<Cell> got;
	for (int i = 0; i < Size * Size; ++i) {
		RMGCornerStruct const & corner = Grid[i];
		if (corner.Changed) {
			return false;
		}
		if (corner.Height != Base || Flags(corner) != 0) {
			got.push_back({i % Size, i / Size, corner.Height, Flags(corner)});
		}
	}
	if (got.size() != want.size()) {
		return false;
	}
	for (std::size_t i = 0; i < got.size(); ++i) {
		if (got[i].X != want[i].X || got[i].Y != want[i].Y || got[i].Height != want[i].Height
			|| got[i].Flags != want[i].Flags) {
			return false;
		}
	}
	return true;
}

void TestMoves()
{
	// Direction 1: the centre at 60 among 40s; the seven lower neighbours
	// raised to 48 and marked, the one at 55 left (within 12).
	Fresh(7, 40, {{3, 3, 60, false}, {4, 4, 55, false}});
	Check("raise: 1", RMG::Smooth_Corners(3, 3, 1, 0) == 1);
	Check("raise: the lower neighbours at 48", Cells({{2, 2, 48, 2}, {3, 2, 48, 2}, {4, 2, 48, 2}, {2, 3, 48, 2},
		{3, 3, 60, 0}, {4, 3, 48, 2}, {2, 4, 48, 2}, {3, 4, 48, 2}, {4, 4, 55, 0}}));

	// Direction 0: the centre at 30; 50 and 45 lowered to 42, 40 left.
	Fresh(7, 30, {{3, 3, 30, false}, {4, 3, 50, false}, {2, 2, 45, false}, {3, 2, 40, false}});
	Check("lower: 1", RMG::Smooth_Corners(3, 3, 0, 0) == 1);
	Check("lower: the higher neighbours at 42", Cells({{2, 2, 42, 2}, {3, 2, 40, 0}, {4, 3, 42, 2}}));

	// Direction 0, a far lower neighbour (12): not moved but visited, its
	// own neighbours (the centre too) lowered to 24.
	Fresh(7, 30, {{2, 3, 12, false}});
	Check("pull: 1", RMG::Smooth_Corners(3, 3, 0, 0) == 1);
	Check("pull: the lower one's neighbours at 24, the centre too", Cells({{1, 2, 24, 2}, {2, 2, 24, 2},
		{3, 2, 24, 2}, {1, 3, 24, 2}, {2, 3, 12, 0}, {3, 3, 24, 2}, {1, 4, 24, 2}, {2, 4, 24, 2}, {3, 4, 24, 2}}));
}

void TestLocked()
{
	Fresh(7, 30, {{4, 4, 50, true}});
	Check("locked, far, mode 0: 0", RMG::Smooth_Corners(3, 3, 1, 0) == 0 && Cells({{4, 4, 50, 1}}));
	Fresh(7, 30, {{4, 4, 50, true}});
	Check("locked, far, mode 1: passed over", RMG::Smooth_Corners(3, 3, 1, 1) == 1 && Cells({{4, 4, 50, 1}}));
	Fresh(7, 30, {{4, 4, 42, true}});
	Check("locked, within 12: 1", RMG::Smooth_Corners(3, 3, 1, 0) == 1 && Cells({{4, 4, 42, 1}}));

	// A failure deep in: the centre at 50, the 30s raised to 38 in turn
	// until (4, 2), whose locked neighbour at 70 fails it.
	Fresh(7, 30, {{3, 3, 50, false}, {5, 3, 70, true}});
	Check("deep failure, mode 0: 0", RMG::Smooth_Corners(3, 3, 1, 0) == 0);
	Check("deep failure, mode 0: stopped at (4, 2)", Cells({{2, 2, 38, 2}, {3, 2, 38, 2}, {4, 2, 38, 2},
		{3, 3, 50, 0}, {5, 3, 70, 1}}));
	Fresh(7, 30, {{3, 3, 50, false}, {5, 3, 70, true}});
	Check("deep failure, mode 1: 1", RMG::Smooth_Corners(3, 3, 1, 1) == 1);
	Check("deep failure, mode 1: every neighbour raised", Cells({{2, 2, 38, 2}, {3, 2, 38, 2}, {4, 2, 38, 2},
		{2, 3, 38, 2}, {3, 3, 50, 0}, {4, 3, 38, 2}, {5, 3, 70, 1}, {2, 4, 38, 2}, {3, 4, 38, 2}, {4, 4, 38, 2}}));
}

void TestFixes()
{
	if constexpr (Fixes::Enabled) {
		Fresh(4, 30, {{0, 0, 60, false}});
		Check("fix: at the grid's corner: 1", RMG::Smooth_Corners(0, 0, 1, 0) == 1);
		Check("fix: only the grid's corners moved", Cells({{0, 0, 60, 0}, {1, 0, 48, 2}, {2, 0, 36, 2}, {0, 1, 48, 2},
			{1, 1, 48, 2}, {2, 1, 36, 2}, {0, 2, 36, 2}, {1, 2, 36, 2}, {2, 2, 36, 2}}));
	}
}

} // namespace

int main()
{
	RMGCornerStruct * const corners = RMG::Corners;
	int const columns = RMG::CornerColumns;
	int const rows = RMG::CornerRows;
	TestMoves();
	TestLocked();
	TestFixes();
	RMG::Corners = corners;
	RMG::CornerColumns = columns;
	RMG::CornerRows = rows;
	if (failures == 0) {
		std::printf("w25w_rmgsmooth: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
