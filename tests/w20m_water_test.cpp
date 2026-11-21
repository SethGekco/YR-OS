// VERIFIES 0x59BAB0 (RMG::InLayoutRect)
// VERIFIES 0x59B940 (RMG::LandCost)
// VERIFIES 0x59A8F0 (RMG::SplitArea)
// VERIFIES 0x59BBC0 (MapSeedClass::GrowLand)
// VERIFIES 0x59AD10 (MapSeedClass::WaterLayout0)
// VERIFIES 0x59AFA0 (MapSeedClass::WaterLayout1)
// VERIFIES 0x59B200 (MapSeedClass::WaterLayout2)
// VERIFIES 0x5A0160 (MapSeedClass::SpreadRegion)
// VERIFIES 0x5A0410 (MapSeedClass::ShrinkRegion)
// VERIFIES 0x59C920 (MapSeedClass::SeedLake)
// VERIFIES 0x59D510 (MapSeedClass::SeedSea)
//
// The random-map generator's water, wave 20b, on the wave 10a world (the
// generator's map: 4 < X + Y <= 26, X and Y less than 4 apart, 77 cells;
// MapRect {0, 0, 4, 11}). Expected values by hand from the disassembly
// (the cell counts of the map, its X >= 8 part and the two rings round
// (8, 8): 77, 40 and 23, counted by /tmp/w20m_counts.py, a few lines of
// Python not kept in the repository). Tile sets: water 20, shore pieces 40
// (no pictures), green 200 (tests/w20r_common.h).
//
// InLayoutRect and LandCost: by hand, rectangles and the screen frame
// (the ellipse sums 0.125, 0.625, exactly 1 and 3.125; the arithmetic
// shift that puts (6, 5) on (5, 5) but not (4, 5)).
// SplitArea: the slots of 1, 3, 4, 5 and 7 by hand, the randomizer
// Disabled (the side draw 0: rows run down; each short row the first left),
// and the other side with a real draw replayed on a twin.
// SpreadRegion and ShrinkRegion: rings round (8, 8) by hand, the stops at
// a cell that is not blank or of another region, the merge's levels.
// GrowLand: on a map of water every wet cell it can reach becomes land of
// unknown_308 (its size is at least 400, more than the map has), so the
// result does not hang on the draws; the 200 tries of a random start.
// The layouts: their results hang on every draw and on the shore pass, so
// they are checked for what holds whatever the draws (every map cell
// water of no region, land of a region numbered from 1 or thin water the
// shore pass cleared in such a region, no shore piece left, a region
// number at least for each of WaterLayout0's slots) and for the same seed
// giving the same map and draws again.
// SeedLake: the room test (no draw), a lake that takes the whole map, one
// too small and one that meets another region (by hand), the 200 tries of
// a random start; SeedSea: a start outside the map (no draw), a course
// with its branch from a given cell and from a random edge cell, the
// randomizer Disabled (the stop draw 0 ends it after one step, so it fails
// and is taken back); and courses from random edge cells with real draws:
// the map is too small for the 40 steps a sea needs (a course stays
// within a quarter turn of its heading, and the map is 21 cells along its
// long side; the twelve seeds lay 4 to 14 cells), so each is taken back
// whole, its first cell the edge cell the replayed draws give, no cliff
// (unknown_bool_310 false), and the same seed gives the same draws again. With the randomizer Disabled the
// normal source draws from a stand-in (0.5, 0.75, 0.5, ...: the deviates
// 0, then the spare sqrt(-2 ln 0.25 / 0.25) * 0.5, then 0 ...), as the
// earlier generator tests do. A sea's success path (its shores, rings,
// lake and cliff) needs a larger map and is left to the end-to-end test.
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "shell/msengine.h" // the rectangle comparison DynamicVectorClass<RectangleStruct> needs

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;
using W20r::Inside;

MapClass & Map()
{
	return MapClass::Instance;
}

MapSeedClass & Seed()
{
	return MapSeedClass::Instance;
}

RectangleStruct const All{0, 0, 0x200, 0x200};
RectangleStruct const None{0, 0, 0, 0};

// The generator's fields these functions read, set for a test and put back
// after: list growth 4 * 4, nothing used, region 3, level 2, no cliffs,
// no water, two players.
struct SeedFields
{
	int Saved[7];
	bool Flag;

	static int * Field(int i)
	{
		MapSeedClass & s = Seed();
		int * const fields[7] = {&s.unknown_180, &s.unknown_184, &s.unknown_304, &s.unknown_308, &s.Level,
			&s.WaterAmount, &s.NumPlayers};
		return fields[i];
	}

	SeedFields()
	{
		int const values[7] = {4, 4, 0, 3, 2, 0, 2};
		for (int i = 0; i < 7; ++i) {
			Saved[i] = *Field(i);
			*Field(i) = values[i];
		}
		Flag = Seed().unknown_bool_310;
		Seed().unknown_bool_310 = false;
	}
	~SeedFields()
	{
		for (int i = 0; i < 7; ++i) {
			*Field(i) = Saved[i];
		}
		Seed().unknown_bool_310 = Flag;
	}
};

// The generator's random state: its Randomizer and its normal source.
struct State
{
	Randomizer Random;
	GaussianRandom Normal;
};

State Save()
{
	return State{MapSeedRandomizer, MapSeedGaussian};
}

void Load(State const & state)
{
	MapSeedRandomizer = state.Random;
	MapSeedGaussian = state.Normal;
}

