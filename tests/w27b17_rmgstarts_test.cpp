// VERIFIES 0x594420 (RMG::GrowZoneRegion)
// VERIFIES 0x594B50 (RMG::CreateStarts)
// VERIFIES 0x594870 (MapRegionClass::PlaceStarts)
// VERIFIES 0x594F40 (MapRegionClass::SpreadStarts)
// VERIFIES 0x595400 (MapRegionClass::PlaceTechBuilding)
// VERIFIES 0x5A1FB0 (MapSeedClass::ClearStartAreas)
// VERIFIES 0x5A95B0 (MapSeedClass::PlaceTechBuildings)
// VERIFIES 0x5AD930 (IndexClass<MapRegionClass *>::Increase_Table_Size)
//
// The random-map generator's starting points (wave 27 batch w27b17,
// src/mapseed/rmgstarts.cpp) on the wave 10a world (16 x 16 cells, the
// generator's map the 77 cells with 4 < X + Y <= 26 and X, Y less than 4
// apart; tests/w20r_common.h). Expected values by hand from the
// disassembly. Distances only compared, with clear margins or exact ties,
// so the table root of Math::sqrt (0x4CAC40) changes no outcome. The draws
// replayed with the generator's draw helpers (verified elsewhere) in the
// order the disassembly makes them, and the Randomizer compared after.
// The game is not running (Game::IsActive false), so Unlimbo refuses every
// tech building: each one is made (ScenarioClass::UniqueID one more) and
// deleted after its 100 tries; where it would have fitted needs a game.
// CreateStarts on this map: every region is below the 400 cells kept, so
// the shares and the per-region PlaceStarts are not reached here.
#include "w20r_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "rules/rulesclass.h"
#include "runtime/indexclass.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"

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

// Field by field: the three bytes after Disabled are padding, copied from
// whatever stack temporary was assigned (they differed on Windows).
bool Same(Randomizer const & a, Randomizer const & b)
{
	return a.Disabled == b.Disabled && a.Next1 == b.Next1 && a.Next2 == b.Next2
		&& std::memcmp(a.Table, b.Table, sizeof(a.Table)) == 0;
}

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

// Increase_Table_Size(amount): a negative amount fails; else a table of
// IndexSize + amount pairs, the IndexCount pairs copied, the old one freed,
// IndexSize grown, Archive null; true.
void TestIncreaseTableSize()
{
	IndexClass<MapRegionClass *> index;
	MapRegionClass * const a = reinterpret_cast<MapRegionClass *>(0x1000);
	MapRegionClass * const b = reinterpret_cast<MapRegionClass *>(0x2000);
	Check("Increase_Table_Size: from nothing", index.Increase_Table_Size(3) && index.IndexSize == 3
		&& index.IndexCount == 0 && index.IndexTable != nullptr);
	index.Add_Index(7, a);
	index.Add_Index(5, b);
	index.Archive = &index.IndexTable[1];
	auto const * const old = index.IndexTable;
	Check("Increase_Table_Size: a negative amount fails", !index.Increase_Table_Size(-1) && index.IndexSize == 3
		&& index.IndexTable == old && index.Archive == &index.IndexTable[1]);
	Check("Increase_Table_Size: grown by 4", index.Increase_Table_Size(4) && index.IndexSize == 7 && index.IndexCount == 2);
	Check("Increase_Table_Size: the pairs copied", index.IndexTable[0].ID == 7 && index.IndexTable[0].Data == a
		&& index.IndexTable[1].ID == 5 && index.IndexTable[1].Data == b);
	Check("Increase_Table_Size: Archive cleared", index.Archive == nullptr);
	Check("Increase_Table_Size: by 0 too", index.Increase_Table_Size(0) && index.IndexSize == 7
		&& index.IndexTable[1].Data == b);
}

