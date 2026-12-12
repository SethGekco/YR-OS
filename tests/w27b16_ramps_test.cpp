// VERIFIES 0x590970 (MapRegionClass::PlaceRamp)
// VERIFIES 0x5910F0 (MapRegionClass::RampSouth)
// VERIFIES 0x591740 (MapRegionClass::RampEast)
// VERIFIES 0x591D80 (MapRegionClass::RampNorth)
// VERIFIES 0x592440 (MapRegionClass::RampWest)
// VERIFIES 0x593030 (MapRegionClass::RampNorthEast)
// VERIFIES 0x593550 (MapRegionClass::RampNorthWest)
// VERIFIES 0x593AF0 (MapRegionClass::RampSouthWest)
//
// The random-map generator's ramps between two regions of different levels
// (wave 27 batch w27b16): the four straight placers, three of the corner
// placers (the fourth, RampSouthEast, is w26c02's) and the dispatcher that
// picks one. The wave 10a world of 16 x 16 cells is too small for the
// dispatcher's rectangles (16 and 17 cells across), so this test lays its
// own map of 32 x 32 cells (the 512-wide pointer layout, every cell with
// x + y above 0 usable) and a grid of 32 records a row; the generator's map
// is MapWidth 16, MapLimit 48 (x + y in 17 .. 48, x and y less than 16
// apart), so that the claims near its edge show RMG::IsInsideMap's test.
// This region is 3 at level 6, the lower one 7 at level 2 (listed for
// RMG::FindRegion), a third region 5 only blocks rectangles; RampBase 3200,
// the slope set at 50 (one-cell tiles, piece k with RampKind 20 + k and the
// heights 1, 2, 3, 1, 2, 3, ...). The records start as a checkerboard of 3
// and 7 so that every claim shows. Every case compares all 1,024 cells and
// records with what the disassembly says it writes, in its order (claims,
// pieces, slope, ramp). Expected values by hand from the disassembly; the
// slope tables read from the executable's data.
#include "w20r_common.h"

#include "astar/astarclass.h"
#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"

#include <cstdio>
#include <initializer_list>
#include <memory>
#include <vector>

namespace {

using W20r::At;

constexpr int Side = 32;
constexpr int Pieces = 50;     // IsometricTileTypeClass::SlopeSetPieces here
constexpr int RampBase = 3200; // W20r::TileSets
constexpr int Self = 3;
constexpr int SelfLevel = 6;
constexpr int Low = 7;
constexpr int LowLevel = 2;
constexpr int Third = 5;

// The slope set's pieces: heights (RampKind 20 + k).
int const Heights[10] = {1, 2, 3, 1, 2, 3, 1, 2, 3, 1};

// The level steps of a slope's five cells (0x82AF3C, 0x82AF78, 0x82AFB4,
// 0x82AFF0, all the same) and each straight placer's slopes, row 0 (the
// ends offset one way) and row 1 (0x82AF50, 0x82AF8C, 0x82AFC8, 0x82B004:
// words read as bytes), from the executable's data.
int const Steps[5] = {3, 2, 1, 0, 0};
int const SouthRows[2][5] = {{11, 15, 15, 15, 7}, {12, 16, 16, 16, 8}};
int const EastRows[2][5] = {{10, 14, 14, 14, 6}, {11, 15, 15, 15, 7}};
int const NorthRows[2][5] = {{10, 14, 14, 14, 6}, {9, 13, 13, 13, 5}};
int const WestRows[2][5] = {{9, 13, 13, 13, 5}, {12, 16, 16, 16, 8}};

// The generator's map (MapWidth 16, MapLimit 48), by hand.
bool Inside(int x, int y)
{
	return x + y > 16 && x - y < 16 && y - x < 16 && x + y <= 48;
}

void Report(char const * what, char const * part, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s: %s\n", what, part);
		++W10a::failures;
	}
}

// The map of 32 x 32 cells, its grid and the generator's map, installed
// for the test's run and put back afterwards.
struct World
{
	std::vector<CellClass *> Pointers;
	std::vector<CellClass> Storage;
	CellClass ** SavedItems;
	int SavedCapacity;
	RectangleStruct SavedMapRect;
	RectangleStruct SavedVisible;
	int SavedDimension;
	int SavedWidth;
	int SavedLimit;
	RMGCellDataStruct * SavedCells;
	RMGCellDataStruct * Records;

	World() : Pointers(0x40000, nullptr), Storage(Side * Side)
	{
		MapClass & map = MapClass::Instance;
		SavedItems = map.Cells.Items;
		SavedCapacity = map.Cells.Capacity;
		SavedMapRect = map.MapRect;
		SavedVisible = map.VisibleRect;
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass & cell = Cell(x, y);
				cell.MapCoords = At(x, y);
				Pointers[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
		map.Cells.Items = Pointers.data();
		map.Cells.Capacity = static_cast<int>(Pointers.size());
		// IsWithinUsableArea: 4 - 4 + level < x + y, x + y <= 122 + level,
		// x - y < 76, y - x < 44.
		map.MapRect = RectangleStruct{0, 0, 4, 11};
		map.VisibleRect = RectangleStruct{-20, -2, 60, 60};
		SavedDimension = AStarClass::MapCellDimension;
		AStarClass::MapCellDimension = Side;
		Records = RMG::NewGrid();
		SavedCells = RMG::Cells;
		RMG::Cells = Records;
		SavedWidth = RMG::MapWidth;
		SavedLimit = RMG::MapLimit;
		RMG::MapWidth = 16;
		RMG::MapLimit = 48;
	}
	~World()
	{
		MapClass & map = MapClass::Instance;
		map.Cells.Items = SavedItems;
		map.Cells.Capacity = SavedCapacity;
		map.MapRect = SavedMapRect;
		map.VisibleRect = SavedVisible;
		RMG::Cells = SavedCells;
		RMG::DeleteGrid(Records);
		AStarClass::MapCellDimension = SavedDimension;
		RMG::MapWidth = SavedWidth;
		RMG::MapLimit = SavedLimit;
	}
	World(World const &) = delete;
	World & operator=(World const &) = delete;

	CellClass & Cell(int x, int y) { return Storage[static_cast<std::size_t>(y * Side + x)]; }
	RMGCellDataStruct & Record(int x, int y) { return Records[y * Side + x]; }

	// Bare cells, the records a checkerboard of this region and the lower.
	void Reset()
	{
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass & cell = Cell(x, y);
				cell.IsoTileTypeIndex = 0xFFFF;
				cell.Level = 0;
				cell.SlopeIndex = 0;
				cell.SubTileIndex = 0;
				Record(x, y).MapRegionIndex = (x + y) % 2 == 0 ? Self : Low;
			}
		}
		MapClass::InvalidCell.IsoTileTypeIndex = 0xFFFF;
		RMG::Cells = Records;
	}
};

// This region (or, without a grid, region -1) and the lower one, listed.
struct Regions
{
	MapRegionClass Mine;
	MapRegionClass Lower;

