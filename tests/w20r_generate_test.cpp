// VERIFIES 0x599650 (MapSeedClass::InitMap)
// VERIFIES 0x598960 (MapSeedClass::Generate)
// VERIFIES 0x5981F0 (MapSeedClass::ReadGeneratorRules)
//
// The random-map generator end to end, wave 20a, on the wave 10a world
// (16 x 16 cells, MapRect {0, 0, 4, 11}: 4 < X + Y <= 26, X and Y less
// than 4 apart). The scenario reader (0x686B20) is the one seam the
// game's path crosses; its handler keeps the keys InitMap wrote and leaves
// the world as it is.
//
// InitMap with MapSeedRandomizer's draws switched off (Disabled: the one
// raw draw is 0): the map's size in cells from the size tables by hand and
// from re/briefs/models/w20r_initmap.py (x87 chop mode, exact rationals),
// the keys written, the grid made for the map's cells, every cell at level
// 4, the lighting from RMGMD.INI's lists at Time, the middle waypoint.
//
// Generate with real draws (Seed 17), a land map (MapType 3) without water,
// rugged 0, temperate: every stage runs (rules, InitMap, VaryWater, the
// wet and dry regions, SplitAll, ConnectRegions, the cliffs, SpreadGreen,
// the starts, tech buildings, ore, hills, LATs, the cleanup); checked: it
// returns, the grid and the regions are gone, the counters cleared, the
// map's cells stay in range, and the same seed gives the same map and the
// same draws again while another seed draws differently. (The starts
// need a region of 400 cells, more than the test map has. Without
// NeutralTechBuildings a tech-building count above 0 reads the list's
// null block, as the executable would: seeds 17 and 20 were found by
// trying seeds 1 .. 20, the count drawn being 0 only for 17, 18 and 20.
// A watchdog ends the test should a stage not end.)
#include "w20r_common.h"

#include "housetype/housetypeclass.h"
#include "ini/cciniclass.h"
#include "mapseed/mapseedclass.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "theater/theater.h"

#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

// The generator's grid sized for the W10a map without a grid made (the
// generator makes and frees its own).
struct Dimensions
{
	int Dimension;
	int Offsets[8];
	int Width;
	int Limit;

	Dimensions() : Dimension(AStarClass::MapCellDimension), Width(RMG::MapWidth), Limit(RMG::MapLimit)
	{
		AStarClass::MapCellDimension = 16;
		int const steps[8] = {-16, -15, 1, 17, 16, 15, -1, -17};
		for (int i = 0; i < 8; ++i) {
			Offsets[i] = AStarClass::CellIndexOffsets[i];
			AStarClass::CellIndexOffsets[i] = steps[i];
		}
		RMG::MapWidth = 4;
		RMG::MapLimit = 26;
	}
	~Dimensions()
	{
		AStarClass::MapCellDimension = Dimension;
		for (int i = 0; i < 8; ++i) {
			AStarClass::CellIndexOffsets[i] = Offsets[i];
		}
		RMG::MapWidth = Width;
		RMG::MapLimit = Limit;
	}
};

// The LAT tiles moved next to W20r's sets (rough 210, sand 220, pave 230,
// their LAT sets 3020, 3010 and 3030, the clear tile 0) and a tile type
// list of 3300 fillers, so that every index the stages lay has an entry.
struct MoreTiles
{
	using T = IsometricTileTypeClass;
	int Saved[7];
	IsometricTileTypeClass Filler;
	std::vector<IsometricTileTypeClass *> Items;
	W10a::LentArray<IsometricTileTypeClass *> * Lent;

	MoreTiles() : Items(3300, &Filler)
	{
		int * const sets[7] = {&T::RoughTile, &T::SandTile, &T::PaveTile, &T::ClearToRoughLat, &T::ClearToSandLat,
			&T::ClearToPaveLat, &T::ClearTile};
		int const values[7] = {210, 220, 230, 3020, 3010, 3030, 0};
		for (int i = 0; i < 7; ++i) {
			Saved[i] = *sets[i];
			*sets[i] = values[i];
		}
		Lent = new W10a::LentArray<IsometricTileTypeClass *>(IsometricTileTypeClass::Array, Items.data(), 3300);
	}
	~MoreTiles()
	{
		delete Lent;
		int * const sets[7] = {&T::RoughTile, &T::SandTile, &T::PaveTile, &T::ClearToRoughLat, &T::ClearToSandLat,
			&T::ClearToPaveLat, &T::ClearTile};
		for (int i = 0; i < 7; ++i) {
			*sets[i] = Saved[i];
		}
	}
};

