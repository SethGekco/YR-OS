// The random-map generator's tests of a rectangle of cells and the regions'
// neighbour lists (src/mapseed/rmgconnect.cpp, wave 27b batch 15), on the
// wave 20a random-map fixture (tests/w20r_common.h: the W10a world, a grid
// of 16 records a row; the generator's map is 4 < X + Y <= 26 with X and Y
// less than 4 apart). Expected values by hand from the disassembly; the
// regions' cell counts from a small Python model of that diamond (37 cells
// with X < 8, 6 with X >= 8 and Y < 8, 34 with both at least 8).
// - RectHasRegionCells (0x5A1E50; the rectangle in ECX, the region in EDX,
//   then a stack word it does not read and the count): the rectangle's
//   cells row by row, X and Y taken as shorts, inside the generator's map,
//   whose record's region (-1 without a grid) is `region`; true as soon as
//   `count` of them are met, else false.
// - IsFlatRect (0x5A7440): false unless the four corners (X, Y), (X + W -
//   1, Y), (X, Y + H - 1), (X + W - 1, Y + H - 1) are inside the map; then
//   every cell of the rectangle at the level of (X, Y) (signed byte
//   +0x11B), and each a paved road or road end (only when `paved`), or
//   blank, misc pave or pave.
// - CanBuildOn (0x5902C0): the level of (X, Y) read first; false unless
//   the four corners are inside; then every cell from (X, Y) to (X + W,
//   Y + H), both included (a row and a column more than the rectangle),
//   without overlay, at that level, blank or wet.
// - MapRegionClass::RampMask (0x590FD0): count = _ftol((15.0 - 5.0) x
//   (1.0f - fraction) + 5.0); the 5 x 5 square around the cell (from X - 2,
//   Y - 2 as shorts) must hold `count` cells of the region, else *ok false
//   and 0 (*ok is not written otherwise); then the bit of each of the eight
//   5 x 5 squares around it that holds as many (0x82AF18: 0x40, 0x80, 0x01,
//   0x20, -, 0x02, 0x10, 0x08, 0x04 by row and column, read from the
//   executable's data).
// - MapRegionClass::FindNeighbours (0x58F0C0): Neighbours a new list
//   (growth 10); each neighbour (8 facings) of a border cell (BorderCells)
//   inside the generator's map marks its record's region (when 0 or more);
//   the marked numbers below NextIndex, other than the region's own, are
//   added in order; NumValidCells the records of the region whose
//   coordinates are not (0, 0).
// - MapRegionClass::Connect (0x5905D0): a wet region takes each of its
//   neighbours but the last as `near` (its region found in Array) when it
//   has more than one neighbour or more than 50 cells (its own wetness and
//   level not looked at), and each later neighbour as `far` when that one
//   has more than one neighbour or more than 50 cells, is dry, at near's
//   level and near at this region's: Bridge(near, far). The counts are
//   read again each time round. Seen through the generator's draws: here
//   no bridge can be laid (the 3 x 3 squares beyond the strips leave the
//   map), so each Bridge call is its 200 draws of a random cell of this
//   one-cell region, and the expected state is that of as many Bridge
//   calls. A dry region takes each neighbour with a higher number and
//   another level: a draw of 0 .. 100 (101 / (2^32 - 1) of a draw, again
//   while above 100), when below the seed's Accessibility another of 1 ..
//   2 (1 + a draw / 2^31, again while above 2); then up to 100 tries of a
//   cell of the higher region's border (MapSeed_RandomRanged over its
//   count) for PlaceRamp (from the higher one, down to the lower), until
//   as many ramps as wanted are laid; none laid clears unknown_bool_1B.
//   Here the higher region has 4 cells, too few for any ramp (RampMask
//   needs at least 5), so all 100 tries are drawn.
// - RMG::ConnectRegions (0x58EF10): no foundation shown; RaiseCliffGap
//   (region -1, which never answers false) for every cell of the map's
//   walk; every region dropped (DeleteAll in line: each record's region
//   and +0x3C -1, the regions deleted from the last, NextIndex 0); a region
//   grown (GrowRegion) from each record still in no region whose
//   coordinates are not (0, 0), its unknown_bool_1A cleared; then for every
//   region FindNeighbours, then Connect, then its Neighbours deleted and
//   nulled; true. Here the map is flat bare ground: its 77 cells (Python
//   model) grow into one dry region (more than 74 cells), which has no
//   neighbour to join.
#include "w20r_common.h"