	explicit Regions(int index = Self)
	{
		Mine.ArrayIndex = index;
		Mine.Level = SelfLevel;
		Lower.ArrayIndex = Low;
		Lower.Level = LowLevel;
		MapRegionClass::Array.AddItem(&Lower);
	}
	~Regions() { MapRegionClass::Array.Clear(); }
};

// What each cell and record should hold.
struct Want
{
	int Region;
	int Level;
	int Slope;
	int Tile;
	int Sub;
};

struct Expect
{
	Want Cells[Side][Side];
	bool Grid;

	Expect(World & world, bool grid) : Grid(grid)
	{
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass const & cell = world.Cell(x, y);
				Cells[y][x] = Want{world.Record(x, y).MapRegionIndex, cell.Level, cell.SlopeIndex, cell.IsoTileTypeIndex,
					cell.SubTileIndex};
			}
		}
	}
	Want & operator()(int x, int y) { return Cells[y][x]; }
};

// A claim: the cells x in [x0, x1) of the rows [y0, y1) inside the
// generator's map join `region` at `level`.
void Claim(Expect & e, int x0, int x1, int y0, int y1, int region, int level)
{
	for (int y = y0; y < y1; ++y) {
		for (int x = x0; x < x1; ++x) {
			if (!Inside(x, y)) {
				continue;
			}
			if (e.Grid) {
				e(x, y).Region = region;
			}
			e(x, y).Level = level;
		}
	}
}

// RMG::PlaceTile of slope-set piece k (one cell, inside the map only),
// the lower region's, at its height plus this region's level less 4.
void Piece(Expect & e, int k, int x, int y)
{
	if (!Inside(x, y)) {
		return;
	}
	Want & w = e(x, y);
	w.Sub = 0;
	w.Tile = Pieces + k;
	w.Level = Heights[k] + SelfLevel - 4;
	w.Slope = 20 + k;
	if (e.Grid) {
		w.Region = Low;
	}
}

// A cell of the slope across a straight ramp: its step plus this region's
// level less 4, the slope and the ramp tile RampBase + slope - 1; the
// record left alone.
void Slope(Expect & e, int x, int y, int step, int slope)
{
	Want & w = e(x, y);
	w.Level = step + SelfLevel - 4;
	w.Slope = slope;
	w.Sub = 0;
	w.Tile = RampBase + slope - 1;
}

// A ramp cell of a straight placer: the record joins the lower region (no
// test of the generator's map).
void Ramp(Expect & e, int x, int y, int level, int slope, int tile)
{
	Want & w = e(x, y);
	if (e.Grid) {
		w.Region = Low;
	}
	w.Slope = slope;
	w.Level = level;
	w.Tile = RampBase + tile;
	w.Sub = 0;
}

// A ramp cell of a corner placer: the record left alone.
void Corner(Expect & e, int x, int y, int level, int slope, int tile)
{
	Want & w = e(x, y);
	w.Slope = slope;
	w.Level = level;
	w.Tile = RampBase + tile;
	w.Sub = 0;
}

void Compare(char const * what, World & world, Expect & e)
{
	int bad = 0;
	for (int y = 0; y < Side; ++y) {
		for (int x = 0; x < Side; ++x) {
			Want const & want = e(x, y);
			CellClass const & cell = world.Cell(x, y);
			Want const got{world.Record(x, y).MapRegionIndex, cell.Level, cell.SlopeIndex, cell.IsoTileTypeIndex, cell.SubTileIndex};
			if (got.Region != want.Region || got.Level != want.Level || got.Slope != want.Slope || got.Tile != want.Tile
				|| got.Sub != want.Sub) {
				if (bad < 4) {
					std::printf("  %s (%d, %d): region %d/%d level %d/%d slope %d/%d tile %d/%d sub %d/%d (got/expected)\n",
						what, x, y, got.Region, want.Region, got.Level, want.Level, got.Slope, want.Slope, got.Tile, want.Tile,
						got.Sub, want.Sub);
				}
				++bad;
			}
		}
	}
	if (bad != 0) {
		std::printf("FAIL %s: %d cell(s) differ\n", what, bad);
		++W10a::failures;
	}
	Report(what, "the map's InvalidCell untouched", MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF);
}

// The generator's in-line draw of 0 or 1 (a raw draw times 2 / (2^32 - 1),
// 0x7ED8B0, chopped; drawn again above 1, which a chopped product never
// is): 1 from a raw draw of 2^31 up, else 0. A model by hand.
int TwinPick(Randomizer & twin)
{
	unsigned const raw = static_cast<unsigned>(twin.Random());
	return raw >= 0x80000000u ? 1 : 0;
}

// A seed whose first in-line draws are `first` and `second` (-1: any).
unsigned SeedFor(int first, int second = -1)
{
	for (unsigned seed = 1;; ++seed) {
		Randomizer twin(seed);
		if (TwinPick(twin) != first) {
			continue;
		}
		if (second >= 0 && TwinPick(twin) != second) {
			continue;
		}
		return seed;
	}
}

using Placer = bool (MapRegionClass::*)(CellStruct const *, CellStruct const *, int);

struct Blocker
{
	int X;
	int Y;
};

// One placer call on a fresh world (`blockers` the third region's), the
// generator's Randomizer seeded for a first draw `pick` (-1: none drawn);
// then the answer, the raw draws and every cell against `paint`. Without
// `grid` RMG::Cells is null and this region is -1.
template <typename Paint>
void Run(World & world, char const * what, Placer placer, CellStruct from, CellStruct to, bool answer, int pick, Paint paint,
	std::initializer_list<Blocker> blockers = {}, bool grid = true)
{
	world.Reset();
	for (Blocker const & b : blockers) {
		world.Record(b.X, b.Y).MapRegionIndex = Third;
	}
	Regions regions(grid ? Self : -1);
	Expect e(world, grid);
	paint(e, regions.Mine.ArrayIndex);
	MapSeedRandomizer = Randomizer(SeedFor(pick < 0 ? 0 : pick));
	Randomizer const before = MapSeedRandomizer;
	if (!grid) {
		RMG::Cells = nullptr;
	}
	bool const got = (regions.Mine.*placer)(&from, &to, Low);
	RMG::Cells = world.Records;
	Report(what, "answer", got == answer);
	Report(what, "raw draws", W20r::DrewTimes(before, pick < 0 ? 0 : 1));
	Compare(what, world, e);
}

void Nothing(Expect &, int)
{
}

// RampSouth (0x5910F0), `from` west, `to` east.

// From (10, 16) to (20, 16): the rectangle 5, 13, 19, 11; half 8; the
// claims end at row 26 (rect.Y + rect.H + 2); the ramp 5 across.
void South1(Expect & e, int self)
{
	Claim(e, 5, 15, 17, 26, Low, LowLevel);
	Claim(e, 15, 25, 17, 26, Low, LowLevel);
	Claim(e, 9, 15, 15, 17, self, SelfLevel);
	Claim(e, 14, 21, 15, 17, self, SelfLevel);
	Piece(e, 0, 10, 16);
	Piece(e, 1, 18, 16);
	for (int y = 16; y <= 19; ++y) {
		for (int x = 13; x <= 17; ++x) {
			Ramp(e, x, y, 5 - (y - 16), 4, 3);
		}
	}
}

