// VERIFIES 0x5A1350 (RMG::CliffVariant)
// VERIFIES 0x5A17F0 (RMG::VaryCliffs)
// VERIFIES 0x5A19E0 (RMG::FixCliffCorners)
// VERIFIES 0x59B740 (RMG::SpreadGreen)
// VERIFIES 0x59C630 (RMG::VaryWater)
//
// The random-map generator's passes over the whole map (wave 27 batch
// w27b17, src/mapseed/rmgstages.cpp) on the wave 10a world (16 x 16 cells,
// the generator's map the cells with 4 < X + Y <= 26 and X, Y less than 4
// apart, tests/w20r_common.h; tile sets: water 20, cliffs 100, green 200).
// Expected values by hand from the disassembly. The map's cell walk visits
// (7, 7), (7, 8), (8, 7), (8, 8) in that order (indices 33, 36, 37, 40 of
// its 84 cells, from a small Python model of 0x578350 / 0x578290). The
// draws are replayed on a captured twin of the generator's Randomizer with
// the executable's in-line draw: fild of the raw draw, fmul by the
// constant (CliffVariant 0x7ED8B0 = 2 / (2^32 - 1), VaryWater 0x7ED9E8,
// 0x7ED9E0, 0x7ED9D8), fadd 1.0 (0x7E1718) where the code has it, _ftol,
// drawn again while above the bound (an unsigned compare). The cliff masks
// of FixCliffCorners' cases come from a Python model of the mask bits
// (0x80 at Y - 1, 0x01 at X + 1, Y - 1, clockwise; tests/w20r_grid_test.cpp)
// run over the walk with the levels it changes: each case has one cell
// that matches.
#include "w20r_common.h"

#include "mapseed/mapseedrandom.h"
#include "runtime/fpu.h"

#include <initializer_list>
#include <cstdio>
#include <vector>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

double const Raw2 = 4.656612874161595e-10;    // 0x7ED8B0
double const Scale = 2.3283064370807974e-10;  // 0x7ED898

// The executable's in-line draw: Ftol(raw * scale [+ add]) until it is not
// above `max` (unsigned). `raws` counts the raw draws.
int Draw(Randomizer & twin, double scale, double add, unsigned max, int & raws)
{
	int value;
	do {
		double product = FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(twin.Random())), scale);
		if (add != 0.0) {
			product = FPU::Chop_Add(product, add);
		}
		value = FPU::Ftol(product);
		++raws;
	} while (static_cast<unsigned>(value) > max);
	return value;
}

// MapSeed_RandomRanged (0x598030, verified) run on the twin.
int Ranged(Randomizer & twin, int min, int max, int & raws)
{
	Randomizer const saved = MapSeedRandomizer;
	MapSeedRandomizer = twin;
	int const value = MapSeed_RandomRanged(min, max);
	// The raw draws it took: the twin stepped until it is where the
	// generator's Randomizer is.
	Randomizer probe = twin;
	for (int n = 1; n < 100; ++n) {
		probe.Random();
		Randomizer a = probe;
		Randomizer b = MapSeedRandomizer;
		if (a.Random() == b.Random() && a.Random() == b.Random()) {
			raws += n;
			break;
		}
	}
	twin = MapSeedRandomizer;
	MapSeedRandomizer = saved;
	return value;
}

// A tile of `across` x `down` cells (at most four), every cell present.
struct Tile
{
	W10a::TileFile File;
	IsometricTileTypeClass Type;

	Tile(int index, int across, int down = 1) : File(across * down)
	{
		File.Header.CellsAcross = across;
		File.Header.CellsDown = down;
		Type.ArrayIndex = index;
		Type.CellsAcross = across;
		Type.CellsDown = down;
		Type.Image = File.AsImage();
	}
	~Tile() { Type.Image = nullptr; }
};

