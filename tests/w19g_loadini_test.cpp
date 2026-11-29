// DisplayClass::LoadFromINI (wave 19g), the map of a scenario file, on the
// wave 10a world (16 x 16 cells, MapRect {0, 0, 4, 11}). The cells are made
// anew by InitCells and MapClass::CreateEmptyMap (0x565C10, real since
// wave 19b; its own test is tests/w19m_emptymap_test.cpp), seen by their
// effects: the file's Size is the world's own (4 x 11, X and Y read and
// zeroed), so the map's diamond is the world's and its 77 cells lie in the
// world's storage, made anew in place at level 0 (the cells off it, made
// anew by InitCells, given level 0); the pathfinding rebuilt (the world's
// per-cell arrays handed over first: InitPathfinding frees and makes them).
// A file without Size (read as 0, 0, 0, 0) is not run: a map of no size
// has no walk and no growth step for the subzones. The
// theater's tile loader (IsometricTileTypeClass::LoadTiles, 0x545150) is
// real since wave 19b: the snow theater's INI (SNOWMD.INI, written for the
// test; tests/w19l_tileloader.h) names a clear set of one tile and a water
// set of four, so the loader deletes the five lent tiles (made with new;
// their destructor, 0x544A70 through slot 8, 0x54A170, is real since wave
// 20a: the watch hears each announced) and leaves five tiles of its own,
// 0 clear and 1 to 4 water, as the lent ones were.
//
// Expected values by hand from the disassembly:
//  - the cells the map's walk visits are collected with the walk itself
//    (the converted callee); each gets the clear tile (ClearTile, 0 here)
//    and its level 0 + Level (a byte: 0 + 128 is -128), or with Fill=water
//    WaterSet (1 here) plus RandomRanged(0, 3) of a copy of the scenario's
//    randomizer taken in the walk's order (the converted callee as the
//    model);
//  - [CellTags] 390 is the cell (6, 3) below format 4 (390 = 3 * 128 + 6),
//    and so is 0390 (skipped: the cell has a tag by then); 3005 is the cell
//    (5, 3) from format 4 on;
//  - the home waypoint the file lacks: (4 + 11) / 2 = 7 on both axes;
//  - the view: a cell centre (256 x + 128, 256 y + 128, 0) projects to (30
//    (x - y), 15 (x + y) + 15), inside the bounds ClampTacticalPos works
//    out for VisibleRect {-10, -2, 30, 30} (X -400 .. 760, Y 125 .. 760):
//    (3, 7) gives (-120, 165) and (4, 6) (-60, 165);
//  - a missing LocalSize reads as 0, 0, 0, 0 (INIClass::Read4Integers
//    parses its built-in "0,0,0,0" for a missing entry; the default is not
//    reached);
//  - LocalSize {2, 3, 1, 2} through SetVisibleRect's clamps on the map
//    {0, 0, 4, 11} (X at least 2, the width at most 4 - 2 - 2 = 0, the
//    height at most 11 - 3 - 6 = 2): {2, 3, 0, 2}; without LocalSize
//    {0, 0, 0, 0}: {2, 2, 0, 0};
//  - the scenario's UniqueID: the value after InitCells and CreateEmptyMap
//    (each of the 256 cells InitCells makes anew takes one, CellClass's
//    constructor, then each of the diamond's 77 CreateEmptyMap makes anew
//    and the invalid cell it makes anew last) plus 10,000, whatever the
//    tile loader's types took dropped; then one more for the stand-in cell
//    made anew after [IsoMapPack3]: 500 + 256 + 78 + 10,000 + 1 and 900 +
//    256 + 78 + 10,000;
//  - the diamond of 4 x 11: X + Y 5 .. 26 and X, Y less than 4 apart, 4
//    cells for each odd sum and 3 for each even one, 11 of each: 77;
//    MapCoordBounds 1, 1, 14, 14 (11 - 1 + 4); the subzones' growth steps
//    4 x 11 x 4 over 4, 16, 64: 44, 11, 2;
//  - [IsoMapPack3] a raw list (MapClass::Read_IsoMapPack3): the cell (2, 3)
//    tile 4, SubTileIndex 1, level 6, then the zero cell;
//  - the lowest level (LowestCellLevel, from 13): 0, the cells off the
//    walk (CreateEmptyMap's level), and 0 once the walk's cells are at
//    -128.
// VERIFIES 0x4ACE70
#include "w10a_world.h"
#include "w19l_callbackprobe.h"
#include "w25f_mapbuffers.h"
#include "w19l_tileloader.h"

