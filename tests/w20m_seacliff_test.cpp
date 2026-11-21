// VERIFIES 0x5A08D0 (MapSeedClass::GrowBand)
// VERIFIES 0x59E740 (MapSeedClass::SeaCliff)
//
// The random-map generator's sea cliffs, wave 20b, on the wave 10a world
// (the generator's map: 4 < X + Y <= 26, X and Y less than 4 apart).
// Expected values by hand from the disassembly.
//
// GrowBand: each case is laid out so that the order the band takes its
// cells in does not hang on the draws (a key is 1.5 times the turn, 0 ..
// pi, plus a draw of 0 .. 2, so a turn of 0 always beats one of pi / 2 or
// more), or so that one cell is queued at a time (a corridor); the length
// by hand from the float, ln of the border cells and Ftol. The draws are
// replayed in the order the body makes them (a key a queued cell, the
// length's draw, a deviate a step) on the generator's Randomizer and
// normal source, restored.
//
// SeaCliff: the cell positions of the ground check, the two water bands,
// the raised side and each waterfall operation are worked out by hand for
// one course in each direction (the lists below); a twin run on the same
// world replays them in order, the water's draws with the same scaled
// draws and the band, the shores and the extra rings through the
// converted GrowBand, RMG::BuildShores and SpreadRegion, and every cell,
// record, the placement and the generator's random state must come out
// the same. A few cells are also checked against literal values. Tile
// sets: water 20, shore pieces 40 (fillers), the waterfalls moved to 120
// (north), 124 (east), 128 (south) and 132 (west), each piece a one-cell
// tile of height 1.
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"

#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <vector>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

MapClass & Map()
{
	return MapClass::Instance;
}

MapSeedClass & Seed()
{
	return MapSeedClass::Instance;
}

// The generator's fields the two functions read, set for a test and put
// back after: list growth 4 * 4 (nodes and heap of 100), unknown_308 6.
struct SeedFields
{
	int Saved[3];
	SeedFields()
	{
		MapSeedClass & seed = Seed();
		Saved[0] = seed.unknown_180;
		Saved[1] = seed.unknown_184;
		Saved[2] = seed.unknown_308;
		seed.unknown_180 = 4;
		seed.unknown_184 = 4;
		seed.unknown_308 = 6;
	}
	~SeedFields()
	{
		MapSeedClass & seed = Seed();
		seed.unknown_180 = Saved[0];
		seed.unknown_184 = Saved[1];
		seed.unknown_308 = Saved[2];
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

// Every cell of the world a tile (not blank) but those listed.
void Fill(std::initializer_list<CellStruct> blank)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			Cell(x, y)->IsoTileTypeIndex = 150;
		}
	}
	for (CellStruct const & cell : blank) {
		Cell(cell.X, cell.Y)->IsoTileTypeIndex = 0xFFFF;
	}
}

// --- GrowBand ---------------------------------------------------------------