#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/randomizer.h"

#include <cstdio>
#include <vector>

using namespace W20r;
using W10a::failures;

namespace {

RectangleStruct Rect(int x, int y, int width, int height)
{
	return RectangleStruct{x, y, width, height};
}

void ClearRegions(Grid & grid)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).MapRegionIndex = -1;
		}
	}
}

// The road and pave sets of the tests (save and put back the game's).
struct PaveSets
{
	using T = IsometricTileTypeClass;
	int Saved[4];
	PaveSets() : Saved{T::PavedRoads, T::PavedRoadEnds, T::MiscPaveTile, T::PaveTile}
	{
		T::PavedRoads = 500;    // 500 .. 514
		T::PavedRoadEnds = 520; // 520 .. 523
		T::MiscPaveTile = 540;  // 540 .. 553
		T::PaveTile = 560;      // 560 .. 575
	}
	~PaveSets()
	{
		T::PavedRoads = Saved[0];
		T::PavedRoadEnds = Saved[1];
		T::MiscPaveTile = Saved[2];
		T::PaveTile = Saved[3];
	}
};

void Bare()
{
	W10a::World::Last->Reset();
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			Cell(x, y)->Level = 0;
		}
	}
}

// VERIFIES 0x5A1E50
void TestRectHasRegionCells()
{
	Grid grid;
	ClearRegions(grid);
	grid(6, 6).MapRegionIndex = 5;
	grid(7, 6).MapRegionIndex = 5;
	grid(6, 7).MapRegionIndex = 5;
	grid(7, 7).MapRegionIndex = 5;
	grid(1, 1).MapRegionIndex = 5; // outside the generator's map
	RectangleStruct square = Rect(6, 6, 2, 2);
	Check("region cells: four of four", RMG::RectHasRegionCells(&square, 5, 0, 4));
	Check("region cells: not five", !RMG::RectHasRegionCells(&square, 5, 0, 5));
	Check("region cells: another region", !RMG::RectHasRegionCells(&square, 3, 0, 1));
	Check("region cells: the stack word not read", RMG::RectHasRegionCells(&square, 5, 12345, 4));
	RectangleStruct big = Rect(0, 0, 8, 8);
	Check("region cells: a cell outside the map not counted", RMG::RectHasRegionCells(&big, 5, 0, 4)
		&& !RMG::RectHasRegionCells(&big, 5, 0, 5));
	Check("region cells: count 0 needs one met", RMG::RectHasRegionCells(&square, 5, 0, 0)
		&& !RMG::RectHasRegionCells(&square, 9, 0, 0));
	RectangleStruct wide = Rect(0x10006, 0x10006, 2, 2);
	Check("region cells: X and Y as shorts", RMG::RectHasRegionCells(&wide, 5, 0, 4));
	RectangleStruct empty = Rect(6, 6, 0, 2);
	Check("region cells: no width, false", !RMG::RectHasRegionCells(&empty, 5, 0, 0));
	// Without a grid every cell of the map is region -1.
	RMGCellDataStruct * const records = RMG::Cells;
	RMG::Cells = nullptr;
	RectangleStruct corner = Rect(0, 0, 2, 2);
	Check("region cells: no grid, -1 inside the map", RMG::RectHasRegionCells(&square, -1, 0, 4)
		&& !RMG::RectHasRegionCells(&square, -1, 0, 5) && !RMG::RectHasRegionCells(&square, 5, 0, 1));
	Check("region cells: no grid, nothing outside", !RMG::RectHasRegionCells(&corner, -1, 0, 1));
	RMG::Cells = records;
	ClearRegions(grid);
}

