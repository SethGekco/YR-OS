// VERIFIES 0x58BDC0 (RMGCellDataStruct::RMGCellDataStruct)
// VERIFIES 0x5AC230 (RMG::IsInsideMap)
// VERIFIES 0x58C2A0 (RMG::CellAt(CellStruct const &))
// VERIFIES 0x58C2C0 (RMG::CellAt(int))
// VERIFIES 0x58D070 (RMG::SetRegion)
// VERIFIES 0x58D0A0 (RMG::Region)
// VERIFIES 0x5A0090 (RMG::SetRegion2)
// VERIFIES 0x5A00C0 (RMG::Region2)
// VERIFIES 0x58BC20 (RMG::ClearStarts)
// VERIFIES 0x58B7D0 (RMG::CountStarts)
// VERIFIES 0x58BB00 (RMG::StartTile)
// VERIFIES 0x5943E0 (RMG::FindRegion)
// VERIFIES 0x5A6C10 (RMG::PlaceTile)
// VERIFIES 0x588C40 (CellStruct::operator+=)
// VERIFIES 0x594010 (MapRegionClass::CanTakeRect)
// VERIFIES 0x5A7250 (RMG::CanPaveRect)
//
// The random-map generator's grid helpers, wave 17b (middle range), on the
// wave 10a world (16 x 16 cells). Expected values by hand from the
// pseudocode: the generator's map is MapWidth 4, MapLimit 26 (the cells
// with 4 < X + Y <= 26 and X, Y less than 4 apart), its grid 16 records a
// row.
#include "w10a_world.h"

#include "astar/astarclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "mapseed/mapregionclass.h"
#include "mapseed/rmgcells.h"
#include "runtime/structures.h"

#include <cstring>
#include <new>