// GrowZoneRegion(start, type, zone): a region from the start (its number
// NextIndex), the records met marked +0x3C with it; the cells popped from
// the end of the list, each given the region (+0x38) and added to its
// Cells; their 8 neighbours (north clockwise) taken when inside the map,
// Passability 0, of the zone in the type's table and not met (+0x3C -1).
void TestGrowZoneRegion(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	MapRegionClass::DeleteAll(); // (the records' +0x38, +0x3C -1)
	MapRegionClass::NextIndex = 3;
	unsigned short savedEntries[16 * 16];
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).unknown_3C = -1;
			grid(x, y).MapRegionIndex = 7;
			savedEntries[y * 16 + x] = world.Entry(x, y).ZoneArrayIndex;
			world.Entry(x, y).ZoneArrayIndex = 0;
		}
	}
	unsigned short typeZones[4] = {0, 1, 0, 0}; // type 2: number 1 is zone 1
	unsigned short decoy[4] = {1, 1, 1, 1};     // type 0: every number zone 1
	unsigned short * const savedTypes[2] = {Map().MovementZones[0], Map().MovementZones[2]};
	Map().MovementZones[0] = decoy;
	Map().MovementZones[2] = typeZones;
	for (CellStruct const cell : {At(6, 6), At(6, 5), At(7, 7), At(5, 6), At(8, 8), At(7, 6), At(6, 7)}) {
		world.Entry(cell.X, cell.Y).ZoneArrayIndex = 1;
	}
	grid(7, 6).unknown_3C = 9;       // met already
	Cell(6, 7)->Passability = 1;     // not passable
	RMG::GrowZoneRegion(Cell(6, 6), static_cast<MovementZone>(2), 1);
	Check("GrowZoneRegion: one region numbered 3", MapRegionClass::Array.Count == 1 && MapRegionClass::NextIndex == 4
		&& MapRegionClass::Array.Items[0]->ArrayIndex == 3);
	MapRegionClass const * region = MapRegionClass::Array.Items[0];
	CheckIs("GrowZoneRegion: NumValidCells", region->NumValidCells, 5);
	Check("GrowZoneRegion: popped from the end", region->Cells.Count == 5 && Is(region->Cells.Items[0], 6, 6)
		&& Is(region->Cells.Items[1], 5, 6) && Is(region->Cells.Items[2], 7, 7) && Is(region->Cells.Items[3], 8, 8)
		&& Is(region->Cells.Items[4], 6, 5));
	bool records = true;
	for (CellStruct const cell : {At(6, 6), At(5, 6), At(7, 7), At(8, 8), At(6, 5)}) {
		records = records && grid(cell.X, cell.Y).MapRegionIndex == 3 && grid(cell.X, cell.Y).unknown_3C == 3;
	}
	Check("GrowZoneRegion: the records given region 3", records);
	Check("GrowZoneRegion: the met and the blocked cell left", grid(7, 6).MapRegionIndex == 7
		&& grid(7, 6).unknown_3C == 9 && grid(6, 7).MapRegionIndex == 7 && grid(6, 7).unknown_3C == -1);
	Check("GrowZoneRegion: other zones left", grid(7, 5).MapRegionIndex == 7 && grid(5, 5).unknown_3C == -1);

	// From (9, 6): (10, 6) is of the zone but outside the map (10 - 6 = 4).
	world.Entry(9, 6).ZoneArrayIndex = 1;
	world.Entry(10, 6).ZoneArrayIndex = 1;
	world.Entry(10, 7).ZoneArrayIndex = 1;
	RMG::GrowZoneRegion(Cell(9, 6), static_cast<MovementZone>(2), 1);
	region = MapRegionClass::Array.Items[1];
	Check("GrowZoneRegion: the second region, 4", MapRegionClass::Array.Count == 2 && region->ArrayIndex == 4
		&& region->NumValidCells == 2 && Is(region->Cells.Items[0], 9, 6) && Is(region->Cells.Items[1], 10, 7));
	Check("GrowZoneRegion: outside the map left", grid(10, 6).MapRegionIndex == 7 && grid(10, 6).unknown_3C == -1);
	MapRegionClass::DeleteAll();
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			world.Entry(x, y).ZoneArrayIndex = savedEntries[y * 16 + x];
		}
	}
	Map().MovementZones[0] = savedTypes[0];
	Map().MovementZones[2] = savedTypes[1];
	world.Reset();
}

