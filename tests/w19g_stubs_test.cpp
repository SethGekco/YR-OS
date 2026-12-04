// The small members of the map layers and the tactical view (wave 19g):
// GScreenClass's Init, three empty or one-line slots of the display and
// mouse layers, the sidebar's empty cameo-text setter, a strip's
// constructor, the tactical view's loading constructor and destructor, a
// waypoint path's Clear and the stand-in cell's initializer. Expected
// values by hand from the disassembly.
// VERIFIES 0x4F42B0
// VERIFIES 0x40D250
// VERIFIES 0x40D280
// VERIFIES 0x4AAD20
// VERIFIES 0x6A4FF0
// VERIFIES 0x6A80A0
// VERIFIES 0x6D1E30
// VERIFIES 0x6DC470
// VERIFIES 0x6D1E80 (the complete destructor the deleting one 0x6DC470 has inline)
// VERIFIES 0x763BE0
// VERIFIES 0x565060
#include "w19l_callbackprobe.h"
#include "w25f_mapbuffers.h"

#include "display/displayclass.h"
#include "display/displaytacticalclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "map/mouseclass.h"
#include "map/waypointpathclass.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"
#include "ui/tooltipmanager.h"

#include <cstdio>
#include <cstring>
#include <new>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

GadgetClass ButtonProbe;

void TestGScreenInit()
{
	// Slot 6: the map object's Init_Clear (MouseClass's: the cursor
	// forgotten) and Init_IO (ScrollClass's, down to the display layer's:
	// the battlefield's gadget made the button list). The sidebar hidden
	// and its art not loaded, so the tab layer stops after the sidebar's
	// part (as in w16a_videoreset).
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	Surface * const savedSidebar = DSurface::Sidebar;
	BSurface sidebarSurface(168, 400);
	DSurface::Sidebar = &sidebarSurface;
	ToolTipManager tips;
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	MouseClass & map = MouseClass::Instance;
	map.IsSidebarActive = false;
	TabClass::unknown_B0FC0C = false;
	DisplayClass::Buttons = &ButtonProbe;
	map.MouseCursorLastIndex = 7;
	map.MouseCursorIsMini = true;
	// The game's idle work between MapClass::Init_Clear's steps services
	// the sound (a pending seam of the network pass).
	CallBackProbe::Probe sound([] {});
	map.GScreenInit(3);
	Check("init: the cursor forgotten", map.MouseCursorLastIndex == 0 && !map.MouseCursorIsMini);
	Check("init: the buttons laid out", DisplayClass::Buttons == &DisplayTacticalClass::Instance);
	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;
	DSurface::Sidebar = savedSidebar;
	ScenarioClass::Instance = savedScenario;
}

void TestSlots()
{
	MouseClass & map = MouseClass::Instance;
	// MouseClass's slot 40: the cursor asked for last.
	map.MouseCursorLastIndex = 0x2A;
	Check("last cursor", map.GetLastMouseCursor() == 0x2A);
	// Slots 43 and 44 of the lower layers and the cameo-text setter:
	// nothing.
	int const lastX = map.unknown_int_5550;
	Point2D point{5, 6};
	map.DisplayClass::RightMouseButtonClick(&point);
	map.vt_entry_AC(9);
	map.SetCameoTextShown(true);
	Check("empty slots: nothing", map.unknown_int_5550 == lastX && map.GetLastMouseCursor() == 0x2A);
	map.MouseCursorLastIndex = 0;
}