// From (10, 15) to (21, 17), down by 2 (row 1): the rectangle 5, 12, 20,
// 13; half 9. Pick 0: the slope at X 17 (slopeX 4), the ramp at (13, 15);
// pick 1: the slope at X 13, the ramp moved by (2, 2).
void South2(Expect & e, int self, int pick)
{
	Claim(e, 5, 16, 16, 27, Low, LowLevel);
	Claim(e, 15, 26, 18, 27, Low, LowLevel);
	Claim(e, 9, 16, 14, 16, self, SelfLevel);
	Claim(e, 14, 22, 14, 18, self, SelfLevel);
	Piece(e, 0, 10, 15);
	Piece(e, 1, 19, 17);
	int const sx = pick == 0 ? 17 : 13;
	for (int i = 0; i < 2; ++i) {
		for (int k = 0; k < 5; ++k) {
			Slope(e, sx + i, 15 + k + i, Steps[k], SouthRows[1][k]);
		}
	}
	int const rx = pick == 0 ? 13 : 15;
	int const ry = pick == 0 ? 15 : 17;
	for (int y = ry; y < ry + 4; ++y) {
		for (int x = rx; x < rx + 4; ++x) {
			Ramp(e, x, y, 5 - (y - ry), 4, 3);
		}
	}
}

// From (10, 17) to (20, 16), up by 1 (row 0, slopeY -1): the rectangle 5,
// 13, 19, 12. Pick 0: the slope at (17, 16), the ramp at (13, 17); pick 1:
// the slope at (13, 16), the ramp moved by (1, -1).
void South3(Expect & e, int self, int pick)
{
	Claim(e, 5, 15, 18, 27, Low, LowLevel);
	Claim(e, 15, 25, 17, 27, Low, LowLevel);
	Claim(e, 9, 15, 15, 18, self, SelfLevel);
	Claim(e, 14, 21, 15, 17, self, SelfLevel);
	Piece(e, 0, 10, 17);
	Piece(e, 1, 18, 16);
	int const sx = pick == 0 ? 17 : 13;
	for (int k = 0; k < 5; ++k) {
		Slope(e, sx, 16 + k, Steps[k], SouthRows[0][k]);
	}
	int const rx = pick == 0 ? 13 : 14;
	int const ry = pick == 0 ? 17 : 16;
	for (int y = ry; y < ry + 4; ++y) {
		for (int x = rx; x < rx + 4; ++x) {
			Ramp(e, x, y, 5 - (y - ry), 4, 3);
		}
	}
}

// From (10, 16) to (16, 17): 6 across, 1 down, the steepest it takes; the
// slope alone (no ramp cells), at X 13 for either pick.
void SouthSteepest(Expect & e, int self)
{
	Claim(e, 5, 13, 17, 27, Low, LowLevel);
	Claim(e, 13, 21, 18, 27, Low, LowLevel);
	Claim(e, 9, 13, 15, 17, self, SelfLevel);
	Claim(e, 12, 17, 15, 18, self, SelfLevel);
	Piece(e, 0, 10, 16);
	Piece(e, 1, 14, 17);
	for (int k = 0; k < 5; ++k) {
		Slope(e, 13, 16 + k, Steps[k], SouthRows[1][k]);
	}
}

void TestSouth(World & world)
{
	Placer const p = &MapRegionClass::RampSouth;
	Run(world, "south: level", p, At(10, 16), At(20, 16), true, -1, South1);
	Run(world, "south: down, pick 0", p, At(10, 15), At(21, 17), true, 0, [](Expect & e, int self) { South2(e, self, 0); });
	Run(world, "south: down, pick 1", p, At(10, 15), At(21, 17), true, 1, [](Expect & e, int self) { South2(e, self, 1); });
	Run(world, "south: up, pick 0", p, At(10, 17), At(20, 16), true, 0, [](Expect & e, int self) { South3(e, self, 0); });
	Run(world, "south: up, pick 1", p, At(10, 17), At(20, 16), true, 1, [](Expect & e, int self) { South3(e, self, 1); });
	Run(world, "south: the steepest", p, At(10, 16), At(16, 17), true, 1, SouthSteepest);
	Run(world, "south: too steep", p, At(10, 16), At(16, 18), false, -1, Nothing);
	Run(world, "south: third region at the rectangle's top left", p, At(10, 16), At(20, 16), false, -1, Nothing, {{5, 13}});
	Run(world, "south: third region at its bottom right", p, At(10, 16), At(20, 16), false, -1, Nothing, {{23, 23}});
	Run(world, "south: third regions just outside", p, At(10, 16), At(20, 16), true, -1, South1,
		{{4, 13}, {5, 12}, {24, 23}, {23, 24}});
	Run(world, "south: no grid", p, At(10, 15), At(21, 17), true, 1, [](Expect & e, int self) { South2(e, self, 1); }, {},
		false);
}

// RampEast (0x591740), `from` south, `to` north.

// From (16, 21) to (16, 11): the rectangle 13, 7, 11, 19; half 5; the ramp
// 5 rows up from Y 18.
void East1(Expect & e, int self)
{
	Claim(e, 17, 24, 16, 26, Low, LowLevel);
	Claim(e, 17, 24, 7, 16, Low, LowLevel);
	Claim(e, 15, 17, 16, 22, self, SelfLevel);
	Claim(e, 15, 17, 11, 16, self, SelfLevel);
	Piece(e, 2, 16, 19);
	Piece(e, 3, 16, 11);
	for (int y = 14; y <= 18; ++y) {
		for (int x = 16; x <= 19; ++x) {
			Ramp(e, x, y, 5 - (x - 16), 3, 2);
		}
	}
}

// From (15, 22) to (17, 11), east by 2 (row 1): the rectangle 12, 7, 13,
// 20; half 6. Pick 0: the slope at Y 15 (slopeY -4), the ramp at (15, 16);
// pick 1: the slope at Y 19, the ramp moved by (2, -2).
void East2(Expect & e, int self, int pick)
{
	Claim(e, 16, 23, 16, 27, Low, LowLevel);
	Claim(e, 18, 25, 7, 17, Low, LowLevel);
	Claim(e, 14, 16, 16, 23, self, SelfLevel);
	Claim(e, 14, 18, 11, 17, self, SelfLevel);
	Piece(e, 2, 15, 20);
	Piece(e, 3, 17, 11);
	int const sy = pick == 0 ? 15 : 19;
	for (int i = 0; i < 2; ++i) {
		for (int k = 0; k < 5; ++k) {
			Slope(e, 15 + k + i, sy - i, Steps[k], EastRows[1][k]);
		}
	}
	int const rx = pick == 0 ? 15 : 17;
	int const ry = pick == 0 ? 16 : 14;
	for (int y = ry; y < ry + 4; ++y) {
		for (int x = rx; x < rx + 4; ++x) {
			Ramp(e, x, y, 5 - (x - rx), 3, 2);
		}
	}
}

