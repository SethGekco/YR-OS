// Wave 23a: the random-map generator's placers (mapseed/rmgtowns.cpp):
// the town buildings and civilians, the roadside buildings and civilians,
// and the lamps round the starts, on the W10a world with the wave 20a grid
// of records (tests/w20r_common.h). The types and houses are `*new` and
// lent to their arrays (never deleted). The game is not running
// (Game::IsActive false), so every Unlimbo answers false: each object made
// is deleted again, and the tests count the draws (replayed from a
// captured twin of the generator's Randomizer where they depend on drawn
// cells) and the objects made (ScenarioClass::UniqueID, one number per
// object). Expected values by hand from the disassembly. The placing
// branches (health, Mark, the name taken off a list) stay untested: they
// need a running game.
// VERIFIES 0x5A6920
// VERIFIES 0x5A8720
// VERIFIES 0x5A6510
// VERIFIES 0x5A82E0
// VERIFIES 0x5A91E0
#include "w10a_world.h"
#include "w24l_standinlocomotor.h"
#include "w20r_common.h"

#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "infantry/infantryclass.h"
#include "infantrytype/infantrytypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "mapseed/rmgroads.h"
#include "rules/rulesclass.h"
#include "runtime/randomizer.h"
#include "runtime/vectorclass.h"
#include "scenario/scenarioclass.h"
#include "unit/unitclass.h"
#include "unittype/unittypeclass.h"

#include <cstdio>
#include <cstring>
#include <vector>

namespace {

using W20r::At;
using W20r::Cell;
using W10a::Check;

template<class T>
T * Named(char const * id, int index)
{
	T * const type = new T;
	std::strcpy(type->ID, id);
	type->ArrayIndex = index;
	return type;
}

int Made()
{
	return ScenarioClass::Instance->UniqueID;
}

// The draws of `count` calls of MapSeed_DrawScaled(scale, 0, max) skipped
// on the generator's Randomizer.
void Skip(int count)
{
	for (int i = 0; i < count; ++i) {
		MapSeedRandomizer.Random();
	}
}

struct World
{
	std::vector<InfantryTypeClass *> Infantry;
	std::vector<UnitTypeClass *> Units;
	std::vector<BuildingTypeClass *> Buildings;
	std::vector<HouseTypeClass *> Countries;
	std::vector<HouseClass *> Houses;
	CellStruct Foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	BuildingTypeClass * Lamp = nullptr;

	World()
	{
		char const * const infantry[3] = {"CIV1", "CIV2", "CIV3"};
		for (int i = 0; i < 3; ++i) {
			Infantry.push_back(Named<InfantryTypeClass>(infantry[i], i));
		}
		char const * const units[4] = {"PICK", "WINI", "BUS", "CAR"};
		for (int i = 0; i < 4; ++i) {
			Units.push_back(Named<UnitTypeClass>(units[i], i));
		}
		char name[8];
		for (int i = 1; i <= 18; ++i) {
			std::snprintf(name, sizeof(name), "CITY%02d", i);
			Buildings.push_back(Named<BuildingTypeClass>(name, static_cast<int>(Buildings.size())));
		}
		for (int i = 1; i <= 15; ++i) {
			std::snprintf(name, sizeof(name), "ABAN%02d", i);
			Buildings.push_back(Named<BuildingTypeClass>(name, static_cast<int>(Buildings.size())));
		}
		for (int i = 1; i <= 21; ++i) {
			std::snprintf(name, sizeof(name), "CA%04d", i);
			Buildings.push_back(Named<BuildingTypeClass>(name, static_cast<int>(Buildings.size())));
		}
		Lamp = Named<BuildingTypeClass>("GALITE", static_cast<int>(Buildings.size()));
		Lamp->PlaceAnywhere = true; // CanPlaceHere answers yes at once
		Buildings.push_back(Lamp);
		for (BuildingTypeClass * type : Buildings) {
			type->FoundationData = Foundation;
		}
		Countries.push_back(Named<HouseTypeClass>("Neutral", 0));
		Countries.push_back(Named<HouseTypeClass>("Special", 1));
		for (HouseTypeClass * country : Countries) {
			std::strcpy(country->Name, country->ID);
			HouseClass * const house = new HouseClass;
			house->Type = country;
			Houses.push_back(house);
		}
	}
};

// The arrays lent for one test: the world's types, those named in `drop`
// left out of the building list.
struct Lend
{
	std::vector<BuildingTypeClass *> Buildings;
	W10a::LentArray<InfantryTypeClass *> InfantryLent;
	W10a::LentArray<UnitTypeClass *> UnitLent;
	W10a::LentArray<BuildingTypeClass *> * BuildingLent;
	W10a::LentArray<HouseTypeClass *> CountryLent;
	HouseClass ** Items;
	int Count;
	int Capacity;