// SpreadStarts(candidates): wanted = Ftol((TiberiumLayout * 0.01 * 12 /
// NumPlayers + 2) * unknown_20); with no starts all candidates, none with
// none; more than there are: all. The first spot the first cell (i) of the
// farthest pair (strictly farther: the first pair of a tie), then the
// candidate farthest from its nearest spot (strictly: the first of a tie).
// A pair in different regions of the grid is 20 farther.
void TestSpreadStarts()
{
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedLayout = seed.TiberiumLayout;
	int const savedPlayers = seed.NumPlayers;
	MapRegionClass region;
	DynamicVectorClass<CellStruct> four(0, nullptr);
	for (CellStruct const cell : {At(5, 5), At(9, 5), At(5, 9), At(7, 7)}) { // A, B, C, D
		four.AddItem(cell);
	}
	struct Case
	{
		int Layout, Players, Starts, Count;
		char const * Order; // indexes into A, B, C, D
	};
	// BC (5.66) is the farthest pair: B first (not C). Then C (5.66 from B),
	// then A (4 from B and C), then D.
	Case const cases[] = {
		{25, 4, 1, 2, "12"},   // 3 / 4 + 2 = 2.75: 2
		{25, 3, 1, 3, "120"},  // 3 / 3 + 2 = 3
		{50, 2, 1, 4, "1203"}, // 5 > 4 candidates: all 4
		{0, 2, 2, 4, "1203"},  // 2 x 2 = 4
		{0, 2, 0, 4, "1203"},  // no starts: all candidates
	};
	for (Case const & test : cases) {
		seed.TiberiumLayout = test.Layout;
		seed.NumPlayers = test.Players;
		region.unknown_20 = test.Starts;
		DynamicVectorClass<CellStruct> * const spots = region.SpreadStarts(&four);
		bool ok = spots != nullptr && spots->Count == test.Count;
		for (int i = 0; ok && i < test.Count; ++i) {
			CellStruct const & want = four.Items[test.Order[i] - '0'];
			ok = Is(spots->Items[i], want.X, want.Y);
		}
		char what[96];
		std::snprintf(what, sizeof(what), "SpreadStarts: layout %d, %d players, %d starts", test.Layout, test.Players,
			test.Starts);
		Check(what, ok);
		delete spots;
	}
	// No starts and no candidates: none; one start and none: an empty list;
	// one candidate: that one.
	DynamicVectorClass<CellStruct> none(0, nullptr);
	region.unknown_20 = 0;
	Check("SpreadStarts: no starts, no candidates: null", region.SpreadStarts(&none) == nullptr);
	region.unknown_20 = 1;
	DynamicVectorClass<CellStruct> * spots = region.SpreadStarts(&none);
	Check("SpreadStarts: one start, no candidates: an empty list", spots != nullptr && spots->Count == 0);
	delete spots;
	DynamicVectorClass<CellStruct> one(0, nullptr);
	one.AddItem(At(8, 8));
	spots = region.SpreadStarts(&one);
	Check("SpreadStarts: one candidate", spots != nullptr && spots->Count == 1 && Is(spots->Items[0], 8, 8));
	delete spots;
	// D in another region of the grid: AD, BD, CD 22.83 (exactly alike):
	// the first, A, first; then D; then B (4 from A, as C: B first).
	{
		W20r::Grid grid;
		grid(7, 7).MapRegionIndex = 1;
		seed.TiberiumLayout = 25;
		seed.NumPlayers = 3;
		region.unknown_20 = 1;
		spots = region.SpreadStarts(&four);
		Check("SpreadStarts: 20 farther in another region", spots != nullptr && spots->Count == 3
			&& Is(spots->Items[0], 5, 5) && Is(spots->Items[1], 7, 7) && Is(spots->Items[2], 9, 5));
		delete spots;
	}
	seed.TiberiumLayout = savedLayout;
	seed.NumPlayers = savedPlayers;
}