void Start(unsigned seed)
{
	MapSeedRandomizer = Randomizer(seed);
	MapSeedGaussian.HasSpare = false;
	MapSeedGaussian.Spare = 0.0;
}

bool Same(State const & a, State const & b)
{
	Randomizer left = a.Random;
	Randomizer right = b.Random;
	for (int i = 0; i < 3; ++i) {
		if (left.Random() != right.Random()) {
			return false;
		}
	}
	return a.Normal.HasSpare == b.Normal.HasSpare && std::memcmp(&a.Normal.Spare, &b.Normal.Spare, sizeof(double)) == 0;
}

// The randomizer Disabled (every raw draw 0) and the normal source drawing
// from a stand-in: 0.5 and 0.75 in turn (v1 0, v2 0.5, s 0.25: the deviate
// 0 and the spare 1.665...). Put back after.
int ScriptCalls = 0;

double ScriptedUniform()
{
	return (ScriptCalls++ & 1) == 0 ? 0.5 : 0.75;
}

struct Disabled
{
	State Before;

	Disabled() : Before(Save())
	{
		MapSeedRandomizer.Disabled = true;
		MapSeedGaussian.HasSpare = false;
		MapSeedGaussian.Spare = 0.0;
		MapSeedGaussian.Uniform = &ScriptedUniform;
		ScriptCalls = 0;
	}
	~Disabled() { Load(Before); }
};

// Every cell of the world and every record of its 16 x 16 cells.
struct Shot
{
	std::vector<int> Values;

	bool operator==(Shot const & other) const { return Values == other.Values; }
};

constexpr int PerCell = 7;

Shot Take(W20r::Grid & grid)
{
	Shot shot;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			CellClass const * const cell = Cell(x, y);
			RMGCellDataStruct const & record = grid(x, y);
			shot.Values.push_back(cell->IsoTileTypeIndex);
			shot.Values.push_back(cell->SubTileIndex);
			shot.Values.push_back(cell->Level);
			shot.Values.push_back(record.MapRegionIndex);
			shot.Values.push_back(record.unknown_3C);
			shot.Values.push_back(record.unknown_bool_44);
			shot.Values.push_back(record.unknown_bool_4B);
		}
	}
	return shot;
}

// The cells whose values differ between two shots, in (y, x) order (without
// `marksToo`, the +0x3C marks and +0x44 flags aside).
std::vector<CellStruct> Changed(Shot const & a, Shot const & b, bool marksToo = true)
{
	std::vector<CellStruct> cells;
	for (int i = 0; i < 256; ++i) {
		for (int k = 0; k < PerCell; ++k) {
			if (!marksToo && (k == 4 || k == 5)) {
				continue;
			}
			if (a.Values[static_cast<std::size_t>(i * PerCell + k)] != b.Values[static_cast<std::size_t>(i * PerCell + k)]) {
				cells.push_back(At(i % 16, i / 16));
				break;
			}
		}
	}
	return cells;
}

bool SameCells(std::vector<CellStruct> const & got, std::vector<CellStruct> want)
{
	if (got.size() != want.size()) {
		return false;
	}
	for (CellStruct const & cell : got) {
		bool found = false;
		for (CellStruct const & other : want) {
			found = found || other == cell;
		}
		if (!found) {
			return false;
		}
	}
	return true;
}

// Every cell of the generator's map water (20), cell 0, level 0.
void Flood()
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			if (Inside(x, y)) {
				Cell(x, y)->IsoTileTypeIndex = 20;
				Cell(x, y)->SubTileIndex = 0;
			}
		}
	}
}

// A cell taken back: clear ground (0), cell 0, the generator's level, no
// region, +0x4B clear.
bool TakenBack(W20r::Grid & grid, int x, int y, int level)
{
	return Cell(x, y)->IsoTileTypeIndex == 0 && Cell(x, y)->SubTileIndex == 0 && Cell(x, y)->Level == level
		&& grid(x, y).MapRegionIndex == 0 && !grid(x, y).unknown_bool_4B;
}

// A map cell with a neighbour outside the map.
bool Border(int x, int y)
{
	for (CellStruct const & step : Unsorted::AdjacentCell) {
		if (!Inside(x + step.X, y + step.Y)) {
			return true;
		}
	}
	return false;
}

// --- InLayoutRect and LandCost ----------------------------------------------