// CliffVariant over the offsets -2 .. 42 from CliffSet (100), 24 seeds
// each: the families of three (4 .. 6, 8 .. 10, 11 .. 13, 14 .. 16,
// 22 .. 24, 34 .. 36), 28 and 29 swapped, the rest unchanged and no draw.
void TestCliffVariant()
{
	W20r::TileSets sets;
	int const base = IsometricTileTypeClass::CliffSet;
	bool bothSeen = true;
	for (int offset = -2; offset <= 42; ++offset) {
		bool seenLow = false;
		bool seenHigh = false;
		for (unsigned seed = 1; seed <= 24; ++seed) {
			MapSeedRandomizer = Randomizer(seed * 7919u);
			Randomizer const before = MapSeedRandomizer;
			Randomizer twin = MapSeedRandomizer;
			int raws = 0;
			int expected = base + offset;
			int low = -1;
			switch (offset) {
			case 4: case 8: case 11: case 14: case 22:
				expected = Draw(twin, Raw2, 1.0, 2, raws) + offset + base; // 1 .. 2
				low = base + offset + 1;
				break;
			case 5: case 9: case 12: case 15: case 23:
				expected = Draw(twin, Raw2, 0.0, 1, raws) * 2 + offset - 1 + base;
				low = base + offset - 1;
				break;
			case 6: case 10: case 13: case 16: case 24:
				expected = Draw(twin, Raw2, 0.0, 1, raws) + offset - 2 + base;
				low = base + offset - 2;
				break;
			case 28:
				expected = base + 29;
				break;
			case 29:
				expected = base + 28;
				break;
			case 34:
				expected = Ranged(twin, 1, 2, raws) + 34 + base;
				low = base + 35;
				break;
			case 35:
				expected = Ranged(twin, 0, 1, raws) * 2 + 34 + base;
				low = base + 34;
				break;
			case 36:
				expected = Ranged(twin, 0, 1, raws) + 34 + base;
				low = base + 34;
				break;
			default:
				break;
			}
			int const got = RMG::CliffVariant(base + offset);
			if (got != expected || !W20r::DrewTimes(before, raws)) {
				std::printf("FAIL CliffVariant: offset %d seed %u: %d, expected %d (%d draws)\n", offset, seed, got,
					expected, raws);
				++W10a::failures;
			}
			if (low != -1) {
				seenLow = seenLow || got == low;
				seenHigh = seenHigh || got != low;
			}
		}
		bool const drawn = offset == 4 || offset == 5 || offset == 6 || offset == 8 || offset == 9 || offset == 10
			|| (offset >= 11 && offset <= 16) || (offset >= 22 && offset <= 24) || (offset >= 34 && offset <= 36);
		if (drawn) {
			bothSeen = bothSeen && seenLow && seenHigh;
		}
	}
	Check("CliffVariant: both outcomes of every drawn family seen", bothSeen);
	// By hand: 28 and 29 swap without a draw; 7, 27, 40 stay.
	MapSeedRandomizer = Randomizer(5u);
	Randomizer const before = MapSeedRandomizer;
	Check("CliffVariant: 128 -> 129, 129 -> 128", RMG::CliffVariant(128) == 129 && RMG::CliffVariant(129) == 128);
	Check("CliffVariant: 107, 127, 140 and 99 stay", RMG::CliffVariant(107) == 107 && RMG::CliffVariant(127) == 127
		&& RMG::CliffVariant(140) == 140 && RMG::CliffVariant(99) == 99);
	Check("CliffVariant: no draw for those", W20r::DrewTimes(before, 0));
}

