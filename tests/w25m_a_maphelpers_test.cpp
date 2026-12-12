// VERIFIES 0x565470 (MapClass::GetCellFromRectCoords, Point2D)
// VERIFIES 0x5654E0 (MapClass::GetRectCoordsFromCell, Point2D)
// VERIFIES 0x565580 (MapClass::GetCellFromRectCoords, CellStruct)
// VERIFIES 0x5655C0 (MapClass::GetCellFromVisibleCoords, CellStruct)
// VERIFIES 0x565610 (MapClass::GetRectCoordsFromCell, CellStruct)
// VERIFIES 0x567370 (MapClass::RevealArea1_Through_Radar)
// VERIFIES 0x58B7E0 (RMG::Get_Tile_Left)
// VERIFIES 0x58B7F0 (RMG::Get_Tile_Top)
// VERIFIES 0x58B800 (RMG::Get_Tile_Width)
// VERIFIES 0x58B810 (RMG::Get_Tile_Height)
// VERIFIES 0x58C1C0 (RMG::Is_Unreserved)
// VERIFIES 0x58C1F0 (RMG::Flag_44)
// VERIFIES 0x58C210 (RMG::Reserve)
// VERIFIES 0x58C240 (RMG::Unreserve)
// VERIFIES 0x58C270 (RMG::Clear_Reserved)
// VERIFIES 0x58C6C0 (RMG::Reset_Unknown_3C)
// VERIFIES 0x58D0D0 (RMG::Set_Unknown_3C)
// VERIFIES 0x58D100 (RMG::Get_Unknown_3C)
// VERIFIES 0x58BCD0 (MapSeedClass::Is_Gem_Type)
// VERIFIES 0x58BCF0 (MapSeedClass::Is_Land_Type)
// VERIFIES 0x58BD20 (MapSeedClass::Is_Water_Type)
// VERIFIES 0x58BD40 (MapSeedClass::Is_Water_Type2)
// VERIFIES 0x58BD60 (MapSeedClass::Is_Water_Type3)
// VERIFIES 0x58BD80 (MapSeedClass::Map_Type_Allows)
//
// The map's code found between the functions (wave 25b, middle range).
// Expected values by hand from the disassembly (the diamond formulas of
// the visible-area forms, verified in their own tests, without the visible
// rectangle). The reveal runs RevealArea1 (0x5673A0, verified in
// w11m_revealarea_test.cpp) for real on that test's board, its radar case.
#include "fakes.h"

#include "cell/cellclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "map/mapclass.h"
#include "astar/astarclass.h"
#include "mapseed/mapseedclass.h"
#include "mapseed/rmgcells.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "tactical/tacticalclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned const kEdge = static_cast<unsigned>(CellFlag::EdgeRevealed);
unsigned const kPlot = static_cast<unsigned>(CellFlag::IsPlot);
unsigned const kMapped = static_cast<unsigned>(AltCellFlag::Mapped);
unsigned const kNoFog = static_cast<unsigned>(AltCellFlag::NoFog);

struct World
{
	World()
	{
		ScenarioClass::Instance = &Scenario;
		RulesClass::Instance = &Rules;
		TacticalClass::Instance = &Tactical;
	}
	ScenarioClass Scenario;
	RulesClass Rules;
	TacticalClass Tactical;
};

World & TheWorld()
{
	static World world;
	return world;
}

// As in w11m_revealarea_test.cpp: a 512 x 512 map with a 9 x 9 block of
// cells around (cx, cy), each marked IsPlot, unmapped, the shroud picture
// 100; the map redraws and the view shows everything.
struct Board
{
	Board(int cx, int cy) : Cells(0x40000, nullptr), Storage(81)
	{
		World & world = TheWorld();
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
		SavedRedraw = MapClass::Instance.RedrawBitfield;
		MapClass::Instance.RedrawBitfield = 0;
		SavedRect = MapClass::Instance.MapRect;
		MapClass::Instance.MapRect = RectangleStruct{0, 0, 100, 100};
		MapClass::InvalidCell = CellClass{};
		ZeroCellStart(MapClass::InvalidCell);
		SavedView = DSurface::ViewBounds;
		DSurface::ViewBounds = RectangleStruct{0, 0, 20000, 20000};
		world.Tactical.TacticalPos = Point2D{-10000, 0};
		world.Tactical.VisibleCellCount = 0;
		world.Tactical.Redrawing = false;
		world.Scenario.SpecialFlags = 0;
		++Unsorted::CurrentFrame;
		int used = 0;
		for (int y = cy - 4; y <= cy + 4; ++y) {
			for (int x = cx - 4; x <= cx + 4; ++x) {
				CellClass & cell = Storage[static_cast<std::size_t>(used++)];
				ZeroCellStart(cell);
				cell.MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
				cell.IsoTileTypeIndex = 0xFFFF;
				cell.Visibility = 100;
				cell.Flags = kPlot;
				Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
			}
		}
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
		MapClass::Instance.RedrawBitfield = SavedRedraw;
		MapClass::Instance.MapRect = SavedRect;
		MapClass::InvalidCell = CellClass{};
		DSurface::ViewBounds = SavedView;
		TheWorld().Tactical.VisibleCellCount = 0;
	}
	CellClass & At(int x, int y) { return *Cells[static_cast<std::size_t>(y * 0x200 + x)]; }
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int SavedRedraw = 0;
	RectangleStruct SavedRect;
	RectangleStruct SavedView;
};