void TestInLayoutRect()
{
	auto in = [](int x, int y, RectangleStruct const & rect, bool ellipse, double w2, double h2) {
		CellStruct const cell = At(x, y);
		return RMG::InLayoutRect(&cell, &rect, ellipse, w2, h2);
	};
	Check("InLayoutRect: NoRect takes any cell", in(100, -5, None, false, 0.0, 0.0) && in(3, 3, None, true, 1.0, 1.0));
	// {2, 3, 4, 5}: X 2 .. 5, Y 3 .. 7.
	RectangleStruct const plain{2, 3, 4, 5};
	Check("InLayoutRect: inside the rectangle", in(2, 3, plain, false, 0.0, 0.0) && in(5, 7, plain, false, 0.0, 0.0));
	Check("InLayoutRect: outside it", !in(6, 3, plain, false, 0.0, 0.0) && !in(2, 8, plain, false, 0.0, 0.0)
		&& !in(1, 5, plain, false, 0.0, 0.0) && !in(5, 2, plain, false, 0.0, 0.0));
	// The ellipse of {0, 0, 4, 4}, 1 / 2^2 each way (MapRect.Width 4): the
	// offsets (X - Y + 3) / 2 - 2 and (X + Y - 5) / 2 - 2.
	RectangleStruct const square{0, 0, 4, 4};
	Check("InLayoutRect: (5, 5) inside the ellipse (0.125)", in(5, 5, square, true, 0.25, 0.25));
	Check("InLayoutRect: (6, 6) inside (0.625)", in(6, 6, square, true, 0.25, 0.25));
	Check("InLayoutRect: (7, 6) on it (exactly 1) is outside", !in(7, 6, square, true, 0.25, 0.25));
	Check("InLayoutRect: (8, 8) outside (3.125)", !in(8, 8, square, true, 0.25, 0.25));
	Check("InLayoutRect: the weights as given ((6, 6): 2.3125; (5, 5): 0.3125)",
		!in(6, 6, square, true, 0.25, 1.0) && in(5, 5, square, true, 0.25, 1.0));
	// {1, 2, 4, 4}: the corner counts twice. (7, 8): offsets -2 and 1.5 ->
	// 1 + 0.5625; (8, 7): -1 and 1 -> 0.5.
	RectangleStruct const moved{1, 2, 4, 4};
	Check("InLayoutRect: a moved ellipse", !in(7, 8, moved, true, 0.25, 0.25) && in(8, 7, moved, true, 0.25, 0.25));
}

void TestLandCost()
{
	auto cost = [](CellStruct drift, CellStruct cell, RectangleStruct const & rect, CellStruct centre, float across,
					float along) { return RMG::LandCost(&drift, &cell, &rect, &centre, across, along); };
	RectangleStruct const rect{1, 1, 1, 1};
	Check("LandCost: NoRect, the distance from the drift point", cost(At(3, 4), At(0, 0), None, At(9, 9), 2.0f, 3.0f) == 5.0);
	// (6, 5) and (5, 5) are one place in the halved screen frame (1 >> 1 is
	// 0, 11 >> 1 and 10 >> 1 both 5).
	Check("LandCost: the centre's own place costs 0", cost(At(12, 12), At(6, 5), rect, At(5, 5), 1.0f, 1.0f) == 0.0);
	// (7, 7) from (5, 5): u 0, v 2 -> all along; the drift 3 cells off.
	Check("LandCost: along only, 3 * 2.5", cost(At(10, 7), At(7, 7), rect, At(5, 5), 1.5f, 2.5f) == 7.5);
	// (13, 6) from (5, 5): u 3, v 4 -> 0.6 across and 0.8 along; 10 * (0.6 +
	// 0.8) to the last bits of the chopped quotients.
	double const mixed = cost(At(13, 16), At(13, 6), rect, At(5, 5), 1.0f, 1.0f);
	Check("LandCost: 10 * (3 / 5 + 4 / 5)", std::fabs(mixed - 14.0) < 1e-12);
	// (4, 5): -1 >> 1 is -1, so u 1 and v 1 (not 0): 2 * sqrt(2) (the
	// table root, float precision).
	double const shifted = cost(At(4, 7), At(4, 5), rect, At(5, 5), 1.0f, 1.0f);
	Check("LandCost: the arithmetic shift, 2 * sqrt(2)", std::fabs(shifted - 2.0 * std::sqrt(2.0)) < 1e-6);
}

// --- SplitArea ---------------------------------------------------------------

bool Rects(DynamicVectorClass<RectangleStruct> const & got, std::vector<RectangleStruct> const & want)
{
	if (got.Count != static_cast<int>(want.size())) {
		return false;
	}
	for (int i = 0; i < got.Count; ++i) {
		RectangleStruct const & a = got.Items[i];
		RectangleStruct const & b = want[static_cast<std::size_t>(i)];
		if (a.X != b.X || a.Y != b.Y || a.Width != b.Width || a.Height != b.Height) {
			return false;
		}
	}
	return true;
}

