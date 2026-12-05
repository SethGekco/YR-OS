// VERIFIES 0x592AF0 (MapRegionClass::RampSouthEast)
//
// The random-map generator's south-east corner ramp placer (no caller),
// wave 26 batch w26c02, on the wave 10a world with the wave 20a grid (16
// records a row; the generator's map MapWidth 4, MapLimit 26: the cells
// with 4 < X + Y <= 26 and X, Y less than 4 apart). This region is 3 at
// level 4, the lower one 7 at level 1 (listed for RMG::FindRegion);
// RampBase 3200, the slope set at 50 (one-cell tiles at 50 and 53, the
// heights 2 and 3, the ramp kinds 9 and 11). Expected values by hand from
// the disassembly.
#include "w20r_common.h"

#include <cstdio>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

struct Region
{
	MapRegionClass Self;
	MapRegionClass Low;

	Region()
	{
		Self.ArrayIndex = 3;
		Self.Level = 4;
		Low.ArrayIndex = 7;
		Low.Level = 1;
		MapRegionClass::Array.AddItem(&Low);
	}
	~Region() { MapRegionClass::Array.Clear(); }
};

void Records(W20r::Grid & grid, int region)
{
	for (int i = 0; i < 256; ++i) {
		grid.Records[i].MapRegionIndex = region;
	}
}

// The cells of the world with this slope.
int Slopes(int slope)
{
	int count = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			count += Cell(x, y)->SlopeIndex == slope;
		}
	}
	return count;
}

bool Ramp(int x, int y, int level, int slope, int tile)
{
	CellClass const * const cell = Cell(x, y);
	return cell->Level == level && cell->SlopeIndex == slope && cell->IsoTileTypeIndex == 3200 + tile
		&& cell->SubTileIndex == 0;
}

bool Claimed(W20r::Grid & grid, int x, int y, int region, int level)
{
	return grid(x, y).MapRegionIndex == region && Cell(x, y)->Level == level && Cell(x, y)->IsoTileTypeIndex == 0xFFFF;
}

bool Untouched(W20r::Grid & grid, int x, int y, int region)
{
	return grid(x, y).MapRegionIndex == region && Cell(x, y)->Level == 0 && Cell(x, y)->SlopeIndex == 0
		&& Cell(x, y)->IsoTileTypeIndex == 0xFFFF;
}

// from (4, 7), to (7, 4): 3 x 3, the rectangle 2, 2, 13, 13.
void TestSquare(W10a::World & world, W20r::Grid & grid)
{
	world.Reset();
	Records(grid, 3);
	// Some cells of the rectangle start as the lower region's, so the
	// claims for this region show.
	for (CellStruct const cell : {At(4, 6), At(5, 5), At(6, 5), At(5, 6), At(6, 6), At(6, 4), At(6, 7), At(7, 7)}) {
		grid(cell.X, cell.Y).MapRegionIndex = 7;
	}
	Cell(7, 7)->SubTileIndex = 5;
	Region region;
	CellStruct const from = At(4, 7);
	CellStruct const to = At(7, 4);
	Check("square: true", region.Self.RampSouthEast(&from, &to, 7));

	// The rows below `from` (Y 8 .. 14, X 2 .. 14) and the columns east of
	// `to` (X 8 .. 14, Y 2 .. 14) join region 7 at its level, inside the
	// generator's map only.
	Check("rows: (5, 8) region 7 at level 1", Claimed(grid, 5, 8, 7, 1));
	Check("rows: (12, 12) and (13, 13)", Claimed(grid, 12, 12, 7, 1) && Claimed(grid, 13, 13, 7, 1));
	Check("rows: (4, 8) and (14, 13) outside the map", Untouched(grid, 4, 8, 3) && Untouched(grid, 14, 13, 3));
	Check("columns: (8, 5), (8, 6), (11, 9), (14, 12)", Claimed(grid, 8, 5, 7, 1) && Claimed(grid, 8, 6, 7, 1)
		&& Claimed(grid, 11, 9, 7, 1) && Claimed(grid, 14, 12, 7, 1));
	Check("columns: (9, 5) outside the map", Untouched(grid, 9, 5, 3));
	Check("columns: not west of X 8 above the rows", Untouched(grid, 7, 5, 3) && Untouched(grid, 3, 5, 3));

	// This region's cells at its level: (4, 6) beside `from`; the quirk's
	// row to->X: (6, 7) (and (7, 7), a ramp cell after); the square
	// between the ends.
	Check("from: (4, 6) region 3 at level 4", Claimed(grid, 4, 6, 3, 4));
	Check("quirk: (6, 7) on the row to->X taken", Claimed(grid, 6, 7, 3, 4));
	Check("quirk: (6, 4) beside `to` not taken", Untouched(grid, 6, 4, 7));
	Check("between: (5, 5), (6, 5), (5, 6), (6, 6)", Claimed(grid, 5, 5, 3, 4) && Claimed(grid, 6, 5, 3, 4)
		&& Claimed(grid, 5, 6, 3, 4) && Claimed(grid, 6, 6, 3, 4));

	// The slope-set tiles: SlopeSetPieces at `from`, + 3 at `to`, region 7,
	// the height plus level 4 less 4.
	CellClass const * const west = Cell(4, 7);
	Check("tile: SlopeSetPieces at from", west->IsoTileTypeIndex == 50 && west->Level == 2 && west->SlopeIndex == 9
		&& grid(4, 7).MapRegionIndex == 7);
	CellClass const * const north = Cell(7, 4);
	Check("tile: SlopeSetPieces + 3 at to", north->IsoTileTypeIndex == 53 && north->Level == 3 && north->SlopeIndex == 11
		&& grid(7, 4).MapRegionIndex == 7);

	// The corner: (7, 7) .. (10, 10), slope 7, tile RampBase + 6.
	Check("corner: four cells down from level 3", Ramp(7, 7, 3, 7, 6) && Ramp(8, 8, 2, 7, 6) && Ramp(9, 9, 1, 7, 6)
		&& Ramp(10, 10, 0, 7, 6));
	Check("corner: (7, 7) region 3 by the quirk's claim", grid(7, 7).MapRegionIndex == 3);
	// West of the corner, row from->Y + j: slope 4, RampBase + 3.
	Check("west: (7, 8); (7, 9), (8, 9); (7, 10) .. (9, 10)", Ramp(7, 8, 2, 4, 3) && Ramp(7, 9, 1, 4, 3)
		&& Ramp(8, 9, 1, 4, 3) && Ramp(7, 10, 0, 4, 3) && Ramp(8, 10, 0, 4, 3) && Ramp(9, 10, 0, 4, 3));
	// North of the corner, column to->X + j: slope 3, RampBase + 2.
	Check("north: (8, 7); (9, 7), (9, 8); (10, 7) .. (10, 9)", Ramp(8, 7, 2, 3, 2) && Ramp(9, 7, 1, 3, 2)
		&& Ramp(9, 8, 1, 3, 2) && Ramp(10, 7, 0, 3, 2) && Ramp(10, 8, 0, 3, 2) && Ramp(10, 9, 0, 3, 2));
	CheckIs("square: slope 7 cells", Slopes(7), 4);
	CheckIs("square: slope 4 cells", Slopes(4), 6);
	CheckIs("square: slope 3 cells", Slopes(3), 6);
	Check("square: the ramp cells' records as claimed", grid(7, 8).MapRegionIndex == 7 && grid(8, 7).MapRegionIndex == 7);
}

