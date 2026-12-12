// VERIFIES 0x731D00 (Game::SetLastSelectionCommand), VERIFIES 0x68BCB0
// (ScenarioClass::NextUniqueID), VERIFIES 0x555AC0
// (ScenarioClass::ScenarioLighting), VERIFIES 0x6551C0
// (RadarClass::QueueCell), VERIFIES 0x6565A0 (RadarClass::RefreshCell),
// VERIFIES 0x661020 (BlendColors), VERIFIES 0x661190 (ScaleColor) and
// VERIFIES 0x6D8700 (TacticalClass::GetOcclusion), VERIFIES 0x689760
// (ScenarioClass::GetGlobalVariable), VERIFIES 0x689A00
// (ScenarioClass::GetLocalVariable), VERIFIES 0x68BD00
// (ScenarioClass::GetWaypointCoords3D) and VERIFIES 0x71FA30
// (TEventClass::GetHouse). Expected values worked
// out by hand from the disassembly; the occlusion frames are the bytes of
// the executable's table at 0x7F4194.
#include "cell/cellclass.h"
#include "color/colorstruct.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "game/typeselecting.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "radar/radarclass.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "trigger/teventclass.h"

#include <cstdint>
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

// A 0x40000-entry map with cells only where the test puts them.
struct Board
{
	Board() : Cells(0x40000, nullptr), Storage(64)
	{
		MapClass::Instance.Cells.Items = Cells.data();
		MapClass::Instance.Cells.Capacity = static_cast<int>(Cells.size());
	}
	~Board()
	{
		MapClass::Instance.Cells.Items = nullptr;
		MapClass::Instance.Cells.Capacity = 0;
	}
	CellClass & Put(short x, short y)
	{
		CellClass & cell = Storage[static_cast<std::size_t>(Used++)];
		cell.MapCoords = CellStruct{x, y};
		Cells[static_cast<std::size_t>(y * 0x200 + x)] = &cell;
		return cell;
	}
	std::vector<CellClass *> Cells;
	std::vector<CellClass> Storage;
	int Used = 0;
};

void TestSelectionCommand()
{
	Game::LastSelectionCommand = 5;
	Game::SelectionCommandFlag = true;
	Game::SetLastSelectionCommand(3);
	Check("SetLastSelectionCommand stores the command", Game::LastSelectionCommand == 3);
	Check("SetLastSelectionCommand clears the flag", !Game::SelectionCommandFlag);
	Game::SetLastSelectionCommand(0);
	Check("SetLastSelectionCommand(0)", Game::LastSelectionCommand == 0 && !Game::SelectionCommandFlag);
}

void TestUniqueID()
{
	static ScenarioClass scenario;
	scenario.UniqueID = 1000000;
	Check("NextUniqueID returns the new count", scenario.NextUniqueID() == 1000001);
	Check("NextUniqueID keeps it", scenario.UniqueID == 1000001);
	Check("NextUniqueID counts on", scenario.NextUniqueID() == 1000002);
}

void TestScenarioLighting()
{
	int const saved = GameOptionsClass::Instance.DetailLevel;
	// 1000 = 0b1111101000, 999 = 0b1111100111.
	struct Case { int detail; int red; int green; int blue; };
	Case const cases[] = {
		{3, 1000, 0, 999},
		{2, 992, 0, 992},
		{1, 960, 0, 960},
		{0, 896, 0, 896},
	};
	for (Case const & c : cases) {
		GameOptionsClass::Instance.DetailLevel = c.detail;
		int red = 1500;
		int green = -5;
		int blue = 999;
		ScenarioClass::ScenarioLighting(&red, &green, &blue);
		Check("ScenarioLighting red", red == c.red);
		Check("ScenarioLighting green", green == c.green);
		Check("ScenarioLighting blue", blue == c.blue);
	}
	// A value below the mask's step disappears; 0 stays 0.
	GameOptionsClass::Instance.DetailLevel = 2;
	int a = 31;
	int b = 32;
	int c = 0;
	ScenarioClass::ScenarioLighting(&a, &b, &c);
	Check("ScenarioLighting small values", a == 0 && b == 32 && c == 0);
	GameOptionsClass::Instance.DetailLevel = saved;
}