void TestSplitArea()
{
	using R = RectangleStruct;
	{
		Disabled off;
		DynamicVectorClass<R> rects(0, nullptr);
		R const area{0, 0, 20, 40};
		RMG::SplitArea(rects, 1, &area);
		Check("SplitArea 1: the whole area, 2 in", Rects(rects, {R{2, 2, 16, 36}}));
	}
	{
		// 4: 2 x 2 slots of 10 x 20 (rows of a column each, the side draw 0).
		Disabled off;
		DynamicVectorClass<R> rects(0, nullptr);
		R const area{0, 0, 20, 40};
		RMG::SplitArea(rects, 4, &area);
		Check("SplitArea 4: down the columns",
			Rects(rects, {R{2, 2, 6, 16}, R{2, 22, 6, 16}, R{12, 2, 6, 16}, R{12, 22, 6, 16}}));
	}
	{
		// 3: root 1, two rows of two, one short (the draw 0: the first),
		// half a slot on.
		Disabled off;
		DynamicVectorClass<R> rects(0, nullptr);
		R const area{0, 0, 20, 40};
		RMG::SplitArea(rects, 3, &area);
		Check("SplitArea 3: the first row short", Rects(rects, {R{2, 12, 6, 16}, R{12, 2, 6, 16}, R{12, 22, 6, 16}}));
	}
	{
		// 5: three columns, two rows of 15 x 13, the first short.
		Disabled off;
		DynamicVectorClass<R> rects(0, nullptr);
		R const area{0, 0, 30, 40};
		RMG::SplitArea(rects, 5, &area);
		Check("SplitArea 5", Rects(rects, {R{2, 8, 11, 9}, R{2, 21, 11, 9}, R{17, 2, 11, 9}, R{17, 15, 11, 9},
			R{17, 28, 11, 9}}));
	}
	{
		// 7: three rows of three, two short: the first draw takes row 0, the
		// second (of rows 1 and 2) row 1.
		Disabled off;
		DynamicVectorClass<R> rects(0, nullptr);
		R const area{0, 0, 30, 30};
		RMG::SplitArea(rects, 7, &area);
		Check("SplitArea 7: rows 0 and 1 short", Rects(rects, {R{2, 7, 6, 6}, R{2, 17, 6, 6}, R{12, 7, 6, 6},
			R{12, 17, 6, 6}, R{22, 2, 6, 6}, R{22, 12, 6, 6}, R{22, 22, 6, 6}}));
	}
	// The other side (a draw of 0.5 or more): rows run across. A seed whose
	// first draw is that high, found on a twin; 3 slots, the short row the
	// replayed draw's.
	State const saved = Save();
	unsigned seed = 1;
	for (;; ++seed) {
		Start(seed);
		if (MapSeed_Uniform() >= 0.5) {
			break;
		}
	}
	Start(seed);
	MapSeed_Uniform();
	int const shortRow = MapSeed_DrawIndex(2);
	Start(seed);
	{
		DynamicVectorClass<R> rects(0, nullptr);
		R const area{0, 0, 20, 40};
		RMG::SplitArea(rects, 3, &area);
		std::vector<R> const want = shortRow == 0
			? std::vector<R>{R{7, 2, 6, 16}, R{2, 22, 6, 16}, R{12, 22, 6, 16}}
			: std::vector<R>{R{2, 2, 6, 16}, R{12, 2, 6, 16}, R{7, 22, 6, 16}};
		Check("SplitArea 3, rows across, the replayed short row", Rects(rects, want));
	}
	Load(saved);
}

// --- SpreadRegion and ShrinkRegion ------------------------------------------

std::vector<CellStruct> RegionCells(W20r::Grid & grid, int region)
{
	std::vector<CellStruct> cells;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			if (grid(x, y).MapRegionIndex == region) {
				cells.push_back(At(x, y));
			}
		}
	}
	return cells;
}

std::vector<CellStruct> Block(int x0, int y0, int x1, int y1)
{
	std::vector<CellStruct> cells;
	for (int y = y0; y <= y1; ++y) {
		for (int x = x0; x <= x1; ++x) {
			if (Inside(x, y)) {
				cells.push_back(At(x, y));
			}
		}
	}
	return cells;
}

void TestSpreadRegion(W10a::World & world)
{
	{
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		grid(8, 8).MapRegionIndex = 5;
		Check("SpreadRegion: one ring, true", Seed().SpreadRegion(5, 1, All, false, 0));
		Check("SpreadRegion: the 3 x 3 round (8, 8)", SameCells(RegionCells(grid, 5), Block(7, 7, 9, 9)));
		Check("SpreadRegion: tiles and levels left", Cell(7, 7)->IsoTileTypeIndex == 0xFFFF && Cell(7, 7)->Level == 0);
	}
	{
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		grid(8, 8).MapRegionIndex = 5;
		Check("SpreadRegion: two rings, true", Seed().SpreadRegion(5, 2, All, false, 0));
		// The 5 x 5 less (6, 10) and (10, 6), outside the map.
		std::vector<CellStruct> const two = RegionCells(grid, 5);
		CheckIs("SpreadRegion: 23 cells", static_cast<long long>(two.size()), 23);
		Check("SpreadRegion: the 5 x 5 inside the map", SameCells(two, Block(6, 6, 10, 10)));
	}
	{
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		grid(8, 8).MapRegionIndex = 5;
		RectangleStruct const right{8, 0, 0x200, 0x200};
		Check("SpreadRegion: inside X >= 8 only", Seed().SpreadRegion(5, 1, right, false, 0)
			&& SameCells(RegionCells(grid, 5), Block(8, 7, 9, 9)));
	}
	{
		// (9, 8), east, not blank: the ring stops there (north and north-east
		// already taken) with false.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		grid(8, 8).MapRegionIndex = 5;
		Cell(9, 8)->IsoTileTypeIndex = 150;
		Check("SpreadRegion: a cell not blank stops it", !Seed().SpreadRegion(5, 1, All, false, 0));
		Check("SpreadRegion: the cells before it taken", SameCells(RegionCells(grid, 5), {At(8, 8), At(8, 7), At(9, 7)}));
	}
	{
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		grid(8, 8).MapRegionIndex = 5;
		grid(7, 8).MapRegionIndex = 4;
		Check("SpreadRegion: another region stops it", !Seed().SpreadRegion(5, 1, All, false, 0)
			&& grid(7, 8).MapRegionIndex == 4);
	}
	{
		// Merging region 4: its wet (9, 8) and blank (8, 9) join; the blank
		// cells joining get level 7, the water keeps its level.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		grid(8, 8).MapRegionIndex = 5;
		grid(9, 8).MapRegionIndex = 4;
		grid(8, 9).MapRegionIndex = 4;
		Cell(9, 8)->IsoTileTypeIndex = 20;
		Cell(9, 8)->Level = 1;
		Check("SpreadRegion: merging, true", Seed().SpreadRegion(5, 1, All, true, 7));
		Check("SpreadRegion: merging, the 3 x 3", SameCells(RegionCells(grid, 5), Block(7, 7, 9, 9)));
		Check("SpreadRegion: merging, the levels", Cell(9, 8)->Level == 1 && Cell(8, 9)->Level == 7
			&& Cell(7, 8)->Level == 7 && Cell(8, 8)->Level == 0);
	}
	world.Reset();
}