// PlaceStarts(first): extra = DrawScaled(3 / (2^32 - 1), 0, 2); up to
// extra + 15 x unknown_20 candidates in 300 tries, each a DrawIndex of the
// region's Cells, kept when its 6 x 6 square can be paved and it lies 4
// cells inside VisibleRect; SpreadStarts of them; then every home cell
// NoCell, waypoint first + i the i-th spot, its cell flagged 4, home cell i
// (from 0: quirk) the spot; the starts taken off the list's front and the
// rest kept as SpareStarts.
void TestPlaceStarts(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	RMG::MapWidth = 8; // the squares' corners inside the map
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedLayout = seed.TiberiumLayout;
	int const savedPlayers = seed.NumPlayers;
	seed.TiberiumLayout = 0; // wanted (0 + 2) x 1
	seed.NumPlayers = 2;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	CellStruct homes[8] = {};
	std::memcpy(homes, scenario.HouseHomeCells, sizeof(homes));
	MapRegionClass region;
	region.Cells.AddItem(At(8, 8));
	region.Cells.AddItem(At(9, 10));
	region.unknown_20 = 1;

	MapSeedRandomizer = Randomizer(77u);
	Randomizer const before = MapSeedRandomizer;
	int const extra = MapSeed_DrawScaled(6.984919311242392e-10, 0.0, 2);
	int const firstPick = MapSeed_DrawIndex(2);
	bool both = false;
	for (int i = 1; i < extra + 15; ++i) {
		int const pick = MapSeed_DrawIndex(2);
		both = both || pick != firstPick;
	}
	Randomizer const after = MapSeedRandomizer;
	MapSeedRandomizer = before;
	CellStruct const c0 = region.Cells.Items[firstPick];
	CellStruct const other = region.Cells.Items[1 - firstPick];
	Check("PlaceStarts: the seed draws both cells", both);
	scenario.ClearWaypoints();
	region.PlaceStarts(3);
	Check("PlaceStarts: 1 + extra + 15 draws", Same(MapSeedRandomizer, after));
	CellStruct waypoint;
	scenario.GetWaypointCoords(&waypoint, 3);
	Check("PlaceStarts: waypoint 3 the first spot", waypoint == c0);
	Check("PlaceStarts: its cell flagged 4", (Cell(c0.X, c0.Y)->Flags & 4) != 0 && (Cell(other.X, other.Y)->Flags & 4) == 0);
	Check("PlaceStarts: home cell 0 (not 3) the spot", scenario.HouseHomeCells[0] == c0);
	bool cleared = true;
	for (int i = 1; i < 8; ++i) {
		cleared = cleared && scenario.HouseHomeCells[i] == RMG::NoCell;
	}
	Check("PlaceStarts: the other home cells NoCell", cleared);
	Check("PlaceStarts: the other spot kept", region.SpareStarts != nullptr && region.SpareStarts->Count == 1
		&& region.SpareStarts->Items[0] == other);

	// No starts and no extra candidate: SpreadStarts answers null, nothing
	// written, one draw.
	int seedNumber = 1;
	for (;; ++seedNumber) {
		MapSeedRandomizer = Randomizer(static_cast<unsigned>(seedNumber));
		if (MapSeed_DrawScaled(6.984919311242392e-10, 0.0, 2) == 0) {
			break;
		}
	}
	MapSeedRandomizer = Randomizer(static_cast<unsigned>(seedNumber));
	Randomizer const plain = MapSeedRandomizer;
	MapRegionClass empty;
	empty.Cells.AddItem(At(8, 8));
	empty.unknown_20 = 0;
	scenario.HouseHomeCells[5] = At(1, 2);
	empty.PlaceStarts(0);
	Check("PlaceStarts: none: one draw", W20r::DrewTimes(plain, 1));
	Check("PlaceStarts: none: nothing written", empty.SpareStarts == nullptr && scenario.HouseHomeCells[5] == At(1, 2));

	std::memcpy(scenario.HouseHomeCells, homes, sizeof(homes));
	scenario.ClearWaypoints();
	seed.TiberiumLayout = savedLayout;
	seed.NumPlayers = savedPlayers;
	RMG::MapWidth = 4;
	world.Reset();
}