void TestQueueCell()
{
	RadarClass radar;
	CellStruct const first{3, 4};
	CellStruct const second{4, 3};
	radar.QueueCell(&first);
	Check("QueueCell appends", radar.unknown_cells_1224.Count == 1 && radar.unknown_cells_1224.Items[0] == first);
	Check("QueueCell flags the radar", radar.unknown_bool_14D9);

	// A queued cell is found and nothing happens, the flag included.
	radar.unknown_bool_14D9 = false;
	radar.QueueCell(&first);
	Check("QueueCell keeps one entry per cell", radar.unknown_cells_1224.Count == 1);
	Check("QueueCell leaves the flag for a queued cell", !radar.unknown_bool_14D9);

	radar.QueueCell(&second);
	Check("QueueCell second cell", radar.unknown_cells_1224.Count == 2 && radar.unknown_cells_1224.Items[1] == second);
	Check("QueueCell second cell flag", radar.unknown_bool_14D9);

	// A full vector that may not grow drops the cell; the flag is set all
	// the same.
	RadarClass full;
	CellStruct storage[1];
	full.unknown_cells_1224.SetCapacity(1, storage);
	full.unknown_cells_1224.CapacityIncrement = 0;
	full.QueueCell(&first);
	full.unknown_bool_14D9 = false;
	full.QueueCell(&second);
	Check("QueueCell full vector", full.unknown_cells_1224.Count == 1 && full.unknown_cells_1224.Items[0] == first);
	Check("QueueCell full vector still flags", full.unknown_bool_14D9);
}

// A radar with a surface and a bit array of its own.
struct RadarRig
{
	RadarRig(int width, int height) : Screen(width, height), Bits(static_cast<std::size_t>(width * height / 8 + 1), 0)
	{
		Radar.unknown_121C = &Screen;
		Radar.unknown_1274 = Bits.data();
		Radar.unknown_points_125C.CapacityIncrement = 64;
	}
	// The radar's destructor frees its pictures (FreePictures 0x655A90):
	// the surface and the bits are the rig's.
	~RadarRig()
	{
		Radar.unknown_121C = nullptr;
		Radar.unknown_1274 = nullptr;
	}
	bool Has(int x, int y) const
	{
		for (int i = 0; i < Radar.unknown_points_125C.Count; ++i) {
			if (Radar.unknown_points_125C.Items[i].X == x && Radar.unknown_points_125C.Items[i].Y == y) {
				return true;
			}
		}
		return false;
	}
	BSurface Screen;
	std::vector<unsigned char> Bits;
	RadarClass Radar;
};