void TestShrinkRegion(W10a::World & world)
{
	auto prepare = [](W20r::Grid & grid) {
		for (CellStruct const & cell : Block(7, 7, 9, 9)) {
			grid(cell.X, cell.Y).MapRegionIndex = 5;
			Cell(cell.X, cell.Y)->IsoTileTypeIndex = 20;
			Cell(cell.X, cell.Y)->SubTileIndex = 3;
		}
		grid(3, 3).unknown_3C = 9;
	};
	{
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		prepare(grid);
		Check("ShrinkRegion: one ring, true", Seed().ShrinkRegion(5, 1, 0));
		bool ring = true;
		for (CellStruct const & cell : Block(7, 7, 9, 9)) {
			if (cell.X != 8 || cell.Y != 8) {
				ring = ring && TakenBack(grid, cell.X, cell.Y, 2);
			}
		}
		Check("ShrinkRegion: the ring clear ground at Level in region 0", ring);
		Check("ShrinkRegion: the middle kept", grid(8, 8).MapRegionIndex == 5 && Cell(8, 8)->IsoTileTypeIndex == 20
			&& Cell(8, 8)->SubTileIndex == 3);
		CheckIs("ShrinkRegion: one step clears no marks", grid(3, 3).unknown_3C, 9);
	}
	{
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		prepare(grid);
		Check("ShrinkRegion: two rings, true", Seed().ShrinkRegion(5, 2, 7));
		bool all = true;
		for (CellStruct const & cell : Block(7, 7, 9, 9)) {
			CellClass const * const c = Cell(cell.X, cell.Y);
			all = all && grid(cell.X, cell.Y).MapRegionIndex == 7 && c->IsoTileTypeIndex == 0 && c->SubTileIndex == 0
				&& c->Level == 2 && grid(cell.X, cell.Y).unknown_3C == 0;
		}
		Check("ShrinkRegion: all nine into region 7, marks cleared", all);
		CheckIs("ShrinkRegion: two steps clear the marks", grid(3, 3).unknown_3C, 0);
	}
	world.Reset();
}

// --- GrowLand and the layouts -------------------------------------------------

void TestGrowLand(W10a::World & world)
{
	W20r::TileSets sets;
	W20r::Tiles tiles;
	for (int directional = 0; directional < 2; ++directional) {
		// The whole map: every water cell joins region 3; the shores fit (no
		// water left), region 4 is next.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Flood();
		Start(5u);
		int const start[2] = {8, 8};
		CellStruct const centre = At(8, 8);
		int const got = Seed().GrowLand(10, &All, start, false, &centre, 0.25, directional != 0);
		std::printf("GrowLand, %s\n", directional != 0 ? "directional" : "by distance");
		CheckIs("  the cells: the whole map", got, 77);
		bool land = true;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				if (Inside(x, y)) {
					land = land && Cell(x, y)->IsoTileTypeIndex == 0 && grid(x, y).MapRegionIndex == 3
						&& Cell(x, y)->Level == 0;
				} else {
					land = land && Cell(x, y)->IsoTileTypeIndex == 0xFFFF && grid(x, y).MapRegionIndex == 0;
				}
			}
		}
		Check("  every map cell land of region 3", land);
		CheckIs("  the next region", Seed().unknown_308, 4);
	}
	{
		// X >= 8 only (no ellipse): the 40 cells there.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Flood();
		Start(6u);
		int const start[2] = {8, 8};
		CellStruct const centre = At(8, 8);
		RectangleStruct const right{8, 0, 0x200, 0x200};
		int const got = Seed().GrowLand(10, &right, start, false, &centre, 0.25, false);
		CheckIs("GrowLand: X >= 8, the cells", got, 40);
		bool land = true;
		bool shore = false;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				int const tile = Cell(x, y)->IsoTileTypeIndex;
				int const region = grid(x, y).MapRegionIndex;
				if (Inside(x, y) && x >= 8) {
					land = land && tile == 0 && region == 3;
				} else if (Inside(x, y)) {
					// Water, or thin border water the shore pass took out.
					land = land && ((tile == 20 && region == 0) || (tile == 0xFFFF && region == 3 && Border(x, y)));
				} else {
					land = land && tile == 0xFFFF && region == 0;
				}
				shore = shore || (tile >= 40 && tile < 82);
			}
		}
		Check("GrowLand: X >= 8, land of region 3, the rest water (or cleared border water)", land);
		Check("GrowLand: X >= 8, no shore piece left", !shore);
		CheckIs("GrowLand: X >= 8, the next region", Seed().unknown_308, 4);
	}
	{
		// A random start with the randomizer Disabled: (1, 4) every try (X
		// 0 + 1 + Y 0, 4 - 0 + 0); not wet, so 200 tries and 0, nothing
		// changed.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Flood();
		Cell(1, 4)->IsoTileTypeIndex = 0xFFFF;
		Shot const before = Take(grid);
		Disabled off;
		int const start[2] = {0, 0};
		CellStruct const centre = At(8, 8);
		CheckIs("GrowLand: no wet random start, 0", Seed().GrowLand(10, &All, start, false, &centre, 0.25, false), 0);
		Check("GrowLand: no wet random start, nothing changed", Take(grid) == before && Seed().unknown_308 == 3);
	}
	{
		// The same with (1, 4) wet: the whole map from there.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Flood();
		Disabled off;
		int const start[2] = {0, 0};
		CellStruct const centre = At(8, 8);
		CheckIs("GrowLand: a random start at (1, 4), the whole map",
			Seed().GrowLand(10, &All, start, false, &centre, 0.25, false), 77);
		Check("GrowLand: a random start, (1, 4) and (13, 13) land", grid(1, 4).MapRegionIndex == 3
			&& Cell(13, 13)->IsoTileTypeIndex == 0 && Seed().unknown_308 == 4);
	}
	world.Reset();
}