	Lend(World & world, int houses = 2, char const * drop = nullptr)
		: InfantryLent(InfantryTypeClass::Array, world.Infantry.data(), static_cast<int>(world.Infantry.size())),
		  UnitLent(UnitTypeClass::Array, world.Units.data(), static_cast<int>(world.Units.size())),
		  CountryLent(HouseTypeClass::Array, world.Countries.data(), static_cast<int>(world.Countries.size())),
		  Items(HouseClass::ArrayItems), Count(HouseClass::ArrayCount), Capacity(HouseClass::ArrayCapacity)
	{
		for (BuildingTypeClass * type : world.Buildings) {
			if (drop == nullptr || std::strcmp(type->ID, drop) != 0) {
				Buildings.push_back(type);
			}
		}
		// Each type at its place in the list (FindIndex answers the index).
		for (std::size_t i = 0; i < Buildings.size(); ++i) {
			Buildings[i]->ArrayIndex = static_cast<int>(i);
		}
		BuildingLent = new W10a::LentArray<BuildingTypeClass *>(BuildingTypeClass::Array, Buildings.data(),
			static_cast<int>(Buildings.size()));
		HouseClass::ArrayItems = world.Houses.data();
		HouseClass::ArrayCount = houses;
		HouseClass::ArrayCapacity = houses;
	}
	~Lend()
	{
		delete BuildingLent;
		HouseClass::ArrayItems = Items;
		HouseClass::ArrayCount = Count;
		HouseClass::ArrayCapacity = Capacity;
	}
};

bool Listed(int infantry, int units, int buildings)
{
	return InfantryClass::Array.Count == infantry && UnitClass::Array.Count == units
		&& BuildingClass::Array.Count == buildings;
}

// One object of each kind made and deleted: one number each.
void TestOneNumberEach(World & world)
{
	Lend lend(world);
	int const before = Made();
	delete new InfantryClass(world.Infantry[0], world.Houses[0]);
	Check("setup: a soldier takes one number", Made() == before + 1);
	delete new UnitClass(world.Units[0], world.Houses[0]);
	Check("setup: a vehicle takes one number", Made() == before + 2);
	delete new BuildingClass(world.Buildings[0], world.Houses[0]);
	Check("setup: a building takes one number", Made() == before + 3);
}

// PlaceTownPeople: 1 .. 5 wanted, twice as many civilians made, none
// placed. Each try draws a cell of the list, and a facing when the cell
// is in the usable area with nothing on it.
void TestTownPeople(World & world)
{
	Lend lend(world);
	MapClass & map = MapClass::Instance;
	int const infantry = InfantryClass::Array.Count;
	int const units = UnitClass::Array.Count;
	int const buildings = BuildingClass::Array.Count;
	CellStruct const spots[2] = {At(8, 8), At(0, 0)};
	for (CellStruct const & spot : spots) {
		DynamicVectorClass<CellStruct> cells;
		cells.AddItem(spot);
		bool const open = map.IsWithinUsableArea(spot, true) && map.GetCellAt(spot)->FirstObject == nullptr;
		Randomizer const before = MapSeedRandomizer;
		int const count = MapSeed_DrawScaled(1.1641532185403987e-09, 1.0, 5);
		MapSeedRandomizer = before;
		int const made = Made();
		RMG::PlaceTownPeople(cells);
		Check(open ? "PlaceTownPeople: an open cell, a facing per try" : "PlaceTownPeople: a closed cell, no facing",
			W20r::DrewTimes(before, 1 + count * 2 * (1 + 60 * (open ? 2 : 1))));
		Check("PlaceTownPeople: twice the count made", Made() == made + count * 2);
		Check("PlaceTownPeople: and deleted", Listed(infantry, units, buildings));
	}
	Check("PlaceTownPeople: (8, 8) is open, (0, 0) is not",
		map.IsWithinUsableArea(spots[0], true) && !map.IsWithinUsableArea(spots[1], true));
}

// PlaceRoadPeople: 1 .. 4 wanted; each try draws the move down, then the
// move across (0 .. 16 less 8), and a facing on an open cell (replayed).
void TestRoadPeople(World & world)
{
	Lend lend(world);
	MapClass & map = MapClass::Instance;
	int const infantry = InfantryClass::Array.Count;
	int const units = UnitClass::Array.Count;
	CellStruct const at = At(9, 5);
	Randomizer const before = MapSeedRandomizer;
	int const count = MapSeed_DrawScaled(9.31322574832319e-10, 1.0, 4);
	int draws = 1;
	int facings = 0;
	for (int attempt = 0; attempt < count * 2; ++attempt) {
		MapSeed_DrawScaled(1.3969838622484784e-09, 0.0, 5);
		++draws;
		for (int tries = 0; tries < 60; ++tries) {
			int const down = MapSeed_DrawScaled(3.9581209430373555e-09, 0.0, 16);
			int const across = MapSeed_DrawScaled(3.9581209430373555e-09, 0.0, 16);
			draws += 2;
			CellStruct const cell = At(at.X + across - 8, at.Y + down - 8);
			if (map.IsWithinUsableArea(cell, true) && map.GetCellAt(cell)->FirstObject == nullptr) {
				Skip(1);
				++draws;
				++facings;
			}
		}
	}
	MapSeedRandomizer = before;
	int const made = Made();
	RMG::PlaceRoadPeople(&at);
	Check("PlaceRoadPeople: the draws (down first, then across)", W20r::DrewTimes(before, draws));
	Check("PlaceRoadPeople: some tries reached an open cell", facings > 0 && facings < count * 2 * 60);
	Check("PlaceRoadPeople: twice the count made and deleted",
		Made() == made + count * 2 && InfantryClass::Array.Count == infantry && UnitClass::Array.Count == units);
}

// PlaceTownBuildings: Count / 20 .. Count / 10 drawn and halved; twice
// that many buildings made, each tried at 60 drawn cells (pavement cells
// that fit: Unlimbo refuses).
void TestTownBuildings(World & world, W20r::Grid & grid)
{
	(void)grid;
	int const pave = IsometricTileTypeClass::PaveTile;
	IsometricTileTypeClass::PaveTile = 82;
	for (int round = 0; round < 3; ++round) {
		Lend lend(world, 2, round == 2 ? "CITY01" : nullptr);
		DynamicVectorClass<CellStruct> cells;
		for (int i = 0; i < 40; ++i) {
			cells.AddItem(At(8, 8));
		}
		Cell(8, 8)->IsoTileTypeIndex = 82;
		int const buildings = BuildingClass::Array.Count;
		if (round == 0) {
			// Forty cells: 2 .. 4, halved.
			Randomizer const before = MapSeedRandomizer;
			int const wanted = static_cast<int>(static_cast<unsigned>(MapSeed_RandomRanged(2, 4)) >> 1);
			MapSeedRandomizer = before;
			int const made = Made();
			RMG::PlaceTownBuildings(cells);
			Check("PlaceTownBuildings: the draws", W20r::DrewTimes(before, 1 + wanted * 2 * 61));
			Check("PlaceTownBuildings: twice the wanted made and deleted",
				Made() == made + wanted * 2 && BuildingClass::Array.Count == buildings);
		} else if (round == 1) {
			// Five cells: 0 .. 0, nothing wanted; the range still draws.
			cells.Count = 5;
			Randomizer const before = MapSeedRandomizer;
			int const made = Made();
			RMG::PlaceTownBuildings(cells);
			Check("PlaceTownBuildings: none wanted, one draw", W20r::DrewTimes(before, 1) && Made() == made);
		} else {
			// CITY01 unknown: a drawn CITY01 makes nothing (deliberate
			// change) and counts as an attempt.
			Randomizer const before = MapSeedRandomizer;
			int const wanted = static_cast<int>(static_cast<unsigned>(MapSeed_RandomRanged(2, 4)) >> 1);
			int draws = 1;
			int objects = 0;
			for (int attempt = 0; attempt < wanted * 2; ++attempt) {
				int const pick = MapSeed_DrawIndex(18);
				++draws;
				if (pick != 0) {
					Skip(60);
					draws += 60;
					++objects;
				}
			}
			MapSeedRandomizer = before;
			int const made = Made();
			RMG::PlaceTownBuildings(cells);
			Check("PlaceTownBuildings: an unknown name makes nothing",
				W20r::DrewTimes(before, draws) && Made() == made + objects);
		}
	}
	Cell(8, 8)->IsoTileTypeIndex = 0xFFFF;
	IsometricTileTypeClass::PaveTile = pave;
}

// PlaceRoadsideBuildings: 8 .. 12 wanted, each attempt a name drawn from
// the range (15 .. 35 in the temperate theater) and 60 tries of two draws.
// Quirk: a name the rules lack is drawn again without counting an attempt.
void TestRoadsideBuildings(World & world)
{
	MapSeedClass & seed = *new MapSeedClass;
	CellStruct const at = At(8, 8);
	for (int round = 0; round < 3; ++round) {
		Lend lend(world, 2, round == 2 ? "CA0001" : nullptr);
		seed.Theater = round == 1 ? 1 : 0;
		int const low = seed.Theater == 0 ? 15 : 0;
		int const buildings = BuildingClass::Array.Count;
		Randomizer const before = MapSeedRandomizer;
		int const count = MapSeed_DrawScaled(1.1641532185403987e-09, 8.0, 12);
		int draws = 1;
		int attempts = 0;
		int redrawn = 0;
		bool abandoned = false;
		while (attempts < count * 2) {
			int const pick = MapSeed_RandomRanged(low, 35);
			++draws;
			abandoned = abandoned || pick < 15;
			if (round == 2 && pick == 15) {
				++redrawn;
				continue;
			}
			Skip(120);
			draws += 120;
			++attempts;
		}
		MapSeedRandomizer = before;
		int const made = Made();
		seed.PlaceRoadsideBuildings(&at);
		Check(round == 0 ? "PlaceRoadsideBuildings: temperate, the draws"
			: round == 1 ? "PlaceRoadsideBuildings: other theaters, the draws"
						 : "PlaceRoadsideBuildings: an unknown name drawn again",
			W20r::DrewTimes(before, draws));
		Check("PlaceRoadsideBuildings: twice the count made and deleted",
			Made() == made + count * 2 && BuildingClass::Array.Count == buildings);
		if (round == 0) {
			Check("PlaceRoadsideBuildings: temperate draws no ABAN", !abandoned);
		}
		if (round == 1) {
			Check("PlaceRoadsideBuildings: other theaters may draw ABAN", abandoned);
		}
		if (round == 2) {
			Check("PlaceRoadsideBuildings: the unknown name came up", redrawn > 0);
		}
	}
}

// PlaceStartLamps: per Time 0, 0, 2, 4 lamps round each start's waypoint,
// 2048 leptons off at a drawn turn, up to 21 turns.
void TestStartLamps(World & world)
{
	MapSeedClass & seed = *new MapSeedClass;
	MapClass & map = MapClass::Instance;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	CellStruct const saved[2] = {scenario.Waypoints[0], scenario.Waypoints[1]};
	bool const armageddon = Unsorted::ArmageddonMode;
	Unsorted::ArmageddonMode = false;
	int const buildings = BuildingClass::Array.Count;
	{
		Lend lend(world);
		// Time 0 and 1: no lamps, one turn drawn per start.
		seed.NumPlayers = 2;
		seed.Time = 1;
		Randomizer before = MapSeedRandomizer;
		int made = Made();
		seed.PlaceStartLamps();
		Check("PlaceStartLamps: Time 1, one draw per start", W20r::DrewTimes(before, 2) && Made() == made);
		Check("PlaceStartLamps: Armageddon mode put back", !Unsorted::ArmageddonMode);
		// Time 2 round (0, 0): never both lamps on legal cells, so 21 turns.
		seed.NumPlayers = 1;
		seed.Time = 2;
		scenario.Waypoints[0] = At(0, 0);
		before = MapSeedRandomizer;
		made = Made();
		seed.PlaceStartLamps();
		Check("PlaceStartLamps: no legal turn, 21 draws", W20r::DrewTimes(before, 21) && Made() == made);
		// Time 3 round (25, 25) on a 30 x 30 map: the first turn fits; four
		// lamps made (and deleted: Unlimbo refuses).
		RectangleStruct const rect = map.MapRect;
		map.MapRect = RectangleStruct{0, 0, 30, 30};
		seed.Time = 3;
		scenario.Waypoints[0] = At(25, 25);
		before = MapSeedRandomizer;
		made = Made();
		seed.PlaceStartLamps();
		Check("PlaceStartLamps: a legal turn, one draw, four lamps",
			W20r::DrewTimes(before, 1) && Made() == made + 4 && BuildingClass::Array.Count == buildings);
		map.MapRect = rect;
	}
	{
		// No "Special" house: nothing at all.
		Lend lend(world, 1);
		Randomizer const before = MapSeedRandomizer;
		seed.PlaceStartLamps();
		Check("PlaceStartLamps: no Special house, no draw", W20r::DrewTimes(before, 0));
	}
	{
		// No GALITE: nothing at all, Armageddon mode untouched.
		Lend lend(world, 2, "GALITE");
		Unsorted::ArmageddonMode = true;
		Randomizer const before = MapSeedRandomizer;
		seed.PlaceStartLamps();
		Check("PlaceStartLamps: no GALITE, no draw", W20r::DrewTimes(before, 0) && Unsorted::ArmageddonMode);
		Unsorted::ArmageddonMode = false;
	}
	scenario.Waypoints[0] = saved[0];
	scenario.Waypoints[1] = saved[1];
	Unsorted::ArmageddonMode = armageddon;
}

} // namespace

