// DisplayClass's One_Time, Init_Clear, LeftMouseButtonDown,
// SetWaypointMode, RightMouseButtonUp and NextObject (wave 17b, lower
// range). Expected values by hand from
// the disassembly. The game's idle work (Game::CallBack 0x48D080, which
// MapClass::Init_Clear calls; real since wave 19a) is counted at its
// in-game movie question (tests/w19l_callbackprobe.h).
// VERIFIES 0x4A8850
// VERIFIES 0x4A88C0
// VERIFIES 0x4AC380
// VERIFIES 0x4AC700
// VERIFIES 0x4AAD30
// VERIFIES 0x4AA380
#include "w15a_videostage.h"
#include "w19l_callbackprobe.h"

#include "display/displayclass.h"

#include "anim/animclass.h"

#include "game/globals.h"
#include "game/typeselecting.h"
#include "graphics/abuffer.h"
#include "graphics/surface.h"
#include "graphics/zbuffer.h"
#include "house/houseclass.h"
#include "map/waypointpathclass.h"
#include "mix/mixfileclass.h"
#include "runtime/crc.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "tactical/tacticalclass.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

DisplayClass & Map()
{
	static DisplayClass * const map = new DisplayClass;
	return *map;
}

int IdOf(char const * name)
{
	CRCEngine crc;
	return static_cast<int>(crc(name, static_cast<int>(std::strlen(name))));
}

void TestOneTime()
{
	DisplayClass & map = Map();
	// Set_View_Dimensions lays the sidebar out: the stage of
	// tests/w15a_videostage.h, a scenario and the sidebar's surface.
	W15aVideo::Stage stage;
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	DSurface::Sidebar = new BSurface(168, 400);
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr; // Set_View_Dimensions only keeps the bounds
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	map.unknown_pointer_14 = nullptr;

	// Both shapes are found in Retrieve's cache, by the CRC of the name.
	static int placeData = 1;
	static int shadowData = 2;
	MixFileClass::CacheNode * const savedRoot = MixFileClass::CacheRoot;
	MixFileClass::CacheRoot = nullptr;
	MixFileClass::CacheNode place{nullptr, nullptr, IdOf("PLACE.SHP"), &placeData};
	MixFileClass::CacheNode shadow{nullptr, nullptr, IdOf("SHADOW.SHP"), &shadowData};
	MixFileClass::CacheInsert(&place, &MixFileClass::CacheRoot);
	MixFileClass::CacheInsert(&shadow, &MixFileClass::CacheRoot);

	DisplayClass::PlaceShape = nullptr;
	DisplayClass::ShadowShape = nullptr;
	map.One_Time();
	Check("one time: MapClass's first", map.MaxWidth == 0x200 && map.MaxNumCells == 0x40000
		&& map.Cells.Capacity == 0x40000 && DisplayClass::Buttons == nullptr);
	Check("one time: the place shape", DisplayClass::PlaceShape == &placeData);
	Check("one time: the shadow shape", DisplayClass::ShadowShape == &shadowData);
	RectangleStruct expected;
	TacticalClass::ViewBounds(&expected);
	Check("one time: the battlefield is the tactical view's rectangle", DSurface::ViewBounds.X == expected.X
		&& DSurface::ViewBounds.Y == 0 && DSurface::ViewBounds.Width == 800 - 0xA8
		&& DSurface::ViewBounds.Height == 600 - 0x20 && W15aVideo::TacticalGadgetRect().Width == 800 - 0xA8);

	MixFileClass::CacheRoot = savedRoot;
	DSurface::ViewBounds = savedBounds;
	DSurface::WindowBounds = savedWindow;
	TacticalClass::Instance = savedTactical;
	DisplayClass::Buttons = savedButtons;
	ScenarioClass::Instance = savedScenario;
}

