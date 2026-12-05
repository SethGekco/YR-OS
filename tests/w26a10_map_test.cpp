// VERIFIES 0x577A50 (MapClass::RandomCellInBounds)
// VERIFIES 0x578880 (MapClass::GridCellAt)
// VERIFIES 0x578B70 (MapClass::ScreenNinthOf)
// VERIFIES 0x578C50 (MapClass::ScreenNinthCell)
// VERIFIES 0x583AD0 (MapClass::LargestWaterZone)
// VERIFIES 0x57A900 (RMG::ShoreRunLength)
// VERIFIES 0x5856B0 (RMG::BuildShoresFrom)
// VERIFIES 0x585D00 (RMG::BuildCliffsFrom)
// VERIFIES 0x58BE20 (RMG::RandomGridCell)
// VERIFIES 0x58BEA0 (RMG::RandomBlankGridCell)
// VERIFIES 0x58C5A0 (RMG::RandomZoneCell)
// VERIFIES 0x594700 (RMG::RegrowZoneRegions)
// VERIFIES 0x58C100 (MapRegionClass::Delete_Regions)
// VERIFIES 0x58C320 (MapRegionClass::Random_Cell)
// VERIFIES 0x58C3B0 (MapRegionClass::Random_Blank_Cell)
// VERIFIES 0x58C4A0 (MapRegionClass::Random_Inner_Cell)
// VERIFIES 0x58D120 (MapRegionClass::Hand_Over)
// VERIFIES 0x58D1C0 (MapRegionClass::Mark_Rings)
// VERIFIES 0x58EEA0 (MapRegionClass::Mark_Interior)
// VERIFIES 0x594190 (MapRegionClass::Give_Rect)
// VERIFIES 0x5942F0 (MapRegionClass::Take_Rect)
//
// Wave 26 (w26a10): the map's grid and ninth helpers, the largest water
// zone, and the random-map generator's passes from a start, random cells
// and region helpers, on the wave 10a world (16 x 16 cells; the
// generator's map the cells with 4 < X + Y <= 26 and X, Y less than 4
// apart, tests/w20r_common.h). Expected values by hand from the
// pseudocode; the random draws are replayed on a captured twin of the
// generator (the scenario's Randomizer, or MapSeedRandomizer with
// MapSeed_DrawIndex).
#include "w20r_common.h"

#include "mapseed/mapregionclass.h"
#include "runtime/fixes.h"

#include <cstdio>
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

bool Same(CellStruct const & a, int x, int y)
{
	return a.X == x && a.Y == y;
}

bool InvalidAt(CellClass const * got, int x, int y)
{
	return got == &MapClass::InvalidCell && Same(MapClass::InvalidCell.MapCoords, x, y);
}

void TestRandomCell()
{
	LTRBStruct const saved = Map().MapCoordBounds;
	Map().MapCoordBounds = LTRBStruct{2, 3, 10, 8};
	ScenarioClass::Instance->Random = Randomizer(55u);
	Randomizer twin = ScenarioClass::Instance->Random;
	int const dx = twin.RandomRanged(0, 9);
	int const dy = twin.RandomRanged(0, 7);
	CellStruct got{-1, -1};
	CellStruct * const answer = Map().RandomCellInBounds(&got);
	Check("RandomCellInBounds: X then Y in the bounds", answer == &got && Same(got, 2 + dx, 3 + dy));
	Map().MapCoordBounds = saved;
}