void TestCoordinates()
{
	MapClass & map = MapClass::Instance;
	RectangleStruct const savedRect = map.MapRect;
	RectangleStruct const savedVisible = map.VisibleRect;
	map.MapRect = RectangleStruct{0, 0, 50, 60};
	map.VisibleRect = RectangleStruct{3, 5, 40, 30};

	// By hand: (column 4, row 7): X = (8 >> 1) + 4 = 8, Y = (7 >> 1) + 50
	// - 4 = 49. A negative row shifts toward minus infinity: row -3 gives
	// X = (-2 >> 1) + 4 = 3, Y = (-3 >> 1) + 50 - 4 = 44.
	Point2D point{4, 7};
	Point2D out{};
	Check("cell from rect coords", map.GetCellFromRectCoords(&out, &point) == &out && out.X == 8 && out.Y == 49);
	point = Point2D{4, -3};
	map.GetCellFromRectCoords(&out, &point);
	Check("cell from rect coords: a negative row", out.X == 3 && out.Y == 44);

	// Back: cell (8, 49), even width: diagonal -41 >> 1 = -21, + 25 = 4;
	// row 49 - 50 + 8 = 7.
	Point2D cell{8, 49};
	Check("rect coords from cell", map.GetRectCoordsFromCell(&out, &cell) == &out && out.X == 4 && out.Y == 7);
	// An odd width adds 1 to the diagonal: width 51: (-41 + 1) >> 1 = -20,
	// + 25 = 5; row 49 - 51 + 8 = 6.
	map.MapRect.Width = 51;
	map.GetRectCoordsFromCell(&out, &cell);
	Check("rect coords from cell: an odd width", out.X == 5 && out.Y == 6);
	map.MapRect.Width = 50;

	// The CellStruct forms.
	CellStruct small{4, 7};
	CellStruct got{};
	Check("cell from rect coords, cells", map.GetCellFromRectCoords(&got, &small) == &got && got.X == 8 && got.Y == 49);
	CellStruct back{8, 49};
	Check("rect coords from cell, cells", map.GetRectCoordsFromCell(&got, &back) == &got && got.X == 4 && got.Y == 7);
	// The visible form adds VisibleRect: column 4 + 3 = 7, row 7 + 5 = 12:
	// X = (13 >> 1) + 7 = 13, Y = 50 + 6 - 7 = 49; as the Point2D form.
	Check("cell from visible coords, cells", map.GetCellFromVisibleCoords(&got, &small) == &got && got.X == 13
		&& got.Y == 49);
	Point2D visible{4, 7};
	map.GetCellFromVisibleCoords(&out, &visible);
	Check("cell from visible coords, cells: as the Point2D form", out.X == got.X && out.Y == got.Y);
	// Cut to shorts.
	CellStruct far{0, 0};
	map.MapRect.Width = 70000;
	map.GetCellFromRectCoords(&got, &far);
	Check("cell from rect coords, cells: cut to a short", got.X == 0 && got.Y == static_cast<short>(70000));

	map.MapRect = savedRect;
	map.VisibleRect = savedVisible;
}

void TestReveal()
{
	TheWorld();
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	int const savedMode = SessionClass::Instance.GameMode;
	MPGameModeClass * const savedMPMode = SessionClass::Instance.MPGameMode;
	double const savedFactor = TacticalClass::HeightToPixelFactor;
	int const savedLevel = MapClass::LevelHeight;
	HouseClass::CurrentPlayer = nullptr;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.MPGameMode = nullptr;
	TacticalClass::HeightToPixelFactor = 0.25;
	MapClass::LevelHeight = 104;
	TheWorld().Rules.RevealByHeight = false;
	TheWorld().Rules.AllyReveal = false;
	{
		// As RevealArea1's radar case (the last argument true): the edge
		// cell revealed, mapped and its counter down; outside, nothing.
		Board board(60, 60);
		CoordStruct const centre{60 * 256 + 128, 60 * 256 + 128, 0};
		MapClass::Instance.RevealArea1_Through_Radar(11, 22, &centre, 1, nullptr, false, false, false, false);
		CellClass const & cell = board.At(59, 61);
		Check("reveal through radar: revealed, mapped, counter down", (cell.Flags & kEdge) != 0
			&& (cell.Flags & kPlot) == 0 && cell.AltFlags == (kMapped | kNoFog) && cell.ShroudCounter == -1);
		Check("reveal through radar: a cell outside is left", board.At(62, 60).Flags == kPlot
			&& board.At(62, 60).ShroudCounter == 0);
	}
	HouseClass::CurrentPlayer = savedPlayer;
	SessionClass::Instance.GameMode = savedMode;
	SessionClass::Instance.MPGameMode = savedMPMode;
	TacticalClass::HeightToPixelFactor = savedFactor;
	MapClass::LevelHeight = savedLevel;
}