// Region 5 is (8, 8) alone; two of its four neighbours are blank, the rest
// of the world tiles. Float 0.5 with one border cell: ln 1 = 0, taken as 1,
// 0.5 / (1 * 0.5) = 1 step and a draw below 1 (0), so one step: (8, 8)
// queues both, the smaller key is taken at the end of the step and dropped,
// the other one drains.
void TestBandHeading(W10a::World & world)
{
	struct Case
	{
		char const * Name;
		RectangleStruct Rect;
		CellStruct Blank[2];
		CellStruct Joins;
		CellStruct Drops;
	};
	Case const cases[3] = {
		// The full map: heading 0. (9, 8) turns 0, (7, 8) pi.
		{"GrowBand: heading 0", RectangleStruct(0, 0, 0x200, 0x200), {At(9, 8), At(7, 8)}, At(7, 8), At(9, 8)},
		// At the left edge, not the full width: heading pi.
		{"GrowBand: heading pi", RectangleStruct(0, 0, 0x100, 0x200), {At(9, 8), At(7, 8)}, At(9, 8), At(7, 8)},
		// Not at the top: heading 3 pi / 2. (9, 8) turns pi / 2; (8, 9),
		// straight along Y, counts as pi / 2 (a quirk: either way along Y)
		// and turns pi, so it drains (pi / 2 - 3 pi / 2 for the -pi / 2 it
		// lies at would have made it the one dropped).
		{"GrowBand: heading 3 pi / 2, along Y", RectangleStruct(0, 1, 0x200, 0x1FF), {At(9, 8), At(8, 9)}, At(8, 9),
			At(9, 8)},
	};
	for (Case const & c : cases) {
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Fill({c.Blank[0], c.Blank[1]});
		grid(8, 8).MapRegionIndex = 5;
		grid(8, 8).unknown_3C = 9;   // cleared by the walk
		grid(10, 10).unknown_3C = 7; // cleared by the walk
		Start(31u);
		State const before = Save();
		CellStruct const from = At(8, 8);
		bool const answer = Seed().GrowBand(5, 0.5f, &c.Rect, &from, true);
		State const after = Save();
		std::printf("%s\n", c.Name);
		Check("  true", answer);
		Check("  the other one drains: the region, no +0x4B, marked",
			grid(c.Joins.X, c.Joins.Y).MapRegionIndex == 5 && !grid(c.Joins.X, c.Joins.Y).unknown_bool_4B
				&& grid(c.Joins.X, c.Joins.Y).unknown_3C == 5);
		Check("  the smaller key taken last and dropped (marked, no region)",
			grid(c.Drops.X, c.Drops.Y).MapRegionIndex == 0 && grid(c.Drops.X, c.Drops.Y).unknown_3C == 5
				&& !grid(c.Drops.X, c.Drops.Y).unknown_bool_4B);
		Check("  the border cell: region kept, not marked, mark cleared",
			grid(8, 8).MapRegionIndex == 5 && grid(8, 8).unknown_3C == 0 && !grid(8, 8).unknown_bool_4B);
		Check("  marks cleared, tiles left alone", grid(10, 10).unknown_3C == 0 && grid(8, 7).MapRegionIndex == 0
			&& Cell(c.Joins.X, c.Joins.Y)->IsoTileTypeIndex == 0xFFFF && Cell(8, 7)->IsoTileTypeIndex == 150);
		// The draws: the border cell's key, the length's draw, two keys,
		// one deviate.
		Load(before);
		MapSeedRandomizer.Random();
		MapSeed_DrawIndex(1);
		MapSeedRandomizer.Random();
		MapSeedRandomizer.Random();
		MapSeedGaussian.Next();
		Check("  the draws", Same(after, Save()));
	}
}

// The heading-0 case with (8, 7) of region 7: the band is spoiled at its
// first step (the other neighbours still queued), and the drain takes one
// node off and stops.
void TestBandSpoiled(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	SeedFields fields;
	Fill({At(9, 8), At(7, 8)});
	grid(8, 8).MapRegionIndex = 5;
	grid(8, 7).MapRegionIndex = 7;
	Start(31u);
	State const before = Save();
	CellStruct const from = At(8, 8);
	RectangleStruct const rect(0, 0, 0x200, 0x200);
	bool const answer = Seed().GrowBand(5, 0.5f, &rect, &from, true);
	State const after = Save();
	Check("GrowBand: another region met, false", !answer);
	Check("GrowBand: spoiled, nothing drains", grid(7, 8).MapRegionIndex == 0 && grid(7, 8).unknown_3C == 5
		&& grid(9, 8).MapRegionIndex == 0 && grid(9, 8).unknown_3C == 5 && grid(8, 7).MapRegionIndex == 7);
	Load(before);
	MapSeedRandomizer.Random();
	MapSeed_DrawIndex(1);
	MapSeedRandomizer.Random();
	MapSeedRandomizer.Random();
	MapSeedGaussian.Next();
	Check("GrowBand: spoiled, the same draws", Same(after, Save()));
}

