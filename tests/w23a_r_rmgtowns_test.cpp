// Wave 23a: the random-map generator's towns and dirt roads
// (mapseed/rmgtowns.cpp): GrowTown, PaveTown, LayDirtRoad and the root
// CreateTowns, on the wave 20a world (16 x 16 cells, the grid of records 16
// a row; tests/w20r_common.h). The tile sets are moved where a lent array
// of 600 tile types has one-cell tiles with pictures: pavement 82 (16),
// MiscPaveTile 140 (14), PavedRoads 500, PavedRoadEnds 520, Medians 540.
// Expected values by hand from the disassembly (the cell counts of the
// generator's map diamonds counted by a two-line Python loop); the draws
// from a captured twin of the generator's Randomizer.
// VERIFIES 0x5A5360
// VERIFIES 0x5A5B50
// VERIFIES 0x5A89D0
// VERIFIES 0x5A5020
#include "w10a_world.h"
#include "w20r_common.h"

#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgroads.h"
#include "runtime/fixes.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

using W20r::At;
using W20r::Cell;
using W10a::Check;
using Sets = IsometricTileTypeClass;

constexpr int Pave = 82;
constexpr int Misc = 140;
constexpr int Roads = 500;
constexpr int Ends = 520;
constexpr int Medians = 540;

struct PaveSets
{
	int Saved[9];
	static int * const * Sets9()
	{
		static int * const sets[9] = {&Sets::PaveTile, &Sets::MiscPaveTile, &Sets::PavedRoads, &Sets::PavedRoadEnds,
			&Sets::Medians, &Sets::RampSmooth, &Sets::DirtRoadJunction, &Sets::DirtRoadCurve, &Sets::DirtRoadSlopes};
		return sets;
	}
	PaveSets()
	{
		int const values[9] = {Pave, Misc, Roads, Ends, Medians, 3300, 300, 300, 450};
		for (int i = 0; i < 9; ++i) {
			Saved[i] = *Sets9()[i];
			*Sets9()[i] = values[i];
		}
	}
	~PaveSets()
	{
		for (int i = 0; i < 9; ++i) {
			*Sets9()[i] = Saved[i];
		}
	}
};

// IsometricTileTypeClass::Array lent 600 entries, all a filler without a
// picture but those set with Put.
struct BigTiles
{
	IsometricTileTypeClass Filler;
	std::vector<IsometricTileTypeClass *> Items;
	W10a::LentArray<IsometricTileTypeClass *> * Lent;
	std::vector<std::unique_ptr<W20r::RowTile>> Owned;

	BigTiles() : Items(600, &Filler)
	{
		Lent = new W10a::LentArray<IsometricTileTypeClass *>(IsometricTileTypeClass::Array, Items.data(), 600);
	}
	~BigTiles() { delete Lent; }
	void Put(int index, IsometricTileTypeClass * type) { Items[static_cast<std::size_t>(index)] = type; }
	// A one-cell tile with a picture, its own index.
	void Single(int index)
	{
		Owned.push_back(std::make_unique<W20r::RowTile>(index, 1, 0));
		Put(index, &Owned.back()->Type);
	}
	void Fill() { std::fill(Items.begin(), Items.end(), &Filler); }
};

void ClearCells(W20r::Grid & grid)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			CellClass * const cell = Cell(x, y);
			cell->IsoTileTypeIndex = 0xFFFF;
			cell->SubTileIndex = 0;
			cell->SlopeIndex = 0;
			cell->FirstObject = nullptr;
			cell->OverlayTypeIndex = -1;
			cell->Level = 0;
			RMGCellDataStruct & record = grid(x, y);
			record.unknown_3C = 0;
			record.unknown_bool_45 = false;
			record.unknown_bool_46 = false;
		}
	}
}

void Map(int width, int limit)
{
	RMG::MapWidth = width;
	RMG::MapLimit = limit;
}

int Tile(int x, int y)
{
	return Cell(x, y)->IsoTileTypeIndex;
}

bool Listed(DynamicVectorClass<CellStruct> const & list, int x, int y)
{
	for (int i = 0; i < list.Count; ++i) {
		if (list.Items[i].X == x && list.Items[i].Y == y) {
			return true;
		}
	}
	return false;
}