void TestRefreshCell()
{
	RectangleStruct const savedVisible = MapClass::Instance.VisibleRect;
	MapClass::Instance.VisibleRect = RectangleStruct{0, 0, 100, 100};
	CellStruct const cell{7, 6};

	// Column 10 - 6 + 7 = 11, row 6 - 5 + 7 = 8, two wide: pixels
	// 22 - 1 .. 26 + 1 (exclusive) by 16 - 1 .. 18 + 1 (exclusive).
	{
		RadarRig rig(64, 48);
		rig.Radar.unknown_1490 = 10;
		rig.Radar.unknown_1498 = 5;
		rig.Radar.unknown_1240 = 40;
		rig.Radar.unknown_1244 = 30;
		rig.Radar.RadarSizeFactor = 2.0f;
		rig.Radar.RefreshCell(&cell);
		Check("RefreshCell pixel count", rig.Radar.unknown_points_125C.Count == 24);
		Check("RefreshCell corners", rig.Has(21, 15) && rig.Has(26, 18) && !rig.Has(20, 15) && !rig.Has(27, 18)
			&& !rig.Has(21, 14) && !rig.Has(21, 19));
		Check("RefreshCell flags the radar", rig.Radar.unknown_bool_14D9);
	}
	// The products are truncated: 11 * 1.5 = 16.5 -> 16 - 1, 13 * 1.5 =
	// 19.5 -> 19 + 1, 8 * 1.5 = 12 - 1, 9 * 1.5 = 13.5 -> 13 + 1.
	{
		RadarRig rig(64, 48);
		rig.Radar.unknown_1490 = 10;
		rig.Radar.unknown_1498 = 5;
		rig.Radar.unknown_1240 = 40;
		rig.Radar.unknown_1244 = 30;
		rig.Radar.RadarSizeFactor = 1.5f;
		rig.Radar.RefreshCell(&cell);
		Check("RefreshCell truncation count", rig.Radar.unknown_points_125C.Count == 15);
		Check("RefreshCell truncation corners", rig.Has(15, 11) && rig.Has(19, 13) && !rig.Has(20, 13) && !rig.Has(15, 14));
	}
	// The right edge of the playable area (column 2 * 6 - 1): one wide.
	{
		RadarRig rig(64, 48);
		rig.Radar.VisibleRect.Width = 6; // the radar's own map part (+0x104; wave 19g merge)
		rig.Radar.unknown_1490 = 10;
		rig.Radar.unknown_1498 = 5;
		rig.Radar.unknown_1240 = 40;
		rig.Radar.unknown_1244 = 30;
		rig.Radar.RadarSizeFactor = 2.0f;
		rig.Radar.RefreshCell(&cell);
		Check("RefreshCell right edge", rig.Radar.unknown_points_125C.Count == 16 && rig.Has(24, 18) && !rig.Has(25, 18));
		MapClass::Instance.VisibleRect.Width = 100;
	}
	// Column -1 is drawn as column 0, one wide; the edges stop at 0.
	{
		RadarRig rig(64, 48);
		CellStruct const edge{2, 3};
		rig.Radar.unknown_1490 = 0;
		rig.Radar.unknown_1498 = 5;
		rig.Radar.unknown_1240 = 40;
		rig.Radar.unknown_1244 = 30;
		rig.Radar.RadarSizeFactor = 2.0f;
		rig.Radar.RefreshCell(&edge);
		Check("RefreshCell left edge", rig.Radar.unknown_points_125C.Count == 9 && rig.Has(0, 0) && rig.Has(2, 2) && !rig.Has(3, 0));
	}
	// The surface's size bounds the far edges.
	{
		RadarRig rig(23, 17);
		rig.Radar.unknown_1490 = 10;
		rig.Radar.unknown_1498 = 5;
		rig.Radar.unknown_1240 = 40;
		rig.Radar.unknown_1244 = 30;
		rig.Radar.RadarSizeFactor = 2.0f;
		rig.Radar.RefreshCell(&cell);
		Check("RefreshCell surface bounds", rig.Radar.unknown_points_125C.Count == 4 && rig.Has(21, 15) && rig.Has(22, 16));
	}
	// Outside the radar's rectangle, or without a surface: nothing.
	{
		RadarRig rig(64, 48);
		rig.Radar.unknown_1490 = 10;
		rig.Radar.unknown_1498 = 5;
		rig.Radar.unknown_1240 = 5;
		rig.Radar.unknown_1244 = 30;
		rig.Radar.RadarSizeFactor = 2.0f;
		rig.Radar.RefreshCell(&cell);
		Check("RefreshCell outside the rectangle", rig.Radar.unknown_points_125C.Count == 0 && !rig.Radar.unknown_bool_14D9);
		rig.Radar.unknown_1240 = 40;
		rig.Radar.unknown_121C = nullptr;
		rig.Radar.RefreshCell(&cell);
		Check("RefreshCell without a surface", rig.Radar.unknown_points_125C.Count == 0);
	}
	MapClass::Instance.VisibleRect = savedVisible;
}

bool Same(ColorStruct const & color, int r, int g, int b)
{
	return color.R == r && color.G == g && color.B == b;
}

void TestColors()
{
	ColorStruct const from{0, 100, 255};
	ColorStruct const to{255, 200, 0};
	ColorStruct result{1, 2, 3};
	// 63.75, 75 + 50, 191.25.
	Check("BlendColors returns the result", BlendColors(&result, &from, &to, 0.25f) == &result);
	Check("BlendColors quarter", Same(result, 63, 125, 191));
	BlendColors(&result, &from, &to, 0.0f);
	Check("BlendColors 0", Same(result, 0, 100, 255));
	BlendColors(&result, &from, &to, 1.0f);
	Check("BlendColors 1", Same(result, 255, 200, 0));
	// Past the ends the channels are held: 510, 300, -255.
	BlendColors(&result, &from, &to, 2.0f);
	Check("BlendColors beyond", Same(result, 255, 255, 0));
	// -255, 0, 510.
	BlendColors(&result, &from, &to, -1.0f);
	Check("BlendColors before", Same(result, 0, 0, 255));

	ColorStruct const color{10, 100, 200};
	Check("ScaleColor returns the result", ScaleColor(&result, &color, 1.5f) == &result);
	Check("ScaleColor 1.5", Same(result, 15, 150, 255));
	ScaleColor(&result, &color, -1.0f);
	Check("ScaleColor negative", Same(result, 0, 0, 0));
	// 0.3f is a little above 0.3: 3.0000001, 30.000001, 60.000002.
	ScaleColor(&result, &color, 0.3f);
	Check("ScaleColor 0.3", Same(result, 3, 30, 60));
	// 0.7f is a little below 0.7: 6.9999999 -> 6, 69.999999 -> 69, 139.
	ScaleColor(&result, &color, 0.7f);
	Check("ScaleColor 0.7 truncates", Same(result, 6, 69, 139));
}