void TestInitClear()
{
	DisplayClass & map = Map();
	int idle = 0;
	CallBackProbe::Probe callBack([&]() { ++idle; });
	ZBuffer * const savedDepth = ZBuffer::Instance;
	ABuffer * const savedAlpha = ABuffer::Instance;
	// The depth and alpha buffers the game always has (MapClass::Init_Clear
	// fills them unchecked).
	ZBuffer depth(RectangleStruct{0, 0, 4, 2});
	ABuffer alpha(RectangleStruct{0, 0, 4, 2});
	ZBuffer::Instance = &depth;
	ABuffer::Instance = &alpha;

	static CellStruct foundation[1] = {{0x7FFF, 0x7FFF}};
	map.CurrentBuilding = reinterpret_cast<ObjectClass *>(&map);
	map.CurrentBuildingType = reinterpret_cast<ObjectTypeClass *>(&map);
	map.CurrentBuildingOwnerArrayIndex = 3;
	map.CurrentFoundation_Data = foundation;
	map.CurrentSWTypeIndex = 4;
	map.RepairMode = true;
	map.SellMode = true;
	map.PowerToggleMode = true;
	map.PlanningMode = true;
	map.PlaceBeaconMode = true;
	map.DraggingRectangle = true;
	map.unknown_bool_11D0 = true;
	map.LowestLevel = 2;
	for (LayerClass & layer : LayerArray) {
		layer.AddItem(reinterpret_cast<ObjectClass *>(&map));
	}

	map.Init_Clear();
	Check("init clear: MapClass's first", idle == 3 && map.LowestLevel == 13);
	Check("init clear: nothing being placed", map.CurrentBuilding == nullptr && map.CurrentBuildingType == nullptr
		&& map.CurrentBuildingOwnerArrayIndex == -1 && map.CurrentFoundation_Data == nullptr);
	Check("init clear: no superweapon aimed", map.CurrentSWTypeIndex == -1);
	Check("init clear: repair, sell, power modes off", !map.RepairMode && !map.SellMode && !map.PowerToggleMode);
	Check("init clear: planning and beacon modes kept", map.PlanningMode && map.PlaceBeaconMode);
	Check("init clear: no band", !map.DraggingRectangle && !map.unknown_bool_11D0);
	bool empty = true;
	for (LayerClass & layer : LayerArray) {
		empty = empty && layer.Count == 0;
	}
	Check("init clear: every layer emptied", empty);
	map.PlanningMode = false;
	map.PlaceBeaconMode = false;

	ZBuffer::Instance = savedDepth;
	ABuffer::Instance = savedAlpha;
	depth.ReleaseSurface();
	alpha.ReleaseSurface();
}

