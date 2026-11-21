// VERIFIES 0x58BC30 (MapRegionClass::Array initializer)
// VERIFIES 0x58BF70 (MapRegionClass::MapRegionClass)
// VERIFIES 0x58C070 (MapRegionClass::~MapRegionClass)
// VERIFIES 0x5AC290 (MapRegionClass::~MapRegionClass, deleting)
// VERIFIES 0x58CE90 (MapRegionClass::DeleteAll)
// VERIFIES 0x58D410 (MapRegionClass::BorderCells)
// VERIFIES 0x5AD790 (DynamicVectorClass<MapRegionClass *>::RemoveItem)
// VERIFIES 0x5AD0F0 (VectorClass<double>::operator==)
// VERIFIES 0x5AD220 (VectorClass<double>::FindItemIndex)
// VERIFIES 0x5AD350 (DynamicVectorClass<double>::FindItemIndex)
// VERIFIES 0x5AC640 (VectorClass<double>::GetItem)
// VERIFIES 0x5A0700 (MapSeedClass::RegionBorder)
// VERIFIES 0x58C800 (RMG::GrowRegion)
// VERIFIES 0x58CF90 (RMG::GrowWetRegions)
// VERIFIES 0x58D010 (RMG::GrowAllRegions)
// VERIFIES 0x58E5D0 (MapRegionClass::EdgeCells)
// VERIFIES 0x58E740 (MapRegionClass::Spread)
// VERIFIES 0x58E9B0 (MapRegionClass::Flood)
// VERIFIES 0x58C6F0 (RMG::CutCost)
//
// The random-map generator's regions, wave 20a, on the wave 10a world.
// Expected values by hand from the pseudocode: the generator's map has 77
// cells (4 < X + Y <= 26, X and Y less than 4 apart; the first in record
// order is (4, 1)), so one flood over the whole flat blank map takes 77
// cells, more than the 74 that make a region of a dry area. Spread's
// counts from a small Python model of the pseudocode over the same map
// (one ring out of the 3 x 3 block: 23 cells, (8, 4) and (4, 8) outside;
// two rings: 37); EdgeCells and Flood by hand. CutCost's turn and
// distance parts from a Python model of the x87's rounding toward zero
// (Fraction arithmetic) with the draw switched off; the draw part by the
// pseudocode's two chopped products.
#include "w20r_common.h"

#include "mapseed/mapseedclass.h"
#include "runtime/fpu.h"

#include <algorithm>
#include <cstdio>

struct MapRegionTestAccess
{
	static MapRegionClass * Make(int index)
	{
		MapRegionClass * const region = new MapRegionClass();
		region->ArrayIndex = index;
		return region;
	}
};

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

struct Probe : DynamicVectorClass<CellStruct>
{
	static inline int Deaths = 0;
	~Probe() override { ++Deaths; }
};

bool Listed(MapRegionClass const * region)
{
	for (int i = 0; i < MapRegionClass::Array.Count; ++i) {
		if (MapRegionClass::Array.Items[i] == region) {
			return true;
		}
	}
	return false;
}

void AllRegions(W20r::Grid & grid, int region)
{
	for (int i = 0; i < 256; ++i) {
		grid.Records[i].MapRegionIndex = region;
		grid.Records[i].unknown_3C = -1;
	}
}

void TestArrayStart()
{
	// Before any region: the static's state (0x58BC30): empty, growth 10.
	Check("Array: empty at start", MapRegionClass::Array.Count == 0 && MapRegionClass::Array.Capacity == 0);
	CheckIs("Array: growth", MapRegionClass::Array.CapacityIncrement, 10);
	CheckIs("NextIndex: 0 at start", MapRegionClass::NextIndex, 0);
}