void TestVaryCliffs(W10a::World & world)
{
	W20r::TileSets sets;
	W20r::Grid grid;
	W20r::Tiles tiles;
	Tile two(104, 2);
	Tile twoA(105, 2);
	Tile twoB(106, 2);
	Tile three(128, 3);
	Tile threeB(129, 3);
	Tile seven(107, 2);
	for (Tile * tile : {&two, &twoA, &twoB, &three, &threeB, &seven}) {
		tiles.Put(tile->Type.ArrayIndex, &tile->Type);
	}

	// The south neighbour a smaller cell of the same tile: tile 104 laid
	// again as its variant (105 or 106, one draw) from (7, 8) less
	// (0 % 2, 0 / 2), the record's region of (7, 8): (7, 8) and (8, 8).
	world.Reset();
	Cell(7, 7)->IsoTileTypeIndex = 104;
	Cell(7, 7)->SubTileIndex = 1;
	Cell(7, 8)->IsoTileTypeIndex = 104;
	Cell(7, 8)->SubTileIndex = 0;
	grid(7, 8).MapRegionIndex = 6;
	grid(8, 8).MapRegionIndex = 2;
	MapSeedRandomizer = Randomizer(31u);
	Randomizer const before = MapSeedRandomizer;
	Randomizer twin = MapSeedRandomizer;
	int raws = 0;
	int const variant = Draw(twin, Raw2, 1.0, 2, raws) + 4 + 100;
	RMG::VaryCliffs();
	Check("VaryCliffs south: the variant laid at (7, 8)", Cell(7, 8)->IsoTileTypeIndex == variant
		&& Cell(7, 8)->SubTileIndex == 0 && Cell(8, 8)->IsoTileTypeIndex == variant && Cell(8, 8)->SubTileIndex == 1);
	Check("VaryCliffs south: the regions of (7, 8)", grid(7, 8).MapRegionIndex == 6 && grid(8, 8).MapRegionIndex == 6);
	Check("VaryCliffs south: the cell itself stays", Cell(7, 7)->IsoTileTypeIndex == 104 && Cell(7, 7)->SubTileIndex == 1);
	Check("VaryCliffs south: one draw", W20r::DrewTimes(before, raws) && raws == 1);

	// The east neighbour of tile 128 (3 across): 129 (no draw) from (8, 7)
	// less (1 % 3, 1 / 3) = (7, 7), the cell's own tile counted.
	world.Reset();
	Cell(7, 7)->IsoTileTypeIndex = 128;
	Cell(7, 7)->SubTileIndex = 2;
	Cell(8, 7)->IsoTileTypeIndex = 128;
	Cell(8, 7)->SubTileIndex = 1;
	grid(7, 7).MapRegionIndex = 4;
	Randomizer const before2 = MapSeedRandomizer;
	RMG::VaryCliffs();
	Check("VaryCliffs east: 129 laid from (7, 7)", Cell(7, 7)->IsoTileTypeIndex == 129 && Cell(7, 7)->SubTileIndex == 0
		&& Cell(8, 7)->IsoTileTypeIndex == 129 && Cell(8, 7)->SubTileIndex == 1 && Cell(9, 7)->IsoTileTypeIndex == 129
		&& Cell(9, 7)->SubTileIndex == 2);
	Check("VaryCliffs east: the region of (7, 7)", grid(8, 7).MapRegionIndex == 4 && grid(9, 7).MapRegionIndex == 4);
	Check("VaryCliffs east: no draw", W20r::DrewTimes(before2, 0));

	// The sub-cells compared unsigned: 0x90 above 0x10. The origin (7, 8)
	// less (16 % 3, 16 / 3) = (6, 3); of tile 129's three cells only (6, 3)
	// is inside the generator's map.
	world.Reset();
	Cell(7, 7)->IsoTileTypeIndex = 128;
	Cell(7, 7)->SubTileIndex = static_cast<char>(0x90);
	Cell(7, 8)->IsoTileTypeIndex = 128;
	Cell(7, 8)->SubTileIndex = 0x10;
	grid(6, 3).MapRegionIndex = 8;
	RMG::VaryCliffs();
	Check("VaryCliffs unsigned: 129 at (6, 3)", Cell(6, 3)->IsoTileTypeIndex == 129 && Cell(6, 3)->SubTileIndex == 0
		&& Cell(7, 3)->IsoTileTypeIndex == 0xFFFF && Cell(7, 8)->IsoTileTypeIndex == 128);
	// The other way round (0x10 below 0x90): nothing.
	world.Reset();
	Cell(7, 7)->IsoTileTypeIndex = 128;
	Cell(7, 7)->SubTileIndex = 0x10;
	Cell(7, 8)->IsoTileTypeIndex = 128;
	Cell(7, 8)->SubTileIndex = static_cast<char>(0x90);
	RMG::VaryCliffs();
	Check("VaryCliffs unsigned: a larger sub-cell below is left", Cell(6, 3)->IsoTileTypeIndex == 0xFFFF
		&& Cell(7, 7)->IsoTileTypeIndex == 128 && Cell(7, 8)->IsoTileTypeIndex == 128);

	// A piece without a variant (107): nothing laid, no draw; a tile out of
	// the set's 40 (140) not looked at.
	world.Reset();
	Cell(7, 7)->IsoTileTypeIndex = 107;
	Cell(7, 7)->SubTileIndex = 1;
	Cell(7, 8)->IsoTileTypeIndex = 107;
	Cell(7, 8)->SubTileIndex = 0;
	Randomizer const before3 = MapSeedRandomizer;
	RMG::VaryCliffs();
	Check("VaryCliffs: 107 stays", Cell(7, 7)->IsoTileTypeIndex == 107 && Cell(7, 8)->IsoTileTypeIndex == 107
		&& Cell(8, 8)->IsoTileTypeIndex == 0xFFFF && W20r::DrewTimes(before3, 0));
	world.Reset();
}