// ClearStartAreas: for each player's waypoint, the walked cells' +0x3C
// cleared, then from the start outward by distance up to 400 cells kept
// clear (+0x45), their neighbours queued when inside the map, not met
// (+0x3C 0) and blank, met marked with the player's number (from 1); true.
// A wall two cells thick (X + Y 14 and 15) of cliff tiles splits the map.
void TestClearStartAreas(W10a::World & world)
{
	world.Reset();
	W20r::TileSets sets;
	W20r::Grid grid;
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedPlayers = seed.NumPlayers;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	scenario.ClearWaypoints();
	scenario.SetWaypoint(0, At(5, 5));
	scenario.SetWaypoint(1, At(10, 10));
	seed.NumPlayers = 2;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).unknown_3C = 5;
			if (x + y == 14 || x + y == 15) {
				Cell(x, y)->IsoTileTypeIndex = 100;
			}
		}
	}
	Check("ClearStartAreas: true", seed.ClearStartAreas());
	int wrong = 0;
	int kept = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			if (!W20r::Inside(x, y)) {
				wrong += grid(x, y).unknown_bool_45 ? 1 : 0;
				continue;
			}
			bool const wall = x + y == 14 || x + y == 15;
			bool const south = x + y >= 16;
			kept += grid(x, y).unknown_bool_45 ? 1 : 0;
			if (grid(x, y).unknown_bool_45 == wall) {
				std::printf("FAIL ClearStartAreas: (%d, %d) kept clear %d\n", x, y, grid(x, y).unknown_bool_45 ? 1 : 0);
				++wrong;
			}
			if (grid(x, y).unknown_3C != (south ? 2 : 0)) {
				std::printf("FAIL ClearStartAreas: (%d, %d) +0x3C %d\n", x, y, grid(x, y).unknown_3C);
				++wrong;
			}
		}
	}
	CheckIs("ClearStartAreas: cells off the mark", wrong, 0);
	CheckIs("ClearStartAreas: kept clear (77 less the 7 wall cells)", kept, 70);
	// One player: the second's side untouched.
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).unknown_bool_45 = false;
		}
	}
	seed.NumPlayers = 1;
	seed.ClearStartAreas();
	Check("ClearStartAreas: one player", grid(6, 6).unknown_bool_45 && grid(6, 6).unknown_3C == 1
		&& !grid(10, 10).unknown_bool_45 && grid(10, 10).unknown_3C == 0);
	seed.NumPlayers = savedPlayers;
	scenario.ClearWaypoints();
	world.Reset();
}

struct TechWorld
{
	CellStruct Foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	BuildingTypeClass * Types[2];
	HouseTypeClass * Country;
	HouseClass * House;
	HouseClass * Houses[1];

	TechWorld()
	{
		char const * const names[2] = {"CATECH", "CAOILD"};
		for (int i = 0; i < 2; ++i) {
			Types[i] = new BuildingTypeClass;
			std::strcpy(Types[i]->ID, names[i]);
			Types[i]->ArrayIndex = i;
			Types[i]->FoundationData = Foundation;
		}
		Country = new HouseTypeClass;
		std::strcpy(Country->ID, "Neutral");
		std::strcpy(Country->Name, "Neutral");
		Country->ArrayIndex = 0;
		House = new HouseClass;
		House->Type = Country;
		Houses[0] = House;
	}
};

struct TechLend
{
	W10a::LentArray<BuildingTypeClass *> Buildings;
	W10a::LentArray<HouseTypeClass *> Countries;
	HouseClass ** Items;
	int Count;
	int Capacity;

	explicit TechLend(TechWorld & world)
		: Buildings(BuildingTypeClass::Array, world.Types, 2), Countries(HouseTypeClass::Array, &world.Country, 1),
		  Items(HouseClass::ArrayItems), Count(HouseClass::ArrayCount), Capacity(HouseClass::ArrayCapacity)
	{
		HouseClass::ArrayItems = world.Houses;
		HouseClass::ArrayCount = 1;
		HouseClass::ArrayCapacity = 1;
		for (BuildingTypeClass * type : world.Types) {
			RulesClass::Instance->NeutralTechBuildings.AddItem(type);
		}
	}
	~TechLend()
	{
		RulesClass::Instance->NeutralTechBuildings.Clear();
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = Count;
		HouseClass::ArrayCapacity = Capacity;
	}
};