// From (17, 21) to (16, 11), west by 1 (row 0, slopeX -1): the rectangle
// 13, 7, 12, 19. Pick 0: the slope at (16, 14), the ramp at (17, 15); pick
// 1: the slope at (16, 18), the ramp moved by (-1, -1).
void East3(Expect & e, int self, int pick)
{
	Claim(e, 18, 25, 16, 26, Low, LowLevel);
	Claim(e, 17, 24, 7, 16, Low, LowLevel);
	Claim(e, 15, 18, 16, 22, self, SelfLevel);
	Claim(e, 15, 17, 11, 16, self, SelfLevel);
	Piece(e, 2, 17, 19);
	Piece(e, 3, 16, 11);
	int const sy = pick == 0 ? 14 : 18;
	for (int k = 0; k < 5; ++k) {
		Slope(e, 16 + k, sy, Steps[k], EastRows[0][k]);
	}
	int const rx = pick == 0 ? 17 : 16;
	int const ry = pick == 0 ? 15 : 14;
	for (int y = ry; y < ry + 4; ++y) {
		for (int x = rx; x < rx + 4; ++x) {
			Ramp(e, x, y, 5 - (x - rx), 3, 2);
		}
	}
}

void TestEast(World & world)
{
	Placer const p = &MapRegionClass::RampEast;
	Run(world, "east: level", p, At(16, 21), At(16, 11), true, -1, East1);
	Run(world, "east: shifted east, pick 0", p, At(15, 22), At(17, 11), true, 0, [](Expect & e, int self) { East2(e, self, 0); });
	Run(world, "east: shifted east, pick 1", p, At(15, 22), At(17, 11), true, 1, [](Expect & e, int self) { East2(e, self, 1); });
	Run(world, "east: shifted west, pick 0", p, At(17, 21), At(16, 11), true, 0, [](Expect & e, int self) { East3(e, self, 0); });
	Run(world, "east: shifted west, pick 1", p, At(17, 21), At(16, 11), true, 1, [](Expect & e, int self) { East3(e, self, 1); });
	Run(world, "east: too steep", p, At(15, 20), At(18, 13), false, -1, Nothing);
	Run(world, "east: third region at the rectangle's top left", p, At(16, 21), At(16, 11), false, -1, Nothing, {{13, 7}});
	Run(world, "east: third region at its bottom right", p, At(16, 21), At(16, 11), false, -1, Nothing, {{23, 25}});
	Run(world, "east: third regions just outside", p, At(16, 21), At(16, 11), true, -1, East1,
		{{12, 7}, {13, 6}, {24, 25}, {23, 26}});
	Run(world, "east: no grid", p, At(17, 21), At(16, 11), true, 0, [](Expect & e, int self) { East3(e, self, 0); }, {}, false);
}

// RampNorth (0x591D80), `from` east, `to` west.

// From (20, 16) to (10, 16): the rectangle 6, 9, 18, 11; half 8; this
// region's claims end at row 18 (rect.Y + rect.H - 2).
void North1(Expect & e, int self)
{
	Claim(e, 6, 16, 9, 16, Low, LowLevel);
	Claim(e, 14, 25, 9, 16, Low, LowLevel);
	Claim(e, 10, 16, 16, 18, self, SelfLevel);
	Claim(e, 14, 21, 16, 18, self, SelfLevel);
	Piece(e, 4, 10, 13);
	Piece(e, 5, 18, 13);
	Piece(e, 6, 19, 15);
	for (int y = 13; y <= 16; ++y) {
		for (int x = 13; x <= 17; ++x) {
			Ramp(e, x, y, 5 - (16 - y), 2, 1);
		}
	}
}

// From (21, 15) to (10, 17), `to` 2 lower (row 1): the rectangle 6, 8, 19,
// 13; half 9. Pick 0: the slope at X 17 (slopeX 4) going up a row a step,
// the ramp at X 13 from row 17 up; pick 1: the slope at X 13, the ramp
// moved by (2, -2).
void North2(Expect & e, int self, int pick)
{
	Claim(e, 6, 17, 8, 17, Low, LowLevel);
	Claim(e, 14, 26, 8, 15, Low, LowLevel);
	Claim(e, 10, 17, 17, 19, self, SelfLevel);
	Claim(e, 14, 22, 15, 19, self, SelfLevel);
	Piece(e, 4, 10, 14);
	Piece(e, 5, 19, 12);
	Piece(e, 6, 20, 14);
	int const sx = pick == 0 ? 17 : 13;
	for (int i = 0; i < 2; ++i) {
		for (int k = 0; k < 5; ++k) {
			Slope(e, sx + i, 17 - k - i, Steps[k], NorthRows[1][k]);
		}
	}
	int const rx = pick == 0 ? 13 : 15;
	int const ry = pick == 0 ? 17 : 15;
	for (int j = 0; j < 4; ++j) {
		for (int x = rx; x < rx + 4; ++x) {
			Ramp(e, x, ry - j, 5 - j, 2, 1);
		}
	}
}

// From (20, 17) to (10, 16), `to` 1 higher (row 0, slopeY 1): the
// rectangle 6, 9, 18, 12. Pick 0: the slope at X 17 from row 17 up, the
// ramp at X 13 from row 16 up; pick 1: the slope at X 13, the ramp moved
// by (1, 1).
void North3(Expect & e, int self, int pick)
{
	Claim(e, 6, 16, 9, 16, Low, LowLevel);
	Claim(e, 14, 25, 9, 17, Low, LowLevel);
	Claim(e, 10, 16, 16, 19, self, SelfLevel);
	Claim(e, 14, 21, 17, 19, self, SelfLevel);
	Piece(e, 4, 10, 13);
	Piece(e, 5, 18, 14);
	Piece(e, 6, 19, 16);
	int const sx = pick == 0 ? 17 : 13;
	for (int k = 0; k < 5; ++k) {
		Slope(e, sx, 17 - k, Steps[k], NorthRows[0][k]);
	}
	int const rx = pick == 0 ? 13 : 14;
	int const ry = pick == 0 ? 16 : 17;
	for (int j = 0; j < 4; ++j) {
		for (int x = rx; x < rx + 4; ++x) {
			Ramp(e, x, ry - j, 5 - j, 2, 1);
		}
	}
}