// Size 0: nothing taken, no draw; the start's record is marked and every
// walked record's +0x3C cleared first.
void TestGrowTownNone(W20r::Grid & grid)
{
	Map(4, 26);
	ClearCells(grid);
	CellClass * const walked = W20r::WalkedCells().front();
	RMGCellDataStruct & far = grid(walked->MapCoords.X, walked->MapCoords.Y);
	far.unknown_3C = 7;
	CellStruct const start = At(8, 8);
	Randomizer const before = MapSeedRandomizer;
	Check("GrowTown: size 0 answers null (fix)", RMG::GrowTown(&start, 0) == nullptr);
	Check("GrowTown: size 0, no draw (fix)", W20r::DrewTimes(before, 0));
	Check("GrowTown: size 0, the start's record marked (fix)", grid(8, 8).unknown_3C == 1);
	Check("GrowTown: the walk clears +0x3C (fix)", walked == Cell(8, 8) || far.unknown_3C == 0);
	Check("GrowTown: size 0, the start not paved (fix)", Tile(8, 8) == 0xFFFF);
}

// Ten cells of the small diamond (77 cells): fewer than 101 taken, so the
// pavement goes back and null comes. An overlay, a cell kept clear (+0x45)
// and a cell with a tile are never queued; every other queued cell drew
// once for its key.
void TestGrowTownFails(W20r::Grid & grid)
{
	Map(4, 26);
	ClearCells(grid);
	Cell(9, 8)->OverlayTypeIndex = 3;
	grid(7, 8).unknown_bool_45 = true;
	Cell(8, 9)->IsoTileTypeIndex = 5;
	CellStruct const start = At(8, 8);
	Randomizer const before = MapSeedRandomizer;
	Check("GrowTown: a small town answers null", RMG::GrowTown(&start, 10) == nullptr);
	int marked = 0;
	bool restored = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			if (grid(x, y).unknown_3C == 1) {
				++marked;
			}
			if (!(x == 8 && y == 9) && Tile(x, y) != 0xFFFF) {
				restored = false;
			}
		}
	}
	Check("GrowTown: the pavement taken back", restored && Tile(8, 9) == 5);
	Check("GrowTown: ten cells taken, each met", marked >= 10 && grid(8, 8).unknown_3C == 1);
	Check("GrowTown: overlay, kept and tiled cells never met",
		grid(9, 8).unknown_3C == 0 && grid(7, 8).unknown_3C == 0 && grid(8, 9).unknown_3C == 0);
	Check("GrowTown: one draw per queued cell", W20r::DrewTimes(before, marked - 1));
	Check("GrowTown: +0x45 left alone", grid(7, 8).unknown_bool_45 && !grid(8, 8).unknown_bool_45);
}

// The large diamond (MapWidth 12, MapLimit 28): its 144 cells in the
// world all taken (the cells past the world's edge are InvalidCell, given
// a tile here), filling 144 * 1.6 = 230.4 > 15 * 15 of their rectangle:
// kept. The cells next to the out-of-world cells (X or Y 15) leave the
// list; the rest are kept clear and Count / 3 MiscPaveTile pieces drawn.
void TestGrowTownKept(W20r::Grid & grid)
{
	Map(12, 28);
	ClearCells(grid);
	int const invalid = MapClass::InvalidCell.IsoTileTypeIndex;
	MapClass::InvalidCell.IsoTileTypeIndex = 5;
	CellStruct const start = At(8, 8);
	Randomizer const before = MapSeedRandomizer;
	DynamicVectorClass<CellStruct> * const list = RMG::GrowTown(&start, 200);
	Check("GrowTown: a large town is kept", list != nullptr);
	if (list != nullptr) {
		Check("GrowTown: the list's increment is size + 2", list->CapacityIncrement == 202);
		Check("GrowTown: the start listed", Listed(*list, 8, 8));
		bool edge = false;
		for (int i = 4; i <= 13; ++i) {
			edge = edge || Listed(*list, 15, i) || Listed(*list, i, 15);
		}
		Check("GrowTown: the cells by the world's edge left out", !edge && list->Count <= 124 && list->Count > 0);
		Check("GrowTown: the left-out cells stay paved", Tile(15, 8) == Pave && Tile(8, 15) == Pave
			&& !grid(15, 8).unknown_bool_45);
		bool kept = true;
		int pieces = 0;
		for (int i = 0; i < list->Count; ++i) {
			CellStruct const c = list->Items[i];
			int const tile = Tile(c.X, c.Y);
			kept = kept && grid(c.X, c.Y).unknown_bool_45 && (tile == Pave || (tile >= Misc && tile <= Misc + 6));
			if (tile >= Misc + 4 && tile <= Misc + 6) {
				// A 2 x 2 piece only on kept cells.
				for (int dx = 0; dx < 2; ++dx) {
					for (int dy = 0; dy < 2; ++dy) {
						kept = kept && grid(c.X + dx, c.Y + dy).unknown_bool_45;
					}
				}
			}
			if (tile != Pave) {
				++pieces;
			}
		}
		Check("GrowTown: listed cells kept clear, paved or a piece", kept);
		Check("GrowTown: at most Count / 3 pieces", pieces <= list->Count / 3);
		int marked = 0;
		for (int i = 0; i < 16 * 16; ++i) {
			if (grid.Records[i].unknown_3C == 1) {
				++marked;
			}
		}
		Check("GrowTown: all 144 cells met", marked == 144);
		Check("GrowTown: 143 key draws, then two per piece round",
			W20r::DrewTimes(before, 143 + 2 * (list->Count / 3)));
		delete list;
	}
	MapClass::InvalidCell.IsoTileTypeIndex = invalid;
}