// A corridor: (5, 8) of region 5, (6, 8) .. (11, 8) blank, the rest tiles,
// so one cell is queued at a time. Float 0.1f (0.10000000149011612):
// one border cell, ln 1 -> 1, 0.5 / 0.100000001 = 4.99999993 -> 4 steps;
// three border cells ((8, 11) and (9, 11) of region 5 too, outside the
// rect), ln 3 = 1.0986 -> 5.49 -> 5 steps (log2 would give 7, a double
// 0.1 would give 5 and 5); give or take a draw of 0 .. 2. Step k takes
// (4 + k, 8) (the first the border cell) and queues (5 + k, 8); the cell
// taken after the last step is dropped.
void TestBandLength(W10a::World & world)
{
	for (int borders : {1, 3}) {
		world.Reset();
		W20r::Grid grid;
		SeedFields fields;
		Fill({At(6, 8), At(7, 8), At(8, 8), At(9, 8), At(10, 8), At(11, 8)});
		grid(5, 8).MapRegionIndex = 5;
		RectangleStruct rect(0, 0, 0x200, 0x200);
		if (borders == 3) {
			grid(8, 11).MapRegionIndex = 5;
			grid(9, 11).MapRegionIndex = 5;
			rect = RectangleStruct(5, 8, 7, 1);
		}
		Start(57u + static_cast<unsigned>(borders));
		State const before = Save();
		CellStruct const from = At(5, 8);
		bool const answer = Seed().GrowBand(5, 0.1f, &rect, &from, false);
		State const after = Save();
		int const base = borders == 1 ? 4 : 5;
		Load(before);
		MapSeedRandomizer.Random();
		int const total = base + MapSeed_DrawIndex(3);
		for (int k = 1; k <= total && k <= 7; ++k) {
			if (k <= 6) {
				MapSeedRandomizer.Random();
			}
			MapSeedGaussian.Next();
		}
		bool const draws = Same(after, Save());
		bool cells = true;
		for (int x = 6; x <= 11; ++x) {
			bool const joined = x <= 4 + total;
			bool const queued = x <= 5 + total;
			cells = cells && grid(x, 8).MapRegionIndex == (joined ? 5 : 0) && grid(x, 8).unknown_bool_4B == joined
				&& grid(x, 8).unknown_3C == (queued ? 5 : 0);
		}
		std::printf("GrowBand: %d border cell(s), %d steps\n", borders, total);
		Check("  true", answer);
		Check("  the corridor's cells by the length", cells);
		Check("  the draws", draws);
		Check("  the other border cells untouched", grid(8, 11).MapRegionIndex == (borders == 3 ? 5 : 0)
			&& grid(8, 11).unknown_3C == 0 && grid(9, 11).unknown_3C == 0);
	}
}

// No border cell inside the rect: no step, nothing drains, true; the marks
// cleared; one draw (the length's).
void TestBandEmpty(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	SeedFields fields;
	Fill({At(9, 8)});
	grid(8, 8).MapRegionIndex = 5;
	grid(8, 8).unknown_3C = 9;
	grid(9, 8).unknown_3C = 3;
	Start(5u);
	State const before = Save();
	CellStruct const from = At(8, 8);
	RectangleStruct const rect(0, 0, 1, 1);
	bool const answer = Seed().GrowBand(5, 0.5f, &rect, &from, true);
	State const after = Save();
	Check("GrowBand: nothing in the rect, true", answer);
	Check("GrowBand: nothing in the rect, marks cleared, nothing joins", grid(9, 8).MapRegionIndex == 0
		&& grid(9, 8).unknown_3C == 0 && grid(8, 8).unknown_3C == 0 && !grid(9, 8).unknown_bool_4B);
	Load(before);
	MapSeed_DrawIndex(1);
	Check("GrowBand: nothing in the rect, the length's draw only", Same(after, Save()));
}

// --- SeaCliff ---------------------------------------------------------------

enum class Op { Piece, NoTile, Down, End };

struct Step
{
	Op What;
	int Tile; // Piece: the tile index
	int X;
	int Y;
};

// One course: the arguments, and by hand the two water bands, the raised
// side and where its band is measured from, the cell whose level the
// waterfalls take, the waterfall operations in order and the position's
// move.
struct Course
{
	char const * Name;
	int Direction;
	CellStruct From;
	CellStruct To;
	RectangleStruct Near;
	RectangleStruct Far;
	RectangleStruct Side;
	CellStruct Start;
	CellStruct Probe;
	std::vector<Step> Steps;
	double MoveX;
	double MoveY;
	bool Placed;      // the band, the shores and the rings fit
	bool Blocked;     // the ground check fails
	CellStruct Other; // a cell of region 7 ((0, 0) for none)
	CellStruct Tiled; // a cell with a tile ((0, 0) for none)
	CellStruct Outside; // a cell of the check's area off the generator's map, given a tile
};

