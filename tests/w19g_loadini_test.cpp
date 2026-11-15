// DisplayClass::LoadFromINI (wave 19g), the map of a scenario file, on the
// wave 10a world (16 x 16 cells, MapRect {0, 0, 4, 11}). The cells are made
// by MapClass::CreateEmptyMap (0x565C10, a pending seam): its handler
// records its arguments and stands in for it (every cell's position put
// back, its level 1 and SubTileIndex 5, the cell (5, 5) given a tag;
// MapRect left as it is). The
// theater's tile loader (0x545150) is a seam too: its handler records its
// arguments and counts 7 more on the scenario's UniqueID.
//
// Expected values by hand from the disassembly:
//  - the cells the map's walk visits are collected with the walk itself
//    (the converted callee); each gets the clear tile (ClearTile, 0 here)
//    and its level 1 + Level (a byte: 1 + 127 is -128), or with Fill=water
//    WaterSet (1 here) plus RandomRanged(0, 3) of a copy of the scenario's
//    randomizer taken in the walk's order (the converted callee as the
//    model);
//  - [CellTags] 390 is the cell (6, 3) below format 4 (390 = 3 * 128 + 6)
//    and 645 the cell (5, 5); 3001 is the cell (1, 3) from format 4 on;
//  - the home waypoint the file lacks: (4 + 11) / 2 = 7 on both axes;
//  - the view: a cell centre (256 x + 128, 256 y + 128, 0) projects to (30
//    (x - y), 15 (x + y) + 15), inside the bounds ClampTacticalPos works
//    out for VisibleRect {-10, -2, 30, 30} (X -400 .. 760, Y 125 .. 760):
//    (3, 7) gives (-120, 165) and (4, 6) (-60, 165);
//  - a missing Size or LocalSize reads as 0, 0, 0, 0 (INIClass::
//    Read4Integers parses its built-in "0,0,0,0" for a missing entry; the
//    defaults are not reached);
//  - LocalSize {2, 3, 1, 2} through SetVisibleRect's clamps on the map
//    {0, 0, 4, 11} (X at least 2, the width at most 4 - 2 - 2 = 0, the
//    height at most 11 - 3 - 6 = 2): {2, 3, 0, 2}; without LocalSize
//    {0, 0, 0, 0}: {2, 2, 0, 0};
//  - the scenario's UniqueID: the value after InitCells (each of the 256
//    cells made anew takes one, CellClass's constructor) plus 10,000, the
//    tile loader's 7 dropped; then one more for the stand-in cell made
//    anew after [IsoMapPack3]: 500 + 256 + 10,000 + 1 and 900 + 256 +
//    10,000;
//  - [IsoMapPack3] a raw list (MapClass::Read_IsoMapPack3): the cell (2, 3)
//    tile 4, SubTileIndex 1, level 6, then the zero cell;
//  - the lowest level (LowestCellLevel, from 13): 1, the cells off the
//    walk; 0 once the walk's cells are at -128.
// VERIFIES 0x4ACE70
#include "w10a_world.h"

#include "display/displayclass.h"
#include "display/displaytacticalclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "isotiletype/isometrictiletypeclass.h"
#include "map/mouseclass.h"
#include "runtime/pending.h"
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

struct EmptyMap
{
	int Calls = 0;
	RectangleStruct Rect{};
	bool Reuse = false;
	int Level = -1;
	bool Unknown = false;
	bool CellsInitialized = false;
};