// VERIFIES 0x5A7440
void TestIsFlatRect()
{
	Grid grid;
	PaveSets sets;
	Bare();
	RectangleStruct r = Rect(6, 6, 3, 2);
	Check("flat: bare ground", RMG::IsFlatRect(&r, false));
	RectangleStruct none = Rect(6, 6, 0, 0);
	Check("flat: an empty rectangle with its corners inside", RMG::IsFlatRect(&none, false));
	RectangleStruct out = Rect(10, 10, 5, 5);
	Check("flat: a corner outside (14, 14)", !RMG::IsFlatRect(&out, true));
	RectangleStruct outLeft = Rect(2, 2, 3, 3);
	Check("flat: the first corner outside (2, 2)", !RMG::IsFlatRect(&outLeft, true));
	Cell(8, 7)->Level = 1;
	Check("flat: another level", !RMG::IsFlatRect(&r, true));
	// The level of (X, Y) is the one: all at -1 is flat.
	for (int y = 6; y < 8; ++y) {
		for (int x = 6; x < 9; ++x) {
			Cell(x, y)->Level = -1;
		}
	}
	Check("flat: all at the first cell's level", RMG::IsFlatRect(&r, false));
	Bare();
	Cell(7, 6)->IsoTileTypeIndex = 514;
	Check("flat: a paved road, not paved", !RMG::IsFlatRect(&r, false));
	Check("flat: a paved road, paved", RMG::IsFlatRect(&r, true));
	Cell(7, 6)->IsoTileTypeIndex = 520;
	Check("flat: a road end, not paved", !RMG::IsFlatRect(&r, false));
	Check("flat: a road end, paved", RMG::IsFlatRect(&r, true));
	Cell(7, 6)->IsoTileTypeIndex = 553;
	Cell(8, 7)->IsoTileTypeIndex = 560;
	Cell(6, 7)->IsoTileTypeIndex = 0;
	Check("flat: misc pave, pave and tile 0", RMG::IsFlatRect(&r, false));
	Cell(6, 7)->IsoTileTypeIndex = 515;
	Check("flat: another tile", !RMG::IsFlatRect(&r, true));
	// Only the rectangle: a road beside it does not matter.
	Bare();
	Cell(9, 6)->IsoTileTypeIndex = 300;
	Cell(6, 8)->Level = 3;
	Check("flat: the cells beside it not read", RMG::IsFlatRect(&r, false));
	Bare();
}

// VERIFIES 0x5902C0
void TestCanBuildOn()
{
	Grid grid;
	TileSets tiles;
	PaveSets sets;
	Bare();
	RectangleStruct r = Rect(6, 6, 2, 2);
	Check("build: bare ground", RMG::CanBuildOn(&r));
	Cell(8, 7)->OverlayTypeIndex = 3; // the column after the rectangle
	Check("build: an overlay in the extra column", !RMG::CanBuildOn(&r));
	Bare();
	Cell(7, 8)->Level = 2; // the row after it
	Check("build: another level in the extra row", !RMG::CanBuildOn(&r));
	Bare();
	Cell(8, 8)->IsoTileTypeIndex = 300; // the corner after both
	Check("build: another tile at (X + W, Y + H)", !RMG::CanBuildOn(&r));
	Bare();
	Cell(9, 9)->IsoTileTypeIndex = 300; // two past: not read
	Cell(6, 9)->Level = 4;
	Check("build: two past the rectangle not read", RMG::CanBuildOn(&r));
	Bare();
	Cell(7, 7)->IsoTileTypeIndex = 20; // water (WaterSet 20)
	Cell(6, 7)->IsoTileTypeIndex = 40; // a shore piece
	Check("build: wet tiles", RMG::CanBuildOn(&r));
	Cell(7, 7)->IsoTileTypeIndex = 500; // a paved road
	Check("build: a road", !RMG::CanBuildOn(&r));
	Bare();
	for (int y = 6; y < 9; ++y) {
		for (int x = 6; x < 9; ++x) {
			Cell(x, y)->Level = -2;
		}
	}
	Check("build: the level of (X, Y)", RMG::CanBuildOn(&r));
	Bare();
	RectangleStruct out = Rect(10, 10, 5, 5);
	Check("build: a corner outside", !RMG::CanBuildOn(&out));
	RectangleStruct outTop = Rect(6, 4, 3, 3);
	Check("build: only the top right corner outside (8, 4)", !RMG::CanBuildOn(&outTop));
	Bare();
}

