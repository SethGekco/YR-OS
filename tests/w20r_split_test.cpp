// VERIFIES 0x58D620 (MapRegionClass::Split)
// VERIFIES 0x58EBC0 (MapRegionClass::SplitAll)
//
// The random-map generator's region split, wave 20a, on the wave 10a
// world. Expected values by hand from the pseudocode and the disassembly,
// with MapSeedRandomizer's draws switched off (Disabled: every
// MapSeed_RandomRanged gives its minimum, the heading and the cost jitter
// 0) and MapSeedGaussian drawing on a fixed uniform 0.75 (the deviates are
// not read for these cases); one run with real draws checks what holds
// for any cut.
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"

#include <algorithm>
#include <cstdio>
#include <set>
#include <utility>
#include <vector>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

double FixedUniform()
{
	return 0.75;
}

struct Quiet
{
	double (*Uniform)();
	Quiet() : Uniform(MapSeedGaussian.Uniform)
	{
		MapSeedRandomizer.Disabled = true;
		MapSeedGaussian.Uniform = &FixedUniform;
		MapSeedGaussian.HasSpare = false;
	}
	~Quiet()
	{
		MapSeedRandomizer.Disabled = false;
		MapSeedGaussian.Uniform = Uniform;
		MapSeedGaussian.HasSpare = false;
	}
};

MapRegionClass * Loose(int index, std::vector<CellStruct> const & cells)
{
	MapRegionClass * const region = new MapRegionClass();
	region->ArrayIndex = index;
	for (CellStruct const & cell : cells) {
		region->Cells.AddItem(cell);
	}
	region->NumValidCells = static_cast<int>(cells.size());
	return region;
}

bool SameCells(DynamicVectorClass<CellStruct> const & cells, std::vector<CellStruct> const & expected)
{
	if (cells.Count != static_cast<int>(expected.size())) {
		return false;
	}
	for (int i = 0; i < cells.Count; ++i) {
		if (cells.Items[i].X != expected[static_cast<std::size_t>(i)].X
			|| cells.Items[i].Y != expected[static_cast<std::size_t>(i)].Y) {
			return false;
		}
	}
	return true;
}

// The band y 7 .. 8, x 5 .. 10 (12 cells), the start (7, 7) first.
std::vector<CellStruct> Band()
{
	return {At(7, 7), At(5, 7), At(6, 7), At(8, 7), At(9, 7), At(10, 7), At(5, 8), At(6, 8), At(7, 8), At(8, 8),
		At(9, 8), At(10, 8)};
}

// One step of the cut on the band: from (7, 7) east costs 0.15, south
// 0.15 + 1.5 pi / 2, west 0.15 + 1.5 pi; east is taken off the heap when
// the step count (12 / 8 = 1) is reached and stays -2, south and west stay
// in the heap and join the cut. Pieces, from the region's last cell:
// (10, 8)'s six cells, the cut (7, 8), (7, 7), (6, 7), and (6, 8), (5, 8),
// (5, 7); the left one joins the cut (its only neighbour), the cut joins
// the right one, which keeps everything.
void TestBandSplit(W10a::World & world)
{
	Quiet quiet;
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	MapRegionClass::DeleteAll();
	MapRegionClass * const self = Loose(40, Band());
	Check("Split: done regions stay", !(self->unknown_bool_1A = true, self->Split()));
	self->unknown_bool_1A = false;
	Check("Split: true", self->Split());
	CheckIs("Split: three pieces made", MapRegionClass::NextIndex, 3);
	CheckIs("Split: one left", MapRegionClass::Array.Count, 1);
	MapRegionClass * const kept = MapRegionClass::Array.Items[0];
	CheckIs("Split: the right piece kept", kept->ArrayIndex, 0);
	CheckIs("Split: all its cells", kept->NumValidCells, 12);
	Check("Split: in flood order, then the merged ones from their last",
		SameCells(kept->Cells, {At(10, 8), At(10, 7), At(9, 8), At(9, 7), At(8, 8), At(8, 7), At(6, 8), At(5, 8),
			At(5, 7), At(6, 7), At(7, 7), At(7, 8)}));
	bool records = true;
	for (CellStruct const & cell : Band()) {
		records = records && grid(cell.X, cell.Y).MapRegionIndex == 0;
	}
	Check("Split: the records", records && grid(7, 6).MapRegionIndex == -1);
	Check("Split: counted, its cells kept", self->unknown_1C == 1 && self->Cells.Count == 12);
	Check("Split: the marks cleared", grid(7, 7).unknown_3C == -1 && grid(6, 7).unknown_3C == -1);
	delete self;
	MapRegionClass::DeleteAll();
}