// MapRect.Width 50, VisibleRect (10, 5, 20, 15): the corner (16, 45), its
// diagonal 61; two thirds of the height 10, four thirds 20.
void TestGridAndNinths(W10a::World & world)
{
	RectangleStruct const savedMap = Map().MapRect;
	RectangleStruct const savedVisible = Map().VisibleRect;
	Map().MapRect = RectangleStruct{0, 0, 50, 11};
	Map().VisibleRect = RectangleStruct{10, 5, 20, 15};

	CellStruct const a{3, 4};
	Check("GridCellAt: step 1 is the cell", Map().GridCellAt(&a, 1, false) == &world.At(3, 4));
	CellStruct const outside{600, 4};
	Check("GridCellAt: step 1, no cell", InvalidAt(Map().GridCellAt(&outside, 1, true), 600, 4));
	// (5, 7): X up by 1 (16 - 5 + 24000 leaves 3), Y up by 2.
	CellStruct const b{5, 7};
	Check("GridCellAt: onto the grid", Map().GridCellAt(&b, 4, true) == &world.At(6, 9));
	Check("GridCellAt: before two thirds, not exact", Map().GridCellAt(&b, 4, false) == &world.At(6, 9));
	// (40, 35): onto (40, 37), X + Y 77 lies between 71 and 81.
	CellStruct const c{40, 35};
	Check("GridCellAt: exact", InvalidAt(Map().GridCellAt(&c, 4, true), 40, 37));
	Check("GridCellAt: half a step back", InvalidAt(Map().GridCellAt(&c, 4, false), 38, 35));
	Check("GridCellAt: step 2, a step less one back", InvalidAt(Map().GridCellAt(&c, 2, false), 39, 34));
	// (45, 40): onto (46, 43), 89 past four thirds.
	CellStruct const d{45, 40};
	Check("GridCellAt: past four thirds, a step less one back", InvalidAt(Map().GridCellAt(&d, 4, false), 43, 40));

	// The ninths: columns of 13 (39 divides by 3), rows of 9 (29 does
	// not: one less).
	CellStruct got{0, 0};
	Check("ScreenNinthCell: 1", Map().ScreenNinthCell(&got, 1) == &got && Same(got, 17, 45));
	Map().ScreenNinthCell(&got, 5);
	Check("ScreenNinthCell: 5", Same(got, 28, 44));
	Map().ScreenNinthCell(&got, 9);
	Check("ScreenNinthCell: 9", Same(got, 39, 42));
	CellStruct const n1{17, 45};
	CellStruct const n5{28, 44};
	CellStruct const n9{39, 42};
	CellStruct const far{50, 40};
	CellStruct const before{2, 45};
	CheckIs("ScreenNinthOf: 1", Map().ScreenNinthOf(&n1), 1);
	CheckIs("ScreenNinthOf: 5", Map().ScreenNinthOf(&n5), 5);
	CheckIs("ScreenNinthOf: 9", Map().ScreenNinthOf(&n9), 9);
	CheckIs("ScreenNinthOf: a fourth column and row count as the third", Map().ScreenNinthOf(&far), 9);
	CheckIs("ScreenNinthOf: before the area (not bounded)", Map().ScreenNinthOf(&before), -3);

	Map().MapRect = savedMap;
	Map().VisibleRect = savedVisible;
}

// The zone walk on this world hands out cells past the 16 x 16 cells
// (the invalid cell, at (53, 19) on the first step), so only the answer
// with no water is pinned here.
void TestWaterZone(W10a::World & world)
{
	world.Reset();
	int zone = 7;
	Check("LargestWaterZone: no water", Map().LargestWaterZone(&zone) == 0 && zone == -1);
	world.Reset();
}

void TestShoreRun(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	// Direction 0 (north): along east (2), the north neighbours.
	Cell(7, 5)->IsoTileTypeIndex = 20;
	Cell(8, 5)->IsoTileTypeIndex = 21;
	Cell(9, 5)->IsoTileTypeIndex = 33;
	CheckIs("ShoreRunLength: three wet beside three dry", RMG::ShoreRunLength(Cell(6, 6), 0), 4);
	Cell(8, 6)->IsoTileTypeIndex = 20;
	CheckIs("ShoreRunLength: stops at a wet cell along", RMG::ShoreRunLength(Cell(6, 6), 0), 2);
	Cell(7, 6)->IsoTileTypeIndex = 20;
	CheckIs("ShoreRunLength: the first along wet", RMG::ShoreRunLength(Cell(6, 6), 0), 1);
	// Direction 3 (south east): along south (4); its neighbour beside is
	// (7, 8) from (6, 7).
	world.Reset();
	Cell(7, 8)->IsoTileTypeIndex = 20;
	CheckIs("ShoreRunLength: direction 3 runs south", RMG::ShoreRunLength(Cell(6, 6), 3), 2);
	world.Reset();
}