// What holds after a layout whatever the draws: each map cell water (the
// water set) of no region, land (0) of a region from 1 to unknown_308 - 1,
// or thin water the shore pass took out (no tile, 0xFFFF, in such a
// region: RMG::ClearThinWater, tested in w20r_grid; on the map's border or
// between two lands); no shore piece anywhere.
bool LayoutHolds(W20r::Grid & grid, int & land, int & water, int & cleared)
{
	land = 0;
	water = 0;
	cleared = 0;
	bool holds = Seed().unknown_308 >= 2;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			int const tile = Cell(x, y)->IsoTileTypeIndex;
			int const region = grid(x, y).MapRegionIndex;
			holds = holds && !(tile >= 40 && tile < 82);
			if (!Inside(x, y)) {
				continue;
			}
			if (tile >= 20 && tile < 34 && region == 0) {
				++water;
			} else if (tile == 0 && region >= 1 && region < Seed().unknown_308) {
				++land;
			} else if (tile == 0xFFFF && region >= 1 && region < Seed().unknown_308) {
				++cleared;
			} else {
				holds = false;
			}
		}
	}
	return holds;
}

struct LayoutRun
{
	Shot Cells;
	State After;
	int Next;
	bool Holds;
	int Land;
	int Water;
	int Cleared;
};

LayoutRun RunLayout(W10a::World & world, int which, unsigned seed, int waterAmount)
{
	world.Reset();
	W20r::Grid grid;
	SeedFields fields;
	Seed().WaterAmount = waterAmount;
	Flood();
	Start(seed);
	switch (which) {
	case 0:
		Seed().WaterLayout0();
		break;
	case 1:
		Seed().WaterLayout1();
		break;
	default:
		Seed().WaterLayout2();
		break;
	}
	int land = 0;
	int water = 0;
	int cleared = 0;
	bool const holds = LayoutHolds(grid, land, water, cleared);
	return LayoutRun{Take(grid), Save(), Seed().unknown_308, holds, land, water, cleared};
}

void TestLayouts(W10a::World & world)
{
	W20r::TileSets sets;
	W20r::Tiles tiles;
	// The map's own rectangle as the visible one (the W10a view is larger
	// than the map, so its slots' centres would fall off the world).
	RectangleStruct const visible = Map().VisibleRect;
	Map().VisibleRect = RectangleStruct{0, 0, 4, 11};
	for (int which = 0; which < 3; ++which) {
		for (unsigned seed : {3u, 11u}) {
			LayoutRun const first = RunLayout(world, which, seed, 30);
			LayoutRun const again = RunLayout(world, which, seed, 30);
			char name[96];
			std::snprintf(name, sizeof name, "WaterLayout%d, seed %u", which, seed);
			std::printf("%s: land %d, water %d, thin water cleared %d, next region %d\n", name, first.Land, first.Water,
				first.Cleared, first.Next);
			Check("  water of no region, land or cleared thin water of a region numbered from 1, no shore piece",
				first.Holds);
			Check("  every map cell counted", first.Land + first.Water + first.Cleared == 77);
			Check("  some land", first.Land > 0);
			Check("  the same seed: the same map, regions and draws", first.Cells == again.Cells
				&& first.Next == again.Next && Same(first.After, again.After));
		}
	}
	// WaterLayout0: NumPlayers 2 plus 1 .. 2 slots (the replayed draw), a
	// GrowLand call at least for each, each call one region number on.
	{
		Start(3u);
		int const more = MapSeed_RandomRanged(1, 2);
		LayoutRun const run = RunLayout(world, 0, 3u, 30);
		Check("WaterLayout0: a region number at least for each slot", run.Next >= 1 + 2 + more
			&& run.Next <= 1 + 10 * (2 + more));
	}
	Map().VisibleRect = visible;
	world.Reset();
}

// --- SeedLake ---------------------------------------------------------------