void TestLeftMouseButtonDown()
{
	DisplayClass & map = Map();
	static TacticalClass tactical{};
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = &tactical;
	RectangleStruct const savedBounds = DSurface::ViewBounds;
	DSurface::ViewBounds = RectangleStruct{10, 20, 300, 200};
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = nullptr;
	SHPStruct * const savedShape = DisplayClass::MouseShape;
	DisplayClass::MouseShape = nullptr;

	// Nothing without a band.
	map.DraggingRectangle = false;
	map.unknown_bool_11D0 = false;
	map.LeftMouseButtonDown(Point2D{100, 100});
	Check("down: nothing without a band", !map.DraggingRectangle && !tactical.Redrawing);

	// A band may start at (50, 60): 4 pixels away (3, 4 gives 5: more
	// than 4) starts it.
	map.unknown_bool_11D0 = true;
	map.unknown_11D4 = Point2D{50, 60};
	map.LeftMouseButtonDown(Point2D{52, 63}); // sqrt(13) = 3.6: 3
	Check("down: a short move does not start the band", !map.DraggingRectangle && map.unknown_bool_11D0);
	map.LeftMouseButtonDown(Point2D{50, 64}); // exactly 4: not more
	Check("down: four pixels do not start the band", !map.DraggingRectangle);
	DisplayClass::Instance.MouseCursorIndex = 7;
	DisplayClass::CursorShown = false;
	map.LeftMouseButtonDown(Point2D{53, 64}); // 5
	Check("down: five pixels start the band", map.DraggingRectangle && !map.unknown_bool_11D0);
	Check("down: the tactical band starts at the start point", tactical.Band.Left == 50 && tactical.Band.Top == 60
		&& tactical.Band.Right == 50 && tactical.Band.Bottom == 60 && tactical.Redrawing);
	Check("down: the global map's cursor is the default one", DisplayClass::Instance.MouseCursorIndex == 0
		&& DisplayClass::CursorShown);

	// Dragging: the point held to the view becomes the band's end.
	tactical.Redrawing = false;
	map.unknown_11DC = Point2D{50, 60};
	map.LeftMouseButtonDown(Point2D{-5, 500});
	Check("drag: held to the view", tactical.Band.Right == 0 && tactical.Band.Bottom == 199 && tactical.Redrawing);
	Check("drag: the map's corner is not moved", map.unknown_11DC.X == 50 && map.unknown_11DC.Y == 60);
	tactical.Redrawing = false;
	map.unknown_11DC = Point2D{299, 0};
	map.LeftMouseButtonDown(Point2D{400, -1});
	Check("drag: the same corner changes nothing", !tactical.Redrawing && tactical.Band.Right == 0);

	// In planning mode a band in progress is not dragged; one that may
	// start starts without the tactical band.
	tactical.ClearBand();
	map.PlanningMode = true;
	map.unknown_bool_11D0 = false;
	map.LeftMouseButtonDown(Point2D{100, 100});
	Check("planning: no drag", tactical.Band.Left == 0 && !tactical.Redrawing);
	map.unknown_bool_11D0 = true;
	map.DraggingRectangle = false;
	map.LeftMouseButtonDown(Point2D{150, 160});
	Check("planning: the band starts, the tactical view does not", map.DraggingRectangle && tactical.Band.Left == 0
		&& !tactical.Redrawing);
	map.PlanningMode = false;
	map.DraggingRectangle = false;

	DisplayClass::MouseShape = savedShape;
	WWMouseClass::Instance = savedMouse;
	DSurface::ViewBounds = savedBounds;
	TacticalClass::Instance = savedTactical;
}

// A mouse that counts slot 4.
class CountingMouse : public WWMouseClass
{
public:
	void ShowCursor() override { ++Shows; }
	int Shows = 0;
};

void TestWaypointMode()
{
	DisplayClass & map = Map();
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass player;
	HouseClass::CurrentPlayer = &player;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	CountingMouse mouse;
	WWMouseClass::Instance = &mouse;
	SHPStruct * const savedShape = DisplayClass::MouseShape;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = true; // the cursor calls change nothing

	map.CurrentBuildingType = nullptr;
	map.PlanningMode = false;
	map.RepairMode = map.SellMode = map.PowerToggleMode = map.PlaceBeaconMode = true;
	player.SelectedPathIndex = -1;

	// On: the first free path (all twelve are free) becomes the selected
	// one; the other modes are off.
	map.SetWaypointMode(1, false);
	Check("on: planning", map.PlanningMode);
	Check("on: the others off", !map.RepairMode && !map.SellMode && !map.PowerToggleMode && !map.PlaceBeaconMode);
	Check("on: the free path selected", player.SelectedPathIndex == 0);

	// Toggling to the same state changes nothing.
	map.SellMode = true;
	map.SetWaypointMode(1, false);
	Check("same: nothing", map.SellMode && map.PlanningMode);

	// Off: a waypoint being moved is put back and the mouse shown.
	WaypointClass moved{1, 2, 3};
	map.unknown_11BC = &moved;
	map.MovedWaypointStart = WaypointClass{10, 20, 30};
	map.SetWaypointMode(-1, false);
	Check("off: planning off, the sell mode off", !map.PlanningMode && !map.SellMode);
	Check("off: the waypoint back where it stood", moved.X == 10 && moved.Y == 20 && moved.Unknown_08 == 30);
	Check("off: forgotten, the mouse shown", map.unknown_11BC == nullptr && mouse.Shows == 1);
	map.SetWaypointMode(0, false);
	Check("off again: nothing", mouse.Shows == 1);

	// While a building is placed: nothing.
	map.CurrentBuildingType = reinterpret_cast<ObjectTypeClass *>(&map);
	map.SetWaypointMode(1, false);
	Check("placing: nothing", !map.PlanningMode);
	map.CurrentBuildingType = nullptr;

	// With keepPath the selected path stays.
	player.SelectedPathIndex = 5;
	map.SetWaypointMode(1, true);
	Check("keep: on, the selection kept", map.PlanningMode && player.SelectedPathIndex == 5);
	map.SetWaypointMode(0, true);

	DisplayClass::MouseShape = savedShape;
	WWMouseClass::Instance = savedMouse;
	HouseClass::CurrentPlayer = savedPlayer;
}