struct Snapshot
{
	std::vector<int> Cells;   // tile, sub-tile, level for each cell
	std::vector<int> Records; // region, +0x3C, +0x4B, +0x40 for each record
	ObjectTypeClass * Placing = nullptr;
	CellStruct Center{};
	CellStruct Invalid{};
	int InvalidTile = 0;
	State Random{Randomizer(1u), GaussianRandom{}};
	bool Answer = false;
	bool Placed = false;
	double X = 0.0;
	double Y = 0.0;
};

Snapshot Take(W20r::Grid & grid)
{
	Snapshot shot;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			CellClass const * const cell = Cell(x, y);
			shot.Cells.push_back(cell->IsoTileTypeIndex);
			shot.Cells.push_back(cell->SubTileIndex);
			shot.Cells.push_back(cell->Level);
			RMGCellDataStruct const & record = grid(x, y);
			shot.Records.push_back(record.MapRegionIndex);
			shot.Records.push_back(record.unknown_3C);
			shot.Records.push_back(record.unknown_bool_4B);
			shot.Records.push_back(record.unknown_40);
		}
	}
	shot.Placing = DisplayClass::Instance.CurrentBuildingType;
	shot.Center = DisplayClass::Instance.CurrentFoundation_CenterCell;
	shot.Invalid = MapClass::InvalidCell.MapCoords;
	shot.InvalidTile = MapClass::InvalidCell.IsoTileTypeIndex;
	shot.Random = Save();
	return shot;
}

bool SameShots(Snapshot const & a, Snapshot const & b)
{
	return a.Cells == b.Cells && a.Records == b.Records && a.Placing == b.Placing && a.Center.X == b.Center.X
		&& a.Center.Y == b.Center.Y && a.Invalid.X == b.Invalid.X && a.Invalid.Y == b.Invalid.Y
		&& a.InvalidTile == b.InvalidTile && Same(a.Random, b.Random);
}

double const StartX = 40.5;
double const StartY = 50.25;

void Prepare(W10a::World & world, W20r::Grid & grid, Course const & course)
{
	world.Reset();
	Cell(course.Probe.X, course.Probe.Y)->Level = 2;
	if (course.Other.X != 0 || course.Other.Y != 0) {
		grid(course.Other.X, course.Other.Y).MapRegionIndex = 7;
	}
	if (course.Tiled.X != 0 || course.Tiled.Y != 0) {
		Cell(course.Tiled.X, course.Tiled.Y)->IsoTileTypeIndex = 150;
	}
	// A tile on a cell of the check's area off the generator's map: not
	// looked at.
	Cell(course.Outside.X, course.Outside.Y)->IsoTileTypeIndex = 150;
	DisplayClass::Instance.SetActiveFoundation(nullptr);
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	DisplayClass::Instance.CurrentFoundation_CenterCell = At(1, 1);
	MapClass::InvalidCell.MapCoords = At(0, 0);
	MapClass::InvalidCell.IsoTileTypeIndex = 0xFFFF;
	Start(91u);
}

Snapshot RunCliff(W10a::World & world, Course const & course)
{
	W20r::Grid grid;
	SeedFields fields;
	Prepare(world, grid, course);
	bool placed = true;
	double x = StartX;
	double y = StartY;
	CellStruct from = course.From;
	CellStruct to = course.To;
	bool const answer = Seed().SeaCliff(6, &from, &to, course.Direction, &placed, &x, &y);
	Snapshot shot = Take(grid);
	shot.Answer = answer;
	shot.Placed = placed;
	shot.X = x;
	shot.Y = y;
	return shot;
}

