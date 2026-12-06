// VERIFIES 0x597FE0 (MapSeedClass::GetUIString_GameSaved)
// VERIFIES 0x599530 (MapSeedClass::Cleanup)
// VERIFIES 0x59A670 (MapSeedClass::ReportProgress)
// VERIFIES 0x59B6D0 (RMG::GreenShoreSides)
// VERIFIES 0x5A1C70 (MapSeedClass::InitRegions)
// VERIFIES 0x5A1F60 (RMG::RaiseCliffGaps)
//
// The random-map generator's out-of-line copies (wave 27 batch w27b17,
// src/mapseed/rmgoutofline.cpp) and the generator dialog's "map saved"
// string (src/mapseed/mapseedclass.cpp), on the wave 10a world (16 x 16
// cells; the generator's map the 77 cells with 4 < X + Y <= 26 and X, Y
// less than 4 apart, tests/w20r_common.h; water 20, shore pieces 40 .. 81,
// green 200). Expected values by hand from the disassembly. InitRegions'
// rings from a small Python model of the generator's map: around the water
// cell (13, 13) the cells at most 5 steps away (8 directions) are 34, the
// other 42 (one piece from (4, 1), the first record in row order); at most
// 4 steps away 27 and 50. The callees are converted and verified
// elsewhere and seen by what they leave: Overpass (the crossing flags
// cleared), RadarClass::SetVisibleRect (its rectangle reset; no usable
// cell, so sub_654650 makes nothing), SessionClass::SetProgress and
// ProgressScreenClass::SetPlayerProgress (the own progress, one node: no
// message), DisplayClass::SetActiveFoundation (the offset cleared).
#include "w20r_common.h"

#include "display/displayclass.h"
#include "mapseed/mapseedclass.h"
#include "radar/radarclass.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/progressscreenclass.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

using W20r::At;
using W20r::Cell;
using W20r::Check;
using W20r::CheckIs;

WideChar deleteText[] = u"Delete";
WideChar loadText[] = u"Load";
WideChar savedText[] = u"Saved";
WideChar saveText[] = u"Save";

// GetUIString_GameSaved: LoadString("GUI:MapSaved", null) (ECX, EDX 0; the
// file and line pushed): the label's value in a table of the four labels.
void TestGameSaved()
{
	static CSFLabel labels[4] = {};
	char const * const names[4] = {"GUI:DeleteMapMenu", "GUI:LoadMapMenu", "GUI:MapSaved", "GUI:SaveMapMenu"};
	for (int i = 0; i < 4; ++i) {
		std::strcpy(labels[i].Name, names[i]);
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
	}
	static WideChar * values[4] = {deleteText, loadText, savedText, saveText};
	static char * extras[4] = {};
	StringTable::Labels = labels;
	StringTable::LabelCount = 4;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;
	StringTable::IsLoaded = true;
	Check("GetUIString_GameSaved: GUI:MapSaved's value", MapSeedClass::Instance.GetUIString_GameSaved() == savedText);
	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
	StringTable::IsLoaded = false;
}

// GreenShoreSides: each shore cell's blank north, east, south and west
// neighbours (facings 0, 2, 4, 6) take GreenTile; the corners and tiled
// neighbours stay.
void TestGreenShoreSides(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	Cell(8, 8)->IsoTileTypeIndex = 40;
	Cell(9, 8)->IsoTileTypeIndex = 0;  // blank too
	Cell(8, 9)->IsoTileTypeIndex = 100; // tiled (a cliff)
	Cell(11, 11)->IsoTileTypeIndex = 81; // the set's last piece
	Cell(5, 5)->IsoTileTypeIndex = 82;   // past the set
	RMG::GreenShoreSides();
	Check("GreenShoreSides: north, east and west green", Cell(8, 7)->IsoTileTypeIndex == 200
		&& Cell(9, 8)->IsoTileTypeIndex == 200 && Cell(7, 8)->IsoTileTypeIndex == 200);
	Check("GreenShoreSides: the tiled south stays", Cell(8, 9)->IsoTileTypeIndex == 100);
	Check("GreenShoreSides: corners stay", Cell(9, 9)->IsoTileTypeIndex == 0xFFFF && Cell(7, 7)->IsoTileTypeIndex == 0xFFFF
		&& Cell(9, 7)->IsoTileTypeIndex == 0xFFFF && Cell(7, 9)->IsoTileTypeIndex == 0xFFFF);
	Check("GreenShoreSides: the shore cell stays", Cell(8, 8)->IsoTileTypeIndex == 40);
	Check("GreenShoreSides: piece 81's sides", Cell(11, 10)->IsoTileTypeIndex == 200
		&& Cell(12, 11)->IsoTileTypeIndex == 200 && Cell(11, 12)->IsoTileTypeIndex == 200
		&& Cell(10, 11)->IsoTileTypeIndex == 200);
	Check("GreenShoreSides: 82 is not shore", Cell(5, 4)->IsoTileTypeIndex == 0xFFFF
		&& Cell(6, 5)->IsoTileTypeIndex == 0xFFFF && Cell(5, 6)->IsoTileTypeIndex == 0xFFFF
		&& Cell(4, 5)->IsoTileTypeIndex == 0xFFFF);
	world.Reset();
}