struct Loader
{
	int Calls = 0;
	int Theater = -1;
	bool Flag = false;
};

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
	Pending::Handler sound(0x406F70, [] {});

	// The tiles: 0 clear, 1 to 4 water; none loads on demand.
	IsometricTileTypeClass tiles[5];
	IsometricTileTypeClass * items[5];
	for (int i = 0; i < 5; ++i) {
		tiles[i].VariantCount = 1;
		tiles[i].DemandLoad = false;
		items[i] = &tiles[i];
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

	TagClass * const otherTag = TagClass::GetInstance(TagTypeClass::FindOrAllocate("W19GOTHER"));
	EmptyMap emptyMap;
	Pending::Handler createEmptyMap(0x565C10,
		[&](MapClass * self, RectangleStruct const * rect, bool reuse, char level, bool unknown) {
			++emptyMap.Calls;
			emptyMap.Rect = *rect;
			emptyMap.Reuse = reuse;
			emptyMap.Level = level;
			emptyMap.Unknown = unknown;
			// InitCells (slot 24) ran first: the marked cell made anew.
			emptyMap.CellsInitialized = self == &map && world.At(1, 1).IsoTileTypeIndex == 0xFFFF;
			for (int y = 0; y < World::Side; ++y) {
				for (int x = 0; x < World::Side; ++x) {
					world.At(x, y).MapCoords = CellStruct{static_cast<short>(x), static_cast<short>(y)};
					world.At(x, y).Level = 1;
					world.At(x, y).SubTileIndex = 5;
				}
			}
			world.At(5, 5).AttachedTag = otherTag;
		});
	Loader loader;
	Pending::Handler loadTiles(0x545150, [&](int theater, bool flag) {
		++loader.Calls;
		loader.Theater = theater;
		loader.Flag = flag;
		scenario.UniqueID += 7;
	});

	// A: Fill clear, format 3, the theater new.
	{
		CCINIClass ini;
		ini.WriteString("Map", "Size", "3,4,20,30");
		ini.WriteString("Map", "Level", "2");
		ini.WriteString("Map", "Theater", "SNOW");
		ini.WriteString("Map", "LocalSize", "2,3,1,2");
		ini.WriteString("Waypoints", "2", "7003");
		ini.WriteString("CellTags", "390", "W19GTAGA");
		ini.WriteString("CellTags", "645", "W19GTAGC");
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
		for (IsometricTileTypeClass & tile : tiles) {
			tile.unknown_308 = 0;
		}

		DisplayClass::Instance.LoadFromINI(ini);

		Check("A: the cells made once", emptyMap.Calls == 1 && emptyMap.CellsInitialized);
		Check("A: the size read", Is(emptyMap.Rect, 3, 4, 20, 30) && emptyMap.Reuse && emptyMap.Level == 0
			&& emptyMap.Unknown);
		bool tiled = true;
		for (CellClass const * cell : visited) {
			if (cell == &world.At(2, 3)) {
				continue;
			}
			tiled = tiled && cell->IsoTileTypeIndex == 0 && cell->Level == 3 && cell->SubTileIndex == 0;
		}
		Check("A: every cell of the walk clear, level 1 + 2", tiled);
		Check("A: a cell off the walk left", offWalk->IsoTileTypeIndex == 0xFFFF && offWalk->Level == 1
			&& offWalk->SubTileIndex == 5);
		Check("A: the pack's cell", world.At(2, 3).IsoTileTypeIndex == 4 && world.At(2, 3).SubTileIndex == 1
			&& world.At(2, 3).Level == 6);
		CheckIs("A: the theater", scenario.Theater, 1);
		Check("A: GScreenInit", MouseClass::Instance.MouseCursorLastIndex == 0
			&& DisplayClass::Buttons == &DisplayTacticalClass::Instance);
		Check("A: the tiles read for the theater", loader.Calls == 1 && loader.Theater == 1 && loader.Flag);
		CheckIs("A: UniqueID", scenario.UniqueID, 10757);
		Check("A: the views", AllViews(scenario, 3, 7));
		Check("A: the view centred", tactical.TacticalCoord1.X == -120 && tactical.TacticalCoord1.Y == 165);
		TagClass * const tag = world.At(6, 3).AttachedTag;
		CellStruct where{};
		Check("A: the tag", tag != nullptr && tag->Type != nullptr && std::strcmp(tag->Type->ID, "W19GTAGA") == 0
			&& Is(*tag->GetDefaultCoords(&where), 6, 3));
		Check("A: the tagged cell twice", CellClass::TaggedCells.Count == 2
			&& Is(CellClass::TaggedCells.Items[0], 6, 3) && Is(CellClass::TaggedCells.Items[1], 6, 3));
		Check("A: a tagged cell kept", world.At(5, 5).AttachedTag == otherTag);
		int const clearUses = static_cast<int>(visited.size()) - (packCellVisited ? 1 : 0);
		CheckIs("A: the clear tile's uses", tiles[0].unknown_308, clearUses);
		CheckIs("A: tile 4's uses", tiles[4].unknown_308, packCellVisited ? 1 : 0);
		Check("A: LocalSize", Is(map.VisibleRect, 2, 3, 0, 2));
		CheckIs("A: the lowest level", map.LowestLevel, 1);
		CheckIs("A: the theater last loaded", Theater::LastTheater, 1);
	}

	// B: Fill water (case ignored), format 4, the same theater, the
	// defaults, the alternate home.
	{
		CCINIClass ini;
		ini.WriteString("Map", "Fill", "water");
		ini.WriteString("Map", "Level", "127");
		ini.WriteString("Map", "Theater", "SNOW");
		ini.WriteString("Waypoints", "5", "6004");
		ini.WriteString("CellTags", "3001", "W19GTAGB");
		ScenarioClass::NewINIFormat = 4;
		scenario.GlobalVariables[0].Value = true;
		scenario.UniqueID = 900;
		DisplayClass::unknown_A8ED5D = true;
		map.VisibleRect = RectangleStruct{-10, -2, 30, 30};
		map.LowestLevel = 13;
		CellClass::TaggedCells.Clear();
		Randomizer model = scenario.Random;

		DisplayClass::Instance.LoadFromINI(ini);

		Check("B: no size: zeros", emptyMap.Calls == 2 && Is(emptyMap.Rect, 0, 0, 0, 0));
		bool water = true;
		for (CellClass const * cell : visited) {
			int const expected = model.RandomRanged(0, 3) + 1;
			water = water && cell->IsoTileTypeIndex == expected && cell->Level == -128 && cell->SubTileIndex == 0;
		}
		Check("B: every cell of the walk water, its level wrapped", water);
		Check("B: no tile read: the theater was the last loaded", loader.Calls == 1);
		CheckIs("B: UniqueID", scenario.UniqueID, 11156);
		Check("B: the counts cleared and none counted", tiles[0].unknown_308 == 0 && tiles[4].unknown_308 == 0);
		CellStruct home{};
		scenario.GetWaypointCoords(&home, 2);
		Check("B: the home waypoint made", scenario.IsDefinedWaypoint(2) && Is(home, 7, 7));
		Check("B: the alternate home's views", AllViews(scenario, 4, 6));
		Check("B: the view centred", tactical.TacticalCoord1.X == -60 && tactical.TacticalCoord1.Y == 165);
		Check("B: the tag at 3001", world.At(1, 3).AttachedTag != nullptr && CellClass::TaggedCells.Count == 2
			&& Is(CellClass::TaggedCells.Items[0], 1, 3));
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