int Made()
{
	return ScenarioClass::Instance->UniqueID;
}

// PlaceTechBuilding: one of NeutralTechBuildings (DrawIndex of 2) made for
// the Neutral house, then 100 tries of a DrawIndex of the region's Cells;
// none placed, so the building deleted.
void TestPlaceTechBuilding(W10a::World & world, TechWorld & tech)
{
	world.Reset();
	W20r::Grid grid;
	TechLend lend(tech);
	MapRegionClass region;
	for (CellStruct const cell : {At(6, 6), At(7, 7), At(8, 8)}) {
		region.Cells.AddItem(cell);
	}
	MapSeedRandomizer = Randomizer(4242u);
	Randomizer const before = MapSeedRandomizer;
	MapSeed_DrawIndex(2);
	for (int i = 0; i < 100; ++i) {
		MapSeed_DrawIndex(3);
	}
	Randomizer const after = MapSeedRandomizer;
	MapSeedRandomizer = before;
	int const made = Made();
	int const buildings = BuildingClass::Array.Count;
	region.PlaceTechBuilding();
	Check("PlaceTechBuilding: 1 + 100 draws", Same(MapSeedRandomizer, after));
	Check("PlaceTechBuilding: one made and deleted", Made() == made + 1 && BuildingClass::Array.Count == buildings);
	world.Reset();
}

// PlaceTechBuildings, MapType 2: DrawScaled(3 / (2^32 - 1), 0, 2) rounds of
// PlaceTechBuilding in each region with unknown_20 > 0. Other MapTypes:
// DrawScaled(5 / (2^32 - 1), 0, 4) buildings, each a DrawIndex of the
// types, then up to 100 tries of a random record (RandomRanged(0, 255)
// again while its Coords are (0, 0)) until one with a blank cell, after 200
// records (0, 0) itself.
void TestPlaceTechBuildings(W10a::World & world, TechWorld & tech)
{
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedType = seed.MapType;
	for (int wanted = 0; wanted <= 2; ++wanted) {
		world.Reset();
		W20r::Grid grid;
		TechLend lend(tech);
		MapRegionClass::DeleteAll();
		int const starts[3] = {1, 0, 2};
		for (int i = 0; i < 3; ++i) {
			MapRegionClass * const region = new MapRegionClass(At(6 + i, 6 + i));
			region->unknown_20 = starts[i];
			for (int k = 0; k < 3; ++k) {
				region->Cells.AddItem(At(5 + i + k, 6 + i));
			}
		}
		unsigned number = 1;
		for (;; ++number) {
			MapSeedRandomizer = Randomizer(number);
			if (MapSeed_DrawScaled(6.984919311242392e-10, 0.0, 2) == wanted) {
				break;
			}
		}
		MapSeedRandomizer = Randomizer(number);
		MapSeed_DrawScaled(6.984919311242392e-10, 0.0, 2);
		for (int round = 0; round < wanted * 2; ++round) {
			MapSeed_DrawIndex(2);
			for (int i = 0; i < 100; ++i) {
				MapSeed_DrawIndex(3);
			}
		}
		Randomizer const after = MapSeedRandomizer;
		MapSeedRandomizer = Randomizer(number);
		seed.MapType = 2;
		int const made = Made();
		int const buildings = BuildingClass::Array.Count;
		seed.PlaceTechBuildings();
		char what[96];
		std::snprintf(what, sizeof(what), "PlaceTechBuildings MapType 2, %d rounds: two regions each", wanted);
		Check(what, Same(MapSeedRandomizer, after) && Made() == made + wanted * 2 && BuildingClass::Array.Count == buildings);
		MapRegionClass::DeleteAll();
	}
	for (int blank = 0; blank <= 1; ++blank) {
		for (int wanted : {0, 1, 3}) {
			world.Reset();
			W20r::TileSets sets;
			W20r::Grid grid;
			TechLend lend(tech);
			if (blank == 0) {
				for (int y = 0; y < 16; ++y) {
					for (int x = 0; x < 16; ++x) {
						Cell(x, y)->IsoTileTypeIndex = 100;
					}
				}
			}
			unsigned number = 1;
			for (;; ++number) {
				MapSeedRandomizer = Randomizer(number);
				if (MapSeed_DrawScaled(1.1641532185403987e-09, 0.0, 4) == wanted) {
					break;
				}
			}
			MapSeedRandomizer = Randomizer(number);
			MapSeed_DrawScaled(1.1641532185403987e-09, 0.0, 4);
			for (int building = 0; building < wanted; ++building) {
				MapSeed_DrawIndex(2);
				for (int tries = 0; tries < 100; ++tries) {
					// A blank map: the first record with Coords; else 201.
					for (int records = 0; records < (blank != 0 ? 1 : 201); ++records) {
						int index;
						do {
							index = MapSeed_RandomRanged(0, 255);
						} while (grid.Records[index].Coords == CellStruct(0, 0));
					}
				}
			}
			Randomizer const after = MapSeedRandomizer;
			MapSeedRandomizer = Randomizer(number);
			seed.MapType = 1;
			int const made = Made();
			int const buildings = BuildingClass::Array.Count;
			seed.PlaceTechBuildings();
			char what[96];
			std::snprintf(what, sizeof(what), "PlaceTechBuildings MapType 1, %d buildings, %s", wanted,
				blank != 0 ? "blank" : "all tiled");
			Check(what, Same(MapSeedRandomizer, after) && Made() == made + wanted && BuildingClass::Array.Count == buildings);
		}
	}
	seed.MapType = savedType;
	world.Reset();
}