// The water of a band by hand: rows outer, cells inside the generator's
// map, a water tile 0 .. 5 (6 / (2^32 - 1)) and a sub-tile 0 .. 3
// (4 / (2^32 - 1)), region 6.
void ReplayWater(W20r::Grid & grid, RectangleStruct const & rect)
{
	for (int y = rect.Y; y < rect.Y + rect.Height; ++y) {
		for (int x = rect.X; x < rect.X + rect.Width; ++x) {
			if (!W20r::Inside(x, y)) {
				continue;
			}
			Cell(x, y)->IsoTileTypeIndex = 20 + MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5);
			Cell(x, y)->SubTileIndex = static_cast<char>(MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3));
			grid(x, y).MapRegionIndex = 6;
		}
	}
}

Snapshot RunTwin(W10a::World & world, Course const & course, bool & callees)
{
	W20r::Grid grid;
	SeedFields fields;
	Prepare(world, grid, course);
	Snapshot shot;
	callees = true;
	if (course.Blocked) {
		shot = Take(grid);
		shot.Answer = true;
		shot.Placed = false;
		shot.X = StartX;
		shot.Y = StartY;
		return shot;
	}
	ReplayWater(grid, course.Near);
	bool ok = Seed().GrowBand(6, 0.003f, &course.Side, &course.Start, false);
	if (ok) {
		ok = RMG::BuildShores(Map(), 6, false);
	}
	if (ok) {
		ok = Seed().SpreadRegion(6, 2, course.Side, false, 0);
	}
	callees = ok == course.Placed;
	if (ok) {
		for (CellClass * cell : W20r::WalkedCells()) {
			if (grid(cell->MapCoords.X, cell->MapCoords.Y).MapRegionIndex == 6) {
				cell->Level = static_cast<char>(cell->Level + 4);
			}
		}
		ReplayWater(grid, course.Far);
		int const level = Cell(course.Probe.X, course.Probe.Y)->Level;
		bool laid = true;
		for (Step const & step : course.Steps) {
			CellClass * const cell = Map().GetCellAt(At(step.X, step.Y));
			switch (step.What) {
			case Op::Piece: {
				DisplayClass::Instance.CurrentBuildingType = IsometricTileTypeClass::Array.Items[step.Tile];
				CellStruct old;
				CellStruct const where = At(step.X, step.Y);
				DisplayClass::Instance.SetCursorPos(&old, &where);
				RMG::LayTile(Map(), 0, 0x10000, level, 6, &laid, false);
				break;
			}
			case Op::NoTile:
				cell->IsoTileTypeIndex = 0xFFFF;
				break;
			case Op::Down:
				cell->Level = static_cast<char>(cell->Level - 4);
				break;
			case Op::End:
				if (W20r::Inside(step.X, step.Y)) {
					cell->IsoTileTypeIndex = 0xFFFF;
					cell->Level = static_cast<char>(cell->Level + 4);
					cell->SubTileIndex = 0;
					grid(step.X, step.Y).MapRegionIndex = 6;
				}
				break;
			}
		}
	}
	shot = Take(grid);
	shot.Answer = ok;
	shot.Placed = ok;
	shot.X = ok ? StartX + course.MoveX : StartX;
	shot.Y = ok ? StartY + course.MoveY : StartY;
	return shot;
}

Step Piece(int tile, int x, int y)
{
	return Step{Op::Piece, tile, x, y};
}

Step NoTile(int x, int y)
{
	return Step{Op::NoTile, 0, x, y};
}

Step Down(int x, int y)
{
	return Step{Op::Down, 0, x, y};
}

Step End(int x, int y)
{
	return Step{Op::End, 0, x, y};
}