void TestBuildFrom(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Tiles tiles;
	std::size_t const walked = W20r::WalkedCells().size();
	CellStruct const start{6, 6};

	// Cliffs on a flat blank map without a grid: a draw for each flat
	// blank cell (PlaceCliffPiece), the grid made and freed.
	DisplayClass::Instance.CurrentBuildingType = &tiles.Filler;
	MapSeedRandomizer = Randomizer(9u);
	Randomizer before = MapSeedRandomizer;
	Check("BuildCliffsFrom: flat", RMG::BuildCliffsFrom(Map(), &start));
	Check("BuildCliffsFrom: a draw a cell", W20r::DrewTimes(before, static_cast<int>(walked)));
	Check("BuildCliffsFrom: its grid freed, placement cleared", RMG::Cells == nullptr
		&& DisplayClass::Instance.CurrentBuildingType == nullptr && DisplayClass::Instance.CurrentBuilding == nullptr);
	{
		// A gap, a grid given: raised (region 0), the start's area marked
		// (+0x49), every record open again, the grid kept.
		W20r::Grid grid;
		grid(9, 9).unknown_bool_4A = false;
		grid(6, 6).MapRegionIndex = 0;
		Cell(6, 5)->Level = 4;
		Cell(6, 7)->Level = 4;
		Check("BuildCliffsFrom: a gap", RMG::BuildCliffsFrom(Map(), &start));
		Check("BuildCliffsFrom: raised", Cell(6, 6)->Level == 4 && grid(6, 6).MapRegionIndex == 0);
		Check("BuildCliffsFrom: the start marked", grid(6, 6).unknown_bool_49);
		Check("BuildCliffsFrom: records opened, the grid kept", grid(9, 9).unknown_bool_4A && RMG::Cells == grid.Records);
	}
	world.Reset();

	// Shores: a gap between two water cells filled, a draw a cell in each
	// piece walk.
	Cell(5, 6)->IsoTileTypeIndex = 20;
	Cell(7, 6)->IsoTileTypeIndex = 20;
	MapSeedRandomizer = Randomizer(13u);
	before = MapSeedRandomizer;
	Check("BuildShoresFrom: true", RMG::BuildShoresFrom(Map(), &start));
	CheckIs("BuildShoresFrom: the gap filled", Cell(6, 6)->IsoTileTypeIndex, 20);
	Check("BuildShoresFrom: the rest as it was", Cell(6, 5)->IsoTileTypeIndex == 0xFFFF
		&& Cell(6, 7)->IsoTileTypeIndex == 0xFFFF);
	Check("BuildShoresFrom: a draw a cell in each piece walk", W20r::DrewTimes(before, static_cast<int>(2 * walked)));
	Check("BuildShoresFrom: its grid freed, placement cleared", RMG::Cells == nullptr
		&& DisplayClass::Instance.CurrentBuildingType == nullptr);
	world.Reset();
	Cell(5, 6)->IsoTileTypeIndex = 20;
	Cell(7, 6)->IsoTileTypeIndex = 20;
	{
		W20r::Grid grid;
		grid(9, 9).unknown_bool_4A = false;
		Check("BuildShoresFrom: a grid given", RMG::BuildShoresFrom(Map(), &start));
		Check("BuildShoresFrom: the start's water marked", grid(5, 6).unknown_bool_49 && grid(6, 6).unknown_bool_49
			&& !grid(9, 9).unknown_bool_49);
		Check("BuildShoresFrom: records opened, the grid kept", grid(9, 9).unknown_bool_4A && RMG::Cells == grid.Records);
	}
	world.Reset();
}

// The first index MapSeed_DrawIndex(256) gives from `twin` that `accept`
// takes, and how many indexes were drawn.
template<class Accept>
int FirstDrawn(Randomizer twin, Accept accept, int * drawn = nullptr)
{
	Randomizer const saved = MapSeedRandomizer;
	MapSeedRandomizer = twin;
	int index;
	int count = 0;
	do {
		index = MapSeed_DrawIndex(256);
		++count;
	} while (!accept(index));
	MapSeedRandomizer = saved;
	if (drawn != nullptr) {
		*drawn = count;
	}
	return index;
}

