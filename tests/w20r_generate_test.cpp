// VERIFIES 0x599650 (MapSeedClass::InitMap)
// VERIFIES 0x598960 (MapSeedClass::Generate)
// VERIFIES 0x5981F0 (MapSeedClass::ReadGeneratorRules)
//
// The random-map generator, wave 20a, moved in wave 20b onto the loader
// fixture of tests/w20m_loader.h: the game's path of InitMap now calls the
// real scenario reader (0x686B20 is converted; the handler this test had
// for it no longer fires), which clears the scenario and makes the map of
// the generator's size itself, so the 16 x 16 cells of the wave 10a world
// can no longer stand for the map. What the reader reads of InitMap's keys
// is checked through what it does with them (the map, the visible
// rectangle, the theater); the keys it does not reach here ([Basic]
// Player, the lighting: Read_Basic, 0x689E90, comes after
// Prepare_Side_Mixfiles, which answers false without the side's mix file)
// are no longer checked. The per-MapType runs with water, the starts and
// the tile families are tests/w20m_generate_test.cpp's.
//
// InitMap with MapSeedRandomizer's draws switched off (Disabled: the one
// raw draw is 0): the map's size in cells from the size tables by hand and
// from re/briefs/models/w20r_initmap.py (x87 chop mode, exact rationals);
// the reader's map {0, 0, across + 4, down + 12} and visible rectangle {2,
// 5, across, down}, the temperate theater; the grid made for the map's
// cells, every cell at level 4, the lighting from RMGMD.INI's lists at
// Time, the middle waypoint and the home waypoint with it.
//
// Generate with real draws (Seed 17), a land map (MapType 3) without
// water, rugged 0, temperate, Width and Height 1 (73 x 73 cells), two
// players: every stage runs; checked: it returns, the grid and the
// regions are gone, the counters cleared, and the same seed gives the same
// map and the same draws again while another seed draws differently;
// rugged 60 gives other levels, the same again for the same seed, every
// tile clear, green, rough, sand, a LAT or a ramp, levels 0 .. 14. (The
// wave 20a test's flat map by hand needed a map too small for starts and
// cliffs; on the reader's map the regions split and connect.) A watchdog
// ends the test should a stage not end.
#include "w20m_loader.h"
#include "w25f_mapbuffers.h"

#include "runtime/fixes.h"
#include "game/globals.h"
#include "theater/theater.h"

#include <csignal>
#include <cstdio>
#include <filesystem>
#include <string>
#include <unistd.h>