// VERIFIES 0x590FD0
void TestRampMask()
{
	Grid grid;
	ClearRegions(grid);
	MapRegionClass region;
	region.ArrayIndex = 5;
	auto put = [&](int x0, int y0, int count) {
		int placed = 0;
		for (int y = y0; y < y0 + 5 && placed < count; ++y) {
			for (int x = x0; x < x0 + 5 && placed < count; ++x) {
				if (Inside(x, y)) {
					grid(x, y).MapRegionIndex = 5;
					++placed;
				}
			}
		}
		return placed;
	};
	CellStruct const at = At(8, 8);
	// Fraction 1: 5 cells needed. The centre square (6 .. 10) has 5; the
	// one east of it (11 .. 15, 6 .. 10) 5 of its 6; the one south 5 of
	// its 6; the north-west one (1 .. 5) 4.
	put(6, 6, 5);
	put(11, 6, 5);
	put(6, 11, 5);
	put(1, 1, 4);
	bool ok = false;
	Check("ramp mask: east 0x02 and south 0x08", region.RampMask(&at, &ok, 0, 1.0f) == 0x0Au);
	Check("ramp mask: *ok not written when it fits", !ok);
	put(1, 1, 5);
	Check("ramp mask: the north-west square 0x40", region.RampMask(&at, &ok, 777, 1.0f) == 0x4Au);
	// Fraction 0: 15 needed; the centre has 5.
	ok = true;
	Check("ramp mask: too few in the centre, 0", region.RampMask(&at, &ok, 0, 0.0f) == 0 && !ok);
	// Fraction 0.3f: (1 - 0.3f) x 10 + 5 = 11.99999988, cut to 11.
	ClearRegions(grid);
	put(6, 6, 11);
	ok = true;
	Check("ramp mask: 11 for 0.3, the centre fits", region.RampMask(&at, &ok, 0, 0.3f) == 0 && ok);
	ClearRegions(grid);
	put(6, 6, 10);
	Check("ramp mask: 10 is too few for 0.3", region.RampMask(&at, &ok, 0, 0.3f) == 0 && !ok);
	// Fraction 0.5: 10. Every square around: all eight bits.
	ClearRegions(grid);
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).MapRegionIndex = 5;
		}
	}
	ok = false;
	CellStruct const centre = At(7, 7);
	// Around (7, 7) (squares from 0, 5 and 10, Python model): north-west
	// 10 cells of the map, south-east 20, the four beside 6 each, the two
	// other corners none.
	Check("ramp mask: fraction 0.5, ten needed: 0x40 and 0x04", region.RampMask(&centre, &ok, 0, 0.5f) == 0x44u && !ok);
	// 0.4f is 0.40000000596: (1 - 0.4f) x 10 + 5 = 10.99999994, cut to 10
	// (rounded, 11 would leave the north-west square out); 0.35f gives
	// 11.50000006, 11: 0x04 alone.
	Check("ramp mask: fraction 0.4, cut to ten: 0x44", region.RampMask(&centre, &ok, 0, 0.4f) == 0x44u && !ok);
	Check("ramp mask: fraction 0.35, eleven needed: 0x04", region.RampMask(&centre, &ok, 0, 0.35f) == 0x04u && !ok);
	ClearRegions(grid);
}