void TestOcclusion()
{
	static TacticalClass tactical;
	Board board;
	CellStruct const at{10, 10};
	unsigned const mapped = static_cast<unsigned>(AltCellFlag::Mapped);
	unsigned const noFog = static_cast<unsigned>(AltCellFlag::NoFog);

	CellClass & centre = board.Put(10, 10);
	// Neither mapped nor fog-free: hidden completely.
	centre.AltFlags = 0;
	Check("GetOcclusion hidden cell", tactical.GetOcclusion(at, false) == -2);
	// Fog-free but not mapped: no picture.
	centre.AltFlags = noFog;
	Check("GetOcclusion unmapped fog-free cell", tactical.GetOcclusion(at, false) == -1);
	// Mapped, every neighbour off the board (InvalidCell, not mapped).
	centre.AltFlags = mapped;
	MapClass::InvalidCell.AltFlags = 0;
	MapClass::InvalidCell.Flags = 0;
	Check("GetOcclusion all neighbours hidden", tactical.GetOcclusion(at, false) == -2);

	CellClass * around[3][3] = {};
	for (short dy = -1; dy <= 1; ++dy) {
		for (short dx = -1; dx <= 1; ++dx) {
			if (dx != 0 || dy != 0) {
				CellClass & cell = board.Put(static_cast<short>(10 + dx), static_cast<short>(10 + dy));
				cell.AltFlags = mapped;
				cell.Flags = 2;
				around[dy + 1][dx + 1] = &cell;
			}
		}
	}
	Check("GetOcclusion nothing hidden", tactical.GetOcclusion(at, false) == -1);

	// One hidden neighbour at a time: table entries 0x40, 0x80, 0x01,
	// 0x20, 0x02, 0x10, 0x08, 0x04.
	struct Case { int dx; int dy; int frame; };
	Case const cases[] = {
		{-1, -1, 32}, {0, -1, 1}, {1, -1, 33}, {-1, 0, 8},
		{1, 0, 2}, {-1, 1, 35}, {0, 1, 4}, {1, 1, 34},
	};
	for (Case const & c : cases) {
		CellClass & cell = *around[c.dy + 1][c.dx + 1];
		cell.AltFlags = noFog;  // fog-free does not count as mapped
		Check("GetOcclusion one hidden neighbour (shroud)", tactical.GetOcclusion(at, false) == c.frame);
		cell.AltFlags = mapped;
		cell.Flags = 1;
		centre.Flags = 2;
		Check("GetOcclusion one hidden neighbour (fog)", tactical.GetOcclusion(at, true) == c.frame);
		cell.Flags = 2;
	}
	// Two neighbours: (+1, 0) and (0, +1) is entry 0x0A = 6.
	around[1][2]->AltFlags = 0;
	around[2][1]->AltFlags = 0;
	Check("GetOcclusion two hidden neighbours", tactical.GetOcclusion(at, false) == 6);
	around[1][2]->AltFlags = mapped;
	around[2][1]->AltFlags = mapped;

	// The fog reads the other word: bits 0x1 and 0x2.
	centre.Flags = 0;
	Check("GetOcclusion fogged cell", tactical.GetOcclusion(at, true) == -2);
	centre.Flags = 1;
	Check("GetOcclusion fog, bit 1 only", tactical.GetOcclusion(at, true) == -1);
	centre.Flags = 2;
	Check("GetOcclusion fog, nothing hidden", tactical.GetOcclusion(at, true) == -1);
	centre.AltFlags = 0;
	Check("GetOcclusion fog ignores AltFlags", tactical.GetOcclusion(at, true) == -1);
}

