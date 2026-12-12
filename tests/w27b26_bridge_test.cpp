// VERIFIES 0x58F2C0
//
// MapRegionClass::Bridge (wave 27 batch w27b26): a water region bridged
// between the dry regions `first` and `second`. Expected values by hand
// from the disassembly (re/text.dis 0x58F2C0 .. 0x5902B2):
// - each attempt draws a start cell in line (0x58F342): a raw draw of the
//   generator's Randomizer x records (MapCellDimension squared) x
//   1 / (2^32 - 1) (0x7ED898), truncated, again while above records - 1;
//   again from the top while that record's region (+0x38) is not this one
//   or its coordinates are (0, 0);
// - strips three cells across walk out of the water (north and south, then
//   west and east) until RMG::CanPaveRect holds, with a 3 x 3 square
//   beyond each end that must hold too; the across length (south less
//   north) and the along length (east less west) are measured, and the
//   regions of each pair of ends' records (the strip's first cell) must be
//   `first` and `second`, either way round; when both ways join, across is
//   dropped unless it is strictly shorter (0x58F9AA: jge);
// - along is built when shorter than attempts / 25 + 8, else across; then
//   RMG::CanBuildOn of the bridge's rectangle; along: overlay 0x5E at the
//   west end, 0x5C at the east end, 0x4A + x % 4 between, the data the row
//   less the top; across: 0x60 at the north end, 0x62 at the south end,
//   0x53 + y % 4 between, the data the column less the left;
// - each end: RMG::IsFlatRect of a square beyond it, then (only when flat)
//   a draw of 0 .. 1 (raw x 2 / (2^32 - 1), 0x7ED8B0, again while above
//   1); 1 lays PavedRoads + piece, else PavedRoadEnds + piece (RMG::
//   PlaceTile, region and level -1). Along: east {X + W, Y - 2, 6, 6}, road
//   10 or end 0 at (X + W, Y); west {X - 6, Y - 2, 6, 6}, road 9 at (X - 4,
//   Y) or end 2 at (X - 1, Y). Across: north {X - 2, Y - 6, 7, 6}, road 13
//   at (X, Y - 4) or end 1 at (X, Y - 1); south {X - 2, Y + H, 7, 6}, road
//   12 or end 3 at (X, Y + H);
// - repair huts (RMG::PlaceRepairHut): along {X, Y - 1, 2, 5} else {X - 1,
//   Y - 2, 3, 7}, then {X + W - 2, Y - 1, 2, 5} else {X + W - 2, Y - 2, 3,
//   7}; across {X - 1, Y, 5, 2} else {X - 2, Y - 1, 7, 3}, then {X - 1, Y +
//   H - 2, 5, 2} else {X - 2, Y + H - 2, 7, 3};
// - true once built; false after 200 attempts.
// The map is tests/w27b16_ramps_test.cpp's 32 x 32 cells (the generator's
// map MapWidth 16, MapLimit 48), the start cell's record the only one of
// the water region (so each attempt's draws are known); the repair huts
// are those of tests/w27b15_repairhut_test.cpp (in limbo, counted).
#include "w20r_common.h"

#include "astar/astarclass.h"
#include "building/buildingclass.h"
#include "buildingtype/buildingtypeclass.h"
#include "cell/cellclass.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedrandom.h"
#include "mapseed/rmgcells.h"
#include "runtime/randomizer.h"
#include "scenario/scenarioclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <utility>
#include <vector>

namespace {

using W10a::Check;
using W20r::At;
using T = IsometricTileTypeClass;

constexpr int Side = 32;
constexpr int Roads = 84;     // PavedRoads here (84 .. 98)
constexpr int Ends = 140;     // PavedRoadEnds here (140 .. 143)
constexpr int WaterTile = 20; // W20r::TileSets' WaterSet
constexpr int Wet = 9;        // the water region
constexpr int RegionA = 3;
constexpr int RegionB = 7;
constexpr int StartX = 15;
constexpr int StartY = 16;
constexpr int StartRecord = StartY * Side + StartX;

ObjectClass * const Someone = reinterpret_cast<ObjectClass *>(static_cast<std::uintptr_t>(0x5150)); // read only

// The slope byte each end piece's picture carries, so PlaceTile's write shows.
int Kind(int index)
{
	return index % 7 + 1;
}

struct World
{
	std::vector<CellClass *> Pointers;
	std::vector<CellClass> Storage;
	CellClass ** SavedItems;
	int SavedCapacity;
	RectangleStruct SavedMapRect;
	RectangleStruct SavedVisible;
	int SavedDimension;
	int SavedWidth;
	int SavedLimit;
	RMGCellDataStruct * SavedCells;
	RMGCellDataStruct * Records;