// RaiseCliffGaps: the foundation shown cleared (push 0, 0x4A8BF0), then
// RaiseCliffGap(cell, -1) on every cell of the walk while it answers true
// (with -1 it always does): the two one-cell gaps raised 4, their records
// region -1; true.
void TestRaiseCliffGaps(W10a::World & world)
{
	W20r::TileSets sets;
	world.Reset();
	W20r::Grid grid;
	DisplayClass & display = DisplayClass::Instance;
	display.SetActiveFoundation(nullptr);
	display.CurrentFoundation_TopLeftOffset = CellStruct{3, 4};
	Cell(6, 5)->Level = 4; // a gap north and south of (6, 6)
	Cell(6, 7)->Level = 4;
	Cell(9, 10)->Level = 4; // a gap west and east of (10, 10)
	Cell(11, 10)->Level = 4;
	grid(6, 6).MapRegionIndex = 3;
	grid(10, 10).MapRegionIndex = 5;
	grid(8, 8).MapRegionIndex = 2;
	bool const ok = RMG::RaiseCliffGaps();
	Check("RaiseCliffGaps: true", ok);
	Check("RaiseCliffGaps: the foundation offset cleared", display.CurrentFoundation_TopLeftOffset.X == 0
		&& display.CurrentFoundation_TopLeftOffset.Y == 0 && display.CurrentFoundation_Data == nullptr);
	Check("RaiseCliffGaps: both gaps raised", Cell(6, 6)->Level == 4 && Cell(10, 10)->Level == 4);
	Check("RaiseCliffGaps: their regions -1", grid(6, 6).MapRegionIndex == -1 && grid(10, 10).MapRegionIndex == -1);
	int raised = 0;
	for (int y = 0; y < 16; ++y) {
		for (int x = 0; x < 16; ++x) {
			raised += Cell(x, y)->Level == 4 ? 1 : 0;
		}
	}
	CheckIs("RaiseCliffGaps: nothing else raised", raised, 6);
	Check("RaiseCliffGaps: other records kept", grid(8, 8).MapRegionIndex == 2);
	world.Reset();
}

void SetShare(double done, double whole)
{
	ProgressScreenClass & screen = ProgressScreenClass::Instance;
	screen.field_60 = false; // not running: SetPlayerProgress draws nothing
	screen.hWnd = nullptr;
	screen.LoadManager = nullptr;
	screen.TotalPlayers = 2;
	screen.PlayerProgresses[0] = done;
	screen.MainProgress = whole;
}

