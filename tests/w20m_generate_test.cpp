// VERIFIES 0x598960 (MapSeedClass::Generate)
// VERIFIES 0x599650 (MapSeedClass::InitMap)
// VERIFIES 0x59A6C0 (MapSeedClass::SeedWater)
// VERIFIES 0x59C580 (MapSeedClass::SeedWaterBodies)
//
// The random-map generator end to end through the game's path (wave 20b,
// middle range): InitMap(false) calls the real scenario reader in a
// skirmish, which clears the scenario and makes the empty map of the
// generator's size; the stages then run on that map. The stand-ins for
// the game's files are tests/w20m_loader.h's (rules, countries, a theater
// of one-cell tiles, the screen's pieces). Expected values by hand from
// the code (no model of the whole generator exists; a map of 13,992
// cells is not worked out by hand):
//
// - SeedWater (MapType 0, 1, 2; seeds 17 and 20; WaterAmount 40) after
//   InitMap and ReadGeneratorRules: every cell is laid water first and
//   the layouts carve clear ground, so the map holds only the water set's
//   first tile (20), clear ground (0), no tile (0xFFFF, BuildShores'
//   cleared cells), shore pieces (40 .. 81) and green (200), water and
//   land both; the last loop turns every blank side of a shore cell
//   green, so no shore cell has a blank side; no region is left.
// - SeedWaterBodies (MapType 3; WaterAmount 10, 40, 80; seeds 17, 20, 3):
//   unknown_308 counts the call and each success, the sea only above
//   WaterAmount 20: 1 .. 2 at 10 (water laid exactly when a lake was,
//   2), 1 .. 3 above; MapType 4 lays the same cells (every test of
//   MapType in the stage names 3 and 4 together).
// - Generate (MapType 0 .. 4, WaterAmount 40, seed 17, Width and Height
//   2, two players): the size 76 x 76 (the share 2 x 0.33333334f, 70 x
//   (1 - 0.6666667) + 80 x 0.6666667 = 76.67, chopped), the map {0, 0,
//   80, 88} and the visible rectangle {2, 5, 76, 76} the reader made from
//   InitMap's keys; waypoint 700 and the home waypoint at the middle (88 /
//   2 + 80 / 2 = 84: (85, 84)); every tile one of the theater's
//   families, every level 0 .. 14, every slope 0 .. 20, every overlay
//   none, a rock (0xA8 .. 0xB1) or a bridge (0x4A .. 0x63); water on the
//   map; two starts: waypoints 0 and 1 set and the houses' home cells 0
//   and 1 at them, the other six neither, three flagged cells (InitMap's
//   middle and the two starts, the only writers of flag 4); the starts on
//   dry ground; the grid and regions gone, the counters and ScenarioInit
//   back; the same seed gives the same map and the same next draws again
//   (each MapType generated twice), MapType 4 the same map as 3, another
//   seed another map; MapType 3 without water has no water tile (Generate
//   does not call SeedWaterBodies then and no later stage lays water).
// - A larger map (MapType 3, Width and Height 3: across 1.0, 80 x 80
//   cells, the map {0, 0, 84, 92}) for two and for four players: as many
//   starts as players, placed as above.
//
// A watchdog ends the test should a stage not end (the starts' loop
// repeats until the starts fit).
#include "game/globals.h"
#include "w20m_loader.h"
#include "w25f_mapbuffers.h"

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
	static char const text[] = "w20m_generate: the watchdog ran out (a stage did not end)\n";
	ssize_t const ignored = write(2, text, sizeof text - 1);
	(void)ignored;
	_exit(2);
}

std::string Named(char const * what, int mapType, int water, int seed)
{
	char name[160];
	std::snprintf(name, sizeof name, "%s (MapType %d, water %d, seed %d)", what, mapType, water, seed);
	return name;
}

// InitMap through the reader and the generator's rules, as Generate
// starts (the settings made by the caller).
void Begin(int seed)
{
	W20m::PrepareCountries();
	MapSeedRandomizer = Randomizer(static_cast<unsigned>(seed));
	MapSeedGaussian = GaussianRandom{false, 0.0, &MapSeed_Uniform};
	ScenarioClass::Instance->unknown_3598 = 1;
	MapSeedClass::Instance.InitMap(false);
	MapSeedClass::Instance.ReadGeneratorRules();
}

void End()
{
	RMG::DeleteGrid(RMG::Cells);
	RMG::Cells = nullptr;
	MapRegionClass::DeleteAll();
}

bool Blank(CellClass const * cell)
{
	return cell->IsoTileTypeIndex == 0xFFFF || cell->IsoTileTypeIndex == 0;
}

std::vector<int> Tiles()
{
	std::vector<int> tiles;
	for (CellClass * cell : W20r::WalkedCells()) {
		tiles.push_back(cell->IsoTileTypeIndex);
	}
	return tiles;
}