// The generator's settings for a run, put back after.
struct Settings
{
	int Saved[16];
	WideChar Description;

	static int * Field(int i)
	{
		MapSeedClass & s = MapSeedClass::Instance;
		int * const fields[16] = {&s.Theater, &s.MapType, &s.Resources, &s.Ruggedness, &s.Time, &s.WaterAmount,
			&s.NumPlayers, &s.Tiberium, &s.TiberiumLayout, &s.Vegetation, &s.UrbanPresence, &s.Width, &s.Height,
			&s.Accessibility, &s.RegionSize, &s.Seed};
		return fields[i];
	}

	Settings(int mapType, int width, int height, int players, int time, int seed)
		: Description(MapSeedClass::Instance.DescriptionBuffer[0])
	{
		for (int i = 0; i < 16; ++i) {
			Saved[i] = *Field(i);
			*Field(i) = 0; // temperate, no resources, flat, no water, ore, trees or towns
		}
		MapSeedClass & s = MapSeedClass::Instance;
		s.MapType = mapType;
		s.Time = time;
		s.NumPlayers = players;
		s.Width = width;
		s.Height = height;
		s.Seed = seed;
		s.DescriptionBuffer[0] = 1; // a description already: no string table
	}
	~Settings()
	{
		for (int i = 0; i < 16; ++i) {
			*Field(i) = Saved[i];
		}
		MapSeedClass::Instance.DescriptionBuffer[0] = Description;
	}
};

// RMGMD.INI in the test's directory: three times of day.
void WriteRules()
{
	std::ofstream file("RMGMD.INI");
	file << "[General]\n"
		 << "RMGLevelLightSettings=0,5,10\n"
		 << "TemperateAmbientLight=80,90,100\n"
		 << "SnowAmbientLight=60,70,75\n"
		 << "TemperateAmbientRed=100,101,102\n"
		 << "TemperateAmbientGreen=110,111,112\n"
		 << "TemperateAmbientBlue=120,121,122\n"
		 << "SnowAmbientRed=1,2,3\n"
		 << "SnowAmbientGreen=4,5,6\n"
		 << "SnowAmbientBlue=7,8,9\n"
		 << "RMGVegetationMinimums=0,0,0\n"
		 << "RMGVegetationMaximums=0,0,0\n"
		 << "RMGMinimumTiberium=0\n"
		 << "RMGMaximumTiberium=0\n"
		 << "MaxTrees=0\n";
}

// What the scenario reader was handed.
struct ReadKeys
{
	int Calls = 0;
	bool Random = false;
	std::string Theater, Size, LocalSize, Level, Player, TechLevel, Ambient, RedTint, LightLevel, IonAmbient, IonBlue;
};

std::string Key(CCINIClass * ini, char const * section, char const * key)
{
	char buffer[128] = {};
	ini->ReadString(section, key, "", buffer, sizeof buffer);
	return buffer;
}

void Watchdog(int)
{
	static char const text[] = "w20r_generate: the watchdog ran out (a stage did not end)\n";
	ssize_t const ignored = write(2, text, sizeof text - 1);
	(void)ignored;
	_exit(2);
}

// --- 0x599650 ---------------------------------------------------------------