// A region the cut cannot enter (every cell green, not blank) on a wider
// map (MapWidth 8: 131 cells): the start (7, 7) alone is cut. The rest
// (made first, from the region's last cell) takes it in (the larger dry
// neighbour), then, with more than 100 cells, a level from its one
// neighbour (level 4): 0 or 8, the first (0) drawn; without zeros
// (MapType 3) 8. The map's cells of the region move by the change.
void TestBigSplit(W10a::World & world, int mapType, int expected)
{
	Quiet quiet;
	W20r::TileSets sets;
	world.Reset();
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			Cell(x, y)->IsoTileTypeIndex = 200;
			Cell(x, y)->Level = 4;
		}
	}
	W20r::Grid grid;
	RMG::MapWidth = 8;
	MapRegionClass::DeleteAll();
	MapRegionClass * const edge = new MapRegionClass(At(13, 13)); // number 0
	edge->Level = 4;
	edge->NumValidCells = 5;
	std::vector<CellStruct> cells{At(7, 7)};
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			if (!RMG::IsInsideMap(At(x, y))) {
				continue;
			}
			if (x + y == 26) {
				grid(x, y).MapRegionIndex = 0;
			} else if (!(x == 7 && y == 7)) {
				cells.push_back(At(x, y));
			}
		}
	}
	MapRegionClass * const self = Loose(40, cells);
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedType = seed.MapType;
	seed.MapType = mapType;
	Check("big Split: true", self->Split());
	seed.MapType = savedType;
	CheckIs("big Split: 126 cells", static_cast<long long>(cells.size()), 126);
	CheckIs("big Split: two pieces made", MapRegionClass::NextIndex, 3);
	Check("big Split: the start's piece merged away", MapRegionClass::Array.Count == 2
		&& MapRegionClass::Array.Items[0] == edge && MapRegionClass::Array.Items[1]->ArrayIndex == 1);
	MapRegionClass * const rest = MapRegionClass::Array.Items[1];
	CheckIs("big Split: all the cells", rest->NumValidCells, 126);
	Check("big Split: the start last", rest->Cells.Count == 126 && rest->Cells.Items[125].X == 7
		&& rest->Cells.Items[125].Y == 7 && rest->BaseCellCoords.X == cells.back().X);
	CheckIs("big Split: the level", rest->Level, expected);
	CheckIs("big Split: a cell moved", Cell(6, 6)->Level, expected);
	CheckIs("big Split: the start moved too", Cell(7, 7)->Level, expected);
	CheckIs("big Split: the neighbour's cells stay", Cell(12, 14)->Level, 4);
	CheckIs("big Split: the neighbour", edge->Level, 4);
	delete self;
	MapRegionClass::DeleteAll();
	RMG::MapWidth = 4;
	world.Reset();
}

// With real draws: whatever the cut, the old region's cells end up in the
// regions left, each once, and the records agree.
void TestRealSplit(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	MapRegionClass::DeleteAll();
	MapSeedRandomizer = Randomizer(20u);
	MapSeedGaussian.HasSpare = false;
	MapRegionClass * const self = Loose(40, Band());
	Check("real Split: true", self->Split());
	std::set<std::pair<int, int>> seen;
	int total = 0;
	bool agree = true;
	for (int i = 0; i < MapRegionClass::Array.Count; ++i) {
		MapRegionClass const * const region = MapRegionClass::Array.Items[i];
		total += region->NumValidCells;
		agree = agree && !region->unknown_24 && region->Cells.Count == region->NumValidCells;
		for (int c = 0; c < region->Cells.Count; ++c) {
			CellStruct const cell = region->Cells.Items[c];
			agree = agree && seen.insert({cell.X, cell.Y}).second
				&& grid(cell.X, cell.Y).MapRegionIndex == region->ArrayIndex;
		}
	}
	CheckIs("real Split: every cell once", total, 12);
	Check("real Split: the records agree", agree && seen.size() == 12);
	delete self;
	MapRegionClass::DeleteAll();
}