// Library Gamma 1 'Place Urban Areas' (Ares 0.1): the town placers draw
// from Ares' lists. The buildings: one of its 13 names known (CABUNK01,
// the first), the rest make nothing. The people: of its 14 (six
// infantry, then eight vehicles) only CIV1 .. CIV3, its first three, are
// known here.
void TestGamma1Towns(World & world)
{
	BuildingTypeClass * const bunker = Named<BuildingTypeClass>("CABUNK01", 0);
	bunker->FoundationData = world.Foundation;
	world.Buildings.push_back(bunker);
	Library::Select(Library::Id::Gamma1);
	int const pave = IsometricTileTypeClass::PaveTile;
	IsometricTileTypeClass::PaveTile = 82;
	Cell(8, 8)->IsoTileTypeIndex = 82;
	{
		Lend lend(world);
		DynamicVectorClass<CellStruct> cells;
		for (int i = 0; i < 40; ++i) {
			cells.AddItem(At(8, 8));
		}
		Randomizer const before = MapSeedRandomizer;
		int const wanted = static_cast<int>(static_cast<unsigned>(MapSeed_RandomRanged(2, 4)) >> 1);
		int draws = 1;
		int objects = 0;
		for (int attempt = 0; attempt < wanted * 2; ++attempt) {
			int const pick = MapSeed_DrawIndex(13);
			++draws;
			if (pick == 0) {
				Skip(60);
				draws += 60;
				++objects;
			}
		}
		MapSeedRandomizer = before;
		int const made = Made();
		RMG::PlaceTownBuildings(cells);
		Check("Gamma1 PlaceTownBuildings: Ares' 13, CABUNK01 only known",
			W20r::DrewTimes(before, draws) && Made() == made + objects);

		DynamicVectorClass<CellStruct> spot;
		spot.AddItem(At(8, 8));
		Randomizer const first = MapSeedRandomizer;
		int const count = MapSeed_DrawScaled(1.1641532185403987e-09, 1.0, 5);
		int peopleDraws = 1;
		int people = 0;
		for (int attempt = 0; attempt < count * 2; ++attempt) {
			int const pick = MapSeed_DrawIndex(14);
			++peopleDraws;
			if (pick < 3) {
				Skip(120); // 60 tries: a cell and a facing (open)
				peopleDraws += 120;
				++people;
			}
		}
		MapSeedRandomizer = first;
		int const madeBefore = Made();
		RMG::PlaceTownPeople(spot);
		Check("Gamma1 PlaceTownPeople: Ares' 14, CIV1 .. CIV3 only known",
			W20r::DrewTimes(first, peopleDraws) && Made() == madeBefore + people);
	}
	Cell(8, 8)->IsoTileTypeIndex = 0xFFFF;
	IsometricTileTypeClass::PaveTile = pave;
	Library::Clear();
	world.Buildings.pop_back();
}

int main()
{
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	W20r::Grid grid;
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	World & types = *new World;
	// The game registers its locomotor classes at start-up; the vehicle's
	// constructor makes the type's (Drive) and raises a COM error without
	// one, as the executable does (FIX UnitNewNoLocomotor).
	Platform_RegisterComClass(types.Units[0]->Locomotor, MakeStandInLocomotor);
	MapSeedRandomizer = Randomizer(2468);
	Game::IsActive = false;

	TestOneNumberEach(types);
	TestTownPeople(types);
	TestRoadPeople(types);
	TestTownBuildings(types, grid);
	TestRoadsideBuildings(types);
	TestStartLamps(types);
	TestGamma1Towns(types);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