void TestNorth(World & world)
{
	Placer const p = &MapRegionClass::RampNorth;
	Run(world, "north: level", p, At(20, 16), At(10, 16), true, -1, North1);
	Run(world, "north: to lower, pick 0", p, At(21, 15), At(10, 17), true, 0, [](Expect & e, int self) { North2(e, self, 0); });
	Run(world, "north: to lower, pick 1", p, At(21, 15), At(10, 17), true, 1, [](Expect & e, int self) { North2(e, self, 1); });
	Run(world, "north: to higher, pick 0", p, At(20, 17), At(10, 16), true, 0, [](Expect & e, int self) { North3(e, self, 0); });
	Run(world, "north: to higher, pick 1", p, At(20, 17), At(10, 16), true, 1, [](Expect & e, int self) { North3(e, self, 1); });
	Run(world, "north: too steep", p, At(16, 16), At(10, 18), false, -1, Nothing);
	Run(world, "north: third region at the rectangle's top left", p, At(20, 16), At(10, 16), false, -1, Nothing, {{6, 9}});
	Run(world, "north: third region at its bottom right", p, At(20, 16), At(10, 16), false, -1, Nothing, {{23, 19}});
	Run(world, "north: third regions just outside", p, At(20, 16), At(10, 16), true, -1, North1,
		{{5, 9}, {6, 8}, {24, 19}, {23, 20}});
	Run(world, "north: no grid", p, At(21, 15), At(10, 17), true, 1, [](Expect & e, int self) { North2(e, self, 1); }, {},
		false);
}

// RampWest (0x592440), `from` north, `to` south.

// From (16, 11) to (16, 21): the rectangle 9, 7, 11, 19; half 5; this
// region's claims end at X 19 (rect.X + rect.W - 1); the ramp 5 rows from
// Y 14.
void West1(Expect & e, int self)
{
	Claim(e, 9, 16, 7, 16, Low, LowLevel);
	Claim(e, 9, 16, 17, 26, Low, LowLevel);
	Claim(e, 16, 19, 11, 17, self, SelfLevel);
	Claim(e, 16, 19, 17, 22, self, SelfLevel);
	Piece(e, 7, 13, 11);
	Piece(e, 8, 13, 19);
	Piece(e, 9, 15, 20);
	for (int y = 14; y <= 18; ++y) {
		for (int j = 0; j < 4; ++j) {
			Ramp(e, 16 - j, y, 5 - j, 1, 0);
		}
	}
}

// From (15, 10) to (17, 21), east by 2 (row 1, slopeX 1): the rectangle 8,
// 6, 13, 20; half 6. Pick 0: the slope at Y 17 (slopeY 4), the ramp from
// (15, 13); pick 1: the slope at Y 13, the ramp moved by (2, 2).
void West2(Expect & e, int self, int pick)
{
	Claim(e, 8, 15, 6, 16, Low, LowLevel);
	Claim(e, 8, 17, 16, 26, Low, LowLevel);
	Claim(e, 15, 20, 10, 17, self, SelfLevel);
	Claim(e, 17, 20, 16, 22, self, SelfLevel);
	Piece(e, 7, 12, 10);
	Piece(e, 8, 14, 19);
	Piece(e, 9, 16, 20);
	int const sy = pick == 0 ? 17 : 13;
	for (int i = 0; i < 2; ++i) {
		for (int k = 0; k < 5; ++k) {
			Slope(e, 16 - k + i, sy + i, Steps[k], WestRows[1][k]);
		}
	}
	int const rx = pick == 0 ? 15 : 17;
	int const ry = pick == 0 ? 13 : 15;
	for (int y = ry; y < ry + 4; ++y) {
		for (int j = 0; j < 4; ++j) {
			Ramp(e, rx - j, y, 5 - j, 1, 0);
		}
	}
}

// From (17, 11) to (16, 21), west by 1 (row 0): the rectangle 9, 7, 12,
// 19. Pick 0: the slope at Y 18, the ramp from (17, 14); pick 1: the slope
// at Y 14, the ramp moved by (-1, 1).
void West3(Expect & e, int self, int pick)
{
	Claim(e, 9, 17, 7, 16, Low, LowLevel);
	Claim(e, 9, 16, 17, 26, Low, LowLevel);
	Claim(e, 17, 20, 11, 17, self, SelfLevel);
	Claim(e, 16, 20, 17, 22, self, SelfLevel);
	Piece(e, 7, 14, 11);
	Piece(e, 8, 13, 19);
	Piece(e, 9, 15, 20);
	int const sy = pick == 0 ? 18 : 14;
	for (int k = 0; k < 5; ++k) {
		Slope(e, 17 - k, sy, Steps[k], WestRows[0][k]);
	}
	int const rx = pick == 0 ? 17 : 16;
	int const ry = pick == 0 ? 14 : 15;
	for (int y = ry; y < ry + 4; ++y) {
		for (int j = 0; j < 4; ++j) {
			Ramp(e, rx - j, y, 5 - j, 1, 0);
		}
	}
}

void TestWest(World & world)
{
	Placer const p = &MapRegionClass::RampWest;
	Run(world, "west: level", p, At(16, 11), At(16, 21), true, -1, West1);
	Run(world, "west: shifted east, pick 0", p, At(15, 10), At(17, 21), true, 0, [](Expect & e, int self) { West2(e, self, 0); });
	Run(world, "west: shifted east, pick 1", p, At(15, 10), At(17, 21), true, 1, [](Expect & e, int self) { West2(e, self, 1); });
	Run(world, "west: shifted west, pick 0", p, At(17, 11), At(16, 21), true, 0, [](Expect & e, int self) { West3(e, self, 0); });
	Run(world, "west: shifted west, pick 1", p, At(17, 11), At(16, 21), true, 1, [](Expect & e, int self) { West3(e, self, 1); });
	Run(world, "west: too steep", p, At(15, 11), At(18, 18), false, -1, Nothing);
	Run(world, "west: third region at the rectangle's top left", p, At(16, 11), At(16, 21), false, -1, Nothing, {{9, 7}});
	Run(world, "west: third region at its bottom right", p, At(16, 11), At(16, 21), false, -1, Nothing, {{19, 25}});
	Run(world, "west: third regions just outside", p, At(16, 11), At(16, 21), true, -1, West1,
		{{8, 7}, {9, 6}, {20, 25}, {19, 26}});
	Run(world, "west: no grid", p, At(15, 10), At(17, 21), true, 0, [](Expect & e, int self) { West2(e, self, 0); }, {}, false);
}

// RampNorthEast (0x593030), `from` south east, `to` north west.

// From (19, 19) to (14, 14): the rectangle 12, 7, 15, 15.
void NorthEast1(Expect & e, int self)
{
	Claim(e, 12, 27, 7, 14, Low, LowLevel);
	Claim(e, 20, 27, 7, 22, Low, LowLevel);
	Claim(e, 14, 15, 14, 16, self, SelfLevel);
	Claim(e, 18, 20, 19, 20, self, SelfLevel);
	Claim(e, 15, 19, 15, 19, self, SelfLevel);
	Piece(e, 2, 19, 17);
	Piece(e, 4, 14, 11);
	for (int j = 0; j < 4; ++j) {
		Corner(e, 19 + j, 14 - j, 5 - j, 6, 5);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 2 + j; ++i) {
			Corner(e, 19 + j, 16 - i, 5 - j, 3, 2);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 2 + j; ++i) {
			Corner(e, 17 + i, 14 - j, 5 - j, 2, 1);
		}
	}
}