// Neither section: a 4 x 3 rectangle lays nothing and draws nothing.
void TestPaveTownSmall(W20r::Grid & grid)
{
	Map(12, 28);
	ClearCells(grid);
	DynamicVectorClass<CellStruct> cells;
	cells.AddItem(At(7, 7));
	cells.AddItem(At(10, 9));
	Cell(8, 8)->IsoTileTypeIndex = Pave;
	Randomizer const before = MapSeedRandomizer;
	RMG::PaveTown(cells);
	Check("PaveTown: a small town, no draw", W20r::DrewTimes(before, 0));
	Check("PaveTown: a small town, nothing laid", Tile(8, 8) == Pave && Tile(7, 7) == 0xFFFF);
}

// The streets across over an 8 x 8 paved town at (7, 7): one walk from
// (7, 9) to (14, 9) less a draw b of 0 .. 3 (seven cells walked); a street
// when at least six cells are left (b <= 1): a road end at (7, 9) (no
// room west), roads to the end and a junction or road end there (a coin);
// else the next walk from (7, 11) is five cells and nothing is laid.
void TestPaveTownAcross(W20r::Grid & grid)
{
	bool shortSeen = false;
	bool junction = false;
	bool roadEnd = false;
	bool ok = true;
	for (int trial = 0; trial < 80 && !(shortSeen && junction && roadEnd); ++trial) {
		Map(12, 28);
		ClearCells(grid);
		MapSeedRandomizer = Randomizer(4000u + static_cast<unsigned>(trial));
		DynamicVectorClass<CellStruct> cells;
		for (int y = 7; y <= 14; ++y) {
			for (int x = 7; x <= 14; ++x) {
				Cell(x, y)->IsoTileTypeIndex = Pave;
				cells.AddItem(At(x, y));
			}
		}
		Randomizer const before = MapSeedRandomizer;
		int const back = MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3);
		int const coin = back <= 1 ? MapSeed_DrawScaled(4.656612874161595e-10, 0.0, 1) : -1;
		MapSeedRandomizer = before;
		RMG::PaveTown(cells);
		std::vector<int> expected(256, 0xFFFF);
		for (int y = 7; y <= 14; ++y) {
			for (int x = 7; x <= 14; ++x) {
				expected[static_cast<std::size_t>(y * 16 + x)] = Pave;
			}
		}
		if (back <= 1) {
			expected[9 * 16 + 7] = Ends + 2;
			for (int x = 8; x <= 13 - back; ++x) {
				expected[static_cast<std::size_t>(9 * 16 + x)] = Roads;
			}
			expected[static_cast<std::size_t>(9 * 16 + 14 - back)] = coin != 0 ? Roads + 10 : Ends;
			junction = junction || coin != 0;
			roadEnd = roadEnd || coin == 0;
		} else {
			shortSeen = true;
		}
		for (int i = 0; i < 256; ++i) {
			ok = ok && Tile(i % 16, i / 16) == expected[static_cast<std::size_t>(i)];
		}
		ok = ok && W20r::DrewTimes(before, back <= 1 ? 2 : 1);
	}
	Check("PaveTown: the streets across", ok);
	Check("PaveTown: across, short walks and both ends seen", shortSeen && junction && roadEnd);
}