// A seed whose first in-line 0 .. 1 draw (Raw2, no add) is `want`.
unsigned SeedFor(int want)
{
	for (unsigned seed = 1;; ++seed) {
		Randomizer twin(seed);
		int raws = 0;
		if (Draw(twin, Raw2, 0.0, 1, raws) == want) {
			return seed;
		}
	}
}

void Raise(std::vector<CellStruct> const & cells)
{
	for (CellStruct const & at : cells) {
		Cell(at.X, at.Y)->Level = 4;
	}
}

bool LevelsAre(std::vector<CellStruct> const & high)
{
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			bool up = false;
			for (CellStruct const & at : high) {
				up = up || (at.X == x && at.Y == y);
			}
			if (Cell(x, y)->Level != (up ? 4 : 0)) {
				return false;
			}
		}
	}
	return true;
}

void TestFixCliffCorners(W10a::World & world)
{
	W20r::TileSets sets;
	W20r::Grid grid;
	unsigned const zero = SeedFor(0);
	unsigned const one = SeedFor(1);

	// Mask 0x83 at (8, 8) (higher (8, 7), (9, 7), (9, 8)) and at its south
	// east (9, 9) ((10, 8), (10, 9) too); the east cell (9, 8) blank: a draw
	// of 0 drops it 4 into (8, 8)'s region.
	std::vector<CellStruct> const east = {At(8, 7), At(9, 7), At(9, 8), At(10, 8), At(10, 9)};
	world.Reset();
	Raise(east);
	grid(8, 8).MapRegionIndex = 3;
	grid(9, 8).MapRegionIndex = 9;
	MapSeedRandomizer = Randomizer(zero);
	Randomizer before = MapSeedRandomizer;
	RMG::FixCliffCorners();
	Check("FixCliffCorners 0x83: (9, 8) down", LevelsAre({At(8, 7), At(9, 7), At(10, 8), At(10, 9)}));
	Check("FixCliffCorners 0x83: its region (8, 8)'s", grid(9, 8).MapRegionIndex == 3 && grid(8, 8).MapRegionIndex == 3);
	Check("FixCliffCorners 0x83: one draw", W20r::DrewTimes(before, 1));
	world.Reset();
	Raise(east);
	grid(8, 8).MapRegionIndex = 3;
	grid(9, 8).MapRegionIndex = 9;
	MapSeedRandomizer = Randomizer(one);
	before = MapSeedRandomizer;
	RMG::FixCliffCorners();
	Check("FixCliffCorners 0x83: a draw of 1 leaves it", LevelsAre(east) && grid(9, 8).MapRegionIndex == 9
		&& W20r::DrewTimes(before, 1));
	// The east cell not blank: no draw, nothing.
	world.Reset();
	Raise(east);
	Cell(9, 8)->IsoTileTypeIndex = 50;
	MapSeedRandomizer = Randomizer(zero);
	before = MapSeedRandomizer;
	RMG::FixCliffCorners();
	Check("FixCliffCorners 0x83: a tiled east cell stays, no draw", LevelsAre(east) && W20r::DrewTimes(before, 0));

	// Mask 0x38 at (8, 8) (higher (8, 9), (7, 9), (7, 8)) and at (9, 9)
	// ((9, 10), (8, 10)); the west cell (7, 8) drops on a draw of 0.
	std::vector<CellStruct> const west = {At(8, 9), At(7, 9), At(7, 8), At(9, 10), At(8, 10)};
	world.Reset();
	Raise(west);
	grid(8, 8).MapRegionIndex = 5;
	grid(7, 8).MapRegionIndex = 1;
	MapSeedRandomizer = Randomizer(zero);
	before = MapSeedRandomizer;
	RMG::FixCliffCorners();
	Check("FixCliffCorners 0x38: (7, 8) down", LevelsAre({At(8, 9), At(7, 9), At(9, 10), At(8, 10)}));
	Check("FixCliffCorners 0x38: its region (8, 8)'s", grid(7, 8).MapRegionIndex == 5 && W20r::DrewTimes(before, 1));
	world.Reset();
	Raise(west);
	MapSeedRandomizer = Randomizer(one);
	before = MapSeedRandomizer;
	RMG::FixCliffCorners();
	Check("FixCliffCorners 0x38: a draw of 1 leaves it", LevelsAre(west) && W20r::DrewTimes(before, 1));

	// Mask 0xE0 at (8, 8) (higher (8, 7), (7, 8), (7, 7)), at its south
	// west (7, 9) and its north east (9, 7): (8, 8) up 4 into (7, 8)'s
	// region, no draw.
	std::vector<CellStruct> const notch = {At(8, 7), At(7, 8), At(7, 7), At(6, 9), At(6, 8), At(9, 6), At(8, 6)};
	world.Reset();
	Raise(notch);
	grid(7, 8).MapRegionIndex = 7;
	grid(8, 8).MapRegionIndex = 2;
	before = MapSeedRandomizer;
	RMG::FixCliffCorners();
	std::vector<CellStruct> raised = notch;
	raised.push_back(At(8, 8));
	Check("FixCliffCorners 0xE0: (8, 8) up", LevelsAre(raised));
	Check("FixCliffCorners 0xE0: the west region, no draw", grid(8, 8).MapRegionIndex == 7 && W20r::DrewTimes(before, 0));
	// The notch cell tiled: it stays.
	world.Reset();
	Raise(notch);
	Cell(8, 8)->IsoTileTypeIndex = 50;
	grid(8, 8).MapRegionIndex = 2;
	RMG::FixCliffCorners();
	Check("FixCliffCorners 0xE0: a tiled cell stays", LevelsAre(notch) && grid(8, 8).MapRegionIndex == 2);
	world.Reset();
}

