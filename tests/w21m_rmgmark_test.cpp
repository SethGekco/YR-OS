// Wave 21b (middle range): two of the random-map generator's grid helpers
// (mapseed/rmgcells): RMG::MarkTile and RMG::CellsRect, on the wave 10a
// world as tests/w17m_rmg_test.cpp sets it up (the generator's map is
// MapWidth 4, MapLimit 26: the cells with 4 < X + Y <= 26 and X, Y less
// than 4 apart; its grid 16 records a row). Expected values by hand from
// the disassembly.
// VERIFIES 0x5A7FA0
// VERIFIES 0x5A7640
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "mapseed/rmgcells.h"
#include "runtime/vectorclass.h"

#include <cstdio>

namespace {

using W10a::Check;

CellStruct At(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

bool Same(RectangleStruct const & r, int x, int y, int w, int h)
{
	return r.X == x && r.Y == y && r.Width == w && r.Height == h;
}

void TestMarkTile()
{
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 16;
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	RMGCellDataStruct * const grid = new RMGCellDataStruct[16 * 16];
	RMG::Cells = grid;

	// A tile of 2 x 2 cells whose third cell has no picture.
	W10a::TileFile file{4};
	file.Header.CellsAcross = 2;
	file.Header.CellsDown = 2;
	file.Cells[2] = nullptr;
	IsometricTileTypeClass tiles[2];
	tiles[1].ArrayIndex = 7;
	tiles[1].CellsAcross = 2;
	tiles[1].CellsDown = 2;
	tiles[1].Image = file.AsImage();
	tiles[0].CellsAcross = 2;
	tiles[0].CellsDown = 2;
	IsometricTileTypeClass * items[2] = {&tiles[0], &tiles[1]};
	W10a::LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 2);

	auto flag = [grid](int x, int y) { return grid[y * 16 + x].unknown_bool_46; };
	auto others = [grid](int x, int y) {
		RMGCellDataStruct const & r = grid[y * 16 + x];
		return !r.unknown_bool_44 && !r.unknown_bool_45 && !r.unknown_bool_47 && r.MapRegionIndex == 0;
	};

	// The cells with a picture take the flag; the third keeps its own.
	RMG::MarkTile(1, At(5, 4), true);
	Check("MarkTile: cells 0, 1, 3", flag(5, 4) && flag(6, 4) && flag(6, 5));
	Check("MarkTile: cell 2 has no picture", !flag(5, 5));
	Check("MarkTile: only +0x46", others(5, 4) && others(6, 4) && others(6, 5));
	// And cleared again.
	RMG::MarkTile(1, At(5, 4), false);
	Check("MarkTile: cleared", !flag(5, 4) && !flag(6, 4) && !flag(6, 5));

	// Partly outside the map only the cell inside ((2, 3)) is marked: (1, 2),
	// (2, 2) and (1, 3) have X + Y at most 4.
	RMG::MarkTile(1, At(1, 2), true);
	Check("MarkTile: the cell inside", flag(2, 3));
	Check("MarkTile: the cells outside", !flag(1, 2) && !flag(2, 2) && !flag(1, 3));
	// X - Y must stay below 4: at (9, 4) the cells (9..10, 4..5) have X - Y
	// of 5, 6, 4 and 5.
	RMG::MarkTile(1, At(9, 4), true);
	Check("MarkTile: X - Y too large", !flag(9, 4) && !flag(10, 4) && !flag(10, 5));

	// Without a tile file nothing happens.
	RMG::MarkTile(0, At(7, 7), true);
	Check("MarkTile: no file", !flag(7, 7) && !flag(8, 7) && !flag(7, 8) && !flag(8, 8));

	tiles[1].Image = nullptr;
	delete[] grid;
	RMG::Cells = nullptr;
	AStarClass::MapCellDimension = dimension;
}

void TestCellsRect()
{
	DynamicVectorClass<CellStruct> cells;
	RectangleStruct rect{};
	// Empty: the starting values.
	Check("CellsRect: empty", RMG::CellsRect(&rect, cells) == &rect && Same(rect, 999, 999, -998, -998));
	cells.AddItem(At(12, 30));
	cells.AddItem(At(5, 41));
	cells.AddItem(At(20, 33));
	Check("CellsRect: three cells", RMG::CellsRect(&rect, cells) == &rect && Same(rect, 5, 30, 16, 12));
	// One cell: a 1 x 1 box.
	DynamicVectorClass<CellStruct> one;
	one.AddItem(At(7, 8));
	Check("CellsRect: one cell", RMG::CellsRect(&rect, one) == &rect && Same(rect, 7, 8, 1, 1));
	// Coordinates below 0: the largest stays 0.
	DynamicVectorClass<CellStruct> negative;
	negative.AddItem(At(-3, -5));
	negative.AddItem(At(-1, -9));
	Check("CellsRect: below zero", RMG::CellsRect(&rect, negative) == &rect && Same(rect, -3, -9, 4, 10));
	// Above 999 the smallest stays 999.
	DynamicVectorClass<CellStruct> far;
	far.AddItem(At(1200, 1000));
	Check("CellsRect: past 999", RMG::CellsRect(&rect, far) == &rect && Same(rect, 999, 999, 202, 2));
}

} // namespace

int main()
{
	// The type destructors announce the death: rules that outlive every
	// type, never deleted (as wave 10m's tests do).
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	TestMarkTile();
	TestCellsRect();
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