// The streets down: the town's rectangle (6, 3) 9 x 9 from two corner
// cells, one pavement cell at (11, 8). The rows across (5 and 7) have no
// pavement. Down from (11, 3): the start is (11, 8) moved up by a draw of
// 0 .. 5 (at most to row 5); the walk ends at row 12 (less a draw of 0 ..
// 3 when it went past six rows); the street: a junction three rows up or
// a road end at the start (a coin), roads, then a junction or road end at
// the end (a coin).
void TestPaveTownDown(W20r::Grid & grid)
{
	bool topJunction = false;
	bool topEnd = false;
	bool tailJunction = false;
	bool tailEnd = false;
	bool farStart = false;
	bool ok = true;
	for (int trial = 0; trial < 120 && !(topJunction && topEnd && tailJunction && tailEnd && farStart); ++trial) {
		Map(12, 28);
		ClearCells(grid);
		MapSeedRandomizer = Randomizer(7000u + static_cast<unsigned>(trial));
		Cell(11, 8)->IsoTileTypeIndex = Pave;
		DynamicVectorClass<CellStruct> cells;
		cells.AddItem(At(6, 3));
		cells.AddItem(At(14, 11));
		Randomizer const before = MapSeedRandomizer;
		int const steps = MapSeed_DrawIndex(6);
		int const start = 8 - std::min(steps, 3);
		int const back = start == 5 ? MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3) : 0;
		int const end = 12 - back;
		int const top = MapSeed_DrawScaled(4.656612874161595e-10, 0.0, 1);
		int const tail = MapSeed_DrawScaled(4.656612874161595e-10, 0.0, 1);
		MapSeedRandomizer = before;
		RMG::PaveTown(cells);
		std::vector<int> expected(256, 0xFFFF);
		expected[8 * 16 + 11] = Pave;
		if (top != 0) {
			expected[static_cast<std::size_t>((start - 3) * 16 + 11)] = Roads + 13;
		} else {
			expected[static_cast<std::size_t>(start * 16 + 11)] = Ends + 1;
		}
		for (int y = start + 1; y < end; ++y) {
			expected[static_cast<std::size_t>(y * 16 + 11)] = Roads + 1;
		}
		expected[static_cast<std::size_t>(end * 16 + 11)] = tail != 0 ? Roads + 12 : Ends + 3;
		for (int i = 0; i < 256; ++i) {
			ok = ok && Tile(i % 16, i / 16) == expected[static_cast<std::size_t>(i)];
		}
		ok = ok && W20r::DrewTimes(before, start == 5 ? 4 : 3);
		topJunction = topJunction || top != 0;
		topEnd = topEnd || top == 0;
		tailJunction = tailJunction || tail != 0;
		tailEnd = tailEnd || tail == 0;
		farStart = farStart || start == 5;
	}
	Check("PaveTown: the streets down", ok);
	Check("PaveTown: down, both starts, both ends and a long walk seen",
		topJunction && topEnd && tailJunction && tailEnd && farStart);
}

// Quirk: the columns of the streets down are counted from the height less
// 5: a 9 x 8 rectangle gets none (8 - 5 is not above 3), though its width
// less 5 would be.
void TestPaveTownHeightQuirk(W20r::Grid & grid)
{
	Map(12, 28);
	ClearCells(grid);
	Cell(11, 8)->IsoTileTypeIndex = Pave;
	DynamicVectorClass<CellStruct> cells;
	cells.AddItem(At(6, 3));
	cells.AddItem(At(14, 10));
	Randomizer const before = MapSeedRandomizer;
	RMG::PaveTown(cells);
	Check("PaveTown: the height counts the columns", W20r::DrewTimes(before, 0) && Tile(11, 8) == Pave);
}

// The junction tiles 300 .. 310 from a drawn one: none fits on a cell with
// a tile, so false after the one draw.
void TestLayDirtRoadNone(W20r::Grid & grid, BigTiles & tiles)
{
	Map(4, 26);
	ClearCells(grid);
	tiles.Fill();
	for (int i = 300; i <= 310; ++i) {
		tiles.Single(i);
	}
	Cell(8, 8)->IsoTileTypeIndex = 5;
	CellStruct const at = At(8, 8);
	Randomizer const before = MapSeedRandomizer;
	Check("LayDirtRoad: no junction fits", !RMG::LayDirtRoad(&at));
	Check("LayDirtRoad: no junction, one draw", W20r::DrewTimes(before, 1) && Tile(8, 8) == 5);
}