namespace {

using W10a::Check;
using W10a::CheckIs;

CellStruct At(int x, int y)
{
	return CellStruct{static_cast<short>(x), static_cast<short>(y)};
}

void TestRecord()
{
	alignas(RMGCellDataStruct) unsigned char block[sizeof(RMGCellDataStruct)];
	std::memset(block, 0xAB, sizeof(block));
	RMGCellDataStruct * const record = new (block) RMGCellDataStruct();
	bool zero = record->Coords.X == 0 && record->Coords.Y == 0 && record->MapRegionIndex == 0
		&& record->unknown_3C == 0;
	for (double value : {record->unknown_08, record->unknown_10, record->unknown_18, record->unknown_20,
		     record->unknown_28, record->unknown_30}) {
		zero = zero && value == 0.0;
	}
	Check("record: zeroed", zero);
	Check("record: +0x40 is -1, +0x4A true", record->unknown_40 == -1 && record->unknown_bool_4A
		&& !record->unknown_bool_44 && !record->unknown_bool_45 && !record->unknown_bool_46
		&& !record->unknown_bool_47 && !record->unknown_bool_48 && !record->unknown_bool_49
		&& !record->unknown_bool_4B);
	unsigned untouched04 = 0;
	unsigned untouched4C = 0;
	std::memcpy(&untouched04, block + 0x04, 4);
	std::memcpy(&untouched4C, block + 0x4C, 4);
	Check("record: +0x04 and +0x4C not written", untouched04 == 0xABABABABu && untouched4C == 0xABABABABu);
}

void TestGrid()
{
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	Check("IsInsideMap: (5, 5)", RMG::IsInsideMap(At(5, 5)));
	Check("IsInsideMap: (3, 2)", RMG::IsInsideMap(At(3, 2)));
	Check("IsInsideMap: (2, 2), X + Y not above the width", !RMG::IsInsideMap(At(2, 2)));
	Check("IsInsideMap: (8, 4), X - Y not below", !RMG::IsInsideMap(At(8, 4)));
	Check("IsInsideMap: (4, 8), Y - X not below", !RMG::IsInsideMap(At(4, 8)));
	Check("IsInsideMap: (13, 13), at the limit", RMG::IsInsideMap(At(13, 13)));
	Check("IsInsideMap: (14, 13), past the limit", !RMG::IsInsideMap(At(14, 13)));
	Check("IsInsideMap: negative words", !RMG::IsInsideMap(At(-1, 6)) && RMG::IsInsideMap(At(2, 5)));

	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 16;
	// Without a grid: no write, -1.
	RMG::Cells = nullptr;
	CellStruct const probe = At(3, 4);
	RMG::SetRegion(probe, 5);
	RMG::SetRegion2(&probe, 5);
	Check("Region: no grid", RMG::Region(probe) == -1 && RMG::Region2(&probe) == -1);

	RMGCellDataStruct * const grid = new RMGCellDataStruct[16 * 16];
	RMG::Cells = grid;
	Check("CellAt(cell): Y * 16 + X", RMG::CellAt(At(3, 4)) == grid + 67 && RMG::CellAt(At(0, 0)) == grid);
	Check("CellAt(index)", RMG::CellAt(67) == grid + 67 && RMG::CellAt(0) == grid);
	RMG::SetRegion(At(3, 4), 5);
	CellStruct const other = At(4, 3);
	RMG::SetRegion2(&other, 9);
	Check("SetRegion", grid[67].MapRegionIndex == 5 && grid[52].MapRegionIndex == 9);
	Check("Region", RMG::Region(At(3, 4)) == 5 && RMG::Region(At(4, 3)) == 9 && RMG::Region(At(1, 1)) == 0);
	Check("Region2", RMG::Region2(&other) == 9);
	// A larger dimension spreads the rows.
	AStarClass::MapCellDimension = 20;
	Check("CellAt: the dimension", RMG::CellAt(At(3, 4)) == grid + 83);
	AStarClass::MapCellDimension = 16;

	// The start positions.
	RMG::StartCount = 2;
	RMG::StartTiles[0][0] = 7;
	RMG::StartTiles[0][1] = 8;
	RMG::StartTiles[1][0] = -3;
	RMG::StartTiles[1][1] = 12;
	RMG::StartTiles[2][0] = 99;
	Point2D tile{55, 66};
	RMG::StartTile(&tile, 1);
	Check("StartTile: the second", tile.X == -3 && tile.Y == 12);
	RMG::StartTile(&tile, 0);
	Check("StartTile: the first", tile.X == 7 && tile.Y == 8);
	tile = Point2D{55, 66};
	RMG::StartTile(&tile, 2);
	Check("StartTile: past the count", tile.X == 0 && tile.Y == 0);
	tile = Point2D{55, 66};
	RMG::StartTile(&tile, -1);
	Check("StartTile: negative", tile.X == 0 && tile.Y == 0);
	Check("CountStarts", RMG::CountStarts() == 2);
	RMG::ClearStarts();
	Check("ClearStarts", RMG::CountStarts() == 0 && RMG::StartCount == 0);
	RMG::StartTile(&tile, 0);
	Check("StartTile: none after clearing", tile.X == 0 && tile.Y == 0);

	// The regions.
	MapRegionClass first;
	first.ArrayIndex = 4;
	MapRegionClass second;
	second.ArrayIndex = 2;
	MapRegionClass third;
	third.ArrayIndex = 2;
	MapRegionClass::Array.AddItem(&first);
	MapRegionClass::Array.AddItem(&second);
	MapRegionClass::Array.AddItem(&third);
	Check("FindRegion: by ArrayIndex, the first", RMG::FindRegion(2) == &second && RMG::FindRegion(4) == &first);
	Check("FindRegion: none", RMG::FindRegion(3) == nullptr);
	MapRegionClass::Array.Count = 0;
	Check("FindRegion: empty list", RMG::FindRegion(4) == nullptr);
	MapRegionClass::Array.Clear();

	RMG::Cells = nullptr;
	delete[] grid;
	AStarClass::MapCellDimension = dimension;
}

void TestPlaceTile(W10a::World & world)
{
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 16;
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	RMGCellDataStruct * const grid = new RMGCellDataStruct[16 * 16];
	RMG::Cells = grid;

	// A tile of 2 x 2 cells whose third cell has no picture.
	W10a::TileFile file{4};
	file.Header.CellsAcross = 2;
	file.Header.CellsDown = 2;
	file.Cells[2] = nullptr;
	file.Images[0].unknown_28 = 2;
	file.Images[0].RampKind = 3;
	file.Images[1].unknown_28 = 5;
	file.Images[1].RampKind = 0;
	file.Images[3].unknown_28 = 1;
	file.Images[3].RampKind = 7;
	IsometricTileTypeClass tiles[2];
	tiles[1].ArrayIndex = 7;
	tiles[1].CellsAcross = 2;
	tiles[1].CellsDown = 2;
	tiles[1].Image = file.AsImage();
	tiles[0].CellsAcross = 2;
	tiles[0].CellsDown = 2;
	IsometricTileTypeClass * items[2] = {&tiles[0], &tiles[1]};
	W10a::LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 2);