std::vector<Course> Courses()
{
	std::vector<Course> courses;
	// Direction 0 (-Y), the line (7, 13) .. (9, 13): check (5, 1) 7 x 12;
	// water (7, 9) 3 x 4 and (7, 1) 3 x 8; the side Y >= 9 from (7, 9);
	// the row's first cell c = (5, 7), its level from (5, 5); north + 0 at
	// c, + 3 at (c.X + 3 + 2, c.Y); no tile at (6, 7) and (10, 7); (6 ..
	// 10, 7) down; the ends (4, 8) and (12, 8) off the map; the row (3,
	// odd then even): + 1 at (7, 8), + 2 at (8, 8). Y - 12.
	courses.push_back(Course{"SeaCliff: direction 0", 0, At(7, 13), At(9, 13), RectangleStruct(7, 9, 3, 4),
		RectangleStruct(7, 1, 3, 8), RectangleStruct(0, 9, 0x200, 0x200 - 9), At(7, 9), At(5, 5),
		{Piece(120, 5, 7), Piece(123, 10, 7), NoTile(6, 7), NoTile(10, 7), Down(6, 7), Down(7, 7), Down(8, 7),
			Down(9, 7), Down(10, 7), End(4, 8), End(12, 8), Piece(121, 7, 8), Piece(122, 8, 8)},
		0.0, -12.0, true, false, At(0, 0), At(0, 0), At(5, 1)});
	// Direction 2 (+X), the line (3, 6) .. (3, 8): check (4, 4) 12 x 7;
	// water (4, 6) 4 x 3 and (8, 6) 8 x 3; the side X < 7 from (8, 6); c =
	// (8, 9), its level from (10, 9); east + 0 at c, + 3 at (8, 9 - 5) =
	// (8, 4) (off the map); the ends (8, 11) and (8, 3) (off); the row:
	// + 1 at (8, 8), + 2 at (8, 6). X + 12.
	courses.push_back(Course{"SeaCliff: direction 2", 2, At(3, 6), At(3, 8), RectangleStruct(4, 6, 4, 3),
		RectangleStruct(8, 6, 8, 3), RectangleStruct(0, 0, 7, 0x200), At(8, 6), At(10, 9),
		{Piece(124, 8, 9), Piece(127, 8, 4), End(8, 11), End(8, 3), Piece(125, 8, 8), Piece(126, 8, 6)}, 12.0, 0.0,
		true, false, At(0, 0), At(0, 0), At(15, 10)});
	// Direction 4 (+Y), the line (8, 3) .. (6, 3): check (4, 4) 7 x 12;
	// water (6, 4) 3 x 4 and (6, 8) 3 x 8; the side Y < 7 from (6, 4); c =
	// (4, 8) (off the map), its level from (4, 10) (off the map, read all
	// the same); south + 0 at c, + 3 at (9, 8); the ends (3, 8) (off) and
	// (11, 8); the row: + 1 at (6, 8), + 2 at (7, 8). Y + 12.
	courses.push_back(Course{"SeaCliff: direction 4", 4, At(8, 3), At(6, 3), RectangleStruct(6, 4, 3, 4),
		RectangleStruct(6, 8, 3, 8), RectangleStruct(0, 0, 0x200, 7), At(6, 4), At(4, 10),
		{Piece(128, 4, 8), Piece(131, 9, 8), End(3, 8), End(11, 8), Piece(129, 6, 8), Piece(130, 7, 8)}, 0.0, 12.0,
		true, false, At(0, 0), At(0, 0), At(4, 15)});
	// Direction 6 (-X), the line (13, 8) .. (13, 6): check (1, 4) 12 x 7;
	// water (9, 6) 4 x 3 and (1, 6) 8 x 3; the side X >= 9 from (9, 6); c
	// = (7, 9), its level from (5, 9) (off the map); west + 0 at c, + 3 at
	// (7, 4); no tile at (7, 8) and at (7, 9 + 8 + 2) = (7, 19) (the far
	// band's width: a quirk; off the world, so the map's InvalidCell);
	// (7, 9 .. 5) down; the ends (8, 11) and (8, 3) (off); the row: + 1 at
	// (8, 8), + 2 at (8, 6). X - 12.
	courses.push_back(Course{"SeaCliff: direction 6", 6, At(13, 8), At(13, 6), RectangleStruct(9, 6, 4, 3),
		RectangleStruct(1, 6, 8, 3), RectangleStruct(9, 0, 0x200 - 9, 0x200), At(9, 6), At(5, 9),
		{Piece(132, 7, 9), Piece(135, 7, 4), NoTile(7, 8), NoTile(7, 19), Down(7, 9), Down(7, 8), Down(7, 7),
			Down(7, 6), Down(7, 5), End(8, 11), End(8, 3), Piece(133, 8, 8), Piece(134, 8, 6)},
		-12.0, 0.0, true, false, At(0, 0), At(0, 0), At(1, 10)});
	// Direction 0 with a region-7 cell at (10, 13) (below the check's
	// rows): the near water laid, the band spoiled; false, nothing more.
	Course spoiled = courses[0];
	spoiled.Name = "SeaCliff: the band spoiled";
	spoiled.Placed = false;
	spoiled.Other = At(10, 13);
	courses.push_back(spoiled);
	// Direction 0 with a region-7 cell in the check: true, nothing done.
	Course blocked = courses[0];
	blocked.Name = "SeaCliff: ground of another region";
	blocked.Placed = false;
	blocked.Blocked = true;
	blocked.Other = At(10, 12);
	courses.push_back(blocked);
	// Direction 2 with a tile in the check: true, nothing done.
	Course tiled = courses[1];
	tiled.Name = "SeaCliff: ground with a tile";
	tiled.Placed = false;
	tiled.Blocked = true;
	tiled.Tiled = At(12, 10);
	courses.push_back(tiled);
	return courses;
}