// From (21, 19) to (14, 15): 7 across, 4 down; the rectangle 12, 8, 17, 14.
void NorthEast2(Expect & e, int self)
{
	Claim(e, 12, 29, 8, 15, Low, LowLevel);
	Claim(e, 22, 29, 8, 22, Low, LowLevel);
	Claim(e, 14, 15, 15, 17, self, SelfLevel);
	Claim(e, 20, 22, 19, 20, self, SelfLevel);
	Claim(e, 15, 21, 16, 19, self, SelfLevel);
	Piece(e, 2, 21, 17);
	Piece(e, 4, 14, 12);
	for (int j = 0; j < 4; ++j) {
		Corner(e, 21 + j, 15 - j, 5 - j, 6, 5);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 1 + j; ++i) {
			Corner(e, 21 + j, 16 - i, 5 - j, 3, 2);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 4 + j; ++i) {
			Corner(e, 17 + i, 15 - j, 5 - j, 2, 1);
		}
	}
}

// From (17, 17) to (14, 14): 3 x 3, the smallest; the rectangle 12, 7, 13,
// 13; the first column and row have no cells.
void NorthEast3(Expect & e, int self)
{
	Claim(e, 12, 25, 7, 14, Low, LowLevel);
	Claim(e, 18, 25, 7, 20, Low, LowLevel);
	Claim(e, 14, 15, 14, 16, self, SelfLevel);
	Claim(e, 16, 18, 17, 18, self, SelfLevel);
	Claim(e, 15, 17, 15, 17, self, SelfLevel);
	Piece(e, 2, 17, 15);
	Piece(e, 4, 14, 11);
	for (int j = 0; j < 4; ++j) {
		Corner(e, 17 + j, 14 - j, 5 - j, 6, 5);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < j; ++i) {
			Corner(e, 17 + j, 14 - i, 5 - j, 3, 2);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < j; ++i) {
			Corner(e, 17 + i, 14 - j, 5 - j, 2, 1);
		}
	}
}

void TestNorthEast(World & world)
{
	Placer const p = &MapRegionClass::RampNorthEast;
	Run(world, "north east: 5 x 5", p, At(19, 19), At(14, 14), true, -1, NorthEast1);
	Run(world, "north east: 7 x 4", p, At(21, 19), At(14, 15), true, -1, NorthEast2);
	Run(world, "north east: 3 x 3", p, At(17, 17), At(14, 14), true, -1, NorthEast3);
	Run(world, "north east: 2 across", p, At(19, 19), At(17, 14), false, -1, Nothing);
	Run(world, "north east: 2 down", p, At(19, 19), At(14, 17), false, -1, Nothing);
	Run(world, "north east: the ends the other way round", p, At(14, 14), At(19, 19), false, -1, Nothing);
	Run(world, "north east: third region at the rectangle's top left", p, At(19, 19), At(14, 14), false, -1, Nothing, {{12, 7}});
	Run(world, "north east: third region at its bottom right", p, At(19, 19), At(14, 14), false, -1, Nothing, {{26, 21}});
	Run(world, "north east: third regions just outside", p, At(19, 19), At(14, 14), true, -1, NorthEast1,
		{{11, 7}, {12, 6}, {27, 21}, {26, 22}});
	Run(world, "north east: no grid", p, At(21, 19), At(14, 15), true, -1, NorthEast2, {}, false);
}

// RampNorthWest (0x593550), `from` north east, `to` south west.

// From (19, 12) to (14, 17): the rectangle 7, 5, 15, 15.
void NorthWest1(Expect & e, int self)
{
	Claim(e, 7, 22, 5, 12, Low, LowLevel);
	Claim(e, 7, 14, 5, 20, Low, LowLevel);
	Claim(e, 19, 20, 12, 14, self, SelfLevel);
	Claim(e, 14, 16, 17, 18, self, SelfLevel);
	Claim(e, 15, 19, 13, 17, self, SelfLevel);
	Piece(e, 5, 17, 9);
	Piece(e, 6, 18, 11);
	Piece(e, 8, 11, 15);
	Piece(e, 9, 13, 16);
	for (int j = 0; j < 4; ++j) {
		Corner(e, 14 - j, 12 - j, 5 - j, 5, 4);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 2 + j; ++i) {
			Corner(e, 16 - i, 12 - j, 5 - j, 2, 1);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 2 + j; ++i) {
			Corner(e, 14 - j, 14 - i, 5 - j, 1, 0);
		}
	}
}

// From (18, 11) to (14, 17): 4 across, 6 down; the rectangle 7, 4, 14, 16.
void NorthWest2(Expect & e, int self)
{
	Claim(e, 7, 21, 4, 11, Low, LowLevel);
	Claim(e, 7, 14, 4, 20, Low, LowLevel);
	Claim(e, 18, 19, 11, 13, self, SelfLevel);
	Claim(e, 14, 16, 17, 18, self, SelfLevel);
	Claim(e, 15, 18, 12, 17, self, SelfLevel);
	Piece(e, 5, 16, 8);
	Piece(e, 6, 17, 10);
	Piece(e, 8, 11, 15);
	Piece(e, 9, 13, 16);
	for (int j = 0; j < 4; ++j) {
		Corner(e, 14 - j, 11 - j, 5 - j, 5, 4);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 1 + j; ++i) {
			Corner(e, 15 - i, 11 - j, 5 - j, 2, 1);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 3 + j; ++i) {
			Corner(e, 14 - j, 14 - i, 5 - j, 1, 0);
		}
	}
}

void TestNorthWest(World & world)
{
	Placer const p = &MapRegionClass::RampNorthWest;
	Run(world, "north west: 5 x 5", p, At(19, 12), At(14, 17), true, -1, NorthWest1);
	Run(world, "north west: 4 x 6", p, At(18, 11), At(14, 17), true, -1, NorthWest2);
	Run(world, "north west: 2 across", p, At(16, 12), At(14, 17), false, -1, Nothing);
	Run(world, "north west: 2 down", p, At(19, 12), At(14, 14), false, -1, Nothing);
	Run(world, "north west: third region at the rectangle's top left", p, At(19, 12), At(14, 17), false, -1, Nothing, {{7, 5}});
	Run(world, "north west: third region at its bottom right", p, At(19, 12), At(14, 17), false, -1, Nothing, {{21, 19}});
	Run(world, "north west: third regions just outside", p, At(19, 12), At(14, 17), true, -1, NorthWest1,
		{{6, 5}, {7, 4}, {22, 19}, {21, 20}});
	Run(world, "north west: no grid", p, At(18, 11), At(14, 17), true, -1, NorthWest2, {}, false);
}

// RampSouthWest (0x593AF0), `from` north west, `to` south east.