	World() : Pointers(0x40000, nullptr), Storage(Side * Side)
	{
		MapClass & map = MapClass::Instance;
		SavedItems = map.Cells.Items;
		SavedCapacity = map.Cells.Capacity;
		SavedMapRect = map.MapRect;
		SavedVisible = map.VisibleRect;
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass & cell = Cell(x, y);
				cell.MapCoords = At(x, y);
				Pointers[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
		map.Cells.Items = Pointers.data();
		map.Cells.Capacity = static_cast<int>(Pointers.size());
		map.MapRect = RectangleStruct{0, 0, 4, 11};
		map.VisibleRect = RectangleStruct{-20, -2, 60, 60};
		SavedDimension = AStarClass::MapCellDimension;
		AStarClass::MapCellDimension = Side;
		Records = RMG::NewGrid();
		SavedCells = RMG::Cells;
		RMG::Cells = Records;
		SavedWidth = RMG::MapWidth;
		SavedLimit = RMG::MapLimit;
		RMG::MapWidth = 16;
		RMG::MapLimit = 48;
	}
	~World()
	{
		MapClass & map = MapClass::Instance;
		map.Cells.Items = SavedItems;
		map.Cells.Capacity = SavedCapacity;
		map.MapRect = SavedMapRect;
		map.VisibleRect = SavedVisible;
		RMG::Cells = SavedCells;
		RMG::DeleteGrid(Records);
		AStarClass::MapCellDimension = SavedDimension;
		RMG::MapWidth = SavedWidth;
		RMG::MapLimit = SavedLimit;
	}
	World(World const &) = delete;
	World & operator=(World const &) = delete;

	CellClass & Cell(int x, int y) { return Storage[static_cast<std::size_t>(y * Side + x)]; }
	RMGCellDataStruct & Record(int x, int y) { return Records[y * Side + x]; }

	// Bare land at level 0, water over x0 .. x1, y0 .. y1, the records'
	// regions by `region` and their coordinates (0, 0) but the start
	// record's: the water region's, at (15, 16).
	template<class F>
	void Lay(int x0, int x1, int y0, int y1, F region)
	{
		for (int y = 0; y < Side; ++y) {
			for (int x = 0; x < Side; ++x) {
				CellClass & cell = Cell(x, y);
				bool const water = x0 <= x && x <= x1 && y0 <= y && y <= y1;
				cell.IsoTileTypeIndex = water ? WaterTile : 0xFFFF;
				cell.Level = 0;
				cell.SlopeIndex = 0;
				cell.SubTileIndex = 0;
				cell.OverlayTypeIndex = -1;
				cell.OverlayData = 0;
				cell.FirstObject = nullptr;
				Record(x, y).MapRegionIndex = region(x, y);
				Record(x, y).Coords = At(0, 0);
			}
		}
		Record(StartX, StartY).MapRegionIndex = Wet;
		Record(StartX, StartY).Coords = At(StartX, StartY);
		MapClass::InvalidCell.IsoTileTypeIndex = 0xFFFF;
		RMG::Cells = Records;
	}

	// A cell at level 1 in each square beyond the ends (none flat then).
	void Bumps()
	{
		Cell(23, 18).Level = 1;
		Cell(7, 18).Level = 1;
		Cell(18, 13).Level = 1;
		Cell(18, 24).Level = 1;
	}
};

struct Want
{
	int Tile;
	int Sub;
	int Slope;
	int Level;
	int Overlay;
	int Data;
	int Region;
};

bool Equal(Want const & a, Want const & b)
{
	return a.Tile == b.Tile && a.Sub == b.Sub && a.Slope == b.Slope && a.Level == b.Level && a.Overlay == b.Overlay
		&& a.Data == b.Data && a.Region == b.Region;
}

using State = std::vector<Want>;

State Snap(World & world)
{
	State state;
	for (int y = 0; y < Side; ++y) {
		for (int x = 0; x < Side; ++x) {
			CellClass const & cell = world.Cell(x, y);
			state.push_back(Want{cell.IsoTileTypeIndex, cell.SubTileIndex, cell.SlopeIndex, cell.Level,
				cell.OverlayTypeIndex, cell.OverlayData, world.Record(x, y).MapRegionIndex});
		}
	}
	return state;
}

Want & Of(State & state, int x, int y)
{
	return state[static_cast<std::size_t>(y * Side + x)];
}

void Same(char const * what, State const & want, World & world)
{
	State const got = Snap(world);
	for (std::size_t i = 0; i < got.size(); ++i) {
		if (!Equal(got[i], want[i])) {
			Want const & g = got[i];
			Want const & w = want[i];
			std::printf("FAIL %s: cell (%d, %d) tile %d/%d sub %d/%d slope %d/%d level %d/%d overlay %d/%d data %d/%d"
						" region %d/%d\n",
				what, static_cast<int>(i % Side), static_cast<int>(i / Side), g.Tile, w.Tile, g.Sub, w.Sub, g.Slope,
				w.Slope, g.Level, w.Level, g.Overlay, w.Overlay, g.Data, w.Data, g.Region, w.Region);
			++W10a::failures;
			return;
		}
	}
}

// An along bridge's overlays over x0 .. x0 + width - 1 and three rows.
void Along(State & s, int x0, int y0, int width)
{
	for (int y = y0; y < y0 + 3; ++y) {
		for (int x = x0; x < x0 + width; ++x) {
			Want & w = Of(s, x, y);
			w.Overlay = x == x0 ? 0x5E : x == x0 + width - 1 ? 0x5C : 0x4A + x % 4;
			w.Data = y - y0;
		}
	}
}

// An across bridge's overlays over three columns and y0 .. y0 + height - 1.
void Across(State & s, int x0, int y0, int height)
{
	for (int y = y0; y < y0 + height; ++y) {
		for (int x = x0; x < x0 + 3; ++x) {
			Want & w = Of(s, x, y);
			w.Overlay = y == y0 ? 0x60 : y == y0 + height - 1 ? 0x62 : 0x53 + y % 4;
			w.Data = x - x0;
		}
	}
}

// RMG::PlaceTile of a one-cell piece, region -1, level kept.
void Piece(State & s, int index, int x, int y)
{
	Want & w = Of(s, x, y);
	w.Tile = index;
	w.Sub = 0;
	w.Slope = Kind(index);
	w.Region = -1;
}

// The draws by hand on a twin of the generator's Randomizer.
constexpr double Scale = 2.3283064370807974e-10; // 0x7ED898
constexpr double Two = 4.656612874161595e-10;    // 0x7ED8B0

void Model_Start(Randomizer & r)
{
	int const records = Side * Side;
	for (;;) {
		double const raw = static_cast<double>(static_cast<unsigned>(r.Random()));
		int const index = static_cast<int>(raw * records * Scale);
		if (index > records - 1) {
			continue;
		}
		if (index == StartRecord) {
			return;
		}
	}
}

int Model_Draw01(Randomizer & r)
{
	for (;;) {
		double const raw = static_cast<double>(static_cast<unsigned>(r.Random()));
		int const value = static_cast<int>(raw * Two);
		if (value <= 1) {
			return value;
		}
	}
}

bool SameDraws(Randomizer model)
{
	Randomizer now = MapSeedRandomizer;
	return model.Random() == now.Random() && model.Random() == now.Random();
}

int Huts()
{
	return ScenarioClass::Instance->UniqueID;
}

struct Regions
{
	MapRegionClass Water;
	MapRegionClass A;
	MapRegionClass B;