// ReportProgress: the scenario's +0x3598 tested as a byte. Set: the
// session's SetProgress(percent + 99) (one node, so nothing is sent: the
// own progress raised to 200 x 0.01 x 30 = 60 from a quarter). Clear:
// SetPlayerProgress(0, percent, -1, -1) at once (200 x 0.01 x 30).
void TestReportProgress()
{
	ScenarioClass & scenario = *ScenarioClass::Instance;
	int const saved3598 = scenario.unknown_3598;
	double const & own = ProgressScreenClass::Instance.PlayerProgresses[0];
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	NodeNameType me{};
	NodeNameType::Array.AddItem(&me);
	session.GameMode = 3;
	Unsorted::ArmageddonMode = false;
	scenario.IsRandom = false;

	SetShare(50.0, 200.0);
	scenario.unknown_3598 = 0x101;
	MapSeedClass::ReportProgress(-69);
	Check("ReportProgress: in a session game, SetProgress(percent + 99)", own == 60.0);
	SetShare(50.0, 200.0);
	scenario.unknown_3598 = 0x100; // the low byte clear
	MapSeedClass::ReportProgress(30);
	Check("ReportProgress: the byte clear, the loading screen at once", own == 60.0);
	SetShare(50.0, 200.0);
	scenario.unknown_3598 = 0;
	MapSeedClass::ReportProgress(10);
	Check("ReportProgress: lowered at once (no share test)", own == 20.0);

	NodeNameType::Array.Clear();
	session.GameMode = savedMode;
	scenario.unknown_3598 = saved3598;
}

// InitRegions: the grid's regions and +0x3C -1, the old regions deleted,
// NextIndex 0; a region of each wet or green cell (here the water at
// (13, 13): region 0, one cell); each wet region spread
// (NumValidCells > 8000) + 4 + (MapType not 3 or 4) rings and flooded
// through records marked +0x4B; the rest grown as regions (one piece of
// dry cells, too small but with no neighbour at (3, 1) or (4, 0) inside the
// map: region 1 after all).
void TestInitRegions(W10a::World & world)
{
	W20r::TileSets sets;
	MapSeedClass & seed = MapSeedClass::Instance;
	int const savedType = seed.MapType;
	for (int mapType = 0; mapType <= 4; ++mapType) {
		world.Reset();
		W20r::Grid grid;
		MapRegionClass::DeleteAll();
		MapRegionClass::NextIndex = 7;
		new MapRegionClass(At(6, 6));
		new MapRegionClass(At(9, 9));
		grid(10, 10).MapRegionIndex = 8;
		grid(10, 10).unknown_3C = 9;
		Cell(13, 13)->IsoTileTypeIndex = 20;
		grid(7, 7).unknown_bool_4B = true; // 6 steps from the water
		seed.MapType = mapType;
		seed.InitRegions();
		int const rings = mapType == 3 || mapType == 4 ? 4 : 5;
		char what[96];
		std::snprintf(what, sizeof(what), "InitRegions MapType %d: two regions, 0 and 1", mapType);
		Check(what, MapRegionClass::Array.Count == 2 && MapRegionClass::NextIndex == 2
			&& MapRegionClass::Array.Items[0]->ArrayIndex == 0 && MapRegionClass::Array.Items[1]->ArrayIndex == 1);
		MapRegionClass const * const wet = MapRegionClass::Array.Items[0];
		MapRegionClass const * const dry = MapRegionClass::Array.Items[1];
		std::snprintf(what, sizeof(what), "InitRegions MapType %d: the wet region and the dry one", mapType);
		Check(what, wet->Wet && !dry->Wet && wet->NumValidCells == 1 && dry->NumValidCells == (rings == 5 ? 42 : 50));
		int zero = 0;
		int one = 0;
		for (int y = 0; y < 16; ++y) {
			for (int x = 0; x < 16; ++x) {
				if (!W20r::Inside(x, y)) {
					continue;
				}
				int const steps = std::max(std::abs(x - 13), std::abs(y - 13));
				int const region = grid(x, y).MapRegionIndex;
				bool const flooded = rings == 5 && x == 7 && y == 7;
				int const expected = steps <= rings || flooded ? 0 : 1;
				if (region != expected) {
					std::printf("FAIL InitRegions MapType %d: (%d, %d) region %d, expected %d\n", mapType, x, y, region,
						expected);
					++W10a::failures;
				}
				zero += region == 0 ? 1 : 0;
				one += region == 1 ? 1 : 0;
			}
		}
		std::snprintf(what, sizeof(what), "InitRegions MapType %d: the counts", mapType);
		Check(what, zero == (rings == 5 ? 35 : 27) && one == (rings == 5 ? 42 : 50));
		std::snprintf(what, sizeof(what), "InitRegions MapType %d: +0x3C cleared, untouched at (10, 10)", mapType);
		Check(what, grid(10, 10).unknown_3C == -1 && grid(13, 13).unknown_3C == 0 && grid(5, 5).unknown_3C == 1);
		std::snprintf(what, sizeof(what), "InitRegions MapType %d: no tile laid, the levels kept", mapType);
		Check(what, Cell(8, 8)->IsoTileTypeIndex == 0xFFFF && Cell(5, 5)->IsoTileTypeIndex == 0xFFFF
			&& Cell(13, 13)->IsoTileTypeIndex == 20 && Cell(8, 8)->Level == 0);
		MapRegionClass::DeleteAll();
	}
	seed.MapType = savedType;
	world.Reset();
}