// Only tile 300 fits (the others have a second cell over a tile): laid,
// piece 50 (DirtRoadCurve 250) has no joints, so one entry was handled:
// false, the tile left in place, one draw.
void TestLayDirtRoadDeadEnd(W20r::Grid & grid, BigTiles & tiles)
{
	Map(4, 26);
	ClearCells(grid);
	tiles.Fill();
	tiles.Single(300);
	W20r::RowTile wide(301, 2, 0);
	for (int i = 301; i <= 310; ++i) {
		tiles.Put(i, &wide.Type);
	}
	Cell(9, 8)->IsoTileTypeIndex = 5;
	int const curve = Sets::DirtRoadCurve;
	Sets::DirtRoadCurve = 250;
	CellStruct const at = At(8, 8);
	Randomizer const before = MapSeedRandomizer;
	Check("LayDirtRoad: a dead end answers false", !RMG::LayDirtRoad(&at));
	Check("LayDirtRoad: the dead end laid", Tile(8, 8) == 300 && Tile(9, 8) == 5);
	Check("LayDirtRoad: the dead end, one draw", W20r::DrewTimes(before, 1));
	Sets::DirtRoadCurve = curve;
	tiles.Fill();
}

// A two-joint junction (pieces 0 .. 10) whose joints find no end piece
// (every cell round it has a tile): the junction is cleared again, nothing
// marked, false.
void TestLayDirtRoadUndone(W20r::Grid & grid, BigTiles & tiles)
{
	Map(4, 26);
	ClearCells(grid);
	tiles.Fill();
	int saved[109];
	for (int i = 0; i < 109; ++i) {
		saved[i] = RMG::DirtRoadPieces[i].TileIndex;
		RMG::DirtRoadPieces[i].TileIndex = i < 101 ? 300 + i : 450 + i - 101;
	}
	W20r::RowTile one(300, 1, 0);
	for (int i = 300; i <= 400; ++i) {
		tiles.Put(i, &one.Type);
	}
	for (int i = 450; i < 458; ++i) {
		tiles.Put(i, &one.Type);
	}
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			Cell(x, y)->IsoTileTypeIndex = 5;
		}
	}
	Cell(8, 8)->IsoTileTypeIndex = 0xFFFF;
	CellStruct const at = At(8, 8);
	Check("LayDirtRoad: undone answers false", !RMG::LayDirtRoad(&at));
	bool others = true;
	bool marks = false;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			others = others && ((x == 8 && y == 8) || Tile(x, y) == 5);
			marks = marks || grid(x, y).unknown_bool_46;
		}
	}
	Check("LayDirtRoad: the junction cleared again", Tile(8, 8) == 0xFFFF && others && !marks);
	for (int i = 0; i < 109; ++i) {
		RMG::DirtRoadPieces[i].TileIndex = saved[i];
	}
	tiles.Fill();
}

// UrbanPresence 0: (0 + 0.32) * 3 = 0.96, no town; the pieces' tiles are
// set (DirtRoadCurve + i, DirtRoadSlopes + i - 101) and nothing is drawn.
void TestCreateTownsNone(W20r::Grid & grid)
{
	Map(4, 26);
	ClearCells(grid);
	int saved[109];
	for (int i = 0; i < 109; ++i) {
		saved[i] = RMG::DirtRoadPieces[i].TileIndex;
		RMG::DirtRoadPieces[i].TileIndex = -9;
	}
	MapSeedClass & seed = *new MapSeedClass;
	seed.UrbanPresence = 0;
	Randomizer const before = MapSeedRandomizer;
	seed.CreateTowns();
	bool set = true;
	for (int i = 0; i < 109; ++i) {
		set = set && RMG::DirtRoadPieces[i].TileIndex == (i < 101 ? 300 + i : 450 + i - 101);
	}
	Check("CreateTowns: the pieces' tiles", set);
	Check("CreateTowns: UrbanPresence 0, no draw", W20r::DrewTimes(before, 0));
	for (int i = 0; i < 109; ++i) {
		RMG::DirtRoadPieces[i].TileIndex = saved[i];
	}
}