// The size of the map (Width 1, Height 2, five players: row 3, 80 and 90):
// 80 * (1 - 1/3) + 90 / 3 = 83.33 -> 83 and 80 / 3 + 90 * 2 / 3 = 86.67 ->
// 86, the shares 0.33333334f and 0.6666667f (the model agrees: 83, 86).
void TestInitMap(W10a::World & world)
{
	W20r::TileSets sets;
	MoreTiles tiles;
	Dimensions dims;
	world.Reset();
	Settings settings(3, 1, 2, 5, 1, 1);
	MapSeedClass & seed = MapSeedClass::Instance;
	ScenarioClass * const scenario = ScenarioClass::Instance;
	scenario->unknown_3598 = 1; // the session's progress, not the screen's
	scenario->HomeCell = 3;
	MapRegionClass::DeleteAll();
	new MapRegionClass(At(7, 7)); // deleted by InitMap
	MapSeedRandomizer = Randomizer(9u);
	MapSeedRandomizer.Disabled = true;
	ReadKeys keys;
	Pending::Handler reader(0x686B20, [&keys](CCINIClass * ini, bool random) {
		++keys.Calls;
		keys.Random = random;
		keys.Theater = Key(ini, "Map", "Theater");
		keys.Size = Key(ini, "Map", "Size");
		keys.LocalSize = Key(ini, "Map", "LocalSize");
		keys.Level = Key(ini, "Map", "Level");
		keys.Player = Key(ini, "Basic", "Player");
		keys.TechLevel = Key(ini, HouseTypeClass::ArrayItems[0]->ID, "TechLevel");
		keys.Ambient = Key(ini, "Lighting", "Ambient");
		keys.RedTint = Key(ini, "Lighting", "RedTint");
		keys.LightLevel = Key(ini, "Lighting", "Level");
		keys.IonAmbient = Key(ini, "Lighting", "IonAmbient");
		keys.IonBlue = Key(ini, "Lighting", "IonBlue");
		return true;
	});
	seed.InitMap(false);
	MapSeedRandomizer.Disabled = false;

	CheckIs("InitMap: across", seed.unknown_180, 83);
	CheckIs("InitMap: down", seed.unknown_184, 86);
	CheckIs("InitMap: the level", seed.Level, 4);
	CheckIs("InitMap: the reader once", keys.Calls, 1);
	Check("InitMap: as a random map", keys.Random);
	Check("InitMap: [Map]", keys.Theater == ::Theater::Array[0].ID && keys.Size == "0,0,87,98"
		&& keys.LocalSize == "2,5,83,86" && keys.Level == "4");
	Check("InitMap: the player and its tech level", keys.Player == HouseTypeClass::ArrayItems[0]->ID
		&& keys.TechLevel == "0");
	Check("InitMap: the ambient light 90 / 100", std::atof(keys.Ambient.c_str()) == 0.9
		&& std::atof(keys.IonAmbient.c_str()) == 0.9);
	Check("InitMap: the tint, the level 5 / 100 as an integer, the ion blue",
		std::atof(keys.RedTint.c_str()) == 1.0 && std::atof(keys.LightLevel.c_str()) == 0.0
		&& std::atof(keys.IonBlue.c_str()) == 0.75);
	CheckIs("InitMap: the lists read: lighting levels", seed.RMGLevelLightSettings.Count, 3);
	CheckIs("InitMap: MaxTrees", seed.MaxTrees, 0);

	Check("InitMap: a grid", RMG::Cells != nullptr);
	bool records = true;
	bool levels = true;
	int walked = 0;
	for (CellClass * cell : W20r::WalkedCells()) {
		++walked;
		RMGCellDataStruct const & record = RMG::Cells[cell->MapCoords.Y * 16 + cell->MapCoords.X];
		// The records as the grid's constructor (0x58BDC0) made them: region
		// 0 (InitMap's region deletion leaves them).
		records = records && record.Coords == cell->MapCoords && record.MapRegionIndex == 0;
		levels = levels && cell->Level == 4;
	}
	Check("InitMap: the records carry their cells", records && walked > 0);
	Check("InitMap: every cell at level 4", levels);
	Check("InitMap: a record off the map stays (0, 0)", RMG::Cells[0].Coords == At(0, 0)
		&& RMG::Cells[15].Coords == At(0, 0));
	CheckIs("InitMap: no regions", MapRegionClass::Array.Count, 0);
	CheckIs("InitMap: none numbered", MapRegionClass::NextIndex, 0);
	Check("InitMap: the counters", seed.unknown_304 == 0 && seed.unknown_308 == 0);
	Check("InitMap: the draw 0 is under 0.25", seed.unknown_bool_310);
	Check("InitMap: the lighting at Time 1", scenario->AmbientOriginal == 90 && scenario->NormalLighting.Level == 5
		&& scenario->NormalLighting.Tint.Red == 101 && scenario->NormalLighting.Tint.Green == 111
		&& scenario->NormalLighting.Tint.Blue == 121);
	// The middle: 11 / 2 + 4 / 2 = 7, waypoint 700 at (8, 7) and the home
	// waypoint (3) with it, its cell flagged.
	CellStruct waypoint;
	scenario->GetWaypointCoords(&waypoint, 700);
	Check("InitMap: waypoint 700", waypoint == At(8, 7));
	scenario->GetWaypointCoords(&waypoint, 3);
	Check("InitMap: the home waypoint", waypoint == At(8, 7));
	Check("InitMap: its cell flagged", (Cell(8, 7)->Flags & 4) != 0);
	Check("InitMap: ScenarioInit back", Unsorted::ScenarioInit == 0);

	RMG::DeleteGrid(RMG::Cells);
	RMG::Cells = nullptr;
	scenario->ClearWaypoints();
	scenario->unknown_3598 = 0;
	world.Reset();
}