std::vector<int> Numbers(DynamicVectorClass<int> const * list)
{
	std::vector<int> numbers;
	for (int i = 0; i < list->Count; ++i) {
		numbers.push_back(list->Items[i]);
	}
	return numbers;
}

// VERIFIES 0x58F0C0
void TestFindNeighbours()
{
	Grid grid;
	ClearRegions(grid);
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			if (Inside(x, y)) {
				grid(x, y).MapRegionIndex = x < 8 ? 0 : (y < 8 ? 1 : 2);
			}
		}
	}
	// Records outside the map: (9, 4) beside region 1's (8, 5) is region 3,
	// and (0, 0) is region 0 (its coordinates are (0, 0): not counted).
	grid(9, 4).MapRegionIndex = 3;
	grid(0, 0).MapRegionIndex = 0;
	int const savedNext = MapRegionClass::NextIndex;
	MapRegionClass::NextIndex = 4;
	MapRegionClass regions[3];
	for (int i = 0; i < 3; ++i) {
		regions[i].ArrayIndex = i;
		regions[i].NumValidCells = 999;
		regions[i].FindNeighbours();
	}
	Check("neighbours: region 0 has 1 and 2", Numbers(regions[0].Neighbours) == std::vector<int>{1, 2});
	Check("neighbours: region 1 has 0 and 2, not 3 outside the map", Numbers(regions[1].Neighbours) == std::vector<int>{0, 2});
	Check("neighbours: region 2 has 0 and 1", Numbers(regions[2].Neighbours) == std::vector<int>{0, 1});
	Check("neighbours: a new list growing by 10", regions[0].Neighbours->CapacityIncrement == 10
		&& regions[0].Neighbours->Capacity == 10 && regions[0].Neighbours->IsAllocated);
	Check("neighbours: the cells counted, (0, 0) not", regions[0].NumValidCells == 37 && regions[1].NumValidCells == 6
		&& regions[2].NumValidCells == 34);

	// Region 3 inside the map beside region 1: listed (a number at or past
	// NextIndex would be written past the marks: never run).
	grid(10, 7).MapRegionIndex = 3;
	DynamicVectorClass<int> * const before = regions[1].Neighbours;
	regions[1].FindNeighbours();
	Check("neighbours: 3 inside the map", Numbers(regions[1].Neighbours) == std::vector<int>{0, 2, 3}
		&& regions[1].Neighbours != before && regions[1].NumValidCells == 5);
	// No neighbours: an empty list.
	ClearRegions(grid);
	grid(7, 7).MapRegionIndex = 0;
	MapRegionClass::NextIndex = 4;
	regions[0].FindNeighbours();
	Check("neighbours: a lone cell with no region around", regions[0].Neighbours->Count == 0
		&& regions[0].NumValidCells == 1);
	MapRegionClass::NextIndex = savedNext;
	ClearRegions(grid);
}

// The generator's randomizer as `before` would be after the same draws.
bool SameDraws(Randomizer expected)
{
	Randomizer now = MapSeedRandomizer;
	return expected.Random() == now.Random() && expected.Random() == now.Random();
}

DynamicVectorClass<int> * List(std::vector<int> const & numbers)
{
	DynamicVectorClass<int> * const list = new DynamicVectorClass<int>(); // kept
	for (int number : numbers) {
		list->AddItem(number);
	}
	return list;
}