	MapClass & map = MapClass::Instance;
	RMG::PlaceTile(1, At(5, 4), 9, 6);
	CellClass * const c0 = map.GetCellAt(At(5, 4));
	CellClass * const c1 = map.GetCellAt(At(6, 4));
	CellClass * const c2 = map.GetCellAt(At(5, 5));
	CellClass * const c3 = map.GetCellAt(At(6, 5));
	Check("PlaceTile: cell 0", c0->IsoTileTypeIndex == 7 && c0->SubTileIndex == 0 && c0->Level == 4
		&& c0->SlopeIndex == 3);
	Check("PlaceTile: cell 1", c1->IsoTileTypeIndex == 7 && c1->SubTileIndex == 1 && c1->Level == 7
		&& c1->SlopeIndex == 0);
	Check("PlaceTile: cell 2 has no picture", c2->IsoTileTypeIndex == 0xFFFF && c2->Level == 0);
	Check("PlaceTile: cell 3", c3->IsoTileTypeIndex == 7 && c3->SubTileIndex == 3 && c3->Level == 3
		&& c3->SlopeIndex == 7);
	Check("PlaceTile: the records' region", grid[4 * 16 + 5].MapRegionIndex == 9
		&& grid[4 * 16 + 6].MapRegionIndex == 9 && grid[5 * 16 + 5].MapRegionIndex == 0
		&& grid[5 * 16 + 6].MapRegionIndex == 9);

	// Level -1 keeps the cells' levels; partly outside the map only the
	// cell inside is laid ((1, 2), (2, 2) and (1, 3) have X + Y at most 4).
	world.Reset();
	RMG::PlaceTile(1, At(1, 2), 3, -1);
	CellClass * const inside = map.GetCellAt(At(2, 3));
	Check("PlaceTile: the cell inside", inside->IsoTileTypeIndex == 7 && inside->SubTileIndex == 3
		&& inside->Level == 0 && inside->SlopeIndex == 7 && grid[3 * 16 + 2].MapRegionIndex == 3);
	Check("PlaceTile: the cells outside", map.GetCellAt(At(1, 2))->IsoTileTypeIndex == 0xFFFF
		&& map.GetCellAt(At(2, 2))->IsoTileTypeIndex == 0xFFFF && grid[2 * 16 + 1].MapRegionIndex == 0);

	// Without a grid the cells are laid all the same.
	world.Reset();
	RMG::Cells = nullptr;
	RMG::PlaceTile(1, At(5, 4), 9, 6);
	Check("PlaceTile: no grid", map.GetCellAt(At(5, 4))->IsoTileTypeIndex == 7);

	// Without a tile file nothing happens.
	world.Reset();
	RMG::PlaceTile(0, At(5, 4), 9, 6);
	Check("PlaceTile: no file", map.GetCellAt(At(5, 4))->IsoTileTypeIndex == 0xFFFF);