void TestSeaCliff(W10a::World & world)
{
	W20r::TileSets sets;
	using T = IsometricTileTypeClass;
	T::WaterfallNorth = 120;
	T::WaterfallEast = 124;
	T::WaterfallSouth = 128;
	T::WaterfallWest = 132;
	W20r::Tiles tiles;
	std::vector<W20r::RowTile *> pieces;
	for (int i = 0; i < 16; ++i) {
		pieces.push_back(new W20r::RowTile(120 + i, 1, 1));
		tiles.Put(120 + i, &pieces.back()->Type);
	}
	for (Course const & course : Courses()) {
		Snapshot const got = RunCliff(world, course);
		bool callees = false;
		Snapshot const want = RunTwin(world, course, callees);
		std::printf("%s\n", course.Name);
		Check("  the twin's band, shores and rings as planned", callees);
		Check("  the answer and placed", got.Answer == want.Answer && got.Placed == want.Placed
			&& got.Answer == (course.Placed || course.Blocked) && got.Placed == course.Placed);
		Check("  the position", got.X == want.X && got.Y == want.Y);
		Check("  every cell, record, the placement and the draws as the twin's", SameShots(got, want));
	}
	// Literal values of the direction 0 course.
	{
		Course const course = Courses()[0];
		W20r::Grid grid;
		SeedFields fields;
		Prepare(world, grid, course);
		bool placed = false;
		double x = StartX;
		double y = StartY;
		CellStruct from = course.From;
		CellStruct to = course.To;
		Seed().SeaCliff(6, &from, &to, 0, &placed, &x, &y);
		Check("SeaCliff 0: placed, 12 cells on in -Y", placed && x == StartX && y == StartY - 12.0);
		Check("SeaCliff 0: the last piece is being placed at (8, 8)",
			DisplayClass::Instance.CurrentBuildingType == &pieces[2]->Type
				&& DisplayClass::Instance.CurrentFoundation_CenterCell.X == 8
				&& DisplayClass::Instance.CurrentFoundation_CenterCell.Y == 8);
		Check("SeaCliff 0: the row's pieces at level 2 + 1", Cell(7, 8)->IsoTileTypeIndex == 121 && Cell(7, 8)->Level == 3
			&& Cell(8, 8)->IsoTileTypeIndex == 122 && Cell(8, 8)->Level == 3 && Cell(5, 7)->IsoTileTypeIndex == 120
			&& Cell(5, 7)->Level == 3);
		Check("SeaCliff 0: the second end piece taken out and stepped down",
			Cell(10, 7)->IsoTileTypeIndex == 0xFFFF && Cell(10, 7)->Level == -1 && Cell(6, 7)->Level == -4);
		Check("SeaCliff 0: the strip under the far water down a level", Cell(8, 7)->Level == -4
			&& Cell(8, 7)->IsoTileTypeIndex >= 20 && Cell(8, 7)->IsoTileTypeIndex <= 25 && grid(8, 7).MapRegionIndex == 6);
		Check("SeaCliff 0: the raised side", Cell(10, 12)->Level == 4 && grid(10, 12).MapRegionIndex == 6
			&& Cell(13, 13)->Level == 4 && Cell(8, 5)->Level == 0 && Cell(5, 5)->Level == 2);
		Check("SeaCliff 0: the far water", Cell(8, 5)->IsoTileTypeIndex >= 20 && Cell(8, 5)->IsoTileTypeIndex <= 25
			&& Cell(8, 5)->SubTileIndex >= 0 && Cell(8, 5)->SubTileIndex <= 3 && grid(8, 5).MapRegionIndex == 6);
	}
	// Literal values of the direction 6 course.
	{
		Course const course = Courses()[3];
		W20r::Grid grid;
		SeedFields fields;
		Prepare(world, grid, course);
		bool placed = false;
		double x = StartX;
		double y = StartY;
		CellStruct from = course.From;
		CellStruct to = course.To;
		Seed().SeaCliff(6, &from, &to, 6, &placed, &x, &y);
		Check("SeaCliff 6: placed, 12 cells on in -X", placed && x == StartX - 12.0 && y == StartY);
		Check("SeaCliff 6: the quirk's cell (7, 19), the map's InvalidCell",
			MapClass::InvalidCell.MapCoords.X == 7 && MapClass::InvalidCell.MapCoords.Y == 19);
		Check("SeaCliff 6: the end (8, 11) cleared, raised, region 6", Cell(8, 11)->IsoTileTypeIndex == 0xFFFF
			&& grid(8, 11).MapRegionIndex == 6 && Cell(8, 11)->Level == 4);
		Check("SeaCliff 6: the first piece, stepped down", Cell(7, 9)->IsoTileTypeIndex == 132 && Cell(7, 9)->Level == -1);
		Check("SeaCliff 6: the last piece", DisplayClass::Instance.CurrentBuildingType == &pieces[14]->Type
			&& Cell(8, 6)->IsoTileTypeIndex == 134);
	}
	// The blocked ground: true, placed false, no draw, nothing changed.
	{
		Course const course = Courses()[5];
		W20r::Grid grid;
		SeedFields fields;
		Prepare(world, grid, course);
		State const before = Save();
		bool placed = true;
		double x = StartX;
		double y = StartY;
		CellStruct from = course.From;
		CellStruct to = course.To;
		bool const answer = Seed().SeaCliff(6, &from, &to, 0, &placed, &x, &y);
		Check("SeaCliff: blocked, true, placed false, the position kept",
			answer && !placed && x == StartX && y == StartY);
		Check("SeaCliff: blocked, no draw, no water", Same(before, Save()) && Cell(8, 10)->IsoTileTypeIndex == 0xFFFF);
	}
	// The spoiled band: false, the near water from the first draws.
	{
		Course const course = Courses()[4];
		W20r::Grid grid;
		SeedFields fields;
		Prepare(world, grid, course);
		State const before = Save();
		bool placed = true;
		double x = StartX;
		double y = StartY;
		CellStruct from = course.From;
		CellStruct to = course.To;
		bool const answer = Seed().SeaCliff(6, &from, &to, 0, &placed, &x, &y);
		Check("SeaCliff: spoiled, false, placed false, the position kept",
			!answer && !placed && x == StartX && y == StartY);
		Load(before);
		int const tile = 20 + MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5);
		int const sub = MapSeed_DrawScaled(9.31322574832319e-10, 0.0, 3);
		Check("SeaCliff: spoiled, the first near water cell (7, 9) from the first two draws",
			Cell(7, 9)->IsoTileTypeIndex == tile && Cell(7, 9)->SubTileIndex == sub && grid(7, 9).MapRegionIndex == 6);
		Check("SeaCliff: spoiled, not raised, no far water", Cell(7, 9)->Level == 0 && Cell(8, 5)->IsoTileTypeIndex == 0xFFFF
			&& DisplayClass::Instance.CurrentBuildingType == nullptr);
	}
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	for (W20r::RowTile * piece : pieces) {
		delete piece;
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
	TestBandHeading(world);
	TestBandSpoiled(world);
	TestBandLength(world);
	TestBandEmpty(world);
	TestSeaCliff(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20m_seacliff: all passed\n");
	return 0;
}