void TestConstructor(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	Cell(6, 6)->Level = 3;
	Cell(6, 6)->IsoTileTypeIndex = 20; // water: wet
	Cell(7, 6)->Level = -2;
	MapRegionClass::NextIndex = 5;
	MapRegionClass * const wet = new MapRegionClass(At(6, 6));
	CheckIs("ctor: ArrayIndex from NextIndex", wet->ArrayIndex, 5);
	CheckIs("ctor: NextIndex counts up", MapRegionClass::NextIndex, 6);
	CheckIs("ctor: Level", wet->Level, 3);
	Check("ctor: Wet", wet->Wet);
	Check("ctor: BaseCellCoords", wet->BaseCellCoords.X == 6 && wet->BaseCellCoords.Y == 6);
	Check("ctor: the flags", !wet->unknown_bool_1A && wet->unknown_bool_1B && !wet->unknown_24);
	Check("ctor: zeros", wet->SpareStarts == nullptr && wet->Neighbours == nullptr && wet->NumValidCells == 0
		&& wet->unknown_1C == 0 && wet->unknown_20 == 0 && wet->unknown_40 == 0 && wet->unknown_4C == 0);
	Check("ctor: Cells empty", wet->Cells.Count == 0 && wet->Cells.Capacity == 0 && wet->Cells.IsInitialized
		&& !wet->Cells.IsAllocated);
	CheckIs("ctor: Cells growth", wet->Cells.CapacityIncrement, 100000);
	Check("ctor: listed last", MapRegionClass::Array.Count == 1 && MapRegionClass::Array.Items[0] == wet);
	MapRegionClass * const dry = new MapRegionClass(At(7, 6));
	Check("ctor: a dry cell, its signed level", !dry->Wet && dry->Level == -2 && dry->ArrayIndex == 6);
	Check("ctor: appended", MapRegionClass::Array.Count == 2 && MapRegionClass::Array.Items[1] == dry);

	// The destructor deletes what the region owns and unlists it.
	Probe::Deaths = 0;
	wet->SpareStarts = new Probe;
	delete wet; // 0x5AC290 with the delete flag, 0x58C070's body
	CheckIs("dtor: the owned object deleted", Probe::Deaths, 1);
	Check("dtor: unlisted, the next moved down", MapRegionClass::Array.Count == 1
		&& MapRegionClass::Array.Items[0] == dry);
	delete dry;
	CheckIs("dtor: list empty", MapRegionClass::Array.Count, 0);
	// A region not listed leaves the list alone.
	MapRegionClass * const loose = MapRegionTestAccess::Make(9);
	MapRegionClass * const listed = new MapRegionClass(At(6, 6));
	delete loose;
	Check("dtor: an unlisted region", MapRegionClass::Array.Count == 1 && Listed(listed));
	delete listed;
	MapRegionClass::NextIndex = 0;
	world.Reset();
}

void TestDeleteAll()
{
	W20r::Grid grid;
	AllRegions(grid, 5);
	for (int i = 0; i < 256; ++i) {
		grid.Records[i].unknown_3C = 8;
	}
	MapRegionClass::NextIndex = 3;
	MapRegionClass * const a = new MapRegionClass(At(6, 6));
	MapRegionClass * const b = new MapRegionClass(At(7, 7));
	(void)b;
	Probe::Deaths = 0;
	a->SpareStarts = new Probe;
	MapRegionClass::DeleteAll();
	Check("DeleteAll: list empty", MapRegionClass::Array.Count == 0);
	CheckIs("DeleteAll: the owned object deleted", Probe::Deaths, 1);
	CheckIs("DeleteAll: NextIndex", MapRegionClass::NextIndex, 0);
	bool cleared = true;
	for (int i = 0; i < 256; ++i) {
		cleared = cleared && grid.Records[i].MapRegionIndex == -1 && grid.Records[i].unknown_3C == -1;
	}
	Check("DeleteAll: every record's region and +0x3C -1", cleared);
	// Without a grid only the regions go.
	RMG::Cells = nullptr;
	new MapRegionClass(At(6, 6));
	MapRegionClass::DeleteAll();
	Check("DeleteAll: no grid", MapRegionClass::Array.Count == 0 && MapRegionClass::NextIndex == 0);
}