	tiles[1].Image = nullptr;
	world.Reset();
	delete[] grid;
	AStarClass::MapCellDimension = dimension;
}

void TestCellAdd()
{
	CellStruct cell = At(3, -4);
	CellStruct & result = (cell += At(10, 2));
	Check("operator+=: the sum", cell.X == 13 && cell.Y == -2 && &result == &cell);
	cell = At(0x7FFF, -0x8000);
	cell += At(1, -1);
	Check("operator+=: 16-bit wrap", cell.X == -0x8000 && cell.Y == 0x7FFF);
}

// The world's usable area (MapRect width 4, VisibleRect -10, -2, 30, 30;
// every cell at level 0 and flat): 0 < X + Y <= 62, X - Y < 36, Y - X < 24.
// Every world cell is blank (tile 0xFFFF).
void TestCanTakeRect(W10a::World & world)
{
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 16;
	RMGCellDataStruct * const grid = new RMGCellDataStruct[16 * 16];
	RMG::Cells = grid;
	MapRegionClass region;
	region.ArrayIndex = 3;
	auto setRegion = [&](int x, int y, int value) { grid[y * 16 + x].MapRegionIndex = value; };
	for (int y = 2; y < 4; ++y) {
		for (int x = 2; x < 5; ++x) {
			setRegion(x, y, 3);
		}
	}
	RectangleStruct rect{2, 2, 3, 2};
	Check("CanTakeRect: all the region's", region.CanTakeRect(&rect, -9));
	setRegion(4, 3, 7);
	Check("CanTakeRect: the other region counts", region.CanTakeRect(&rect, 7));
	Check("CanTakeRect: a third region", !region.CanTakeRect(&rect, 5));
	setRegion(4, 3, 3);
	// Only the rectangle's cells are looked at.
	setRegion(5, 3, 9);
	setRegion(2, 4, 9);
	Check("CanTakeRect: the cells around", region.CanTakeRect(&rect, -9));

	// A tile in the way; tile 0 counts as none.
	MapClass & map = MapClass::Instance;
	map.GetCellAt(At(3, 3))->IsoTileTypeIndex = 12;
	Check("CanTakeRect: a tile", !region.CanTakeRect(&rect, -9));
	map.GetCellAt(At(3, 3))->IsoTileTypeIndex = 0;
	Check("CanTakeRect: tile 0", region.CanTakeRect(&rect, -9));
	world.Reset();

	// A corner outside the usable area: (0, 0) (X + Y not above 0); the
	// bottom left (0, 30) (Y - X not below 24). The cells are not looked
	// at.
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			setRegion(x, y, 3);
		}
	}
	RectangleStruct corner{0, 0, 2, 2};
	Check("CanTakeRect: the top left outside", !region.CanTakeRect(&corner, -9));
	corner = RectangleStruct{1, 0, 2, 2};
	Check("CanTakeRect: (1, 0) inside", region.CanTakeRect(&corner, -9));
	RectangleStruct tall{0, 1, 1, 30};
	Check("CanTakeRect: the bottom left outside", !region.CanTakeRect(&tall, -9));
	// An empty rectangle: its corners are tested (X - 1, Y - 1 for the far
	// ones) and no cell.
	RectangleStruct empty{3, 3, 0, 0};
	Check("CanTakeRect: empty", region.CanTakeRect(&empty, -9));
	empty = RectangleStruct{1, 1, 0, 0};
	Check("CanTakeRect: empty, a far corner at (0, 0)", !region.CanTakeRect(&empty, -9));

	// Without a grid every cell is region -1.
	RMG::Cells = nullptr;
	Check("CanTakeRect: no grid", !region.CanTakeRect(&rect, 5) && region.CanTakeRect(&rect, -1));
	region.ArrayIndex = -1;
	Check("CanTakeRect: no grid, region -1", region.CanTakeRect(&rect, 5));

	delete[] grid;
	AStarClass::MapCellDimension = dimension;
}

