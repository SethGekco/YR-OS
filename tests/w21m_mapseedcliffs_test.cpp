// Wave 21b (middle range): MapSeedClass::MakeCliffRegions (mapseed/
// mapseedcliffs), the random-map generator's cliff stage as a method of
// its own, on the wave 20a setup (tests/w20r_common.h: the W10a world, a
// grid of 16 records a row, the tile sets moved, a filler being placed).
//
// Expected values by hand from the disassembly: on MapType 0, 1 and 2
// nothing at all (no record, no region, no draw of the generator's
// Randomizer); on MapType 3 and 4 the same as the five stages called one
// after the other in the executable's order (SplitAll, ConnectRegions,
// FixCliffCorners, BuildCliffs(map, 0, -1), VaryCliffs; each verified by
// its own test), compared record by record, region by region and by the
// Randomizer's next draws, from the same start.
// VERIFIES 0x5A1E10
#include "w20r_common.h"

#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "rules/rulesclass.h"

#include <cstdio>
#include <vector>

namespace {

using W20r::Check;

struct Snapshot
{
	std::vector<int> Records;
	std::vector<int> RegionCells;
	std::vector<int> Levels;
	int Regions = 0;
	Randomizer Random{0u};
	bool GridKept = false;
};

bool operator==(Snapshot const & a, Snapshot const & b)
{
	Randomizer x = a.Random;
	Randomizer y = b.Random;
	return a.Records == b.Records && a.RegionCells == b.RegionCells && a.Levels == b.Levels && a.Regions == b.Regions
		&& a.GridKept == b.GridKept && x.Random() == y.Random() && x.Random() == y.Random();
}

Snapshot Run(W10a::World & world, int mapType, bool direct, Snapshot * before = nullptr)
{
	world.Reset();
	W20r::TileSets sets;
	W20r::Tiles tiles;
	W20r::Grid grid;
	DisplayClass::Instance.CurrentBuildingType = &tiles.Filler;
	MapSeedRandomizer = Randomizer(9u);
	// A step in the middle of the map: (8, 8) raised by 4.
	W20r::Cell(8, 8)->Level = 4;
	MapSeedClass & seed = MapSeedClass::Instance;
	int const saved[4] = {seed.MapType, seed.RegionSize, seed.unknown_180, seed.unknown_184};
	seed.MapType = mapType;
	seed.RegionSize = 0;
	seed.unknown_180 = 10;
	seed.unknown_184 = 10;

	auto take = [&grid]() {
		Snapshot shot;
		for (int i = 0; i < 16 * 16; ++i) {
			shot.Records.push_back(grid.Records[i].MapRegionIndex);
		}
		shot.Regions = MapRegionClass::Array.Count;
		for (int i = 0; i < MapRegionClass::Array.Count; ++i) {
			shot.RegionCells.push_back(MapRegionClass::Array.Items[i]->NumValidCells);
		}
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				shot.Levels.push_back(W20r::Cell(x, y)->Level);
			}
		}
		shot.Random = MapSeedRandomizer;
		shot.GridKept = RMG::Cells == grid.Records;
		return shot;
	};
	if (before != nullptr) {
		*before = take();
	}
	if (direct) {
		MapRegionClass::SplitAll();
		RMG::ConnectRegions();
		RMG::FixCliffCorners();
		RMG::BuildCliffs(MapClass::Instance, 0, -1);
		RMG::VaryCliffs();
	} else {
		seed.MakeCliffRegions();
	}
	Snapshot const after = take();
	seed.MapType = saved[0];
	seed.RegionSize = saved[1];
	seed.unknown_180 = saved[2];
	seed.unknown_184 = saved[3];
	MapRegionClass::DeleteAll();
	DisplayClass::Instance.CurrentBuildingType = nullptr;
	DisplayClass::Instance.CurrentBuilding = nullptr;
	return after;
}

void TestOtherTypes(W10a::World & world)
{
	char const * const names[3] = {"type 0: nothing", "type 1: nothing", "type 2: nothing"};
	for (int type = 0; type < 3; ++type) {
		Snapshot before;
		Snapshot const after = Run(world, type, false, &before);
		Check(names[type], after == before && after.Regions == 0);
	}
}

void TestCliffTypes(W10a::World & world)
{
	for (int type = 3; type <= 4; ++type) {
		Snapshot before;
		Snapshot const method = Run(world, type, false, &before);
		Snapshot const stages = Run(world, type, true);
		Check(type == 3 ? "type 3: the five stages" : "type 4: the five stages", method == stages);
		// Not a comparison of two runs that did nothing: regions were grown
		// again and the Randomizer drew.
		Check(type == 3 ? "type 3: work done" : "type 4: work done", method.Regions > 0 && !(method == before));
	}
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
	TestOtherTypes(world);
	TestCliffTypes(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