void TestVectors()
{
	DynamicVectorClass<MapRegionClass *> list;
	int marks[3] = {};
	MapRegionClass * const p[3] = {reinterpret_cast<MapRegionClass *>(&marks[0]),
		reinterpret_cast<MapRegionClass *>(&marks[1]), reinterpret_cast<MapRegionClass *>(&marks[2])};
	for (MapRegionClass * item : p) {
		list.AddItem(item);
	}
	Check("RemoveItem: the middle", list.RemoveItem(1) && list.Count == 2 && list.Items[0] == p[0]
		&& list.Items[1] == p[2]);
	Check("RemoveItem: past the count", !list.RemoveItem(2) && list.Count == 2);
	Check("RemoveItem: the last", list.RemoveItem(1) && list.Count == 1 && list.Items[0] == p[0]);

	VectorClass<double> a(3);
	VectorClass<double> b(3);
	for (int i = 0; i < 3; ++i) {
		a.Items[i] = 0.5 * i;
		b.Items[i] = 0.5 * i;
	}
	Check("double ==: equal", a == b);
	b.Items[2] = 7.0;
	Check("double ==: one differs", !(a == b));
	VectorClass<double> c(2);
	c.Items[0] = 0.0;
	c.Items[1] = 0.5;
	Check("double ==: capacities differ", !(a == c));
	CheckIs("double FindItemIndex", a.FindItemIndex(1.0), 2);
	CheckIs("double FindItemIndex: none", a.FindItemIndex(3.0), -1);
	a.IsInitialized = false;
	CheckIs("double FindItemIndex: not initialized", a.FindItemIndex(1.0), 0);
	a.IsInitialized = true;
	Check("double GetItem", a.GetItem(1) == 0.5 && b.GetItem(2) == 7.0);

	DynamicVectorClass<double> d;
	d.AddItem(1.5);
	d.AddItem(2.5);
	d.Items[2] = 9.0; // room past the count
	CheckIs("dynamic double FindItemIndex", d.FindItemIndex(2.5), 1);
	CheckIs("dynamic double FindItemIndex: only the count", d.FindItemIndex(9.0), -1);
}

// A 3 x 3 block of region 7 at (5 .. 7, 5 .. 7), the rest in none.
void Block(W20r::Grid & grid)
{
	AllRegions(grid, -1);
	for (int y = 5; y <= 7; ++y) {
		for (int x = 5; x <= 7; ++x) {
			grid(x, y).MapRegionIndex = 7;
		}
	}
}

void TestBorders(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	Block(grid);
	MapRegionClass * const region = MapRegionTestAccess::Make(7);
	DynamicVectorClass<CellStruct> * const border = region->BorderCells();
	CheckIs("BorderCells: eight", border->Count, 8);
	CheckIs("BorderCells: growth", border->CapacityIncrement, 10);
	bool all = true;
	for (int y = 5; y <= 7; ++y) {
		for (int x = 5; x <= 7; ++x) {
			bool found = false;
			for (int i = 0; i < border->Count; ++i) {
				found = found || (border->Items[i].X == x && border->Items[i].Y == y);
			}
			all = all && found == !(x == 6 && y == 6);
		}
	}
	Check("BorderCells: the ring, not the centre", all);
	delete border;
	delete region;

	MapSeedClass & seed = MapSeedClass::Instance;
	int const saved[2] = {seed.unknown_180, seed.unknown_184};
	seed.unknown_180 = 2;
	seed.unknown_184 = 3;
	DynamicVectorClass<CellStruct> * const edge = seed.RegionBorder(7);
	CheckIs("RegionBorder: growth 3 * 2", edge->CapacityIncrement, 6);
	CellStruct const order[8] = {At(5, 5), At(6, 5), At(7, 5), At(5, 6), At(7, 6), At(5, 7), At(6, 7), At(7, 7)};
	bool inOrder = edge->Count == 8;
	for (int i = 0; inOrder && i < 8; ++i) {
		inOrder = edge->Items[i].X == order[i].X && edge->Items[i].Y == order[i].Y;
	}
	Check("RegionBorder: the ring in record order", inOrder);
	delete edge;
	// A product of 0: no room, nothing added.
	seed.unknown_180 = 0;
	DynamicVectorClass<CellStruct> * const none = seed.RegionBorder(7);
	Check("RegionBorder: no growth, empty", none->Count == 0 && none->CapacityIncrement == 0);
	delete none;
	seed.unknown_180 = saved[0];
	seed.unknown_184 = saved[1];
}