void TestRightMouseButtonUp()
{
	DisplayClass & map = Map();
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass player;
	HouseClass::CurrentPlayer = &player;
	player.SelectedPathIndex = -1;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	CountingMouse mouse;
	WWMouseClass::Instance = &mouse;
	SHPStruct * const savedShape = DisplayClass::MouseShape;
	DisplayClass::MouseShape = nullptr;
	DisplayClass::CursorShown = true; // the cursor calls change nothing but the index asked for

	// An object being placed; only its flags byte is read.
	static AnimClass placed;
	ObjectTypeClass * const type = reinterpret_cast<ObjectTypeClass *>(&map); // a marker, never read
	auto ready = [&](bool everything) {
		map.CurrentBuilding = nullptr;
		map.CurrentBuildingType = nullptr;
		map.CurrentBuildingOwnerArrayIndex = 3;
		map.CurrentFoundation_Data = nullptr;
		map.unknown_11BC = nullptr;
		map.RepairMode = map.SellMode = map.PowerToggleMode = map.PlanningMode = map.PlaceBeaconMode = everything;
		map.CurrentSWTypeIndex = everything ? 5 : -1;
		map.MouseCursorLastIndex = 9;
		Game::LastSelectionCommand = 2;
	};
	auto modes = [&](bool repair, bool sell, bool power, int super, bool planning, bool beacon) {
		return map.RepairMode == repair && map.SellMode == sell && map.PowerToggleMode == power
			&& map.CurrentSWTypeIndex == super && map.PlanningMode == planning && map.PlaceBeaconMode == beacon
			&& map.MouseCursorLastIndex == 0;
	};

	// A techno being placed goes first; the modes stay.
	ready(true);
	placed.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Techno) | static_cast<unsigned char>(AbstractFlag::Object);
	map.CurrentBuilding = &placed;
	map.CurrentBuildingType = type;
	map.RightMouseButtonUp(0);
	Check("up: the techno placed let go of", map.CurrentBuilding == nullptr && map.CurrentBuildingType == nullptr
		&& map.CurrentBuildingOwnerArrayIndex == -1 && map.CurrentFoundation_Data == nullptr);
	Check("up: the modes stay, the cursor the default", modes(true, true, true, 5, true, true)
		&& Game::LastSelectionCommand == 2);

	// Something else being placed is kept, and its type stops the repair
	// mode's end (SetRepairMode does nothing while a type is placed).
	ready(true);
	placed.AbstractFlags = static_cast<unsigned char>(AbstractFlag::Object);
	map.CurrentBuilding = &placed;
	map.CurrentBuildingType = type;
	map.RightMouseButtonUp(0);
	Check("up: not a techno: kept, the repair mode too", map.CurrentBuilding == &placed
		&& map.CurrentBuildingType == type && map.CurrentBuildingOwnerArrayIndex == 3
		&& modes(true, true, true, 5, true, true));

	// The repair, sell and power modes each end the others but the
	// superweapon.
	ready(true);
	map.RightMouseButtonUp(0);
	Check("up: repair first, the others with it", modes(false, false, false, 5, false, false));
	ready(true);
	map.RepairMode = false;
	map.RightMouseButtonUp(0);
	Check("up: then sell", modes(false, false, false, 5, false, false));
	ready(true);
	map.RepairMode = map.SellMode = false;
	map.RightMouseButtonUp(0);
	Check("up: then power", modes(false, false, false, 5, false, false));

	// The superweapon alone; then planning; then the beacon.
	ready(true);
	map.RepairMode = map.SellMode = map.PowerToggleMode = false;
	map.RightMouseButtonUp(0);
	Check("up: then the superweapon", modes(false, false, false, -1, true, true));
	map.MouseCursorLastIndex = 9;
	map.RightMouseButtonUp(0);
	Check("up: then planning", !map.PlanningMode && map.MouseCursorLastIndex == 0);
	ready(false);
	map.PlaceBeaconMode = true;
	map.RightMouseButtonUp(0);
	Check("up: then the beacon", modes(false, false, false, -1, false, false) && Game::LastSelectionCommand == 2);

	// Nothing: the selection is dropped.
	ready(false);
	map.RightMouseButtonUp(0);
	Check("up: nothing on: the selection dropped", modes(false, false, false, -1, false, false)
		&& Game::LastSelectionCommand == 0);

	map.CurrentBuilding = nullptr;
	map.CurrentBuildingType = nullptr;
	DisplayClass::MouseShape = savedShape;
	WWMouseClass::Instance = savedMouse;
	HouseClass::CurrentPlayer = savedPlayer;
}