// SplitAll: the threshold 2 * (0 * 0.005 + 0.05) * 10 * 10 = 10. Region 0
// (5 cells) is done; region 1 is wet; region 2 (the band, 12 water
// cells) is split: its cells come back in record order from the last, so
// the cut starts at (10, 8), where no water cell may follow; the two
// pieces (the other 11 cells, then (10, 8)) are wet, so neither joins
// the other, region 2 is deleted and the pieces are passed over.
void TestSplitAll(W10a::World & world)
{
	Quiet quiet;
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	MapRegionClass::DeleteAll();
	for (CellStruct const & cell : Band()) {
		Cell(cell.X, cell.Y)->IsoTileTypeIndex = 20;
		grid(cell.X, cell.Y).MapRegionIndex = 2;
	}
	std::vector<CellStruct> const small{At(5, 4), At(6, 4), At(7, 4), At(5, 5), At(6, 5)}; // not beside the band
	for (CellStruct const & cell : small) {
		grid(cell.X, cell.Y).MapRegionIndex = 0;
	}
	grid(12, 12).MapRegionIndex = 1;
	MapRegionClass * const done = new MapRegionClass(At(5, 4));
	MapRegionClass * const wet = new MapRegionClass(At(12, 12));
	wet->Wet = true;
	MapRegionClass * const band = new MapRegionClass(At(7, 7)); // dry by its flag
	band->Wet = false;
	done->Cells.AddItem(At(1, 1)); // cleared by the recount
	MapSeedClass & seed = MapSeedClass::Instance;
	int const saved[3] = {seed.RegionSize, seed.unknown_180, seed.unknown_184};
	seed.RegionSize = 0;
	seed.unknown_180 = 10;
	seed.unknown_184 = 10;
	MapRegionClass::SplitAll();
	seed.RegionSize = saved[0];
	seed.unknown_180 = saved[1];
	seed.unknown_184 = saved[2];
	CheckIs("SplitAll: four regions", MapRegionClass::Array.Count, 4);
	Check("SplitAll: the band's region gone", MapRegionClass::Array.Items[0] == done
		&& MapRegionClass::Array.Items[1] == wet && MapRegionClass::Array.Items[2]->ArrayIndex == 3
		&& MapRegionClass::Array.Items[3]->ArrayIndex == 4);
	Check("SplitAll: the small one done", done->unknown_bool_1A && done->NumValidCells == 5
		&& SameCells(done->Cells, {At(6, 5), At(5, 5), At(7, 4), At(6, 4), At(5, 4)}));
	Check("SplitAll: its box", done->unknown_40 == 5 && done->unknown_44 == 4 && done->unknown_48 == 3
		&& done->unknown_4C == 2);
	Check("SplitAll: the wet one passed over", !wet->unknown_bool_1A && wet->NumValidCells == 1
		&& wet->unknown_40 == 12 && wet->unknown_48 == 1);
	MapRegionClass * const rest = MapRegionClass::Array.Items[2];
	MapRegionClass * const start = MapRegionClass::Array.Items[3];
	Check("SplitAll: the pieces", rest->NumValidCells == 11 && rest->Wet && !rest->unknown_bool_1A
		&& start->NumValidCells == 1 && start->Wet && start->Cells.Items[0].X == 10 && start->Cells.Items[0].Y == 8);
	Check("SplitAll: the records", grid(10, 8).MapRegionIndex == 4 && grid(5, 7).MapRegionIndex == 3
		&& grid(6, 5).MapRegionIndex == 0);
	MapRegionClass::DeleteAll();
	world.Reset();
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	TestBandSplit(world);
	TestBigSplit(world, 0, 0);
	TestBigSplit(world, 3, 8);
	TestRealSplit(world);
	TestSplitAll(world);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20r_split: all passed\n");
	return 0;
}