void TestGrow(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	// A wet area: water at (6 .. 8, 6 .. 7).
	for (int y = 6; y <= 7; ++y) {
		for (int x = 6; x <= 8; ++x) {
			Cell(x, y)->IsoTileTypeIndex = 20;
		}
	}
	{
		W20r::Grid grid;
		AllRegions(grid, -1);
		MapRegionClass::NextIndex = 2;
		MapRegionClass * const region = RMG::GrowRegion(Cell(6, 6));
		Check("GrowRegion: a wet area makes a region", region != nullptr && MapRegionClass::Array.Count == 1);
		if (region != nullptr) {
			Check("GrowRegion: its fields", region->ArrayIndex == 2 && region->Level == 0 && region->Wet
				&& region->NumValidCells == 6 && region->BaseCellCoords.X == 6 && region->BaseCellCoords.Y == 6);
		}
		bool water = true;
		for (int y = 6; y <= 7; ++y) {
			for (int x = 6; x <= 8; ++x) {
				water = water && grid(x, y).MapRegionIndex == 2 && grid(x, y).unknown_3C == 2;
			}
		}
		Check("GrowRegion: the water's records", water);
		Check("GrowRegion: a dry neighbour looked at, not taken", grid(5, 5).unknown_3C == 2
			&& grid(5, 5).MapRegionIndex == -1);
		Check("GrowRegion: a far cell untouched", grid(12, 12).unknown_3C == -1 && grid(12, 12).MapRegionIndex == -1);

		// GrowWetRegions on a fresh grid: the water once, nothing dry.
		MapRegionClass::DeleteAll();
		AllRegions(grid, -1);
		RMG::GrowWetRegions();
		Check("GrowWetRegions: one region, the water", MapRegionClass::Array.Count == 1
			&& MapRegionClass::Array.Items[0]->NumValidCells == 6 && MapRegionClass::Array.Items[0]->ArrayIndex == 0);
		Check("GrowWetRegions: dry cells in none", grid(4, 1).MapRegionIndex == -1 && grid(10, 10).MapRegionIndex == -1);
		MapRegionClass::DeleteAll();
	}
	world.Reset();

	// The whole flat dry map: 77 cells, one region from (4, 1).
	{
		W20r::Grid grid;
		AllRegions(grid, -1);
		RMG::GrowAllRegions(true);
		Check("GrowAllRegions: one region", MapRegionClass::Array.Count == 1);
		if (MapRegionClass::Array.Count == 1) {
			MapRegionClass const * const region = MapRegionClass::Array.Items[0];
			Check("GrowAllRegions: from (4, 1), 77 cells, flagged", region->BaseCellCoords.X == 4
				&& region->BaseCellCoords.Y == 1 && region->NumValidCells == 77 && region->unknown_bool_1A
				&& !region->Wet);
		}
		Check("GrowAllRegions: the cells' records", grid(10, 10).MapRegionIndex == 0 && grid(0, 0).MapRegionIndex == -1);
		MapRegionClass::DeleteAll();
	}

	// A small dry area (two cells at level 2) of a later region goes to
	// the region of the cell west of the start.
	{
		W20r::Grid grid;
		AllRegions(grid, -1);
		Cell(10, 10)->Level = 2;
		Cell(11, 10)->Level = 2;
		Cell(10, 10)->IsoTileTypeIndex = 150;
		grid(9, 10).MapRegionIndex = 1;
		Cell(9, 10)->Level = 0;
		MapRegionClass::NextIndex = 3;
		MapRegionClass * const none = RMG::GrowRegion(Cell(10, 10));
		Check("GrowRegion: a small dry area makes none", none == nullptr && MapRegionClass::Array.Count == 0
			&& MapRegionClass::NextIndex == 3);
		Check("GrowRegion: merged into region 1", grid(10, 10).MapRegionIndex == 1 && grid(11, 10).MapRegionIndex == 1
			&& !grid(10, 10).unknown_bool_4B);
		Check("GrowRegion: the merged cells without a tile, level 0", Cell(10, 10)->IsoTileTypeIndex == 0
			&& Cell(10, 10)->Level == 0 && Cell(11, 10)->IsoTileTypeIndex == 0 && Cell(11, 10)->Level == 0
			&& Cell(11, 10)->SubTileIndex == 0);
	}
	world.Reset();

	// The same area as region 0: a random border cell's dry neighbour at
	// another level sends the area back to no region (one draw).
	{
		W20r::Grid grid;
		AllRegions(grid, -1);
		Cell(10, 10)->Level = 2;
		Cell(11, 10)->Level = 2;
		MapSeedClass & seed = MapSeedClass::Instance;
		int const saved[2] = {seed.unknown_180, seed.unknown_184};
		seed.unknown_180 = 1;
		seed.unknown_184 = 4;
		MapRegionClass::NextIndex = 0;
		MapSeedRandomizer = Randomizer(77u);
		Randomizer const before = MapSeedRandomizer;
		MapRegionClass * const none = RMG::GrowRegion(Cell(10, 10));
		Check("GrowRegion 0: none made", none == nullptr && MapRegionClass::Array.Count == 0);
		Check("GrowRegion 0: back to no region", grid(10, 10).MapRegionIndex == -1 && grid(11, 10).MapRegionIndex == -1);
		Check("GrowRegion 0: level 0, no tile", Cell(10, 10)->Level == 0 && Cell(11, 10)->Level == 0
			&& Cell(10, 10)->IsoTileTypeIndex == 0);
		Check("GrowRegion 0: one draw", W20r::DrewTimes(before, 1));
		seed.unknown_180 = saved[0];
		seed.unknown_184 = saved[1];
	}
	MapRegionClass::NextIndex = 0;
	world.Reset();
}