// --- 0x59A6C0 ---------------------------------------------------------------

void TestSeedWater()
{
	for (int type = 0; type <= 2; ++type) {
		for (int seed : {17, 20}) {
			W20m::Settings settings(type, 2, 2, 2, 40, seed);
			Begin(seed);
			MapSeedClass::Instance.SeedWater();
			bool tiles = true;
			bool shores = true;
			int water = 0;
			int land = 0;
			for (CellClass * cell : W20r::WalkedCells()) {
				int const tile = cell->IsoTileTypeIndex;
				tiles = tiles && (tile == 0 || tile == 0xFFFF || tile == 20 || (tile >= 40 && tile <= 81) || tile == 200);
				water += tile == 20 ? 1 : 0;
				land += tile == 0 || tile == 200 ? 1 : 0;
				if (cell->Tile_Is_Shore()) {
					for (int facing = 0; facing < 8; facing += 2) {
						shores = shores && !Blank(cell->GetNeighbourCell(static_cast<FacingType>(facing)));
					}
				}
			}
			Check(Named("SeedWater: water, clear, shore and green tiles only", type, 40, seed), tiles);
			Check(Named("SeedWater: water and land", type, 40, seed), water > 0 && land > 0);
			Check(Named("SeedWater: no shore with a blank side", type, 40, seed), shores);
			CheckIs(Named("SeedWater: no regions left", type, 40, seed), MapRegionClass::Array.Count, 0);
			End();
		}
	}
}

// --- 0x59C580 ---------------------------------------------------------------

void TestSeedWaterBodies()
{
	for (int water : {10, 40, 80}) {
		for (int seed : {17, 20, 3}) {
			std::vector<int> three;
			for (int type : {3, 4}) {
				W20m::Settings settings(type, 2, 2, 2, water, seed);
				Begin(seed);
				MapSeedClass & s = MapSeedClass::Instance;
				CheckIs(Named("SeedWaterBodies: InitMap clears the count", type, water, seed), s.unknown_308, 0);
				s.SeedWaterBodies();
				int laid = 0;
				bool known = true;
				std::vector<int> const tiles = Tiles();
				for (int tile : tiles) {
					laid += W20m::WaterTile(tile) ? 1 : 0;
					known = known && W20m::KnownTile(tile);
				}
				int const most = water > 20 ? 3 : 2;
				Check(Named("SeedWaterBodies: the call and its successes counted", type, water, seed),
					s.unknown_308 >= 1 && s.unknown_308 <= most);
				Check(Named("SeedWaterBodies: water exactly when a body was laid", type, water, seed),
					(laid > 0) == (s.unknown_308 > 1));
				Check(Named("SeedWaterBodies: the theater's tiles", type, water, seed), known);
				if (type == 3) {
					three = tiles;
				} else {
					Check(Named("SeedWaterBodies: MapType 4 as 3", type, water, seed), tiles == three);
				}
				End();
			}
		}
	}
}

// --- 0x598960, 0x599650 ---------------------------------------------------

// The starts of `players` placed: waypoints and home cells, the middle and
// the starts flagged, the starts on dry ground.
void CheckStarts(W20m::Snapshot const & shot, int players, std::string const & what)
{
	bool placed = true;
	for (int i = 0; i < 8; ++i) {
		bool const set = !(shot.Waypoints[i] == RMG::NoCell);
		placed = placed && set == (i < players) && shot.Homes[i] == shot.Waypoints[i];
	}
	Check(what + ": the starts' waypoints and home cells", placed);
	bool distinct = true;
	bool dry = true;
	for (int i = 0; i < players; ++i) {
		for (int k = 0; k < i; ++k) {
			distinct = distinct && !(shot.Waypoints[i] == shot.Waypoints[k]);
		}
		CellClass const * const cell = MapClass::Instance.GetCellAt(shot.Waypoints[i]);
		dry = dry && (cell->Flags & 4) != 0 && !W20m::WaterTile(cell->IsoTileTypeIndex) && !cell->Tile_Is_Shore()
			&& cell->Land != LandType::Water && cell->Land != LandType::Rock;
	}
	Check(what + ": the starts apart", distinct);
	Check(what + ": the starts flagged, on dry ground", dry);
	int flagged = 0;
	for (int i = 0; i < shot.CellCount(); ++i) {
		flagged += shot.Cells[static_cast<std::size_t>(i) * 8 + 7];
	}
	CheckIs(what + ": the middle and the starts flagged", flagged, players + 1);
}