// The tile sets moved apart: roads 100-114, road ends 200-203, misc
// pavement 300-313, pavement 400-415. The generator's map: MapWidth 4,
// MapLimit 26.
void TestCanPaveRect(W10a::World & world)
{
	int const saved[4] = {IsometricTileTypeClass::PavedRoads, IsometricTileTypeClass::PavedRoadEnds,
		IsometricTileTypeClass::MiscPaveTile, IsometricTileTypeClass::PaveTile};
	IsometricTileTypeClass::PavedRoads = 100;
	IsometricTileTypeClass::PavedRoadEnds = 200;
	IsometricTileTypeClass::MiscPaveTile = 300;
	IsometricTileTypeClass::PaveTile = 400;
	RMG::MapWidth = 4;
	RMG::MapLimit = 26;
	MapClass & map = MapClass::Instance;
	auto tile = [&](int x, int y, int index) { map.GetCellAt(At(x, y))->IsoTileTypeIndex = index; };

	RectangleStruct rect{4, 3, 3, 2}; // X 4..6, Y 3..4
	Check("CanPaveRect: blank", RMG::CanPaveRect(&rect, false, false));
	tile(4, 3, 313);
	tile(5, 3, 400);
	tile(6, 4, 0);
	Check("CanPaveRect: pavement and tile 0", RMG::CanPaveRect(&rect, false, false));
	tile(5, 4, 114);
	Check("CanPaveRect: a road refused", !RMG::CanPaveRect(&rect, false, true));
	Check("CanPaveRect: a road allowed", RMG::CanPaveRect(&rect, true, false));
	tile(4, 4, 203);
	Check("CanPaveRect: a road end refused", !RMG::CanPaveRect(&rect, true, false));
	Check("CanPaveRect: both allowed", RMG::CanPaveRect(&rect, true, true));
	tile(6, 3, 416);
	Check("CanPaveRect: another tile", !RMG::CanPaveRect(&rect, true, true));
	world.Reset();

	// The corners against the generator's map (4 < X + Y <= 26, X and Y
	// less than 4 apart): (2, 2) has X + Y 4; (3, 2) .. (5, 4) fits; the
	// bottom right (13, 14) is past the limit; the top right (8, 5) is 3
	// apart.
	RectangleStruct corner{2, 2, 2, 2};
	Check("CanPaveRect: the top left outside", !RMG::CanPaveRect(&corner, true, true));
	corner = RectangleStruct{3, 2, 3, 3};
	Check("CanPaveRect: inside", RMG::CanPaveRect(&corner, true, true));
	corner = RectangleStruct{12, 12, 2, 3};
	Check("CanPaveRect: the bottom right past the limit", !RMG::CanPaveRect(&corner, true, true));
	corner = RectangleStruct{5, 5, 4, 1};
	Check("CanPaveRect: the top right (8, 5)", RMG::CanPaveRect(&corner, true, true));
	corner = RectangleStruct{5, 5, 5, 1};
	Check("CanPaveRect: the top right (9, 5) 4 apart", !RMG::CanPaveRect(&corner, true, true));

	IsometricTileTypeClass::PavedRoads = saved[0];
	IsometricTileTypeClass::PavedRoadEnds = saved[1];
	IsometricTileTypeClass::MiscPaveTile = saved[2];
	IsometricTileTypeClass::PaveTile = saved[3];
}

} // namespace

int main()
{
	// The type destructors announce the death: rules that outlive every
	// type, never deleted (as wave 10m's tests do).
	RulesClass::Instance = new RulesClass;
	static W10a::World world;
	TestRecord();
	TestGrid();
	TestPlaceTile(world);
	TestCellAdd();
	TestCanTakeRect(world);
	TestCanPaveRect(world);
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w17m_rmg: all passed\n");
	return 0;
}