// The region's own edge cells, from its last cell to its first.
void TestEdgeCells(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	Block(grid);
	MapRegionClass * const region = MapRegionTestAccess::Make(7);
	for (int y = 5; y <= 7; ++y) {
		for (int x = 5; x <= 7; ++x) {
			region->Cells.AddItem(At(x, y));
		}
	}
	region->NumValidCells = 30;
	DynamicVectorClass<CellStruct> * const edge = region->EdgeCells();
	CheckIs("EdgeCells: growth NumValidCells / 2", edge->CapacityIncrement, 15);
	CellStruct const order[8] = {At(7, 7), At(6, 7), At(5, 7), At(7, 6), At(5, 6), At(7, 5), At(6, 5), At(5, 5)};
	bool inOrder = edge->Count == 8;
	for (int i = 0; inOrder && i < 8; ++i) {
		inOrder = edge->Items[i].X == order[i].X && edge->Items[i].Y == order[i].Y;
	}
	Check("EdgeCells: the ring, last cell first", inOrder);
	delete edge;
	region->NumValidCells = 4;
	DynamicVectorClass<CellStruct> * const small = region->EdgeCells();
	CheckIs("EdgeCells: growth at least 10", small->CapacityIncrement, 10);
	delete small;
	delete region;
}

int CountRegion(W20r::Grid & grid, int region)
{
	int count = 0;
	for (int i = 0; i < 256; ++i) {
		count += grid.Records[i].MapRegionIndex == region ? 1 : 0;
	}
	return count;
}