bool InsideIndex(int index)
{
	return W20r::Inside(index % 16, index / 16);
}

void TestRandomGridCells(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	MapSeedRandomizer = Randomizer(21u);
	int const first = FirstDrawn(MapSeedRandomizer, InsideIndex);
	CellStruct const got = RMG::RandomGridCell();
	Check("RandomGridCell: the first record drawn with a cell", Same(got, first % 16, first / 16));
	MapSeedRandomizer = Randomizer(21u);
	CellStruct const blank = RMG::RandomBlankGridCell();
	Check("RandomBlankGridCell: all blank, the same cell", Same(blank, first % 16, first / 16));
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			Cell(x, y)->IsoTileTypeIndex = 20;
		}
	}
	CellStruct const none = RMG::RandomBlankGridCell();
	Check("RandomBlankGridCell: none blank", Same(none, 0, 0));
	world.Reset();

	// RandomZoneCell: every cell in zone 0 (MovementZones[0][0]).
	unsigned short zones[64] = {};
	unsigned short * const savedZones = Map().MovementZones[0];
	Map().MovementZones[0] = zones;
	grid(first % 16, first / 16).MapRegionIndex = 0;
	MapSeedRandomizer = Randomizer(21u);
	CellStruct const zoned = RMG::RandomZoneCell(0, -1);
	Check("RandomZoneCell: the first record drawn with a cell", Same(zoned, first % 16, first / 16));
	Check("RandomZoneCell: copied over the first record (quirk)", Same(grid(0, 0).Coords, first % 16, first / 16));
	// Another zone: (0, 0) on the 100th draw, the 100th record's copy left.
	grid(0, 0) = RMGCellDataStruct();
	MapSeedRandomizer = Randomizer(22u);
	int drawn = 0;
	Randomizer twin = MapSeedRandomizer;
	int last = 0;
	{
		Randomizer const saved = MapSeedRandomizer;
		MapSeedRandomizer = twin;
		for (int i = 0; i < 100; ++i) {
			last = MapSeed_DrawIndex(256);
		}
		MapSeedRandomizer = saved;
	}
	CellStruct const lastCell = InsideIndex(last) ? At(last % 16, last / 16) : At(0, 0);
	CellStruct const away = RMG::RandomZoneCell(7, -1);
	Check("RandomZoneCell: no cell of the zone", Same(away, 0, 0));
	Check("RandomZoneCell: the 100th record's copy kept", grid(0, 0).Coords.X == lastCell.X
		&& grid(0, 0).Coords.Y == lastCell.Y);
	static_cast<void>(drawn);
	// A region no record has: (0, 0).
	MapSeedRandomizer = Randomizer(21u);
	Check("RandomZoneCell: no record of region 5", Same(RMG::RandomZoneCell(0, 5), 0, 0));
	Map().MovementZones[0] = savedZones;
}

void TestRegrow(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	unsigned short zones[64] = {};
	unsigned short * const savedZones = Map().MovementZones[0];
	Map().MovementZones[0] = zones;
	MapRegionClass::NextIndex = 4;
	new MapRegionClass(At(6, 6)); // listed in Array
	grid(6, 6).MapRegionIndex = 4;
	RMG::RegrowZoneRegions(MovementZone::Normal, 0);
	Check("RegrowZoneRegions: one region of every cell", MapRegionClass::Array.Count == 1
		&& MapRegionClass::Array.Items[0]->ArrayIndex == 0 && MapRegionClass::NextIndex == 1);
	CheckIs("RegrowZoneRegions: its 77 cells", MapRegionClass::Array.Items[0]->NumValidCells, 77);
	Check("RegrowZoneRegions: the records joined", grid(6, 6).MapRegionIndex == 0 && grid(12, 13).MapRegionIndex == 0
		&& grid(2, 2).MapRegionIndex == -1);
	MapRegionClass::DeleteAll();
	// A zone no cell is in: no region.
	RMG::RegrowZoneRegions(MovementZone::Normal, 3);
	Check("RegrowZoneRegions: none in zone 3", MapRegionClass::Array.Count == 0 && grid(6, 6).MapRegionIndex == -1);
	Map().MovementZones[0] = savedZones;
	world.Reset();
}