namespace {

using W20m::Check;
using W20m::CheckIs;

void Watchdog(int)
{
	static char const text[] = "w20r_generate: the watchdog ran out (a stage did not end)\n";
	ssize_t const ignored = write(2, text, sizeof text - 1);
	(void)ignored;
	_exit(2);
}

// The grid InitMap made, freed as Generate's cleanup does.
void FreeGrid()
{
	RMG::DeleteGrid(RMG::Cells);
	RMG::Cells = nullptr;
	MapRegionClass::DeleteAll();
}

// --- 0x599650 ---------------------------------------------------------------

// The size of the map (Width 1, Height 2, five players: row 3, 80 and 90):
// 80 * (1 - 1/3) + 90 / 3 = 83.33 -> 83 and 80 / 3 + 90 * 2 / 3 = 86.67 ->
// 86, the shares 0.33333334f and 0.6666667f (the model agrees: 83, 86).
// The map {0, 0, 87, 98}; its middle 98 / 2 + 87 / 2 = 92: waypoint 700
// at (93, 92).
void TestInitMap()
{
	W20m::PrepareCountries();
	W20m::Settings settings(3, 1, 2, 5, 0, 1);
	MapSeedClass & seed = MapSeedClass::Instance;
	seed.Time = 1;
	ScenarioClass * const scenario = ScenarioClass::Instance;
	scenario->unknown_3598 = 1; // the session's progress, not the screen's
	// The old view marked (a new one may be made at the old one's address).
	TacticalClass::Instance->LastAIFrame = 12345;
	MapSeedRandomizer = Randomizer(9u);
	MapSeedRandomizer.Disabled = true;
	seed.InitMap(false);
	MapSeedRandomizer.Disabled = false;

	CheckIs("InitMap: across", seed.unknown_180, 83);
	CheckIs("InitMap: down", seed.unknown_184, 86);
	CheckIs("InitMap: the level", seed.Level, 4);
	MapClass const & map = MapClass::Instance;
	Check("InitMap: the reader's map from [Map] Size",
		map.MapRect.X == 0 && map.MapRect.Y == 0 && map.MapRect.Width == 87 && map.MapRect.Height == 98);
	Check("InitMap: the reader's visible rectangle from LocalSize", map.VisibleRect.X == 2 && map.VisibleRect.Y == 5
		&& map.VisibleRect.Width == 83 && map.VisibleRect.Height == 86);
	CheckIs("InitMap: the reader's theater", ScenarioClass::Instance->Theater, 0);
	Check("InitMap: the reader's new tactical view", TacticalClass::Instance != nullptr && TacticalClass::Instance->LastAIFrame == -1);
	CheckIs("InitMap: the lists read: lighting levels", seed.RMGLevelLightSettings.Count, 3);
	CheckIs("InitMap: MaxTrees", seed.MaxTrees, 0);

	Check("InitMap: a grid", RMG::Cells != nullptr);
	bool records = true;
	bool levels = true;
	int walked = 0;
	int const dimension = AStarClass::MapCellDimension;
	for (CellClass * cell : W20r::WalkedCells()) {
		++walked;
		RMGCellDataStruct const & record = RMG::Cells[cell->MapCoords.Y * dimension + cell->MapCoords.X];
		// The records as the grid's constructor (0x58BDC0) made them: region
		// 0 (InitMap's region deletion leaves them).
		records = records && record.Coords == cell->MapCoords && record.MapRegionIndex == 0;
		levels = levels && cell->Level == 4;
	}
	Check("InitMap: the records carry their cells", records && walked > 0);
	Check("InitMap: every cell at level 4", levels);
	Check("InitMap: a record off the map stays (0, 0)", RMG::Cells[0].Coords == W20r::At(0, 0));
	CheckIs("InitMap: no regions", MapRegionClass::Array.Count, 0);
	CheckIs("InitMap: none numbered", MapRegionClass::NextIndex, 0);
	Check("InitMap: the counters", seed.unknown_304 == 0 && seed.unknown_308 == 0);
	Check("InitMap: the draw 0 is under 0.25", seed.unknown_bool_310);
	Check("InitMap: the lighting at Time 1", scenario->AmbientOriginal == 90 && scenario->NormalLighting.Level == 5
		&& scenario->NormalLighting.Tint.Red == 101 && scenario->NormalLighting.Tint.Green == 111
		&& scenario->NormalLighting.Tint.Blue == 121);
	CellStruct waypoint;
	scenario->GetWaypointCoords(&waypoint, 700);
	Check("InitMap: waypoint 700", waypoint == W20r::At(93, 92));
	scenario->GetWaypointCoords(&waypoint, scenario->HomeCell);
	Check("InitMap: the home waypoint", waypoint == W20r::At(93, 92));
	Check("InitMap: its cell flagged", (W20r::Cell(93, 92)->Flags & 4) != 0);
	CheckIs("InitMap: ScenarioInit back", Unsorted::ScenarioInit, 0);
	FreeGrid();
}

// The clamp off the land maps (MapType 0, Width and Height 6, five
// players): across 1.2 stored as a float (1.1999999f under chop) gives
// 91.99999 -> 91; down kept as the double 1.2 gives 91.999... -> 91 (the
// model: 91, 91). Nine players read past the row of eight: the
// executable takes the next table's first word (LargeAcross[0], 80) as
// SmallAcross and the one after the tables (0) as LargeDown; with Width
// and Height 0 only the small ones count: 80 each way (FIX
// MapSeedPlayersRow reads the last row, 100 each way). The reader's map is
// 4 wider and 12 higher.
void TestInitMapSizes()
{
	struct Case
	{
		int MapType, Width, Height, Players, Across, Down;
	};
	int const nine = Fixes::Enabled ? 100 : 80;
	Case const cases[] = {{0, 6, 6, 5, 91, 91}, {3, 3, 3, 2, 80, 80}, {4, 0, 0, 9, nine, nine}};
	for (Case const & c : cases) {
		W20m::PrepareCountries();
		W20m::Settings settings(c.MapType, c.Width, c.Height, c.Players, 0, 1);
		ScenarioClass::Instance->unknown_3598 = 1;
		MapSeedRandomizer = Randomizer(9u);
		MapSeedClass::Instance.InitMap(false);
		char name[80];
		std::snprintf(name, sizeof name, "InitMap: size of type %d, %d x %d, %d players", c.MapType, c.Width, c.Height,
			c.Players);
		Check(name, MapSeedClass::Instance.unknown_180 == c.Across && MapSeedClass::Instance.unknown_184 == c.Down);
		RectangleStruct const & rect = MapClass::Instance.MapRect;
		Check(std::string(name) + ": the reader's map",
			rect.Width == c.Across + 4 && rect.Height == c.Down + 12 && rect.X == 0 && rect.Y == 0);
		FreeGrid();
	}
}

// --- 0x598960 ---------------------------------------------------------------

bool Tiles(W20m::Snapshot const & shot)
{
	bool ok = !shot.Cells.empty();
	for (int i = 0; i < shot.CellCount(); ++i) {
		int const * const cell = &shot.Cells[static_cast<std::size_t>(i) * 8];
		int const tile = cell[0];
		bool const land = tile == 0xFFFF || tile == 0 || tile == 200 || tile == 210 || tile == 220 || tile == 230
			|| (tile >= 3000 && tile <= 3075) || (tile >= 3200 && tile <= 3219) || (tile >= 3250 && tile <= 3261)
			|| (tile >= 100 && tile <= 139) || (tile >= 3300 && tile <= 3599);
		ok = ok && land && cell[2] >= 0 && cell[2] <= 14;
	}
	return ok;
}

void TestGenerate()
{
	W20m::Snapshot const first = W20m::Run(3, 1, 1, 2, 0, 17);
	MapSeedClass const & seed = MapSeedClass::Instance;
	Check("Generate: the grid freed", RMG::Cells == nullptr);
	CheckIs("Generate: no regions left", MapRegionClass::Array.Count, 0);
	Check("Generate: the counters cleared", seed.unknown_304 == 0 && seed.unknown_308 == 0);
	CheckIs("Generate: ScenarioInit back", Unsorted::ScenarioInit, 0);
	CheckIs("Generate: the size", seed.unknown_180 * 1000 + seed.unknown_184, 73073);
	Check("Generate: no water, the land's tiles, levels 0 .. 14", Tiles(first));

	W20m::Snapshot const again = W20m::Run(3, 1, 1, 2, 0, 17);
	Check("Generate: the same seed, the same map and draws", first == again);
	W20m::Snapshot const other = W20m::Run(3, 1, 1, 2, 0, 20);
	Check("Generate: another seed draws on differently", other.Draws != first.Draws);

	W20m::Snapshot const hilly = W20m::Run(3, 1, 1, 2, 0, 17, 60);
	W20m::Snapshot const hillyAgain = W20m::Run(3, 1, 1, 2, 0, 17, 60);
	Check("Generate: rugged 60 changes the map", hilly.Cells != first.Cells);
	Check("Generate: the same hills again", hilly == hillyAgain);
	Check("Generate: hills of the land's tiles at levels 0 .. 14", Tiles(hilly));
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	std::signal(SIGALRM, &Watchdog);
	alarm(300);
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w20r_generate.dir";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);
	W20m::WriteGeneratorRules();
	static W20m::Loader loader;

	TestInitMap();
	TestInitMapSizes();
	TestGenerate();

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