#include "display/displayclass.h"
#include "display/displaytacticalclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mouseclass.h"
#include "mapseed/rmgcells.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "theater/theater.h"
#include "trigger/tagclass.h"
#include "trigger/tagtypeclass.h"
#include "ui/tooltipmanager.h"

#include <cstring>
#include <vector>

using namespace W10a;

namespace {

bool Is(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

bool Is(CellStruct const & cell, int x, int y)
{
	return cell.X == x && cell.Y == y;
}

bool AllViews(ScenarioClass const & scenario, int x, int y)
{
	return Is(scenario.View1, x, y) && Is(scenario.View2, x, y) && Is(scenario.View3, x, y)
		&& Is(scenario.View4, x, y);
}

std::vector<CellClass *> Walk()
{
	std::vector<CellClass *> visited;
	MapClass & map = MapClass::Instance;
	map.CellIteratorReset();
	for (CellClass * cell = map.CellIteratorNext(); cell != nullptr; cell = map.CellIteratorNext()) {
		visited.push_back(cell);
	}
	return visited;
}

bool Visited(std::vector<CellClass *> const & visited, CellClass const * cell)
{
	for (CellClass const * one : visited) {
		if (one == cell) {
			return true;
		}
	}
	return false;
}

} // namespace

int main()
{
	static World world;
	MapClass & map = MapClass::Instance;
	ScenarioClass & scenario = world.Scenario;
	TacticalClass & tactical = world.Tactical;

	// GScreenInit's setup (as w19g_stubs): the sidebar hidden and its art
	// not loaded; the game's idle work services the sound (a seam).
	static BSurface sidebarSurface(168, 400);
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &sidebarSurface;
	ToolTipManager tips;
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	MouseClass::Instance.IsSidebarActive = false;
	TabClass::unknown_B0FC0C = false;
	DisplayClass::Buttons = nullptr;
	int const savedFormat = ScenarioClass::NewINIFormat;
	CallBackProbe::Probe sound([] {});

	// The tiles: 0 clear, 1 to 4 water; none loads on demand. The loader
	// deletes them (see above).
	IsometricTileTypeClass * tiles[5];
	IsometricTileTypeClass * items[5];
	for (int i = 0; i < 5; ++i) {
		tiles[i] = new IsometricTileTypeClass;
		tiles[i]->VariantCount = 1;
		tiles[i]->DemandLoad = false;
		items[i] = tiles[i];
	}
	LentArray<IsometricTileTypeClass *> lent(IsometricTileTypeClass::Array, items, 5);
	int const savedClear = IsometricTileTypeClass::ClearTile;
	int const savedWater = IsometricTileTypeClass::WaterSet;
	IsometricTileTypeClass::ClearTile = 0;
	IsometricTileTypeClass::WaterSet = 1;

	std::vector<CellClass *> const visited = Walk();
	CheckIs("the walk visits cells", visited.empty() ? 0 : 1, 1);
	CellClass * offWalk = nullptr;
	for (int y = 0; y < World::Side && offWalk == nullptr; ++y) {
		for (int x = 0; x < World::Side && offWalk == nullptr; ++x) {
			if (!Visited(visited, &world.At(x, y))) {
				offWalk = &world.At(x, y);
			}
		}
	}
	Check("a cell off the walk", offWalk != nullptr);
	if (visited.empty() || offWalk == nullptr) {
		return 1;
	}
	bool const packCellVisited = Visited(visited, &world.At(2, 3));

	// The world's per-cell arrays are its own members: InitPathfinding
	// (0x567110, which CreateEmptyMap calls with `unknown` set) frees what
	// the map holds and makes them anew, so the map lets go of them first.
	map.LevelAndPassability = nullptr;
	map.LevelAndPassabilityStruct2pointer_70 = nullptr;
	// CreateEmptyMap's effects, checked after each load.
	auto const madeEmpty = [&] {
		bool const bounds = Is(map.MapRect, 0, 0, 4, 11) && map.MapCoordBounds.Left == 1 && map.MapCoordBounds.Top == 1
			&& map.MapCoordBounds.Right == 14 && map.MapCoordBounds.Bottom == 14 && RMG::MapWidth == 4
			&& RMG::MapLimit == 26;
		bool const pathfinding = map.LevelAndPassability != nullptr && map.LevelAndPassabilityStruct2pointer_70 != nullptr
			&& map.ValidMapCellCount == 256 && map.SubzoneTracking[0].CapacityIncrement == 44
			&& map.SubzoneTracking[1].CapacityIncrement == 11 && map.SubzoneTracking[2].CapacityIncrement == 2;
		return bounds && pathfinding && MapClass::InvalidCell.IsoTileTypeIndex == 0xFFFF;
	};
	auto const markEmpty = [&] {
		RMG::MapWidth = -1;
		RMG::MapLimit = -1;
		map.ValidMapCellCount = 0;
		MapClass::InvalidCell.IsoTileTypeIndex = 7;
		for (DynamicVectorClass<SubzoneTrackingStruct> & tracking : map.SubzoneTracking) {
			tracking.CapacityIncrement = 0;
		}
	};
	TileLoader::WorkDir workDir("w19g_loadini.d");
	TileLoader::TheaterFile theaterIni("SNOWMD.INI",
		"[General]\nClearTile=0\nWaterSet=1\n[TileSet0000]\nTilesInSet=1\nFileName=W19GLC\n"
		"[TileSet0001]\nTilesInSet=4\nFileName=W19GLW\n");
	TileLoader::DeleteWatch tileDeletes;
	TileLoader::Screen screen; // for the plain light the loader makes
	DynamicVectorClass<IsometricTileTypeClass *> const & tileTypes = IsometricTileTypeClass::Array;

	// A: Fill clear, format 3, the theater new.
	{
		CCINIClass ini;
		ini.WriteString("Map", "Size", "3,4,4,11");
		ini.WriteString("Map", "Level", "2");
		ini.WriteString("Map", "Theater", "SNOW");
		ini.WriteString("Map", "LocalSize", "2,3,1,2");
		ini.WriteString("Waypoints", "2", "7003");
		ini.WriteString("CellTags", "390", "W19GTAGA");
		ini.WriteString("CellTags", "0390", "W19GTAGC");
		unsigned char pack[] = {2, 0, 3, 0, 4, 0, 0, 0, 1, 6, 0, 0, 0, 0};
		ini.WriteUUBlock("IsoMapPack3", pack, static_cast<int>(sizeof pack));
		ScenarioClass::NewINIFormat = 3;
		scenario.HomeCell = 2;
		scenario.AltHomeCell = 5;
		scenario.GlobalVariables[0].Value = false;
		scenario.UniqueID = 500;
		Theater::LastTheater = 0;
		Unsorted::ArmageddonMode = false;
		DisplayClass::unknown_A8ED5D = false;
		map.VisibleRect = RectangleStruct{-10, -2, 30, 30};
		map.LowestLevel = 13;
		MouseClass::Instance.MouseCursorLastIndex = 7;
		CellClass::TaggedCells.Clear();
		world.At(1, 1).IsoTileTypeIndex = 77;
		offWalk->Level = 9;
		offWalk->SubTileIndex = 5;
		for (IsometricTileTypeClass * tile : tiles) {
			tile->unknown_308 = 0;
		}
		markEmpty();

		DisplayClass::Instance.LoadFromINI(ini);

		Check("A: the cells made anew (InitCells first: the marked cell off the walk)",
			world.At(1, 1).IsoTileTypeIndex == 0xFFFF);
		Check("A: the size read, the map made for it (0x565C10), the pathfinding rebuilt", madeEmpty());
		bool tiled = true;
		for (CellClass const * cell : visited) {
			if (cell == &world.At(2, 3)) {
				continue;
			}
			tiled = tiled && cell->IsoTileTypeIndex == 0 && cell->Level == 2 && cell->SubTileIndex == 0;
		}
		Check("A: every cell of the walk clear, level 0 + 2", tiled);
		Check("A: a cell off the walk made anew, at level 0, not tiled", offWalk->IsoTileTypeIndex == 0xFFFF
			&& offWalk->Level == 0 && offWalk->SubTileIndex == 0);
		Check("A: the pack's cell", world.At(2, 3).IsoTileTypeIndex == 4 && world.At(2, 3).SubTileIndex == 1
			&& world.At(2, 3).Level == 6);
		CheckIs("A: the theater", scenario.Theater, 1);
		Check("A: GScreenInit", MouseClass::Instance.MouseCursorLastIndex == 0
			&& DisplayClass::Buttons == &DisplayTacticalClass::Instance);
		bool lentOut = tileDeletes.Deleted.size() == 5;
		for (std::size_t i = 0; lentOut && i < 5; ++i) {
			lentOut = tileDeletes.Deleted[i] == tiles[i];
		}
		bool const loaded = tileTypes.Count == 5 && std::strcmp(tileTypes.Items[0]->ID, "W19GLC01") == 0
			&& std::strcmp(tileTypes.Items[4]->ID, "W19GLW04") == 0 && tileTypes.Items[0]->DemandLoad
			&& IsometricTileTypeClass::ClearTile == 0 && IsometricTileTypeClass::WaterSet == 1;
		Check("A: the tiles read for the theater: the lent ones out, the snow INI's in, loading on demand",
			lentOut && loaded);
		CheckIs("A: UniqueID", scenario.UniqueID, 10835);
		Check("A: the views", AllViews(scenario, 3, 7));
		Check("A: the view centred", tactical.TacticalCoord1.X == -120 && tactical.TacticalCoord1.Y == 165);
		TagClass * const tag = world.At(6, 3).AttachedTag;
		CellStruct where{};
		Check("A: the tag", tag != nullptr && tag->Type != nullptr && std::strcmp(tag->Type->ID, "W19GTAGA") == 0
			&& Is(*tag->GetDefaultCoords(&where), 6, 3));
		Check("A: the tagged cell twice", CellClass::TaggedCells.Count == 2
			&& Is(CellClass::TaggedCells.Items[0], 6, 3) && Is(CellClass::TaggedCells.Items[1], 6, 3));
		Check("A: a tagged cell kept (0390 skipped)", world.At(6, 3).AttachedTag == tag && tag != nullptr
			&& tag->InstanceCount == 1);
		int const clearUses = static_cast<int>(visited.size()) - (packCellVisited ? 1 : 0);
		CheckIs("A: the clear tile's uses", tileTypes.Items[0]->unknown_308, clearUses);
		CheckIs("A: tile 4's uses", tileTypes.Items[4]->unknown_308, packCellVisited ? 1 : 0);
		Check("A: LocalSize", Is(map.VisibleRect, 2, 3, 0, 2));
		CheckIs("A: the lowest level", map.LowestLevel, 0);
		CheckIs("A: the theater last loaded", Theater::LastTheater, 1);
	}

	// B: Fill water (case ignored), format 4, the same theater, the size
	// at 0, 0, no LocalSize, no home waypoint, the alternate home.
	{
		CCINIClass ini;
		ini.WriteString("Map", "Size", "0,0,4,11");
		ini.WriteString("Map", "Fill", "water");
		ini.WriteString("Map", "Level", "128");
		ini.WriteString("Map", "Theater", "SNOW");
		ini.WriteString("Waypoints", "5", "6004");
		ini.WriteString("CellTags", "3005", "W19GTAGB");
		ScenarioClass::NewINIFormat = 4;
		scenario.GlobalVariables[0].Value = true;
		scenario.UniqueID = 900;
		DisplayClass::unknown_A8ED5D = true;
		map.VisibleRect = RectangleStruct{-10, -2, 30, 30};
		map.LowestLevel = 13;
		CellClass::TaggedCells.Clear();
		Randomizer model = scenario.Random;
		IsometricTileTypeClass * const loadedClear = tileTypes.Items[0];
		markEmpty();

		DisplayClass::Instance.LoadFromINI(ini);

		Check("B: the map made again (0x565C10), the pathfinding rebuilt", madeEmpty());
		bool water = true;
		for (CellClass const * cell : visited) {
			int const expected = model.RandomRanged(0, 3) + 1;
			water = water && cell->IsoTileTypeIndex == expected && cell->Level == -128 && cell->SubTileIndex == 0;
		}
		Check("B: every cell of the walk water, its level wrapped", water);
		Check("B: no tile read: the theater was the last loaded", tileDeletes.Deleted.size() == 5
			&& tileTypes.Count == 5 && tileTypes.Items[0] == loadedClear);
		CheckIs("B: UniqueID", scenario.UniqueID, 11234);
		Check("B: the counts cleared and none counted", tileTypes.Items[0]->unknown_308 == 0
			&& tileTypes.Items[4]->unknown_308 == 0);
		CellStruct home{};
		scenario.GetWaypointCoords(&home, 2);
		Check("B: the home waypoint made", scenario.IsDefinedWaypoint(2) && Is(home, 7, 7));
		Check("B: the alternate home's views", AllViews(scenario, 4, 6));
		Check("B: the view centred", tactical.TacticalCoord1.X == -60 && tactical.TacticalCoord1.Y == 165);
		Check("B: the tag at 3005", world.At(5, 3).AttachedTag != nullptr && CellClass::TaggedCells.Count == 2
			&& Is(CellClass::TaggedCells.Items[0], 5, 3) && Is(CellClass::TaggedCells.Items[1], 5, 3));
		Check("B: no LocalSize: zeros, clamped", Is(map.VisibleRect, 2, 2, 0, 0));
		CheckIs("B: the lowest level", map.LowestLevel, 0);
	}

	DisplayClass::unknown_A8ED5D = false;
	ScenarioClass::NewINIFormat = savedFormat;
	IsometricTileTypeClass::ClearTile = savedClear;
	IsometricTileTypeClass::WaterSet = savedWater;
	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;
	DSurface::Sidebar = savedSidebar;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