// The clamp off the land maps (MapType 0, Width and Height 6, five
// players): across 1.2 stored as a float (1.1999999f under chop) gives
// 91.99999 -> 91; down kept as the double 1.2 gives 91.999... -> 91 (the
// model: 91, 91). Nine players read the last row (deliberate change: the
// executable reads past the tables), 100 each way.
void TestInitMapSizes(W10a::World & world)
{
	W20r::TileSets sets;
	MoreTiles tiles;
	Dimensions dims;
	ScenarioClass * const scenario = ScenarioClass::Instance;
	scenario->unknown_3598 = 1;
	Pending::Handler reader(0x686B20, [](CCINIClass *, bool) { return true; });
	struct Case
	{
		int MapType, Width, Height, Players, Across, Down;
	};
	Case const cases[] = {{0, 6, 6, 5, 91, 91}, {3, 3, 3, 2, 80, 80}, {4, 0, 0, 9, 100, 100}};
	for (Case const & c : cases) {
		world.Reset();
		Settings settings(c.MapType, c.Width, c.Height, c.Players, 0, 1);
		MapSeedRandomizer = Randomizer(9u);
		MapSeedClass::Instance.InitMap(false);
		char name[64];
		std::snprintf(name, sizeof name, "InitMap: size of type %d, %d x %d, %d players", c.MapType, c.Width, c.Height,
			c.Players);
		Check(name, MapSeedClass::Instance.unknown_180 == c.Across && MapSeedClass::Instance.unknown_184 == c.Down);
		RMG::DeleteGrid(RMG::Cells);
		RMG::Cells = nullptr;
	}
	scenario->ClearWaypoints();
	scenario->unknown_3598 = 0;
	world.Reset();
}

// --- 0x598960 ---------------------------------------------------------------

struct Snapshot
{
	std::vector<int> Cells;
	unsigned Next = 0;

	bool operator==(Snapshot const & other) const { return Cells == other.Cells && Next == other.Next; }
};

// Every cell no tile, level 4, flat, no overlay.
bool Flat(Snapshot const & shot)
{
	bool flat = !shot.Cells.empty();
	for (std::size_t i = 0; i < shot.Cells.size(); i += 5) {
		flat = flat && shot.Cells[i] == 0xFFFF && shot.Cells[i + 1] == 4 && shot.Cells[i + 2] == 0
			&& shot.Cells[i + 3] == -1 && shot.Cells[i + 4] == 0;
	}
	return flat;
}

Snapshot Generate(W10a::World & world, int seedValue, int rugged, int & readerCalls)
{
	world.Reset();
	Settings settings(3, 1, 1, 2, 0, seedValue);
	MapSeedClass::Instance.Ruggedness = rugged;
	ScenarioClass * const scenario = ScenarioClass::Instance;
	scenario->unknown_3598 = 1;
	scenario->HomeCell = 3;
	Pending::Handler reader(0x686B20, [&readerCalls](CCINIClass *, bool) {
		++readerCalls;
		return true;
	});
	MapSeedClass::Instance.Generate(false, nullptr);
	Snapshot shot;
	for (CellClass * cell : W20r::WalkedCells()) {
		shot.Cells.push_back(cell->IsoTileTypeIndex);
		shot.Cells.push_back(cell->Level);
		shot.Cells.push_back(cell->SlopeIndex);
		shot.Cells.push_back(cell->OverlayTypeIndex);
		shot.Cells.push_back(cell->OverlayData);
	}
	shot.Next = static_cast<unsigned>(MapSeedRandomizer.Random());
	scenario->ClearWaypoints();
	scenario->unknown_3598 = 0;
	return shot;
}