void TestStrip()
{
	// The constructor over a strip full of other values: what it writes,
	// what it keeps (AllowedToDraw, each cameo's unknown_10 and
	// FlashEndFrame).
	alignas(StripClass) static unsigned char memory[sizeof(StripClass)];
	std::memset(memory, 0x5A, sizeof memory);
	StripClass & strip = *reinterpret_cast<StripClass *>(memory);
	Unsorted::CurrentFrame = 321;
	strip.Construct();
	unsigned char allowed;
	std::memcpy(&allowed, &memory[0x1C], 1);
	Check("strip: progress", strip.Progress.Value == 0 && !strip.Progress.HasChanged
		&& strip.Progress.Timer.StartTime == 321 && strip.Progress.Timer.TimeLeft == 0 && strip.Progress.Rate == 0
		&& strip.Progress.Step == 1);
	Check("strip: corner and bounds", strip.Location.X == 0 && strip.Location.Y == 0 && strip.Bounds.X == 0
		&& strip.Bounds.Y == 0 && strip.Bounds.Width == 0 && strip.Bounds.Height == 0);
	Check("strip: index and flags", strip.Index == 0 && strip.NeedsRedraw && strip.unknown_3D == 0
		&& strip.unknown_3E == 0 && strip.unknown_3F == 0 && strip.unknown_40 == 0xFFFFFFFFu);
	Check("strip: counts", strip.TopRowIndex == 0 && strip.unknown_48 == 0 && strip.unknown_4C == 0
		&& strip.unknown_50 == 0 && strip.CameoCount == 0);
	Check("strip: AllowedToDraw kept", allowed == 0x5A);
	bool cameos = true;
	for (BuildType const & cameo : strip.Cameos) {
		cameos = cameos && cameo.ItemIndex == 0 && cameo.ItemType == AbstractType::None && !cameo.IsAlt
			&& cameo.CurrentFactory == nullptr && cameo.unknown_10 == 0x5A5A5A5Au && cameo.FlashEndFrame == 0x5A5A5A5A
			&& cameo.Progress.Value == 0 && cameo.Progress.Timer.StartTime == 321 && cameo.Progress.Step == 1;
	}
	Check("strip: the 75 cameos", cameos);
}

void TestTactical()
{
	TacticalClass * const saved = TacticalClass::Instance;
	{
		TacticalClass view;
		Check("view: Instance", TacticalClass::Instance == &view);
		// The loading constructor: the countdown started on the system
		// clock with nothing left, the rest as it was.
		view.StartTime.StartTime = -5;
		view.StartTime.TimeLeft = 99;
		view.SelectableCount = 12;
		unsigned const before = SystemTimer::GetTime();
		view.ConstructNoInit();
		unsigned const after = SystemTimer::GetTime();
		Check("no init: the countdown", static_cast<unsigned>(view.StartTime.StartTime) >= before
			&& static_cast<unsigned>(view.StartTime.StartTime) <= after && view.StartTime.TimeLeft == 0);
		Check("no init: the rest kept", view.SelectableCount == 12);
	}
	Check("destroyed: Instance null", TacticalClass::Instance == nullptr);
	{
		// Whichever view Instance names.
		TacticalClass first;
		TacticalClass * const other = new TacticalClass;
		Check("second view: Instance", TacticalClass::Instance == other);
		TacticalClass::Instance = &first;
		delete other;
		Check("another destroyed: Instance null all the same", TacticalClass::Instance == nullptr);
	}
	TacticalClass::Instance = saved;
}

void TestWaypointPath()
{
	WaypointPathClass * const path = new WaypointPathClass(3);
	path->Waypoints.AddItem(WaypointClass{1, 2, 3});
	path->Waypoints.AddItem(WaypointClass{4, 5, 6});
	path->CurrentWaypointIndex = 1;
	path->Clear();
	Check("path: emptied", path->Waypoints.Count == 0 && path->CurrentWaypointIndex == -1);
	// Kept, as the planning paths are.
}

void TestInvalidCell()
{
	// The static cell as CellClass's constructor made it.
	CellClass const & cell = MapClass::InvalidCell;
	Check("invalid cell: the constructor's", cell.IsoTileTypeIndex == 0xFFFF && cell.VisibleFrame == -1
		&& cell.ShroudCounter == 1 && cell.Visibility == -2 && cell.Foggedness == -2);
}

} // namespace

int main()
{
	TestInvalidCell(); // before anything touches it
	TestGScreenInit();
	TestSlots();
	TestStrip();
	TestTactical();
	TestWaypointPath();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