void TestRegionHelpers(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;

	// Delete_Regions: the regions go, NextIndex 0, the grid as it was.
	MapRegionClass::NextIndex = 0;
	new MapRegionClass(At(6, 6));
	new MapRegionClass(At(7, 7));
	grid(6, 6).MapRegionIndex = 1;
	MapRegionClass::Delete_Regions();
	Check("Delete_Regions: none left", MapRegionClass::Array.Count == 0 && MapRegionClass::NextIndex == 0
		&& grid(6, 6).MapRegionIndex == 1);

	// Random cells of region 3 ((6, 6) and (7, 7); (7, 7) not blank).
	MapRegionClass region;
	region.ArrayIndex = 3;
	grid(6, 6).MapRegionIndex = 3;
	grid(7, 7).MapRegionIndex = 3;
	auto const ofRegion = [](int index) { return index == 6 * 16 + 6 || index == 7 * 16 + 7; };
	MapSeedRandomizer = Randomizer(31u);
	int const first = FirstDrawn(MapSeedRandomizer, ofRegion);
	CellStruct got{-1, -1};
	Check("Random_Cell: the first record of the region", region.Random_Cell(&got) == &got
		&& Same(got, first % 16, first / 16));
	Cell(7, 7)->IsoTileTypeIndex = 20;
	MapSeedRandomizer = Randomizer(31u);
	region.Random_Blank_Cell(&got);
	Check("Random_Blank_Cell: the blank one", Same(got, 6, 6));
	Cell(6, 6)->IsoTileTypeIndex = 20;
	region.Random_Blank_Cell(&got);
	Check("Random_Blank_Cell: none blank", Same(got, 0, 0));
	world.Reset();

	// Random_Inner_Cell: every cell of the map in region 3 and inside.
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			if (W20r::Inside(x, y)) {
				grid(x, y).MapRegionIndex = 3;
				grid(x, y).unknown_bool_44 = true;
			}
		}
	}
	MapSeedRandomizer = Randomizer(41u);
	int drawn = 0;
	int const inner = FirstDrawn(MapSeedRandomizer, InsideIndex, &drawn);
	region.Random_Inner_Cell(&got);
	Check("Random_Inner_Cell: the first marked record", drawn < 100 && Same(got, inner % 16, inner / 16)
		&& Same(grid(0, 0).Coords, inner % 16, inner / 16));
	grid(0, 0) = RMGCellDataStruct();
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).unknown_bool_44 = false;
		}
	}
	region.Random_Inner_Cell(&got);
	Check("Random_Inner_Cell: none marked", Same(got, 0, 0));
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).MapRegionIndex = 0;
		}
	}
	grid(0, 0) = RMGCellDataStruct();

	// Hand_Over.
	grid(6, 6).MapRegionIndex = 3;
	grid(7, 7).MapRegionIndex = 3;
	grid(6, 6).unknown_bool_4B = true;
	Cell(6, 6)->IsoTileTypeIndex = 20;
	Cell(6, 6)->SubTileIndex = 2;
	Cell(6, 6)->Level = 1;
	region.NumValidCells = 2;
	region.Hand_Over(5, 2);
	Check("Hand_Over: the records", grid(6, 6).MapRegionIndex == 5 && grid(7, 7).MapRegionIndex == 5
		&& !grid(6, 6).unknown_bool_4B && region.NumValidCells == 0);
	Check("Hand_Over: the cells", Cell(6, 6)->IsoTileTypeIndex == 0 && Cell(6, 6)->SubTileIndex == 0
		&& Cell(6, 6)->Level == 2 && Cell(7, 7)->Level == 2);
	region.ArrayIndex = 5;
	region.Hand_Over(6, -1);
	Check("Hand_Over: level -1 keeps the level", grid(6, 6).MapRegionIndex == 6 && Cell(6, 6)->Level == 2);
	region.ArrayIndex = 3;
	world.Reset();

	// Mark_Rings and Mark_Interior: region 3 the cells inside with X + Y
	// 8 or more; its border the sums 8 and 9 (a diagonal neighbour two
	// less), each further ring the next two sums.
	auto const setRegion = [&]() {
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				grid(x, y).MapRegionIndex = W20r::Inside(x, y) && x + y >= 8 ? 3 : 0;
				grid(x, y).unknown_3C = 0;
				grid(x, y).unknown_bool_44 = false;
			}
		}
	};
	auto const regionsBySum = [&](int low, int high, int value) {
		bool ok = true;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				if (W20r::Inside(x, y) && x + y >= low && x + y <= high) {
					ok = ok && grid(x, y).MapRegionIndex == value;
				}
			}
		}
		return ok;
	};
	setRegion();
	region.Mark_Rings(1, 9);
	Check("Mark_Rings: one ring, the border", regionsBySum(8, 9, 9) && regionsBySum(10, 26, 3) && grid(3, 3).MapRegionIndex == 0);
	CheckIs("Mark_Rings: one ring leaves +0x3C", grid(6, 6).unknown_3C, 0);
	setRegion();
	region.Mark_Rings(2, 9);
	Check("Mark_Rings: two rings", regionsBySum(8, 11, 9) && regionsBySum(12, 26, 3));
	Check("Mark_Rings: +0x3C cleared after", grid(6, 6).unknown_3C == -1 && grid(1, 1).unknown_3C == -1);
	setRegion();
	grid(3, 3).unknown_bool_44 = true;
	region.Mark_Interior();
	Check("Mark_Interior: the region back", regionsBySum(8, 26, 3) && grid(3, 3).MapRegionIndex == 0);
	Check("Mark_Interior: the cells eight rings in", grid(12, 12).unknown_bool_44 && grid(11, 14).unknown_bool_44
		&& grid(13, 13).unknown_bool_44 && !grid(11, 12).unknown_bool_44 && !grid(4, 4).unknown_bool_44
		&& !grid(3, 3).unknown_bool_44);
	world.Reset();

	// Give_Rect and Take_Rect.
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			grid(x, y).MapRegionIndex = 0;
		}
	}
	MapRegionClass::NextIndex = 3;
	MapRegionClass * const listed = new MapRegionClass(At(6, 6));
	listed->Level = 2;
	RectangleStruct const rect{1, 2, 3, 3};
	MapRegionClass::Give_Rect(&rect, 3);
	Check("Give_Rect: the cells inside", grid(2, 3).MapRegionIndex == 3 && Cell(2, 3)->Level == 2
		&& grid(3, 4).MapRegionIndex == 3 && Cell(1, 4)->Level == 2);
	Check("Give_Rect: not outside the generator's map nor the rectangle", grid(1, 2).MapRegionIndex == 0
		&& Cell(1, 2)->Level == 0 && Cell(4, 4)->Level == 0);
	if constexpr (Fixes::Enabled) {
		MapRegionClass::Give_Rect(&rect, 99);
		Check("Give_Rect: no such region (FIX RectRegionNone)", grid(2, 3).MapRegionIndex == 99 && Cell(2, 3)->Level == 2);
	}
	region.Level = 5;
	RectangleStruct const small{6, 6, 2, 1};
	region.Take_Rect(&small);
	Check("Take_Rect", grid(6, 6).MapRegionIndex == 3 && grid(7, 6).MapRegionIndex == 3 && Cell(6, 6)->Level == 5
		&& Cell(7, 6)->Level == 5 && Cell(6, 7)->Level == 0);
	MapRegionClass::DeleteAll();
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
	TestRandomCell();
	TestGridAndNinths(world);
	TestWaterZone(world);
	TestShoreRun(world);
	TestBuildFrom(world);
	TestRandomGridCells(world);
	TestRegrow(world);
	TestRegionHelpers(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w26a10_map: all passed\n");
	return 0;
}