void TestSeedLake(W10a::World & world)
{
	W20r::TileSets sets;
	W20r::Tiles tiles;
	{
		// No water owed (WaterAmount 0): false at once, no draw.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Start(7u);
		State const before = Save();
		Shot const cells = Take(grid);
		CellStruct at = At(8, 8);
		Check("SeedLake: no room, false", !Seed().SeedLake(&at));
		Check("SeedLake: no room, no draw, nothing changed", Same(before, Save()) && Take(grid) == cells);
		// 10 x 10 cells, 10 %: 100 * 10 * 0.008 + 100 = 108 owed; 33 used
		// leaves 75, still too little.
		Seed().unknown_180 = 10;
		Seed().unknown_184 = 10;
		Seed().WaterAmount = 10;
		Seed().unknown_304 = 33;
		Check("SeedLake: a room of 75, false", !Seed().SeedLake(&at));
		Check("SeedLake: a room of 75, no draw, nothing changed", Same(before, Save()) && Take(grid) == cells
			&& Seed().unknown_304 == 33);
	}
	auto owed = []() {
		Seed().unknown_180 = 10;
		Seed().unknown_184 = 10;
		Seed().WaterAmount = 10;
	};
	{
		// Room 108: the size a draw between 75 and 108 (round 91.5, spread
		// 16.5, as a third of the room does not fit); the stand-in's deviate
		// 0 makes it 91, more than the map's 77 cells, so the whole map from
		// (8, 8) becomes water of region 3 (77 steps, more than 75 and a
		// quarter of 91).
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		owed();
		Disabled off;
		CellStruct at = At(8, 8);
		Check("SeedLake: the whole map, true", Seed().SeedLake(&at));
		bool water = true;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				if (Inside(x, y)) {
					water = water && Cell(x, y)->IsoTileTypeIndex == 20 && Cell(x, y)->SubTileIndex == 0
						&& grid(x, y).MapRegionIndex == 3;
				} else {
					water = water && Cell(x, y)->IsoTileTypeIndex == 0xFFFF;
				}
				water = water && grid(x, y).unknown_bool_44;
			}
		}
		Check("SeedLake: every map cell water of region 3, every record allowed", water);
		CheckIs("SeedLake: 77 cells used", Seed().unknown_304, 77);
		CheckIs("SeedLake: one draw of the normal source (two uniforms)", ScriptCalls, 2);
	}
	{
		// Ten blank cells from (8, 8), the rest of the world tiled: 10 steps
		// are too few; they go back to clear ground at Level 2.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		owed();
		std::vector<CellStruct> const open = {At(5, 8), At(6, 8), At(7, 8), At(8, 8), At(9, 8), At(10, 8), At(11, 8),
			At(8, 9), At(8, 10), At(8, 11)};
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				Cell(x, y)->IsoTileTypeIndex = 150;
			}
		}
		for (CellStruct const & cell : open) {
			Cell(cell.X, cell.Y)->IsoTileTypeIndex = 0xFFFF;
		}
		Shot const before = Take(grid);
		Disabled off;
		CellStruct at = At(8, 8);
		Check("SeedLake: ten cells, false", !Seed().SeedLake(&at));
		bool back = true;
		for (CellStruct const & cell : open) {
			back = back && TakenBack(grid, cell.X, cell.Y, 2);
		}
		Check("SeedLake: ten cells taken back", back);
		Check("SeedLake: ten cells, only they changed (marks and +0x44 aside)", SameCells(Changed(before, Take(grid), false), open));
		CheckIs("SeedLake: ten cells, none used", Seed().unknown_304, 0);
		bool allowed = true;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				allowed = allowed && grid(x, y).unknown_bool_44;
			}
		}
		Check("SeedLake: a given start allows every record (+0x44)", allowed);
	}
	{
		// (9, 8), east of the start, in region 9: the lake stops at its first
		// cell; (8, 8) goes back, the cells queued stay blank.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		owed();
		grid(9, 8).MapRegionIndex = 9;
		Shot const before = Take(grid);
		Disabled off;
		CellStruct at = At(8, 8);
		Check("SeedLake: another region, false", !Seed().SeedLake(&at));
		Check("SeedLake: another region, (8, 8) taken back", TakenBack(grid, 8, 8, 2));
		Check("SeedLake: another region, only (8, 8) changed (marks and +0x44 aside)",
			SameCells(Changed(before, Take(grid), false), {At(8, 8)}));
		Check("SeedLake: the neighbours queued (marked), still blank", grid(8, 7).unknown_3C == 3
			&& grid(8, 9).unknown_3C == 3 && grid(7, 8).unknown_3C == 3 && Cell(8, 7)->IsoTileTypeIndex == 0xFFFF
			&& grid(9, 8).MapRegionIndex == 9);
	}
	{
		// A random start, the randomizer Disabled: (1, 4) every try (the
		// land's border is empty, as all of the map is region 0, so the
		// shrink changes nothing); not blank, so 200 tries and false.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		owed();
		Cell(1, 4)->IsoTileTypeIndex = 150;
		Shot const before = Take(grid);
		Disabled off;
		CellStruct at = At(0, 0);
		Check("SeedLake: no blank random start, false", !Seed().SeedLake(&at));
		std::vector<CellStruct> changed = Changed(before, Take(grid), false);
		bool allowed = true;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				allowed = allowed && grid(x, y).unknown_bool_44;
			}
		}
		// Only the +0x44 flags were set (every record is region 0).
		bool cellsKept = true;
		Shot const after = Take(grid);
		for (int i = 0; i < 256; ++i) {
			for (int k = 0; k < PerCell; ++k) {
				if (k != 4 && k != 5) {
					cellsKept = cellsKept && before.Values[static_cast<std::size_t>(i * PerCell + k)]
						== after.Values[static_cast<std::size_t>(i * PerCell + k)];
				}
			}
		}
		Check("SeedLake: no blank random start, every record allowed, nothing else changed", allowed && cellsKept);
	}
	world.Reset();
}

// --- SeedSea ----------------------------------------------------------------