void TestScenarioVariables()
{
	static ScenarioClass scenario;
	scenario.GlobalVariables[0].Value = true;
	scenario.GlobalVariables[49].Value = true;
	scenario.LocalVariables[0].Value = true;
	scenario.LocalVariables[99].Value = true;
	// The value byte sits 0x28 into each 0x29-byte record; the locals
	// start 50 records (0x802 bytes) after the globals.
	Check("variable record is 0x29 bytes", sizeof(ScenarioVariable) == 0x29);
	Check("local variables follow the 50 globals",
		reinterpret_cast<char const *>(&scenario.LocalVariables[0]) - reinterpret_cast<char const *>(&scenario.GlobalVariables[0]) == 0x248A - 0x1C88);

	bool value = false;
	Check("GetGlobalVariable 0", scenario.GetGlobalVariable(0, &value) && value);
	value = true;
	Check("GetGlobalVariable 1 is clear", scenario.GetGlobalVariable(1, &value) && !value);
	Check("GetGlobalVariable 49", scenario.GetGlobalVariable(49, &value) && value);
	value = false;
	Check("GetGlobalVariable 50 is out of range", !scenario.GetGlobalVariable(50, &value) && !value);
	value = true;
	Check("GetGlobalVariable -1 is out of range", !scenario.GetGlobalVariable(-1, &value) && value);

	value = false;
	Check("GetLocalVariable 0", scenario.GetLocalVariable(0, &value) && value);
	Check("GetLocalVariable 50 is clear", scenario.GetLocalVariable(50, &value) && !value);
	Check("GetLocalVariable 99", scenario.GetLocalVariable(99, &value) && value);
	value = false;
	Check("GetLocalVariable 100 is out of range", !scenario.GetLocalVariable(100, &value) && !value);
	value = true;
	Check("GetLocalVariable -1 is out of range", !scenario.GetLocalVariable(-1, &value) && value);
}

void TestWaypointCoords3D()
{
	static ScenarioClass scenario;
	Board board;
	int const savedBridge = InitialValues::g_b054bc;
	int const savedLevel = Unsorted::LevelHeight;
	Unsorted::LevelHeight = 104;
	InitialValues::g_b054bc = 416;

	CellClass & cell = board.Put(7, 9);
	cell.Level = 2;
	cell.SlopeIndex = 0;
	cell.Flags = 0;
	scenario.Waypoints[5] = CellStruct{7, 9};

	// Centre of cell (7, 9): 7 * 256 + 128 = 1920, 9 * 256 + 128 = 2432;
	// level 2 of 104 leptons = 208.
	CoordStruct coords{-1, -1, -1};
	CoordStruct * const returned = scenario.GetWaypointCoords3D(&coords, 5);
	Check("GetWaypointCoords3D returns its result", returned == &coords);
	Check("GetWaypointCoords3D ground cell", coords.X == 1920 && coords.Y == 2432 && coords.Z == 208);
	// Either bridge bit lifts it by the bridge height: 208 + 416 = 624.
	cell.Flags = 0x100;
	scenario.GetWaypointCoords3D(&coords, 5);
	Check("GetWaypointCoords3D bridge head", coords.X == 1920 && coords.Y == 2432 && coords.Z == 624);
	cell.Flags = 0x400;
	scenario.GetWaypointCoords3D(&coords, 5);
	Check("GetWaypointCoords3D bridge bit 0x400", coords.Z == 624);
	cell.Flags = 0x200 | 0x800 | 0xFF;
	scenario.GetWaypointCoords3D(&coords, 5);
	Check("GetWaypointCoords3D other bits do not lift", coords.Z == 208);

	InitialValues::g_b054bc = savedBridge;
	Unsorted::LevelHeight = savedLevel;
}

void TestEventHouse()
{
	static TEventClass event;
	Check("GetHouse of a fresh event", event.GetHouse() == nullptr);
	HouseClass * const house = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1234));
	event.House = house;
	Check("GetHouse answers the house", event.GetHouse() == house);
	event.House = nullptr;
}

} // namespace

int main()
{
	TestSelectionCommand();
	TestUniqueID();
	TestScenarioLighting();
	TestQueueCell();
	TestRefreshCell();
	TestColors();
	TestOcclusion();
	TestScenarioVariables();
	TestWaypointCoords3D();
	TestEventHouse();
	if (failures == 0) {
		std::printf("ok\n");
	}
	return failures == 0 ? 0 : 1;
}