void TestSpread(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	MapRegionClass * const region = MapRegionTestAccess::Make(7);
	region->Level = 0;
	Block(grid);
	Check("Spread: one ring", region->Spread(1));
	CheckIs("Spread: one ring, 23 cells", CountRegion(grid, 7), 23);
	Check("Spread: not outside the map", grid(8, 4).MapRegionIndex == -1 && grid(4, 8).MapRegionIndex == -1
		&& grid(3, 6).MapRegionIndex == -1);
	Block(grid);
	Check("Spread: two rings", region->Spread(2));
	CheckIs("Spread: two rings, 37 cells", CountRegion(grid, 7), 37);
	Block(grid);
	Check("Spread: no steps", region->Spread(0) && CountRegion(grid, 7) == 9);

	// Another region at the region's level ends it.
	Block(grid);
	grid(6, 4).MapRegionIndex = 3;
	Check("Spread: another region in the way", !region->Spread(1));
	// At another level it is passed over.
	Block(grid);
	grid(6, 4).MapRegionIndex = 3;
	Cell(6, 4)->Level = 1;
	Check("Spread: another level passed over", region->Spread(1) && grid(6, 4).MapRegionIndex == 3
		&& CountRegion(grid, 7) == 22);
	Cell(6, 4)->Level = 0;
	// A water cell in no region at the level ends it too.
	Block(grid);
	Cell(8, 6)->IsoTileTypeIndex = 20;
	Check("Spread: water in the way", !region->Spread(1));
	Cell(8, 6)->IsoTileTypeIndex = 0;
	// A green cell joins.
	Block(grid);
	Cell(8, 6)->IsoTileTypeIndex = 200;
	Check("Spread: green joins", region->Spread(1) && grid(8, 6).MapRegionIndex == 7);
	Cell(8, 6)->IsoTileTypeIndex = 0;
	delete region;
}

void TestFlood(W10a::World & world)
{
	world.Reset();
	W20r::Grid grid;
	Block(grid);
	for (CellStruct const cell : {At(8, 6), At(9, 6), At(9, 7), At(10, 7), At(11, 9), At(8, 7), At(4, 8)}) {
		grid(cell.X, cell.Y).unknown_bool_4B = true;
	}
	grid(8, 7).MapRegionIndex = 2;
	MapRegionClass * const region = MapRegionTestAccess::Make(7);
	Check("Flood: true", region->Flood());
	Check("Flood: the flagged path joins", grid(8, 6).MapRegionIndex == 7 && grid(9, 6).MapRegionIndex == 7
		&& grid(9, 7).MapRegionIndex == 7 && grid(10, 7).MapRegionIndex == 7);
	Check("Flood: not cut off, outside or taken", grid(11, 9).MapRegionIndex == -1 && grid(4, 8).MapRegionIndex == -1
		&& grid(8, 7).MapRegionIndex == 2);
	CheckIs("Flood: 13 cells", CountRegion(grid, 7), 13);
	delete region;
}

void TestCutCost()
{
	CellStruct const from = At(5, 5);
	CellStruct const west = At(4, 5);
	CellStruct const down = At(5, 8);
	// The draw switched off (Random() 0): the turn and distance alone.
	MapSeedRandomizer.Disabled = true;
	Check("CutCost: the same cell, on heading", RMG::CutCost(&from, &from, 1.5707963267948966) == 0.0);
	// One cell west, heading 0: the direction pi, distance 1.
	Check("CutCost: west", RMG::CutCost(&from, &west, 0.0) == 0x1.3731618ccbb6bp+2);
	// Three cells down (dX 0: pi / 2), heading -7: folded once by 2 pi.
	Check("CutCost: folded by 2 pi", RMG::CutCost(&from, &down, -7.0) == 0x1.f0d241c003423p+1);
	// Heading -3: over pi, taken from 2 pi.
	Check("CutCost: the short way round", RMG::CutCost(&from, &down, -3.0) == 0x1.8260f1732ff0fp+1);
	MapSeedRandomizer.Disabled = false;
	// With a draw: one raw draw scaled by 2.3283064370807974e-10 (about
	// 1 / (2^32 - 1), not 2^-32) and 2.5, each product chopped.
	Randomizer twin = MapSeedRandomizer;
	double const draw = static_cast<double>(static_cast<unsigned>(twin.Random()));
	double const jitter = FPU::Chop_Multiply(FPU::Chop_Multiply(draw, 2.3283064370807974e-10), 2.5);
	Randomizer const before = MapSeedRandomizer;
	Check("CutCost: the draw", RMG::CutCost(&from, &from, 1.5707963267948966) == jitter);
	Check("CutCost: one draw", W20r::DrewTimes(before, 1));
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	TestArrayStart();
	static W10a::World world;
	TestConstructor(world);
	TestDeleteAll();
	TestVectors();
	TestBorders(world);
	TestGrow(world);
	TestEdgeCells(world);
	TestSpread(world);
	TestFlood(world);
	TestCutCost();
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w20r_regions: all passed\n");
	return 0;
}