	Regions()
	{
		Water.ArrayIndex = Wet;
		A.ArrayIndex = RegionA;
		B.ArrayIndex = RegionB;
	}
};

int WestEast(int x, int)
{
	return x < 15 ? RegionA : RegionB;
}

int NorthSouth(int, int y)
{
	return y < 16 ? RegionA : RegionB;
}

int Diagonal(int x, int y)
{
	return x + y < 31 ? RegionA : RegionB;
}

int AllA(int, int)
{
	return RegionA;
}

// One deterministic case: lay, bumps, the expected state, `starts` start
// draws, the result and the huts made.
template<class F, class G>
void Case(World & world, char const * what, int x0, int x1, int y0, int y1, F region, G expect, int starts, bool result,
	int huts, unsigned seed)
{
	world.Lay(x0, x1, y0, y1, region);
	world.Bumps();
	State want = Snap(world);
	expect(want);
	MapSeedRandomizer = Randomizer(seed);
	Randomizer model = MapSeedRandomizer;
	for (int i = 0; i < starts; ++i) {
		Model_Start(model);
	}
	Regions regions;
	int const made = Huts();
	int const listed = BuildingClass::Array.Count;
	bool const got = regions.Water.Bridge(&regions.A, &regions.B);
	char line[160];
	std::snprintf(line, sizeof(line), "%s: the answer", what);
	Check(line, got == result);
	std::snprintf(line, sizeof(line), "%s: the cells and records", what);
	Same(line, want, world);
	std::snprintf(line, sizeof(line), "%s: the draws", what);
	Check(line, SameDraws(model));
	std::snprintf(line, sizeof(line), "%s: the huts", what);
	Check(line, Huts() == made + huts && BuildingClass::Array.Count == listed + huts);
}

void TestDirections(World & world)
{
	// Water x 14 .. 16, y 12 .. 20: along 13 .. 17 (4) joins A and B;
	// across 11 .. 21 (10) has A at both ends.
	Case(world, "along", 14, 16, 12, 20, WestEast,
		[](State & s) {
			Along(s, 13, 15, 5);
			Piece(s, Ends + 0, 18, 15);
			Piece(s, Ends + 2, 12, 15);
		},
		1, true, 2, 1234u);
	// The same with B to the west: either way round.
	Case(world, "along, the regions the other way", 14, 16, 12, 20, [](int x, int) { return x < 15 ? RegionB : RegionA; },
		[](State & s) {
			Along(s, 13, 15, 5);
			Piece(s, Ends + 0, 18, 15);
			Piece(s, Ends + 2, 12, 15);
		},
		1, true, 2, 99u);
	// Water x 11 .. 19, y 15 .. 17: across 14 .. 18 (4) joins A and B;
	// along 10 .. 20 (10) has A at both ends.
	Case(world, "across", 11, 19, 15, 17, NorthSouth,
		[](State & s) {
			Across(s, 14, 14, 5);
			Piece(s, Ends + 1, 14, 13);
			Piece(s, Ends + 3, 14, 19);
		},
		1, true, 2, 4321u);
	// A 3 x 3 pond: both 4 long and both joining; a tie keeps along.
	Case(world, "tie: along", 14, 16, 15, 17, Diagonal,
		[](State & s) {
			Along(s, 13, 15, 5);
			Piece(s, Ends + 0, 18, 15);
			Piece(s, Ends + 2, 12, 15);
		},
		1, true, 2, 77u);
	// A 5 x 3 pond: along 6, across 4, both joining: across.
	Case(world, "across shorter", 13, 17, 15, 17, Diagonal,
		[](State & s) {
			Across(s, 14, 14, 5);
			Piece(s, Ends + 1, 14, 13);
			Piece(s, Ends + 3, 14, 19);
		},
		1, true, 2, 555u);
	// No pair joins: 200 attempts, nothing laid.
	Case(world, "no join", 14, 16, 12, 20, AllA, [](State &) {}, 200, false, 0, 31337u);
}

void TestLimit(World & world)
{
	// Along 11 .. 19 (8 long): under the limit only from attempt 25
	// (25 / 25 + 8 = 9): 26 start draws.
	Case(world, "8 long: attempt 26", 12, 18, 12, 20, WestEast,
		[](State & s) {
			Along(s, 11, 15, 9);
			Piece(s, Ends + 0, 20, 15);
			Piece(s, Ends + 2, 10, 15);
		},
		26, true, 2, 2024u);
	// Along 11 .. 20 (9 long): from attempt 50: 51 start draws.
	Case(world, "9 long: attempt 51", 12, 19, 12, 20, WestEast,
		[](State & s) {
			Along(s, 11, 15, 10);
			Piece(s, Ends + 0, 21, 15);
			Piece(s, Ends + 2, 10, 15);
		},
		51, true, 2, 2025u);
}

void TestFlatEnds(World & world)
{
	// No bumps: each end's square is flat, a draw of 0 .. 1 each (east
	// first): 1 the road piece, 0 the road end.
	bool seen[2][2] = {};
	for (unsigned seed = 1; seed <= 16; ++seed) {
		world.Lay(14, 16, 12, 20, WestEast);
		State want = Snap(world);
		MapSeedRandomizer = Randomizer(seed);
		Randomizer model = MapSeedRandomizer;
		Model_Start(model);
		int const east = Model_Draw01(model);
		int const west = Model_Draw01(model);
		seen[0][east] = true;
		seen[1][west] = true;
		Along(want, 13, 15, 5);
		if (east != 0) {
			Piece(want, Roads + 10, 18, 15);
		} else {
			Piece(want, Ends + 0, 18, 15);
		}
		if (west != 0) {
			Piece(want, Roads + 9, 9, 15);
		} else {
			Piece(want, Ends + 2, 12, 15);
		}
		Regions regions;
		Check("flat ends: built", regions.Water.Bridge(&regions.A, &regions.B));
		Same("flat ends: the pieces", want, world);
		Check("flat ends: the draws", SameDraws(model));
	}
	Check("flat ends: both pieces seen at both ends", seen[0][0] && seen[0][1] && seen[1][0] && seen[1][1]);

	// Across, flat: north road 13 at (14, 10) or end 1 at (14, 13); south
	// road 12 or end 3 at (14, 19).
	bool seenAcross[2][2] = {};
	for (unsigned seed = 1; seed <= 16; ++seed) {
		world.Lay(11, 19, 15, 17, NorthSouth);
		State want = Snap(world);
		MapSeedRandomizer = Randomizer(seed);
		Randomizer model = MapSeedRandomizer;
		Model_Start(model);
		int const north = Model_Draw01(model);
		int const south = Model_Draw01(model);
		seenAcross[0][north] = true;
		seenAcross[1][south] = true;
		Across(want, 14, 14, 5);
		Piece(want, north != 0 ? Roads + 13 : Ends + 1, 14, north != 0 ? 10 : 13);
		Piece(want, south != 0 ? Roads + 12 : Ends + 3, 14, 19);
		Regions regions;
		Check("flat ends across: built", regions.Water.Bridge(&regions.A, &regions.B));
		Same("flat ends across: the pieces", want, world);
		Check("flat ends across: the draws", SameDraws(model));
	}
	Check("flat ends across: both pieces seen at both ends",
		seenAcross[0][0] && seenAcross[0][1] && seenAcross[1][0] && seenAcross[1][1]);
}

// The huts of the along bridge over x 13 .. 17, y 15 .. 17: west {13, 14,
// 2, 5} (cells x 13 .. 15, y 14 .. 19) else {12, 13, 3, 7} (x 12 .. 15,
// y 13 .. 20); east {16, 14, 2, 5} (x 16 .. 18, y 14 .. 19) else {16, 13,
// 3, 7} (x 16 .. 19, y 13 .. 20). Every cell around taken by an object
// but those listed.
void TestHuts(World & world)
{
	struct Row
	{
		char const * What;
		std::vector<std::pair<int, int>> Free;
		int Huts;
	};
	Row const rows[] = {
		{"huts: none free", {}, 0},
		{"huts: west's first", {{13, 14}}, 1},
		{"huts: west's second only", {{12, 13}}, 1},
		{"huts: west's second, its last row", {{12, 20}}, 1},
		{"huts: left of west's second", {{11, 13}}, 0},
		{"huts: below west's second", {{12, 21}}, 0},
		{"huts: east's first", {{18, 19}}, 1},
		{"huts: east's second only", {{19, 20}}, 1},
		{"huts: right of east's second", {{20, 13}}, 0},
		{"huts: one each side", {{12, 13}, {19, 20}}, 2},
		{"huts: two in west's", {{13, 14}, {12, 13}}, 1},
	};
	for (Row const & row : rows) {
		world.Lay(14, 16, 12, 20, WestEast);
		world.Bumps();
		for (int y = 10; y < 23; ++y) {
			for (int x = 10; x < 23; ++x) {
				world.Cell(x, y).FirstObject = Someone;
			}
		}
		for (auto const & cell : row.Free) {
			world.Cell(cell.first, cell.second).FirstObject = nullptr;
		}
		Regions regions;
		int const made = Huts();
		int const listed = BuildingClass::Array.Count;
		Check(row.What, regions.Water.Bridge(&regions.A, &regions.B));
		Check(row.What, Huts() == made + row.Huts && BuildingClass::Array.Count == listed + row.Huts);
	}
	world.Lay(14, 16, 12, 20, WestEast);
}

template<class Type>
Type * Named(char const * id, int index)
{
	Type * const type = new Type;
	std::strcpy(type->ID, id);
	type->ArrayIndex = index;
	return type;
}

} // namespace

int main()
{
	static W10a::World w10;
	// Neutral at index 1 of the countries, its house second of the houses;
	// CABHUT at index 1 of the building types (as w27b15's repair hut test).
	static CellStruct foundation[2] = {{0, 0}, {0x7FFF, 0x7FFF}};
	static std::vector<HouseTypeClass *> countries{Named<HouseTypeClass>("Special", 0), Named<HouseTypeClass>("Neutral", 1)};
	static std::vector<BuildingTypeClass *> buildings{Named<BuildingTypeClass>("GAPOWR", 0),
		Named<BuildingTypeClass>("CABHUT", 1)};
	static std::vector<HouseClass *> houses;
	for (HouseTypeClass * country : countries) {
		std::strcpy(country->Name, country->ID);
		HouseClass * const house = new HouseClass;
		house->Type = country;
		houses.push_back(house);
	}
	for (BuildingTypeClass * type : buildings) {
		type->FoundationData = foundation;
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	int const savedCapacity = HouseClass::ArrayCapacity;
	{
		W10a::LentArray<HouseTypeClass *> countryLent(HouseTypeClass::Array, countries.data(), 2);
		W10a::LentArray<BuildingTypeClass *> buildingLent(BuildingTypeClass::Array, buildings.data(), 2);
		HouseClass::ArrayItems = houses.data();
		HouseClass::ArrayCount = 2;
		HouseClass::ArrayCapacity = 2;

		World world;
		W20r::TileSets sets;
		int const saved[4] = {T::PavedRoads, T::PavedRoadEnds, T::MiscPaveTile, T::PaveTile};
		T::PavedRoads = Roads;
		T::PavedRoadEnds = Ends;
		T::MiscPaveTile = 150;
		T::PaveTile = 152;
		W20r::Tiles tiles;
		std::vector<std::unique_ptr<W20r::RowTile>> pieces;
		for (int index : {Roads + 9, Roads + 10, Roads + 12, Roads + 13, Ends + 0, Ends + 1, Ends + 2, Ends + 3}) {
			pieces.push_back(std::make_unique<W20r::RowTile>(index, 1, 0));
			pieces.back()->File.Images[0].RampKind = static_cast<signed char>(Kind(index));
			tiles.Put(index, &pieces.back()->Type);
		}
		Randomizer const seed = MapSeedRandomizer;

		TestDirections(world);
		TestLimit(world);
		TestFlatEnds(world);
		TestHuts(world);

		MapSeedRandomizer = seed;
		pieces.clear();
		T::PavedRoads = saved[0];
		T::PavedRoadEnds = saved[1];
		T::MiscPaveTile = saved[2];
		T::PaveTile = saved[3];
		HouseClass::ArrayItems = savedItems;
		HouseClass::ArrayCount = savedCount;
		HouseClass::ArrayCapacity = savedCapacity;
	}
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b26_bridge: all passed\n");
	return 0;
}
