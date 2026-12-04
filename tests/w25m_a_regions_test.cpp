// VERIFIES 0x58C2D0 (MapRegionClass::Count_Cells)
// VERIFIES 0x58D5A0 (MapRegionClass::Raise_Cells)
// VERIFIES 0x59C530 (MapSeedClass::Clear_Shore_Tiles)
// VERIFIES 0x59C540
// VERIFIES 0x5A1270 (RMG::Clear_Unknown_3C_Of_Map)
// VERIFIES 0x5A12D0 (RMG::Raise_Cells_Outside)
// VERIFIES 0x59E640 (RMG::Set_Region_Level)
// VERIFIES 0x59E6C0 (RMG::Raise_Region)
// VERIFIES 0x59C800 (MapSeedClass::Green_Ring)
// VERIFIES 0x59C880 (MapSeedClass::Take_Back)
//
// The generator's region code found between the functions (wave 25b,
// middle range), on the wave 20a random-map fixture (tests/w20r_common.h:
// the W10a world, a grid of 16 records a row whose map cells carry their
// positions). Expected values by hand from the disassembly.
#include "w20r_common.h"

#include "cell/cellclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mapclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgcells.h"

#include <cstdio>
#include <new>

using namespace W20r;
using W10a::failures;

namespace {

void TestCount()
{
	Grid grid;
	MapRegionClass region;
	region.ArrayIndex = 7;
	region.NumValidCells = 99;
	// Three map records in region 7, and one at (0, 0) (outside: not
	// counted), one in another region.
	grid(5, 5).MapRegionIndex = 7;
	grid(6, 5).MapRegionIndex = 7;
	grid(8, 9).MapRegionIndex = 7;
	grid(0, 0).MapRegionIndex = 7;
	grid(7, 7).MapRegionIndex = 3;
	region.Count_Cells();
	Check("count cells: the region's records off (0, 0)", region.NumValidCells == 3);
	region.ArrayIndex = 5;
	region.Count_Cells();
	Check("count cells: none", region.NumValidCells == 0);
	grid(0, 0).MapRegionIndex = 0;
}

void TestRaise()
{
	Grid grid;
	MapRegionClass region;
	region.ArrayIndex = 2;
	// Cells of the generator's map (4 < X + Y <= 26, X and Y less than 4
	// apart): the iterator walks only those.
	grid(5, 5).MapRegionIndex = 2;
	grid(7, 5).MapRegionIndex = 2;
	grid(6, 6).MapRegionIndex = 1;
	CellClass * const a = Cell(5, 5);
	CellClass * const b = Cell(7, 5);
	CellClass * const c = Cell(6, 6);
	a->Level = 1;
	b->Level = 127;
	c->Level = 4;
	region.Raise_Cells(3);
	Check("raise cells: the region's cells up", a->Level == 4 && c->Level == 4);
	Check("raise cells: a byte add wraps", b->Level == static_cast<char>(130));
	region.Raise_Cells(static_cast<char>(-4));
	Check("raise cells: down again", a->Level == 0 && c->Level == 4);
	a->Level = 0;
	b->Level = 0;
	c->Level = 0;
	// Without a grid every cell's region is -1: a region numbered -1
	// takes them all.
	RMG::Cells = nullptr;
	region.ArrayIndex = -1;
	region.Raise_Cells(1);
	Check("raise cells: no grid, region -1, every cell", a->Level == 1 && c->Level == 1);
	region.Raise_Cells(static_cast<char>(-1));
	RMG::Cells = grid.Records;
}

void TestShores()
{
	Grid grid;
	int const shore = IsometricTileTypeClass::ShorePieces;
	IsometricTileTypeClass::ShorePieces = 500;
	CellClass * const a = Cell(5, 5);
	CellClass * const b = Cell(7, 5);
	CellClass * const c = Cell(6, 6);
	int const tiles[3] = {a->IsoTileTypeIndex, b->IsoTileTypeIndex, c->IsoTileTypeIndex};
	a->IsoTileTypeIndex = 503;
	a->SubTileIndex = 2;
	b->IsoTileTypeIndex = 500;
	b->SubTileIndex = 1;
	c->IsoTileTypeIndex = 542; // one past the 42
	c->SubTileIndex = 3;
	MapSeedClass::Clear_Shore_Tiles();
	Check("clear shores: shore pieces to tile 0, cell 0", a->IsoTileTypeIndex == 0 && a->SubTileIndex == 0
		&& b->IsoTileTypeIndex == 0 && b->SubTileIndex == 0);
	Check("clear shores: past the pieces, kept", c->IsoTileTypeIndex == 542 && c->SubTileIndex == 3);
	a->IsoTileTypeIndex = tiles[0];
	b->IsoTileTypeIndex = tiles[1];
	c->IsoTileTypeIndex = tiles[2];
	a->SubTileIndex = 0;
	b->SubTileIndex = 0;
	c->SubTileIndex = 0;
	IsometricTileTypeClass::ShorePieces = shore;
}

void TestMapWide()
{
	Grid grid;
	// +0x3C cleared for the map's cells only: (5, 5) is one, (0, 0) not.
	grid(5, 5).unknown_3C = 9;
	grid(0, 0).unknown_3C = 9;
	RMG::Clear_Unknown_3C_Of_Map();
	Check("clear +0x3C: the map's cells", grid(5, 5).unknown_3C == 0 && grid(0, 0).unknown_3C == 9);
	grid(0, 0).unknown_3C = 0;

	// Raised outside region 2: (6, 6) in region 1 goes up, (5, 5) in 2 not.
	grid(5, 5).MapRegionIndex = 2;
	grid(6, 6).MapRegionIndex = 1;
	CellClass * const in = Cell(5, 5);
	CellClass * const out = Cell(6, 6);
	CellClass * const other = Cell(7, 5);
	char const levels[3] = {in->Level, out->Level, other->Level};
	int const region = grid(7, 5).MapRegionIndex;
	RMG::Raise_Cells_Outside(2, 2);
	Check("raise outside: the region kept", in->Level == levels[0]);
	Check("raise outside: the others up", out->Level == static_cast<char>(levels[1] + 2)
		&& (region == 2 || other->Level == static_cast<char>(levels[2] + 2)));
	RMG::Raise_Cells_Outside(static_cast<char>(-2), 2);
	Check("raise outside: down again", out->Level == levels[1] && in->Level == levels[0]);
	// Without a grid every region is -1: region -1 keeps them all.
	RMGCellDataStruct * const records = RMG::Cells;
	RMG::Cells = nullptr;
	RMG::Raise_Cells_Outside(5, -1);
	Check("raise outside: no grid, region -1, none", in->Level == levels[0] && out->Level == levels[1]);
	RMG::Cells = records;

	// Region 2's cells set to a level, then raised; the others kept.
	RMG::Set_Region_Level(2, 6);
	Check("set region level: the region's cells", in->Level == 6 && out->Level == levels[1]);
	RMG::Raise_Region(2, 3);
	Check("raise region: the region's cells", in->Level == 9 && out->Level == levels[1]);
	RMG::Raise_Region(1, static_cast<char>(-1));
	Check("raise region: another region", out->Level == static_cast<char>(levels[1] - 1) && in->Level == 9);
	in->Level = levels[0];
	out->Level = levels[1];
	grid(5, 5).MapRegionIndex = -1;
	grid(6, 6).MapRegionIndex = -1;
}

void TestWater()
{
	Grid grid;
	CellClass * const a = Cell(5, 5);
	CellClass * const b = Cell(7, 5);
	CellClass * const c = Cell(6, 6);
	CellClass * const d = Cell(6, 5);
	int const tiles[4] = {a->IsoTileTypeIndex, b->IsoTileTypeIndex, c->IsoTileTypeIndex, d->IsoTileTypeIndex};
	char const levels[4] = {a->Level, b->Level, c->Level, d->Level};
	int const green = IsometricTileTypeClass::GreenTile;
	IsometricTileTypeClass::GreenTile = 3000;
	grid(5, 5).MapRegionIndex = 2;
	grid(7, 5).MapRegionIndex = 2;
	grid(6, 6).MapRegionIndex = 2;
	grid(6, 5).MapRegionIndex = 1;
	a->IsoTileTypeIndex = 0;
	b->IsoTileTypeIndex = 0xFFFF;
	c->IsoTileTypeIndex = 7;
	d->IsoTileTypeIndex = 0;
	Check("green ring: true", MapSeedClass::Green_Ring(2));
	Check("green ring: the region's blank cells", a->IsoTileTypeIndex == 3000 && b->IsoTileTypeIndex == 3000);
	Check("green ring: a tiled cell and another region kept", c->IsoTileTypeIndex == 7 && d->IsoTileTypeIndex == 0);

	alignas(MapSeedClass) unsigned char storage[sizeof(MapSeedClass)];
	MapSeedClass * const seed = new (storage) MapSeedClass();
	seed->Level = 0x105; // its low byte, 5
	grid(5, 5).unknown_bool_4B = true;
	a->SubTileIndex = 3;
	seed->Take_Back(2, 9, -1, 77);
	Check("take back: the records", grid(5, 5).MapRegionIndex == 9 && !grid(5, 5).unknown_bool_4B
		&& grid(7, 5).MapRegionIndex == 9 && grid(6, 6).MapRegionIndex == 9 && grid(6, 5).MapRegionIndex == 1);
	Check("take back: the cells, at Level", a->IsoTileTypeIndex == 77 && a->SubTileIndex == 0 && a->Level == 5
		&& c->IsoTileTypeIndex == 77 && c->Level == 5);
	Check("take back: another region kept", d->IsoTileTypeIndex == 0 && d->Level == levels[3]);
	seed->Take_Back(1, 0, 2, 0);
	Check("take back: a level given", d->IsoTileTypeIndex == 0 && d->Level == 2 && grid(6, 5).MapRegionIndex == 0);
	seed->~MapSeedClass();

	CellClass * const cells[4] = {a, b, c, d};
	for (int i = 0; i < 4; ++i) {
		cells[i]->IsoTileTypeIndex = tiles[i];
		cells[i]->Level = levels[i];
		cells[i]->SubTileIndex = 0;
	}
	grid(5, 5).MapRegionIndex = -1;
	grid(7, 5).MapRegionIndex = -1;
	grid(6, 6).MapRegionIndex = -1;
	grid(6, 5).MapRegionIndex = -1;
	IsometricTileTypeClass::GreenTile = green;
}

} // namespace

int main()
{
	static W10a::World world;
	TestCount();
	TestRaise();
	TestShores();
	TestMapWide();
	TestWater();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