// The ends that do not fit: nothing changes.
void TestRefused(W10a::World & world, W20r::Grid & grid)
{
	world.Reset();
	Records(grid, 3);
	Region region;
	auto const nothing = [&grid]() {
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				if (!Untouched(grid, x, y, grid(x, y).MapRegionIndex) || grid(x, y).MapRegionIndex == 7) {
					return false;
				}
			}
		}
		return true;
	};
	CellStruct from = At(4, 7);
	CellStruct to = At(6, 4);
	Check("refused: 2 wide", !region.Self.RampSouthEast(&from, &to, 7) && nothing());
	to = At(7, 5);
	Check("refused: 2 tall", !region.Self.RampSouthEast(&from, &to, 7) && nothing());
	from = At(7, 7);
	to = At(4, 4);
	Check("refused: the ends the other way round", !region.Self.RampSouthEast(&from, &to, 7) && nothing());
	// A third region in the rectangle (2, 2, 13, 13): its far corner.
	from = At(4, 7);
	to = At(7, 4);
	grid(14, 14).MapRegionIndex = 5;
	Check("refused: a third region at (14, 14)", !region.Self.RampSouthEast(&from, &to, 7) && nothing());
	grid(14, 14).MapRegionIndex = 3;
	grid(15, 14).MapRegionIndex = 5;
	grid(14, 15).MapRegionIndex = 5;
	Check("taken: a third region outside the rectangle", region.Self.RampSouthEast(&from, &to, 7));
}