// CreateStarts on this map, MapType 3 (zone type 0): the largest zone of
// Update_Pathfinding_1 (a passability wall on row 7: rows 8 .. 15 the
// larger) grown as regions from each passable cell of it inside the map
// whose record is -1 (DeleteAll sets them all -1 first); all below 400 cells (3 % of 16 x 16 less), so dropped;
// no start, no draw; FindStarts; true.
void TestCreateStarts(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	MapSeedClass & seed = MapSeedClass::Instance;
	int const saved[3] = {seed.MapType, seed.unknown_180, seed.unknown_184};
	seed.MapType = 3;
	seed.unknown_180 = 16;
	seed.unknown_184 = 16;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).MapRegionIndex = -1;
			grid(x, y).unknown_3C = -1;
		}
	}
	for (int x = 0; x < 16; ++x) {
		world.Entry(x, 7).CellPassability = 7;
	}
	grid(10, 10).MapRegionIndex = 6; // DeleteAll clears the records first
	grid(2, 2).MapRegionIndex = 6;   // outside the map: -1 afterwards
	MapRegionClass::DeleteAll();
	MapRegionClass::NextIndex = 0;
	MapSeedRandomizer = Randomizer(99u);
	Randomizer const before = MapSeedRandomizer;
	Check("CreateStarts: true", RMG::CreateStarts());
	Check("CreateStarts: no draw", Same(MapSeedRandomizer, before));
	Check("CreateStarts: every region dropped", MapRegionClass::Array.Count == 0);
	CheckIs("CreateStarts: one region grown", MapRegionClass::NextIndex, 1);
	int wrong = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			int const want = W20r::Inside(x, y) && y >= 8 ? 0 : -1;
			if (grid(x, y).MapRegionIndex != want) {
				std::printf("FAIL CreateStarts: (%d, %d) region %d, expected %d\n", x, y, grid(x, y).MapRegionIndex, want);
				++wrong;
			}
		}
	}
	CheckIs("CreateStarts: the records", wrong, 0);
	seed.MapType = saved[0];
	seed.unknown_180 = saved[1];
	seed.unknown_184 = saved[2];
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
	Game::IsActive = false;
	TechWorld & tech = *new TechWorld;
	TestIncreaseTableSize();
	TestGrowZoneRegion(world);
	TestSpreadStarts();
	TestPlaceStarts(world);
	TestClearStartAreas(world);
	TestPlaceTechBuilding(world, tech);
	TestPlaceTechBuildings(world, tech);
	TestCreateStarts(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b17_rmgstarts: all passed\n");
	return 0;
}