// VERIFIES 0x5905D0
void TestConnectWet()
{
	Grid grid;
	ClearRegions(grid);
	Bare();
	grid(8, 8).MapRegionIndex = 0; // the water region's one cell
	static MapRegionClass water;
	static MapRegionClass a;
	static MapRegionClass b;
	static MapRegionClass c;
	static MapRegionClass d;
	static MapRegionClass e;
	water.ArrayIndex = 0;
	water.Wet = true;
	a.ArrayIndex = 1;
	a.Neighbours = List({0, 7}); // two neighbours
	b.ArrayIndex = 2;
	b.Neighbours = List({0});
	b.NumValidCells = 60;        // one neighbour, more than 50 cells
	c.ArrayIndex = 3;
	c.Neighbours = List({0, 7});
	c.Level = 1;                 // another level
	d.ArrayIndex = 4;
	d.Neighbours = List({0, 7});
	d.Wet = true;                // wet: never far, but near
	e.ArrayIndex = 5;
	e.Neighbours = List({0});
	e.NumValidCells = 50;        // one neighbour, 50 cells: never
	water.Neighbours = List({4, 1, 2, 3, 5});
	MapRegionClass * all[6] = {&water, &a, &b, &c, &d, &e};
	W10a::LentArray<MapRegionClass *> lent(MapRegionClass::Array, all, 6);

	// (d, a), (d, b), (a, b): three Bridge calls.
	MapSeedRandomizer = Randomizer(4321u);
	Randomizer const start = MapSeedRandomizer;
	for (int i = 0; i < 3; ++i) {
		water.Bridge(&a, &b);
	}
	Randomizer const three = MapSeedRandomizer;
	Check("connect wet: no bridge can be laid here", Cell(8, 8)->OverlayTypeIndex == -1);
	MapSeedRandomizer = start;
	water.Connect();
	Check("connect wet: three bridges tried", SameDraws(three));
	Check("connect wet: the flag untouched", !water.unknown_bool_1B);

	// e with 51 cells joins as far for d, a and b: six.
	e.NumValidCells = 51;
	MapSeedRandomizer = start;
	for (int i = 0; i < 6; ++i) {
		water.Bridge(&a, &b);
	}
	Randomizer const six = MapSeedRandomizer;
	MapSeedRandomizer = start;
	water.Connect();
	Check("connect wet: 51 cells count", SameDraws(six));

	// The water region at another level than its neighbours: none.
	water.Level = 2;
	MapSeedRandomizer = start;
	water.Connect();
	Check("connect wet: near at another level than this one, none", SameDraws(start));
	water.Level = 0;
	// One neighbour: the outer loop stops before the last, none.
	water.Neighbours = List({1});
	MapSeedRandomizer = start;
	water.Connect();
	Check("connect wet: one neighbour, none", SameDraws(start));
	ClearRegions(grid);
}