// from (3, 7), to (8, 4): 5 wide, 3 tall.
void TestWide(W10a::World & world, W20r::Grid & grid)
{
	world.Reset();
	Records(grid, 3);
	Region region;
	CellStruct const from = At(3, 7);
	CellStruct const to = At(8, 4);
	Check("wide: true", region.Self.RampSouthEast(&from, &to, 7));
	CheckIs("wide: slope 7 cells", Slopes(7), 4);
	CheckIs("wide: slope 4 cells (2 + 3 + 4 + 5)", Slopes(4), 14);
	CheckIs("wide: slope 3 cells", Slopes(3), 6);
	Check("wide: the corner (8, 7) .. (11, 10)", Ramp(8, 7, 3, 7, 6) && Ramp(11, 10, 0, 7, 6));
	Check("wide: west rows from X 6", Ramp(6, 7, 3, 4, 3) && Ramp(7, 7, 3, 4, 3) && Ramp(8, 8, 2, 4, 3)
		&& Ramp(10, 10, 0, 4, 3) && Cell(5, 7)->SlopeIndex == 0 && Cell(11, 9)->SlopeIndex == 3);
	Check("wide: north column from Y 7", Ramp(9, 7, 2, 3, 2) && Ramp(11, 7, 0, 3, 2) && Ramp(11, 9, 0, 3, 2));
	// `from` (3, 7) is outside the generator's map: no tile there, its
	// claim beside it only at (3, 6).
	Check("wide: no tile at from, outside the map", Cell(3, 7)->IsoTileTypeIndex == 0xFFFF && Cell(3, 7)->Level == 0);
	Check("wide: (3, 6) region 3 at level 4", Cell(3, 6)->Level == 4);
	Check("wide: no tile at to (8, 4), outside the map", Cell(8, 4)->IsoTileTypeIndex == 0xFFFF);
	// The quirk's row 8: (7, 8), (8, 8) taken before the ramp covers them.
	Check("wide: the quirk's cells under the ramp", grid(7, 8).MapRegionIndex == 3 && grid(8, 8).MapRegionIndex == 3);
}

// from (3, 8), to (6, 3): 3 wide, 5 tall.
void TestTall(W10a::World & world, W20r::Grid & grid)
{
	world.Reset();
	Records(grid, 3);
	Region region;
	CellStruct const from = At(3, 8);
	CellStruct const to = At(6, 3);
	Check("tall: true", region.Self.RampSouthEast(&from, &to, 7));
	CheckIs("tall: slope 7 cells", Slopes(7), 4);
	CheckIs("tall: slope 4 cells", Slopes(4), 6);
	CheckIs("tall: slope 3 cells (2 + 3 + 4 + 5)", Slopes(3), 14);
	Check("tall: the corner (6, 8) .. (9, 11)", Ramp(6, 8, 3, 7, 6) && Ramp(9, 11, 0, 7, 6));
	Check("tall: north columns from Y 6", Ramp(6, 6, 3, 3, 2) && Ramp(6, 7, 3, 3, 2) && Ramp(7, 8, 2, 3, 2)
		&& Ramp(9, 10, 0, 3, 2) && Cell(6, 5)->SlopeIndex == 0);
	Check("tall: west rows", Ramp(6, 9, 2, 4, 3) && Ramp(8, 11, 0, 4, 3));
	Check("tall: the tile at to", Cell(6, 3)->IsoTileTypeIndex == 53 && Cell(6, 3)->Level == 3);
	Check("tall: between, (4, 4) .. (5, 7) at level 4", Cell(4, 4)->Level == 4 && Cell(5, 7)->Level == 4);
	Check("tall: east of to from X 7, (7, 4) at level 1", Cell(7, 4)->Level == 1 && grid(7, 4).MapRegionIndex == 7);
}

// Without a grid every cell is region -1: a region numbered -1 takes the
// rectangle; the claims set levels only.
void TestNoGrid(W10a::World & world, W20r::Grid & grid)
{
	world.Reset();
	Records(grid, 9);
	RMG::Cells = nullptr;
	Region region;
	region.Self.ArrayIndex = -1;
	CellStruct const from = At(4, 7);
	CellStruct const to = At(7, 4);
	Check("no grid: true", region.Self.RampSouthEast(&from, &to, 7));
	Check("no grid: the levels", Cell(5, 8)->Level == 1 && Cell(8, 5)->Level == 1 && Cell(4, 6)->Level == 4
		&& Cell(6, 7)->Level == 4 && Cell(5, 5)->Level == 4);
	Check("no grid: the ramp", Ramp(7, 7, 3, 7, 6) && Ramp(9, 10, 0, 4, 3) && Ramp(10, 9, 0, 3, 2));
	Check("no grid: the tiles", Cell(4, 7)->IsoTileTypeIndex == 50 && Cell(7, 4)->IsoTileTypeIndex == 53);
	bool records = true;
	for (int i = 0; i < 256; ++i) {
		records = records && grid.Records[i].MapRegionIndex == 9;
	}
	Check("no grid: no record written", records);
	RMG::Cells = grid.Records;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	{
		W20r::Grid grid;
		W20r::TileSets sets;
		int const slopeSet = IsometricTileTypeClass::SlopeSetPieces;
		IsometricTileTypeClass::SlopeSetPieces = 50;
		W20r::Tiles tiles;
		W20r::RowTile west(50, 1, 2);
		W20r::RowTile north(53, 1, 3);
		west.File.Images[0].RampKind = 9;
		north.File.Images[0].RampKind = 11;
		tiles.Put(50, &west.Type);
		tiles.Put(53, &north.Type);

		TestSquare(world, grid);
		TestRefused(world, grid);
		TestWide(world, grid);
		TestTall(world, grid);
		TestNoGrid(world, grid);

		IsometricTileTypeClass::SlopeSetPieces = slopeSet;
		world.Reset();
	}
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w26c02_rampsoutheast: all passed\n");
	return 0;
}