// The open list SpreadGreen builds, modelled: the blank orthogonal
// neighbours (facings 0, 2, 4, 6: north, east, south, west) appended.
void AddBlank(std::vector<CellClass *> & open, int x, int y)
{
	int const steps[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
	for (auto const & step : steps) {
		CellClass * const near = Cell(x + step[0], y + step[1]);
		if (near->Tile_Is_Blank()) {
			open.push_back(near);
		}
	}
}

void TestSpreadGreen(W10a::World & world)
{
	W20r::TileSets sets;
	// One green cell with four blank neighbours: 4 / 3 = 1 turn, a pick of
	// 0 .. 3 (raw x 4 x 0x7ED898) among north, east, south, west.
	world.Reset();
	Cell(8, 8)->IsoTileTypeIndex = 200;
	MapSeedRandomizer = Randomizer(77u);
	Randomizer before = MapSeedRandomizer;
	Randomizer twin = MapSeedRandomizer;
	int raws = 0;
	CellStruct const four[4] = {At(8, 7), At(9, 8), At(8, 9), At(7, 8)};
	// fild of the count, fmul, fmul 0x7ED898 (two chopped products).
	int value;
	do {
		double const product = FPU::Chop_Multiply(
			FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(twin.Random())), 4.0), Scale);
		value = FPU::Ftol(product);
		++raws;
	} while (static_cast<unsigned>(value) > 3u);
	RMG::SpreadGreen();
	int green = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			green += Cell(x, y)->IsoTileTypeIndex == 200 ? 1 : 0;
		}
	}
	Check("SpreadGreen one: the picked neighbour green", Cell(four[value].X, four[value].Y)->IsoTileTypeIndex == 200);
	CheckIs("SpreadGreen one: two green cells", green, 2);
	Check("SpreadGreen one: one draw", W20r::DrewTimes(before, raws));

	// Two blank neighbours only: 2 / 3 = 0 turns, nothing drawn.
	world.Reset();
	Cell(8, 8)->IsoTileTypeIndex = 200;
	Cell(8, 7)->IsoTileTypeIndex = 50;
	Cell(9, 8)->IsoTileTypeIndex = 50;
	before = MapSeedRandomizer;
	RMG::SpreadGreen();
	Check("SpreadGreen: two neighbours, no turn", Cell(8, 9)->IsoTileTypeIndex == 0xFFFF
		&& Cell(7, 8)->IsoTileTypeIndex == 0xFFFF && W20r::DrewTimes(before, 0));

	// Two green cells (7, 7) then (9, 9) in the walk: 8 cells listed, 2
	// turns; each pick taken out of the list (the rest moved down), turned
	// green, its blank neighbours appended. Modelled list, draws on a twin.
	for (unsigned seed : {3u, 11u, 19u, 101u}) {
		world.Reset();
		Cell(7, 7)->IsoTileTypeIndex = 200;
		Cell(9, 9)->IsoTileTypeIndex = 200;
		std::vector<CellClass *> open;
		AddBlank(open, 7, 7);
		AddBlank(open, 9, 9);
		bool const eight = open.size() == 8;
		MapSeedRandomizer = Randomizer(seed);
		before = MapSeedRandomizer;
		twin = MapSeedRandomizer;
		raws = 0;
		std::vector<CellClass *> picked;
		// The model runs on its own copy of the cells' tiles.
		std::vector<int> tiles(256);
		for (int i = 0; i < 256; ++i) {
			tiles[static_cast<std::size_t>(i)] = Cell(i % 16, i / 16)->IsoTileTypeIndex;
		}
		int turns = static_cast<int>(open.size()) / 3;
		for (; turns > 0; --turns) {
			int const count = static_cast<int>(open.size());
			int index;
			do {
				double const product = FPU::Chop_Multiply(
					FPU::Chop_Multiply(static_cast<double>(static_cast<unsigned>(twin.Random())), static_cast<double>(count)),
					Scale);
				index = FPU::Ftol(product);
				++raws;
			} while (static_cast<unsigned>(index) > static_cast<unsigned>(count - 1));
			CellClass * const cell = open[static_cast<std::size_t>(index)];
			open.erase(open.begin() + index);
			picked.push_back(cell);
			int const x = cell->MapCoords.X;
			int const y = cell->MapCoords.Y;
			tiles[static_cast<std::size_t>(y * 16 + x)] = 200;
			int const steps[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};
			for (auto const & step : steps) {
				int const t = tiles[static_cast<std::size_t>((y + step[1]) * 16 + x + step[0])];
				if (t == 0xFFFF || t == 0) {
					open.push_back(Cell(x + step[0], y + step[1]));
				}
			}
		}
		RMG::SpreadGreen();
		bool same = true;
		for (int i = 0; i < 256; ++i) {
			same = same && Cell(i % 16, i / 16)->IsoTileTypeIndex == tiles[static_cast<std::size_t>(i)];
		}
		Check("SpreadGreen two: eight listed", eight);
		Check("SpreadGreen two: the two picks green, nothing else", same && picked.size() == 2);
		Check("SpreadGreen two: the draws", W20r::DrewTimes(before, raws));
	}
	world.Reset();
}