// VERIFIES 0x5905D0
void TestConnectDry()
{
	Grid grid;
	ClearRegions(grid);
	Bare();
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedAccess = seed.Accessibility;
	static MapRegionClass low;
	static MapRegionClass under;
	static MapRegionClass same;
	static MapRegionClass high;
	under.ArrayIndex = 0;
	under.Level = 1;
	low.ArrayIndex = 1;
	low.Level = 0;
	same.ArrayIndex = 2;
	same.Level = 0;
	high.ArrayIndex = 3;
	high.Level = 1;
	grid(10, 10).MapRegionIndex = 3;
	grid(11, 10).MapRegionIndex = 3;
	grid(10, 11).MapRegionIndex = 3;
	grid(11, 11).MapRegionIndex = 3;
	MapRegionClass * all[4] = {&under, &low, &same, &high};
	W10a::LentArray<MapRegionClass *> lent(MapRegionClass::Array, all, 4);

	// A lower number (at another level) and one at the same level: nothing.
	low.Neighbours = List({0, 2});
	low.unknown_bool_1B = true;
	MapSeedRandomizer = Randomizer(99u);
	Randomizer const start = MapSeedRandomizer;
	low.Connect();
	Check("connect dry: lower number or same level, no draw", SameDraws(start) && low.unknown_bool_1B);

	// A higher number at another level, Accessibility 0: the chance drawn,
	// no extra, 100 tries over its 4 border cells, none laid.
	low.Neighbours = List({0, 2, 3});
	seed.Accessibility = 0;
	MapSeedRandomizer = start;
	(void)MapSeed_DrawScaled(2.3515895014516053e-08, 0.0, 100);
	for (int i = 0; i < 100; ++i) {
		(void)MapSeed_RandomRanged(0, 3);
	}
	Randomizer const plain = MapSeedRandomizer;
	MapSeedRandomizer = start;
	low.Connect();
	Check("connect dry: one chance draw and 100 tries", SameDraws(plain));
	Check("connect dry: none laid clears the flag", !low.unknown_bool_1B);

	// Accessibility 101: every chance is below it, the extra drawn too.
	low.unknown_bool_1B = true;
	seed.Accessibility = 101;
	MapSeedRandomizer = start;
	(void)MapSeed_DrawScaled(2.3515895014516053e-08, 0.0, 100);
	(void)MapSeed_DrawScaled(4.656612874161595e-10, 1.0, 2);
	for (int i = 0; i < 100; ++i) {
		(void)MapSeed_RandomRanged(0, 3);
	}
	Randomizer const extra = MapSeedRandomizer;
	MapSeedRandomizer = start;
	low.Connect();
	Check("connect dry: the extra draw below Accessibility", SameDraws(extra) && !low.unknown_bool_1B);
	seed.Accessibility = savedAccess;
	ClearRegions(grid);
}

// VERIFIES 0x58EF10
void TestConnectRegions()
{
	Grid grid;
	TileSets tiles;
	Bare();
	ClearRegions(grid);
	// Records left from an earlier pass: regions 0 .. 2, two regions listed.
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).MapRegionIndex = (x + y) % 3;
		}
	}
	int const savedNext = MapRegionClass::NextIndex;
	int const savedCount = MapRegionClass::Array.Count;
	MapRegionClass::NextIndex = 0;
	MapRegionClass::Array.Count = 0;
	new MapRegionClass(At(5, 5)); // listed by its constructor, deleted by ConnectRegions
	new MapRegionClass(At(9, 9));
	bool const two = MapRegionClass::Array.Count == 2 && MapRegionClass::NextIndex == 2;
	Check("connect regions: two regions before", two);
	Check("connect regions: true", RMG::ConnectRegions());
	Check("connect regions: one region grown, numbered 0", MapRegionClass::Array.Count == 1
		&& MapRegionClass::NextIndex == 1 && MapRegionClass::Array.Items[0]->ArrayIndex == 0);
	MapRegionClass const * const region = MapRegionClass::Array.Count == 1 ? MapRegionClass::Array.Items[0] : nullptr;
	Check("connect regions: dry, level 0, 77 cells, not done", region != nullptr && !region->Wet && region->Level == 0
		&& region->NumValidCells == 77 && !region->unknown_bool_1A);
	Check("connect regions: the neighbour list deleted", region != nullptr && region->Neighbours == nullptr);
	bool records = true;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			records = records && grid(x, y).MapRegionIndex == (Inside(x, y) ? 0 : -1);
		}
	}
	Check("connect regions: the map's records region 0, the others -1", records);
	MapRegionClass::DeleteAll();
	MapRegionClass::NextIndex = savedNext;
	MapRegionClass::Array.Count = savedCount;
	Bare();
}

} // namespace

int main()
{
	static W10a::World world;
	TestRectHasRegionCells();
	TestIsFlatRect();
	TestCanBuildOn();
	TestRampMask();
	TestFindNeighbours();
	TestConnectWet();
	TestConnectDry();
	TestConnectRegions();
	if (failures == 0) {
		std::printf("w27b15 rmg connect: all passed\n");
	}
	return failures == 0 ? 0 : 1;
}