void CheckMap(W20m::Snapshot const & shot, std::string const & what, bool wet)
{
	bool tiles = true;
	bool levels = true;
	bool overlays = true;
	int water = 0;
	for (int i = 0; i < shot.CellCount(); ++i) {
		int const * const cell = &shot.Cells[static_cast<std::size_t>(i) * 8];
		tiles = tiles && W20m::KnownTile(cell[0]);
		levels = levels && cell[2] >= 0 && cell[2] <= 14 && cell[3] >= 0 && cell[3] <= 20;
		overlays = overlays
			&& (cell[4] == -1 || (cell[4] >= 0xA8 && cell[4] <= 0xB1) || (cell[4] >= 0x4A && cell[4] <= 0x63));
		water += W20m::WaterTile(cell[0]) ? 1 : 0;
	}
	Check(what + ": the theater's tiles only", tiles);
	Check(what + ": levels 0 .. 14, slopes 0 .. 20", levels);
	Check(what + ": no overlay but rocks and bridges", overlays);
	if (wet) {
		Check(what + ": water", water > 0);
	} else {
		CheckIs(what + ": no water", water, 0);
	}
}

void TestGenerate()
{
	W20m::Snapshot types[5];
	for (int type = 0; type <= 4; ++type) {
		std::string const what = Named("Generate", type, 40, 17);
		W20m::Snapshot const shot = W20m::Run(type, 2, 2, 2, 40, 17);
		MapSeedClass const & s = MapSeedClass::Instance;
		CheckIs(what + ": across", s.unknown_180, 76);
		CheckIs(what + ": down", s.unknown_184, 76);
		Check(what + ": the reader's map", W20m::SameRect(shot.MapRect, RectangleStruct{0, 0, 80, 88}));
		Check(what + ": the reader's visible rectangle", W20m::SameRect(shot.VisibleRect, RectangleStruct{2, 5, 76, 76}));
		CellStruct middle;
		ScenarioClass::Instance->GetWaypointCoords(&middle, 700);
		CellStruct home;
		ScenarioClass::Instance->GetWaypointCoords(&home, ScenarioClass::Instance->HomeCell);
		Check(what + ": waypoint 700 and the home waypoint at the middle", middle == W20r::At(85, 84) && home == middle);
		Check(what + ": the grid freed", RMG::Cells == nullptr);
		CheckIs(what + ": no regions left", MapRegionClass::Array.Count, 0);
		Check(what + ": the counters cleared", s.unknown_304 == 0 && s.unknown_308 == 0);
		CheckIs(what + ": ScenarioInit back", Unsorted::ScenarioInit, 0);
		CheckIs(what + ": the cells walked", shot.CellCount(), 13992);
		CheckMap(shot, what, true);
		CheckStarts(shot, 2, what);
		W20m::Snapshot const again = W20m::Run(type, 2, 2, 2, 40, 17);
		Check(what + ": the same seed, the same map and draws", again == shot);
		types[type] = shot;
	}
	Check("Generate: MapType 4 makes MapType 3's map", types[4] == types[3]);
	for (int type = 0; type < 3; ++type) {
		Check(Named("Generate: a map of its own", type, 40, 17), !(types[type] == types[3]));
	}

	W20m::Snapshot const other = W20m::Run(3, 2, 2, 2, 40, 20);
	Check("Generate: another seed, another map", other.Cells != types[3].Cells && other.Draws != types[3].Draws);
	CheckMap(other, Named("Generate", 3, 40, 20), true);
	CheckStarts(other, 2, Named("Generate", 3, 40, 20));

	W20m::Snapshot const dry = W20m::Run(3, 2, 2, 2, 0, 17);
	CheckMap(dry, Named("Generate", 3, 0, 17), false);
	CheckStarts(dry, 2, Named("Generate", 3, 0, 17));
}

void TestLargeMap()
{
	for (int players : {2, 4}) {
		char buffer[64];
		std::snprintf(buffer, sizeof buffer, "Generate: 80 x 80, %d players", players);
		std::string const what = buffer;
		W20m::Snapshot const shot = W20m::Run(3, 3, 3, players, 40, 20);
		CheckIs(what + ": across", MapSeedClass::Instance.unknown_180, 80);
		CheckIs(what + ": down", MapSeedClass::Instance.unknown_184, 80);
		Check(what + ": the map", W20m::SameRect(shot.MapRect, RectangleStruct{0, 0, 84, 92}));
		CheckMap(shot, what, true);
		CheckStarts(shot, players, what);
	}
}

} // namespace

int main()
{
	// The archives' CD check (CD::ForceAvailable) asks for no disc, as
	// Bootstrap has it for the game's own archives.
	Game::RequiredCD = -2;
	std::signal(SIGALRM, &Watchdog);
	alarm(600);
	std::filesystem::path const home = std::filesystem::current_path();
	std::filesystem::path const own = home / "w20m_generate.dir";
	std::filesystem::create_directories(own);
	std::filesystem::current_path(own);
	W20m::WriteGeneratorRules();
	static W20m::Loader loader;

	TestSeedWater();
	TestSeedWaterBodies();
	TestGenerate();
	TestLargeMap();

	std::filesystem::current_path(home);
	std::error_code ignored;
	std::filesystem::remove_all(own, ignored);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20m_generate: all passed\n");
	return 0;
}