// An object that says whether it may be picked (slots 25 and 79).
class Pickable : public AnimClass
{
public:
	Pickable(bool techno, bool selectable, bool now) : Selectable(selectable), Now(now)
	{
		AbstractFlags = techno ? static_cast<unsigned char>(AbstractFlag::Techno) : 0;
	}
	bool IsSelectable() const override { return Selectable; }
	bool CanBeSelectedNow() const override { return Now; }
	bool Selectable;
	bool Now;
};

void TestNextObject()
{
	DisplayClass & map = Map();
	static Pickable g0(true, true, true);
	static Pickable g1(true, true, true);
	static Pickable a0(true, false, true);
	static Pickable t0(true, true, true);
	static Pickable t1(true, true, false);
	static Pickable t2(false, true, true);
	static Pickable stranger(true, true, true);
	for (int layer = 0; layer < 5; ++layer) {
		LayerArray[layer].Clear();
	}
	// The walk: Top last to first (t2, t1, t0), Air (a0), Ground (g1, g0).
	LayerArray[2].AddItem(&g0);
	LayerArray[2].AddItem(&g1);
	LayerArray[2].AddItem(nullptr);
	LayerArray[3].AddItem(&a0);
	LayerArray[4].AddItem(&t0);
	LayerArray[4].AddItem(&t1);
	LayerArray[4].AddItem(&t2);
	LayerArray[1].AddItem(&stranger); // the Surface layer is not walked
	Check("next: none given, the first", map.NextObject(nullptr) == &t0);
	Check("next: after the first, the Ground layer's last", map.NextObject(&t0) == &g1);
	Check("next: then its first", map.NextObject(&g1) == &g0);
	Check("next: past the end, the first again", map.NextObject(&g0) == &t0);
	Check("next: one that does not count, the first", map.NextObject(&a0) == &t0 && map.NextObject(&t2) == &t0);
	Check("next: one not on the layers walked, the first", map.NextObject(&stranger) == &t0);
	t0.Now = false;
	g0.Selectable = false;
	g1.AbstractFlags = 0;
	Check("next: none counts, none", map.NextObject(nullptr) == nullptr && map.NextObject(&t0) == nullptr);
	for (int layer = 0; layer < 5; ++layer) {
		LayerArray[layer].Clear();
	}
}

} // namespace

int main()
{
	TestOneTime();
	TestInitClear();
	TestLeftMouseButtonDown();
	TestWaypointMode();
	TestRightMouseButtonUp();
	TestNextObject();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