void TestTiles()
{
	RMG::TileLeft = 3;
	RMG::TileTop = -4;
	RMG::TileWidth = 50;
	RMG::TileHeight = 60;
	Check("tile box getters", RMG::Get_Tile_Left() == 3 && RMG::Get_Tile_Top() == -4 && RMG::Get_Tile_Width() == 50
		&& RMG::Get_Tile_Height() == 60);
	RMG::TileLeft = 0;
	RMG::TileTop = 0;
	RMG::TileWidth = 0;
	RMG::TileHeight = 0;
}

// A grid of 4 x 4 records and one spare after them (Clear_Reserved
// writes the spare's flag).
void TestRecords()
{
	int const dimension = AStarClass::MapCellDimension;
	AStarClass::MapCellDimension = 4;
	RMGCellDataStruct * const grid = new RMGCellDataStruct[17];
	RMG::Cells = grid;
	CellStruct const cell{2, 1}; // record 6
	Check("unreserved at start", RMG::Is_Unreserved(cell) && !RMG::Flag_44(cell));
	RMG::Reserve(cell);
	Check("reserved: +0x45 of record 6", grid[6].unknown_bool_45 && !RMG::Is_Unreserved(cell));
	grid[6].unknown_bool_44 = true;
	Check("flag 44", RMG::Flag_44(cell));
	RMG::Unreserve(cell);
	Check("unreserved again", !grid[6].unknown_bool_45 && RMG::Is_Unreserved(cell));

	// Clear_Reserved clears the spare's flag only (as the executable).
	grid[3].unknown_bool_45 = true;
	grid[16].unknown_bool_45 = true;
	RMG::Clear_Reserved();
	if constexpr (Fixes::Enabled) {
		Check("clear reserved (fix): every record", !grid[3].unknown_bool_45 && grid[16].unknown_bool_45);
	} else {
		Check("clear reserved: only the byte past the last record", grid[3].unknown_bool_45
			&& !grid[16].unknown_bool_45);
	}

	RMG::Set_Unknown_3C(cell, 42);
	Check("set and get +0x3C", grid[6].unknown_3C == 42 && RMG::Get_Unknown_3C(cell) == 42);
	grid[16].unknown_3C = 5;
	RMG::Reset_Unknown_3C();
	bool all = true;
	for (int i = 0; i < 16; ++i) {
		all = all && grid[i].unknown_3C == -1;
	}
	Check("reset +0x3C: every record, not the spare", all && grid[16].unknown_3C == 5);

	RMG::Cells = nullptr;
	delete[] grid;
	AStarClass::MapCellDimension = dimension;
}

void TestTypes()
{
	Check("gem types 1, 3, 4", !MapSeedClass::Is_Gem_Type(0) && MapSeedClass::Is_Gem_Type(1)
		&& !MapSeedClass::Is_Gem_Type(2) && MapSeedClass::Is_Gem_Type(3) && MapSeedClass::Is_Gem_Type(4)
		&& !MapSeedClass::Is_Gem_Type(5));
	bool land = true;
	bool water = true;
	for (int type = -1; type <= 6; ++type) {
		bool const wet = type == 3 || type == 4;
		land = land && MapSeedClass::Is_Land_Type(type) == !wet;
		water = water && MapSeedClass::Is_Water_Type(type) == wet && MapSeedClass::Is_Water_Type2(type) == wet
			&& MapSeedClass::Is_Water_Type3(type) == wet;
	}
	Check("land types: not 3 or 4", land);
	Check("water types: 3 or 4, all three copies", water);
	Check("allows: type 0 with 3 only", MapSeedClass::Map_Type_Allows(0, 3) && !MapSeedClass::Map_Type_Allows(0, 2));
	Check("allows: types 1, 3, 4 without 3", MapSeedClass::Map_Type_Allows(1, 0) && !MapSeedClass::Map_Type_Allows(1, 3)
		&& MapSeedClass::Map_Type_Allows(3, 7) && !MapSeedClass::Map_Type_Allows(4, 3));
	Check("allows: type 2 always, others never", MapSeedClass::Map_Type_Allows(2, 3) && MapSeedClass::Map_Type_Allows(2, 0)
		&& !MapSeedClass::Map_Type_Allows(5, 0) && !MapSeedClass::Map_Type_Allows(-1, 3));
}

} // namespace

int main()
{
	TestCoordinates();
	TestReveal();
	TestTiles();
	TestRecords();
	TestTypes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