// From (14, 12) to (19, 17): the rectangle 7, 8, 15, 15.
void SouthWest1(Expect & e, int self)
{
	Claim(e, 7, 14, 8, 23, Low, LowLevel);
	Claim(e, 7, 22, 18, 25, Low, LowLevel);
	Claim(e, 14, 16, 12, 13, self, SelfLevel);
	Claim(e, 19, 20, 16, 18, self, SelfLevel);
	Claim(e, 15, 19, 13, 17, self, SelfLevel);
	Piece(e, 7, 11, 12);
	Piece(e, 1, 17, 17);
	for (int j = 0; j < 4; ++j) {
		Corner(e, 14 - j, 17 + j, 5 - j, 8, 7);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 2 + j; ++i) {
			Corner(e, 14 - j, 15 + i, 5 - j, 1, 0);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 2 + j; ++i) {
			Corner(e, 16 - i, 17 + j, 5 - j, 4, 3);
		}
	}
}

// From (13, 13) to (19, 16): 6 across, 3 down; the rectangle 6, 9, 16, 13;
// the first column has no cells.
void SouthWest2(Expect & e, int self)
{
	Claim(e, 6, 13, 9, 22, Low, LowLevel);
	Claim(e, 6, 22, 17, 24, Low, LowLevel);
	Claim(e, 13, 15, 13, 14, self, SelfLevel);
	Claim(e, 19, 20, 15, 17, self, SelfLevel);
	Claim(e, 14, 19, 14, 16, self, SelfLevel);
	Piece(e, 7, 10, 13);
	Piece(e, 1, 17, 16);
	for (int j = 0; j < 4; ++j) {
		Corner(e, 13 - j, 16 + j, 5 - j, 8, 7);
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < j; ++i) {
			Corner(e, 13 - j, 16 + i, 5 - j, 1, 0);
		}
	}
	for (int j = 0; j < 4; ++j) {
		for (int i = 0; i < 3 + j; ++i) {
			Corner(e, 16 - i, 16 + j, 5 - j, 4, 3);
		}
	}
}

void TestSouthWest(World & world)
{
	Placer const p = &MapRegionClass::RampSouthWest;
	Run(world, "south west: 5 x 5", p, At(14, 12), At(19, 17), true, -1, SouthWest1);
	Run(world, "south west: 6 x 3", p, At(13, 13), At(19, 16), true, -1, SouthWest2);
	Run(world, "south west: 2 across", p, At(14, 12), At(16, 17), false, -1, Nothing);
	Run(world, "south west: 2 down", p, At(14, 12), At(19, 14), false, -1, Nothing);
	Run(world, "south west: third region at the rectangle's top left", p, At(14, 12), At(19, 17), false, -1, Nothing, {{7, 8}});
	Run(world, "south west: third region at its bottom right", p, At(14, 12), At(19, 17), false, -1, Nothing, {{21, 22}});
	Run(world, "south west: third regions just outside", p, At(14, 12), At(19, 17), true, -1, SouthWest1,
		{{6, 8}, {7, 7}, {22, 22}, {21, 23}});
	Run(world, "south west: no grid", p, At(13, 13), At(19, 16), true, -1, SouthWest2, {}, false);
}

// PlaceRamp (0x590970) at (16, 16). RampMask (0x590FD0) reads the cell's
// 5 x 5 square and its eight neighbours, each a bit (0x82AF18); at
// fraction 1.0 a square counts with 5 cells of this region, at 0.75 with 7,
// at 0.5 with 10.
struct Square
{
	unsigned Bit;
	int X;
	int Y;
};

Square const Squares[9] = {{0x40, 9, 9}, {0x80, 14, 9}, {0x01, 19, 9}, {0x20, 9, 14}, {0x00, 14, 14}, {0x02, 19, 14},
	{0x10, 9, 19}, {0x08, 14, 19}, {0x04, 19, 19}};

// Records: all the lower region's but the squares of `mask`'s bits and the
// cell's own (its first `own` cells), this region's; `blockers` a third's.
void Lay(World & world, unsigned mask, std::initializer_list<Blocker> blockers, int own)
{
	world.Reset();
	for (int y = 0; y < Side; ++y) {
		for (int x = 0; x < Side; ++x) {
			world.Record(x, y).MapRegionIndex = Low;
		}
	}
	for (Square const & s : Squares) {
		if (s.Bit != 0 && (mask & s.Bit) == 0) {
			continue;
		}
		int count = s.Bit == 0 ? own : 25;
		for (int y = s.Y; y < s.Y + 5; ++y) {
			for (int x = s.X; x < s.X + 5; ++x) {
				if (count > 0) {
					world.Record(x, y).MapRegionIndex = Self;
					--count;
				}
			}
		}
	}
	for (Blocker const & b : blockers) {
		world.Record(b.X, b.Y).MapRegionIndex = Third;
	}
}

struct Laid
{
	int K;
	int X;
	int Y;
};

// One PlaceRamp: the answer, the raw draws, and either nothing changed
// (`placed` empty) or exactly the slope-set pieces listed, each at its cell
// (the placer that ran and its two ends; the placers are pinned above).
void Dispatch(World & world, char const * what, unsigned mask, float fraction, std::initializer_list<Blocker> blockers,
	bool answer, int draws, std::initializer_list<Laid> placed, unsigned seed = 1, int own = 25)
{
	Lay(world, mask, blockers, own);
	Regions regions;
	Expect unchanged(world, true);
	MapSeedRandomizer = Randomizer(seed);
	Randomizer const before = MapSeedRandomizer;
	CellStruct const cell = At(16, 16);
	bool const got = regions.Mine.PlaceRamp(&cell, Low, fraction);
	Report(what, "answer", got == answer);
	Report(what, "raw draws", W20r::DrewTimes(before, draws));
	if (placed.size() == 0) {
		Compare(what, world, unchanged);
		return;
	}
	for (int k = 0; k < 10; ++k) {
		int expected = 0;
		for (Laid const & l : placed) {
			if (l.K == k) {
				++expected;
				if (world.Cell(l.X, l.Y).IsoTileTypeIndex != Pieces + k) {
					std::printf("FAIL %s: piece %d not at (%d, %d)\n", what, k, l.X, l.Y);
					++W10a::failures;
				}
			}
		}
		int count = 0;
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				count += world.Cell(x, y).IsoTileTypeIndex == Pieces + k;
			}
		}
		if (count != expected) {
			std::printf("FAIL %s: piece %d laid %d time(s), expected %d\n", what, k, count, expected);
			++W10a::failures;
		}
	}
}