// UrbanPresence 1: three wanted, every round a town (1 - 1 is at most any
// draw), its size 100 .. 2000 in the 77-cell diamond: every town fails, so
// ten rounds end it with the map as it was.
void TestCreateTownsSmallMap(W20r::Grid & grid)
{
	Map(4, 26);
	ClearCells(grid);
	MapSeedClass & seed = *new MapSeedClass;
	seed.UrbanPresence = 1;
	Randomizer const before = MapSeedRandomizer;
	seed.CreateTowns();
	bool unchanged = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			unchanged = unchanged && Tile(x, y) == 0xFFFF && !grid(x, y).unknown_bool_45;
		}
	}
	Check("CreateTowns: towns that never fit leave the map", unchanged);
	Check("CreateTowns: it drew", !W20r::DrewTimes(before, 0));
}

// UrbanPresence 1 on the large diamond, every record of its cells in the
// world carrying its cell: a town is grown, paved and kept. The rules here
// know no CITY or civilian names: the executable makes them from the type
// lists' entry -1 (garbage), so this runs under Fixes only, where FIX
// MapSeedTownUnknownType places none.
void TestCreateTownsLarge(W20r::Grid & grid)
{
	Map(12, 28);
	ClearCells(grid);
	int const invalid = MapClass::InvalidCell.IsoTileTypeIndex;
	MapClass::InvalidCell.IsoTileTypeIndex = 5;
	std::vector<CellStruct> saved(256);
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			saved[static_cast<std::size_t>(y * 16 + x)] = grid(x, y).Coords;
			bool const inside = x + y > 12 && x - y < 12 && y - x < 12 && x + y <= 28;
			grid(x, y).Coords = inside ? At(x, y) : At(0, 0);
		}
	}
	MapSeedRandomizer = Randomizer(99u);
	MapSeedClass & seed = *new MapSeedClass;
	seed.UrbanPresence = 1;
	seed.CreateTowns();
	int paved = 0;
	int kept = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			int const tile = Tile(x, y);
			if ((tile >= Pave && tile < Pave + 16) || (tile >= Misc && tile < Misc + 14) || (tile >= Roads && tile < Roads + 16)
				|| (tile >= Ends && tile < Ends + 4) || (tile >= Medians && tile < Medians + 16)) {
				++paved;
			}
			if (grid(x, y).unknown_bool_45) {
				++kept;
			}
		}
	}
	Check("CreateTowns: a town is kept on the large map (fix)", paved > 100 && kept > 0 && kept <= paved);
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).Coords = saved[static_cast<std::size_t>(y * 16 + x)];
		}
	}
	MapClass::InvalidCell.IsoTileTypeIndex = invalid;
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	W20r::Grid grid;
	W20r::TileSets sets;
	PaveSets pave;
	BigTiles tiles;
	MapSeedRandomizer = Randomizer(12345);

	auto paveTiles = [&tiles]() {
		tiles.Fill();
		for (int i = 0; i < 7; ++i) {
			tiles.Single(Misc + i);
		}
		for (int i = 0; i < 16; ++i) {
			tiles.Single(Roads + i);
			tiles.Single(Medians + i);
		}
		for (int i = 0; i < 4; ++i) {
			tiles.Single(Ends + i);
		}
	};
	paveTiles();
	// Size 0: the executable writes the start's node into an empty block
	// (an overrun); FIX MapSeedTownNoNodes keeps one node.
	if constexpr (Fixes::Enabled) {
		TestGrowTownNone(grid);
	}
	TestGrowTownFails(grid);
	TestGrowTownKept(grid);
	// The cells past the world's edge are blank for the street walks.
	int const invalid = MapClass::InvalidCell.IsoTileTypeIndex;
	MapClass::InvalidCell.IsoTileTypeIndex = 0xFFFF;
	TestPaveTownSmall(grid);
	TestPaveTownAcross(grid);
	TestPaveTownDown(grid);
	TestPaveTownHeightQuirk(grid);
	MapClass::InvalidCell.IsoTileTypeIndex = invalid;
	TestLayDirtRoadNone(grid, tiles);
	TestLayDirtRoadDeadEnd(grid, tiles);
	TestLayDirtRoadUndone(grid, tiles);
	TestCreateTownsNone(grid);
	TestCreateTownsSmallMap(grid);
	paveTiles();
	if constexpr (Fixes::Enabled) {
		TestCreateTownsLarge(grid);
	}
	ClearCells(grid);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