void TestSeedSea(W10a::World & world)
{
	W20r::TileSets sets;
	W20r::Tiles tiles;
	{
		// (1, 1) is outside the map: false, no draw, nothing changed.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Start(9u);
		State const before = Save();
		Shot const cells = Take(grid);
		CellStruct at = At(1, 1);
		Check("SeedSea: a start outside the map, false", !Seed().SeedSea(&at, 0.0, false));
		Check("SeedSea: outside, no draw, nothing changed", Same(before, Save()) && Take(grid) == cells);
	}
	{
		// From (8, 8) heading 0 (+X), the randomizer Disabled: width 1 (no
		// water owed: 1 .. 1), so the line is (8, 8) alone; the branch draw
		// 0 is below 0.01, so a branch from one past the line's end, (8, 9)
		// (the line runs along +Y for heading 0), heading pi / 2 (the
		// stand-in's deviate 0); it lays (8, 9), stops at its draw 0 after
		// one step (fewer than 40) and fails, taking back region 6 (both
		// cells); the course then stops too and fails.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Seed().unknown_308 = 6;
		Seed().Level = 3;
		Shot const before = Take(grid);
		Disabled off;
		CellStruct at = At(8, 8);
		Check("SeedSea: one step from (8, 8), false", !Seed().SeedSea(&at, 0.0, false));
		Check("SeedSea: (8, 8) and its branch's (8, 9) taken back at Level 3",
			TakenBack(grid, 8, 8, 3) && TakenBack(grid, 8, 9, 3));
		Check("SeedSea: nothing else changed", SameCells(Changed(before, Take(grid)), {At(8, 8), At(8, 9)}));
		Check("SeedSea: counters kept", Seed().unknown_304 == 0 && Seed().unknown_308 == 6);
		CheckIs("SeedSea: one normal deviate (the branch's heading)", ScriptCalls, 2);
	}
	{
		// The same course with (8, 8) in region 9: the line fails, so no
		// branch; nothing of region 6 to take back.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Seed().unknown_308 = 6;
		grid(8, 8).MapRegionIndex = 9;
		Shot const before = Take(grid);
		Disabled off;
		CellStruct at = At(8, 8);
		Check("SeedSea: its first cell of region 9, false", !Seed().SeedSea(&at, 0.0, false));
		Check("SeedSea: region 9, nothing changed", Take(grid) == before);
		CheckIs("SeedSea: region 9, no branch (no deviate)", ScriptCalls, 0);
	}
	{
		// A random start, the randomizer Disabled: side 0, X 0, Y 0, the edge
		// cell (0 + 1, 4 - 0) = (1, 4), heading 7 pi / 4 (the deviate 0); the
		// branch from (0, 5), outside the map, fails at once; (1, 4) is taken
		// back.
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Seed().unknown_308 = 6;
		Seed().Level = 3;
		Shot const before = Take(grid);
		Disabled off;
		CellStruct at = At(0, 0);
		Check("SeedSea: random edge (1, 4), false", !Seed().SeedSea(&at, 0.0, false));
		Check("SeedSea: random edge, only (1, 4) changed, taken back",
			SameCells(Changed(before, Take(grid)), {At(1, 4)}) && TakenBack(grid, 1, 4, 3));
		Check("SeedSea: random edge, `at` left (0, 0)", at == At(0, 0));
	}
	// Random edge cells with real draws: each course is taken back whole.
	for (unsigned seed = 1; seed <= 12; ++seed) {
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Seed().unknown_308 = 6;
		Seed().Level = 3;
		Shot const before = Take(grid);
		Start(seed);
		State const start = Save();
		// The edge cell from the first three draws (side, X across 4, Y
		// across 11).
		int const side = MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3);
		int const x = MapSeed_DrawIndex(4);
		int const y = MapSeed_DrawIndex(11);
		CellStruct const edges[4] = {At(x + 1, 4 - x), At(14 - y, 11 - y), At(14 - x, 11 + x), At(y + 1, y + 4)};
		CellStruct const edge = edges[side];
		Load(start);
		CellStruct at = At(0, 0);
		bool const answer = Seed().SeedSea(&at, 0.0, false);
		State const after = Save();
		Shot const result = Take(grid);
		std::vector<CellStruct> const changed = Changed(before, result);
		bool back = true;
		for (CellStruct const & cell : changed) {
			back = back && TakenBack(grid, cell.X, cell.Y, 3);
		}
		char name[64];
		std::snprintf(name, sizeof name, "SeedSea: seed %u, from (%d, %d)", seed, edge.X, edge.Y);
		std::printf("%s: %d cells taken back\n", name, static_cast<int>(changed.size()));
		Check("  false: too short for a sea", !answer);
		Check("  every cell laid taken back (no cliff, no lake)", back && !changed.empty());
		Check("  the edge cell the first", TakenBack(grid, edge.X, edge.Y, 3));
		Check("  counters kept", Seed().unknown_304 == 0 && Seed().unknown_308 == 6);
		// The same draws give the same course again.
		world.Reset();
		W20r::Grid twin;
		Load(start);
		CellStruct again = At(0, 0);
		Seed().SeedSea(&again, 0.0, false);
		Check("  the same seed, the same cells and draws", Take(twin) == result && Same(after, Save()));
	}
	world.Reset();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 16;
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	State const saved = Save();
	TestInLayoutRect();
	TestLandCost();
	TestSplitArea();
	TestSpreadRegion(world);
	TestShrinkRegion(world);
	TestGrowLand(world);
	TestLayouts(world);
	TestSeedLake(world);
	TestSeedSea(world);
	Load(saved);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20m_water: all passed\n");
	return 0;
}