void TestPlaceRamp(World & world)
{
	// The corners: RampSouthWest from (x - 1, y - 5) to (x + 5, y + 1),
	// each end a cell nearer with 0x40, 0x04.
	Dispatch(world, "place: south west corner", 0x82, 1.0f, {}, true, 0, {{7, 12, 11}, {1, 19, 17}});
	Dispatch(world, "place: south west corner, nearer ends", 0xC6, 1.0f, {}, true, 0, {{7, 12, 12}, {1, 18, 17}});
	// RampNorthWest from (x + 5, y - 1) to (x - 1, y + 5) (0x01 and 0x10,
	// which would bring them nearer, are excluded by the test before).
	Dispatch(world, "place: north west corner", 0x0A, 1.0f, {}, true, 0, {{5, 19, 12}, {6, 20, 14}, {8, 12, 19}, {9, 14, 20}});
	// RampNorthEast from (x + 1, y + 5) to (x - 5, y - 1); 0x04 and 0x40
	// bring them nearer and farther.
	Dispatch(world, "place: north east corner", 0x28, 1.0f, {}, true, 0, {{2, 17, 19}, {4, 11, 12}});
	Dispatch(world, "place: north east corner, other ends", 0x6C, 1.0f, {}, true, 0, {{2, 17, 18}, {4, 10, 12}});
	// The fourth corner calls RampNorthEast with its west end first, which
	// never fits: the east ramp follows, from (16 + d1, 21) to (16 + d2, 13)
	// (0x80), its slope one more draw as d1 and d2 differ.
	Dispatch(world, "place: the fourth corner lays no ramp", 0xA0, 1.0f, {}, true, 3, {{2, 16, 19}, {3, 17, 13}}, SeedFor(0, 1));
	// A corner refused (a third region in its rectangle only): the straight
	// cases follow, here the west one.
	Dispatch(world, "place: corner refused, then west", 0x82, 1.0f, {{22, 8}}, true, 2, {{7, 13, 13}, {8, 13, 19}, {9, 15, 20}},
		SeedFor(1, 1));

	// The straight ramps: two draws, `from`'s first, each end moved by one.
	// West from (15 + d1, y - 4) to (15 + d2, y + 4): 0x80 one row down,
	// 0x08 one row up.
	Dispatch(world, "place: west", 0x80, 1.0f, {}, true, 2, {{7, 12, 13}, {8, 12, 19}, {9, 14, 20}}, SeedFor(0, 0));
	Dispatch(world, "place: west, south square", 0x08, 1.0f, {}, true, 3, {{7, 13, 11}, {8, 12, 17}, {9, 14, 18}}, SeedFor(1, 0));
	Dispatch(world, "place: west, both squares", 0x88, 1.0f, {}, true, 3, {{7, 12, 12}, {8, 13, 18}, {9, 15, 19}}, SeedFor(0, 1));
	// East from (16 + d1, y + 4) to (16 + d2, y - 4), 0x40 ruling the west
	// ramp out.
	Dispatch(world, "place: east", 0x48, 1.0f, {}, true, 2, {{2, 17, 17}, {3, 17, 11}}, SeedFor(1, 1));
	Dispatch(world, "place: east, north squares", 0xC8, 1.0f, {}, true, 3, {{2, 17, 18}, {3, 16, 12}}, SeedFor(1, 0));
	// North from (x + 4, 15 + d1) to (x - 4, 15 + d2): 0x20 one column
	// east, 0x02 one west.
	Dispatch(world, "place: north", 0x02, 1.0f, {}, true, 3, {{4, 11, 13}, {5, 17, 12}, {6, 18, 14}}, SeedFor(0, 1));
	Dispatch(world, "place: north, west square", 0x20, 1.0f, {}, true, 2, {{4, 13, 13}, {5, 19, 13}, {6, 20, 15}}, SeedFor(1, 1));
	Dispatch(world, "place: north, both squares", 0x22, 1.0f, {}, true, 3, {{4, 12, 12}, {5, 18, 13}, {6, 19, 15}}, SeedFor(1, 0));
	// South from (x - 4, 16 + d1) to (x + 4, 16 + d2), 0x40 ruling the
	// north ramp out.
	Dispatch(world, "place: south", 0x42, 1.0f, {}, true, 2, {{0, 11, 16}, {1, 17, 16}}, SeedFor(0, 0));
	Dispatch(world, "place: south, west squares", 0x62, 1.0f, {}, true, 3, {{0, 12, 17}, {1, 18, 16}}, SeedFor(1, 0));

	// Above fraction 0.5, with nothing laid: the straight ramps through the
	// cell, no draws, the first that fits.
	Dispatch(world, "place: fallback south", 0x00, 0.75f, {}, true, 0, {{0, 12, 17}, {1, 18, 17}});
	Dispatch(world, "place: fallback east", 0x00, 1.0f, {{7, 20}}, true, 0, {{2, 17, 18}, {3, 17, 12}});
	Dispatch(world, "place: fallback north", 0x00, 1.0f, {{23, 20}}, true, 0, {{4, 12, 12}, {5, 18, 12}, {6, 19, 14}});
	Dispatch(world, "place: fallback west", 0x00, 1.0f, {{22, 16}}, true, 0, {{7, 12, 12}, {8, 12, 18}, {9, 14, 19}});
	Dispatch(world, "place: no fallback fits", 0x00, 1.0f, {{15, 15}}, false, 0, {});
	// The north fallback is tested by the south bit (0x08), as the south
	// one: with 0x08 it is never tried although it fits (the straight west
	// and east ramps draw twice each and are refused).
	Dispatch(world, "place: north fallback skipped by the south bit", 0x08, 1.0f, {{16, 22}}, false, 4, {}, SeedFor(0, 0));
	Dispatch(world, "place: north fallback without the south bit", 0x00, 1.0f, {{16, 22}}, true, 0,
		{{4, 12, 12}, {5, 18, 12}, {6, 19, 14}});
	Dispatch(world, "place: no fallback at fraction 0.5", 0x00, 0.5f, {}, false, 0, {});

	// RampMask's answers that end it at once.
	Dispatch(world, "place: the cell's square short of the count", 0x00, 1.0f, {}, false, 0, {}, 1, 4);
	Dispatch(world, "place: every square this region's", 0xFF, 1.0f, {}, false, 0, {});
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	{
		World world;
		W20r::TileSets sets;
		int const slopeSet = IsometricTileTypeClass::SlopeSetPieces;
		IsometricTileTypeClass::SlopeSetPieces = Pieces;
		W20r::Tiles tiles;
		std::vector<std::unique_ptr<W20r::RowTile>> pieces;
		for (int k = 0; k < 10; ++k) {
			pieces.push_back(std::make_unique<W20r::RowTile>(Pieces + k, 1, Heights[k]));
			pieces.back()->File.Images[0].RampKind = static_cast<signed char>(20 + k);
			tiles.Put(Pieces + k, &pieces.back()->Type);
		}
		Randomizer const seed = MapSeedRandomizer;

		TestSouth(world);
		TestEast(world);
		TestNorth(world);
		TestWest(world);
		TestNorthEast(world);
		TestNorthWest(world);
		TestSouthWest(world);
		TestPlaceRamp(world);

		MapSeedRandomizer = seed;
		pieces.clear();
		IsometricTileTypeClass::SlopeSetPieces = slopeSet;
	}
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b16_ramps: all passed\n");
	return 0;
}
