// VERIFIES 0x58B820 (RMG::FindStarts)
// VERIFIES 0x595740 (MapSeedClass::MapSeedClass(GeneratorTag))
// VERIFIES 0x58B740 (MapSeedClass::Instance initializer)
// VERIFIES 0x58B770 (MapSeedRandomizer initializer)
//
// The random-map generator's start positions and its own MapSeedClass
// object, wave 20a, on the wave 10a world. Expected values by hand from
// the pseudocode: a cell's centre (X * 256 + 128, Y * 256 + 128) in pixels
// is ((x * 60) / 2 + (-y * 60) / 2) / 256 + 0x3C00 across and
// ((x * 30) / 2 + (y * 30) / 2) / 256 down (TacticalClass::LeptonsToPixels),
// in tiles / 60 and / 30: (6, 6) is (15360, 195), tile (256, 6); (8, 7)
// is (15390, 240), tile (256, 8). Over the 84 cells the map's walk visits
// (the 77 inside the generator's map and 7 past X + Y = 26, all inside the
// usable area) the tiles run 254 .. 257 across and 3 .. 14 down (worked
// out with a small Python model of the walk and the same formula).
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>

namespace {

using W20r::At;
using W20r::Check;
using W20r::CheckIs;

void TestFindStarts(W10a::World & world)
{
	world.Reset();
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.ClearWaypoints();
	scenario.Waypoints[0] = At(6, 6);
	scenario.Waypoints[1] = At(8, 7);
	scenario.Waypoints[3] = At(9, 9); // after an undefined one: not read
	RMG::FindStarts();
	CheckIs("FindStarts: two", RMG::StartCount, 2);
	Check("FindStarts: the cells", RMG::StartCells[0].X == 6 && RMG::StartCells[0].Y == 6
		&& RMG::StartCells[1].X == 8 && RMG::StartCells[1].Y == 7);
	Check("FindStarts: the tiles", RMG::StartTiles[0][0] == 256 && RMG::StartTiles[0][1] == 6
		&& RMG::StartTiles[1][0] == 256 && RMG::StartTiles[1][1] == 8);
	CheckIs("FindStarts: the box's left", RMG::TileLeft, 254);
	CheckIs("FindStarts: the box's top", RMG::TileTop, 3);
	CheckIs("FindStarts: the box's width", RMG::TileWidth, 3);
	CheckIs("FindStarts: the box's height", RMG::TileHeight, 11);
	Check("FindStarts: the scenario's copy", scenario.NumberStartingPoints == 2
		&& scenario.StartingPoints[1].X == 256 && scenario.StartingPoints[1].Y == 8
		&& scenario.HouseHomeCells[0].X == 6 && scenario.HouseHomeCells[1].Y == 7
		&& scenario.StartX == 254 && scenario.StartY == 3 && scenario.Width == 3 && scenario.Height == 11);

	// Without a tactical view only the count is cleared.
	TacticalClass * const tactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	RMG::TileLeft = 99;
	RMG::FindStarts();
	Check("FindStarts: no view", RMG::StartCount == 0 && RMG::TileLeft == 99);
	TacticalClass::Instance = tactical;
	// No waypoint 0: no starts, the box all the same.
	scenario.ClearWaypoints();
	RMG::FindStarts();
	Check("FindStarts: no waypoints", RMG::StartCount == 0 && RMG::TileLeft == 254 && scenario.NumberStartingPoints == 0);
	scenario.ClearWaypoints();
}

void TestGeneratorObject()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	Check("Instance: MapSeedClass's defaults", seed.MapType == 1 && seed.NumPlayers == 2 && seed.Seed == -1);
	Check("Instance: no snapshot nor preview", seed.LastSettings == nullptr && seed.Preview == nullptr
		&& seed.unknown_180 == 0 && seed.unknown_184 == 0);
	Check("Instance: the tiberium bounds", seed.RMGMinimumTiberium == 2500 && seed.RMGMaximumTiberium == 5500);
	Check("Instance: MaxTrees, the flags, Level", seed.MaxTrees == 500 && seed.unknown_bool_300
		&& seed.unknown_304 == 0 && seed.Level == 4 && !seed.unknown_bool_310);
	Check("Instance: empty lists", seed.RMGLevelLightSettings.Count == 0 && seed.SnowAmbientBlue.Count == 0
		&& seed.RMGVegetationMaximums.CapacityIncrement == 10 && seed.TemperateOrePatchLamps.Count == 0
		&& seed.SnowOrePatchLamps.CapacityIncrement == 10);
	MapSeedClass * const other = new MapSeedClass(MapSeedClass::GeneratorTag::Generator);
	Check("ctor: another object the same", other->MaxTrees == 500 && other->Level == 4
		&& other->RMGMaximumTiberium == 5500 && other->Width == 0 && other->Seed == -1);
	delete other;
}

} // namespace

int main()
{
	{
		// Before any draw: seeded with 0.
		Randomizer fresh(0u);
		Randomizer twin = MapSeedRandomizer;
		Check("MapSeedRandomizer: seed 0", fresh.Random() == twin.Random() && fresh.Random() == twin.Random());
	}
	RulesClass::Instance = new RulesClass;
	TestGeneratorObject();
	static W10a::World world;
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 16;
	TestFindStarts(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20r_starts: all passed\n");
	return 0;
}