void TestGenerate(W10a::World & world)
{
	W20r::TileSets sets;
	MoreTiles tiles;
	Dimensions dims;
	RectangleStruct const visible = MapClass::Instance.VisibleRect;
	int calls = 0;
	Snapshot const first = Generate(world, 17, 0, calls);
	MapSeedClass const & seed = MapSeedClass::Instance;
	CheckIs("Generate: the scenario read once", calls, 1);
	Check("Generate: the grid freed", RMG::Cells == nullptr);
	CheckIs("Generate: no regions left", MapRegionClass::Array.Count, 0);
	Check("Generate: the counters cleared", seed.unknown_304 == 0 && seed.unknown_308 == 0);
	CheckIs("Generate: ScenarioInit back", Unsorted::ScenarioInit, 0);
	CheckIs("Generate: the size", seed.unknown_180 * 1000 + seed.unknown_184, 73073);
	MapClass::Instance.VisibleRect = visible;

	Snapshot const again = Generate(world, 17, 0, calls);
	Check("Generate: the same seed, the same map and draws", first == again);
	MapClass::Instance.VisibleRect = visible;
	Snapshot const other = Generate(world, 20, 0, calls);
	Check("Generate: another seed draws on differently", other.Next != first.Next);
	// By hand: a dry flat map without ore, trees or towns stays as InitMap
	// left it: no water to seed (WaterAmount 0), the one dry region under
	// the 100 cells a split takes a level for, no starts or tech buildings
	// (see above), no hills (rugged 0: WalkHeights stops, no corner moves),
	// and no LAT patch (each clear cell's chance 0.005; none is rolled for
	// seeds 17 and 20). Every cell no tile (0xFFFF), level 4, flat, bare.
	Check("Generate: the flat map as made", Flat(first) && Flat(other));
	MapClass::Instance.VisibleRect = visible;
	// Rugged 60 (a slope deviation of 0.15, above WalkHeights' 0.025): the
	// walked heights move corners and the cells' levels and slopes follow;
	// the same draws give the same hills again (the cells themselves are
	// not worked out by hand).
	Snapshot const hilly = Generate(world, 17, 60, calls);
	MapClass::Instance.VisibleRect = visible;
	Snapshot const hillyAgain = Generate(world, 17, 60, calls);
	MapClass::Instance.VisibleRect = visible;
	Check("Generate: rugged 60 changes the map", !Flat(hilly));
	Check("Generate: the same hills again", hilly == hillyAgain);
	bool levels = true;
	for (std::size_t i = 0; i < hilly.Cells.size(); i += 5) {
		int const tile = hilly.Cells[i];
		levels = levels && hilly.Cells[i + 1] >= 0 && hilly.Cells[i + 1] <= 14 && hilly.Cells[i + 2] < 19
			&& (tile == 0xFFFF || tile == 0 || (tile >= 3200 && tile < 3218));
	}
	Check("Generate: hills of clear and ramp tiles at levels 0 .. 14", levels);
	world.Reset();
}

} // namespace

int main()
{
	std::signal(SIGALRM, &Watchdog);
	alarm(120);
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w20r_generate.dir";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);
	WriteRules();

	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	// The map's cell bounds, which the W10a world leaves 0: the largest cell
	// values of its 16 x 16 cells (the hills' corner grid is sized by them).
	LTRBStruct const bounds = MapClass::Instance.MapCoordBounds;
	MapClass::Instance.MapCoordBounds = LTRBStruct{0, 0, 15, 15};
	// The sidebar already shown: Finish_Start's TabClass::Activate(1)
	// changes nothing (as in the wave 19a test).
	bool const sidebar = TabClass::Instance.IsSidebarActive;
	TabClass::Instance.IsSidebarActive = true;
	HouseTypeClass * const country = new HouseTypeClass("Americans");
	TestInitMap(world);
	TestInitMapSizes(world);
	TestGenerate(world);
	delete country;
	TabClass::Instance.IsSidebarActive = sidebar;
	MapClass::Instance.MapCoordBounds = bounds;

	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20r_generate: all passed\n");
	return 0;
}