void TestVaryWater(W10a::World & world)
{
	W20r::TileSets sets;
	W20r::Grid grid;
	W20r::Tiles tiles;
	std::vector<Tile *> pieces;
	for (int k = 0; k < 8; ++k) {
		pieces.push_back(new Tile(20 + k, 2, 2));
		tiles.Put(20 + k, &pieces.back()->Type);
	}
	double const Ten = 2.3283064370807974e-09;   // 0x7ED9E8
	double const Pieces = 5.6345015777355296e-08; // 0x7ED9E0
	double const Single = 4.679895938532403e-08;  // 0x7ED9D8

	// Seeds: the first 1 .. 10 draw 1 (single cells), a piece of 0 .. 5,
	// a piece from 240 or 241.
	unsigned seedSingle = 0;
	unsigned seedPiece = 0;
	unsigned seedHigh = 0;
	for (unsigned seed = 1; seed < 200000 && (seedSingle == 0 || seedPiece == 0 || seedHigh == 0); ++seed) {
		Randomizer twin(seed);
		int raws = 0;
		int const a = Draw(twin, Ten, 1.0, 10, raws);
		if (a == 1) {
			seedSingle = seedSingle == 0 ? seed : seedSingle;
			continue;
		}
		int const b = Draw(twin, Pieces, 0.0, 0xF1, raws);
		if (b >= 0xF0) {
			seedHigh = seedHigh == 0 ? seed : seedHigh;
		} else if (b >= 40) {
			seedPiece = seedPiece == 0 ? seed : seedPiece;
		}
	}
	Check("VaryWater: seeds found", seedSingle != 0 && seedPiece != 0 && seedHigh != 0);

	auto const lay = [&]() {
		world.Reset();
		for (CellStruct const & at : {At(7, 7), At(8, 7), At(7, 8), At(8, 8), At(11, 11), At(5, 5)}) {
			Cell(at.X, at.Y)->IsoTileTypeIndex = 20;
			Cell(at.X, at.Y)->SubTileIndex = 0;
		}
		Cell(5, 5)->SubTileIndex = 1; // not a tile's first cell: left
		grid(7, 7).MapRegionIndex = 6;
		grid(8, 8).MapRegionIndex = 2;
	};

	for (unsigned seed : {seedPiece, seedHigh}) {
		// (7, 7) sees a 2 x 2 of first cells: a piece laid at (7, 7) with its
		// region; then (7, 8), (8, 7), (8, 8) are the piece's (not WaterSet's
		// first cell) and (11, 11) a single cell.
		lay();
		MapSeedRandomizer = Randomizer(seed);
		Randomizer const before = MapSeedRandomizer;
		Randomizer twin = MapSeedRandomizer;
		int raws = 0;
		Draw(twin, Ten, 1.0, 10, raws);
		int const b = Draw(twin, Pieces, 0.0, 0xF1, raws);
		int const piece = b >= 0xF0 ? 0xF7 - b : b / 40;
		int const lone = Draw(twin, Single, 0.0, 200, raws) / 40 + 8 + 20;
		RMG::VaryWater();
		Check("VaryWater piece: the 2 x 2 laid", Cell(7, 7)->IsoTileTypeIndex == 20 + piece
			&& Cell(8, 7)->IsoTileTypeIndex == 20 + piece && Cell(7, 8)->IsoTileTypeIndex == 20 + piece
			&& Cell(8, 8)->IsoTileTypeIndex == 20 + piece && Cell(7, 7)->SubTileIndex == 0 && Cell(8, 7)->SubTileIndex == 1
			&& Cell(7, 8)->SubTileIndex == 2 && Cell(8, 8)->SubTileIndex == 3);
		Check("VaryWater piece: (7, 7)'s region on the four", grid(8, 7).MapRegionIndex == 6
			&& grid(7, 8).MapRegionIndex == 6 && grid(8, 8).MapRegionIndex == 6);
		CheckIs("VaryWater piece: the lone cell", Cell(11, 11)->IsoTileTypeIndex, lone);
		Check("VaryWater piece: (5, 5) left", Cell(5, 5)->IsoTileTypeIndex == 20 && Cell(5, 5)->SubTileIndex == 1);
		Check("VaryWater piece: three draws", W20r::DrewTimes(before, raws));
		if (seed == seedHigh) {
			Check("VaryWater piece: 240 -> 7, 241 -> 6", (b == 0xF0 && piece == 7) || (b == 0xF1 && piece == 6));
		} else {
			Check("VaryWater piece: b / 40", piece == b / 40 && piece >= 1 && piece <= 5);
		}
	}

	{
		// A 1 .. 10 draw of 1: (7, 7) a single cell, then (7, 8) (its east
		// still a first cell, its south not water), (8, 7), (8, 8), (11, 11):
		// five singles in the walk's order.
		lay();
		MapSeedRandomizer = Randomizer(seedSingle);
		Randomizer const before = MapSeedRandomizer;
		Randomizer twin = MapSeedRandomizer;
		int raws = 0;
		Draw(twin, Ten, 1.0, 10, raws);
		int singles[5];
		for (int & value : singles) {
			value = Draw(twin, Single, 0.0, 200, raws) / 40 + 28;
		}
		RMG::VaryWater();
		Check("VaryWater singles: in the walk's order", Cell(7, 7)->IsoTileTypeIndex == singles[0]
			&& Cell(7, 8)->IsoTileTypeIndex == singles[1] && Cell(8, 7)->IsoTileTypeIndex == singles[2]
			&& Cell(8, 8)->IsoTileTypeIndex == singles[3] && Cell(11, 11)->IsoTileTypeIndex == singles[4]);
		Check("VaryWater singles: the sub-cells and regions kept", Cell(8, 8)->SubTileIndex == 0
			&& grid(8, 8).MapRegionIndex == 2);
		Check("VaryWater singles: six draws", W20r::DrewTimes(before, raws) && raws >= 6);
	}
	for (Tile * tile : pieces) {
		delete tile;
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
	TestCliffVariant();
	TestVaryCliffs(world);
	TestFixCliffCorners(world);
	TestSpreadGreen(world);
	TestVaryWater(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b17_rmgstages: all passed\n");
	return 0;
}