// Cleanup: +0x304 and +0x308 zeroed, the grid freed and null, the regions
// deleted (from the last), NextIndex 0, Overpass(true) (the crossing flags
// 0x100000, 0x200000 and the animation flag 0x20000 cleared on the walked
// cells), the radar's visible rectangle set from the map's (none usable
// here: the rectangle reset to (10000, 10000, 0, 0), unknown_1498 -1,
// and its picture made (nothing for an empty rectangle). The map's
// SetVisibleRect (0x567230) clips (0, 100, 0, 0) to the map's rectangle and
// pulls it 2 cells in: (2, 2, 0, 0); so a = 2 + 2 + 1 = 5, b = 4 - 2 + 2 = 4,
// unknown_1490 = b - a = -1 and unknown_1494 = (a + 0 - 1) - (b + 1 - 0) = -1.
void TestCleanup(W10a::World & world)
{
	world.Reset();
	MapClass & map = MapClass::Instance;
	MapSeedClass & seed = MapSeedClass::Instance;
	RectangleStruct const savedVisible = map.VisibleRect;
	map.VisibleRect = RectangleStruct{0, 100, 0, 0};
	RadarClass & radar = RadarClass::Instance;
	radar.unknown_rect_149C = RectangleStruct{1, 2, 3, 4};
	radar.unknown_1498 = 55;
	seed.unknown_304 = 5;
	seed.unknown_308 = 7;
	RMG::Cells = RMG::NewGrid();
	MapRegionClass::DeleteAll();
	MapRegionClass::NextIndex = 4;
	new MapRegionClass(At(6, 6));
	new MapRegionClass(At(7, 7));
	new MapRegionClass(At(8, 8));
	Cell(6, 6)->Flags = 0x100000 | 0x200000 | 0x20000 | 4;
	seed.Cleanup();
	Check("Cleanup: +0x304 and +0x308 zero", seed.unknown_304 == 0 && seed.unknown_308 == 0);
	Check("Cleanup: no grid", RMG::Cells == nullptr);
	Check("Cleanup: no regions, NextIndex 0", MapRegionClass::Array.Count == 0 && MapRegionClass::NextIndex == 0);
	CheckIs("Cleanup: Overpass cleared the flags", static_cast<long long>(Cell(6, 6)->Flags), 4);
	Check("Cleanup: the radar's rectangle reset", radar.unknown_rect_149C.X == 10000 && radar.unknown_rect_149C.Y == 10000
		&& radar.unknown_rect_149C.Width == 0 && radar.unknown_rect_149C.Height == 0 && radar.unknown_1498 == -1);
	CheckIs("Cleanup: unknown_1490", radar.unknown_1490, -1);
	CheckIs("Cleanup: unknown_1494", radar.unknown_1494, -1);
	Check("Cleanup: the visible rectangle clipped", map.VisibleRect.X == 2 && map.VisibleRect.Y == 2
		&& map.VisibleRect.Width == 0 && map.VisibleRect.Height == 0);
	// Again without a grid or regions: nothing to free.
	seed.unknown_304 = 1;
	seed.Cleanup();
	Check("Cleanup: no grid, no regions", seed.unknown_304 == 0 && RMG::Cells == nullptr && MapRegionClass::NextIndex == 0);
	map.VisibleRect = savedVisible;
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
	TestGameSaved();
	TestGreenShoreSides(world);
	TestRaiseCliffGaps(world);
	TestReportProgress();
	TestInitRegions(world);
	TestCleanup(world);
	AStarClass::MapCellDimension = dimension;
	if (W10a::failures != 0) {
		std::printf("%d failure(s)\n", W10a::failures);
		return 1;
	}
	std::printf("w27b17_rmgoutofline: all passed\n");
	return 0;
}
