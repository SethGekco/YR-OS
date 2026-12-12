// The map layers' constructors and destructors (wave 25a). The one map
// object (MouseClass::Instance, its initializer 0x40D190) is read first
// thing in main: what the constructors MouseClass 0x5BDA40, ScrollClass
// 0x692290, TabClass 0x6CFE20, SidebarClass 0x6A4E60 and GScreenClass
// 0x4F4220 stored at start-up (the button indices looked up in the table
// Team01, Team02, Team03, TypeSelect, Deploy, AttackMove, Guard, Beacon,
// Stop, PlanningMode, Cheer; the planning mode's notice sink set to the
// map's notice part), and the 240 sidebar buttons of 0x6A4DC0
// (ControlClass(0, 0, 0, 0x3C, 0x30, 0x19, false)). Then each layer made on
// the heap and deleted: the deleting destructors run the radar layer's
// body (0x652C00, FreePictures: every picture and buffer lent to it is
// freed) and free the block; GScreenClass's frees only its block. The
// frees are seen through this test's own operator delete. Expected values
// by hand from the disassembly.
// VERIFIES 0x40D190
// VERIFIES 0x5BDA40
// VERIFIES 0x692290
// VERIFIES 0x6CFE20
// VERIFIES 0x6A4E60
// VERIFIES 0x4F4220
// VERIFIES 0x6A4DC0
// VERIFIES 0x652C00
// VERIFIES 0x6587A0
// VERIFIES 0x6404B0
// VERIFIES 0x6AC7F0
// VERIFIES 0x5BE9E0
// VERIFIES 0x6938F0
// VERIFIES 0x40D290
// VERIFIES 0x4F4C00
#include "map/gscreenclass.h"
#include "map/mouseclass.h"
#include "planning/planningtokenclass.h"
#include "power/powerclass.h"
#include "radar/radarclass.h"
#include "sidebar/sidebarclass.h"

#include <cstdio>
#include <cstdlib>
#include <new>

namespace {

bool Watching = false;
void * Freed[64];
int FreedCount = 0;

} // namespace

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (Watching && block != nullptr && FreedCount < 64) {
		Freed[FreedCount++] = block;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	operator delete(block);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

bool WasFreed(void const * block)
{
	for (int i = 0; i < FreedCount; ++i) {
		if (Freed[i] == block) {
			return true;
		}
	}
	return false;
}

void TestTheMapObject()
{
	MouseClass & map = MouseClass::Instance;
	Check("gscreen: no shake, the redraw bit 2", map.ScreenShakeX == 0 && map.ScreenShakeY == 0
		&& map.RedrawBitfield == 2);
	Check("mouse: the cursor words 0", !map.MouseCursorIsMini && map.MouseCursorIndex == 0
		&& map.MouseCursorLastIndex == 0 && map.MouseCursorCurrentFrame == 0);
	Check("scroll: edge scrolling on", map.unknown_byte_5559 && !map.unknown_byte_555A && !map.unknown_byte_5558
		&& !map.unknown_byte_554C && map.unknown_int_5548 == 0 && map.unknown_int_5550 == 0
		&& map.unknown_int_5554 == 0);
	Check("tab: the three flags set", map.ThumbActive && map.MissionTimerPinged && map.unknown_byte_5546);
	Check("tab: both timers started at frame 0", map.unknown_timer_552C.StartTime == 0
		&& map.unknown_timer_552C.TimeLeft == 0 && map.InsufficientFundsBlinkTimer.StartTime == 0
		&& map.InsufficientFundsBlinkTimer.TimeLeft == 0);
	Check("tab: the credits cleared", map.TabData.TargetValue == 0 && map.TabData.LastValue == 0
		&& !map.TabData.NeedsRedraw && map.TabData.ValueDelta == 0);
	Check("tab: the button indices", TabClass::Team01Index == 0 && TabClass::Team02Index == 1
		&& TabClass::Team03Index == 2 && TabClass::TypeSelectIndex == 3 && TabClass::DeployIndex == 4
		&& TabClass::AttackMoveIndex == 5 && TabClass::GuardIndex == 6 && TabClass::BeaconIndex == 7
		&& TabClass::StopIndex == 8 && TabClass::PlanningModeIndex == 9 && TabClass::CheerIndex == 10);
	Check("tab: the planning notice sink is the map", Planning::unknown_AC4B80 == static_cast<INoticeSink *>(&map));
	Check("sidebar: to be redrawn, first tab", map.SidebarNeedsRedraw && map.ActiveTabIndex == 0
		&& map.unknown_53A0 == 0 && !map.HideObjectNameInTooltip && !map.IsSidebarActive
		&& !map.unknown_bool_53A8 && !map.unknown_bool_5514 && !map.unknown_bool_5515);
	bool strips = true;
	for (StripClass const & strip : map.Tabs) {
		strips = strips && strip.Progress.Value == 0 && strip.Progress.Step == 1 && strip.Progress.Rate == 0
			&& strip.Progress.Timer.StartTime == 0 && strip.NeedsRedraw && strip.unknown_40 == 0xFFFFFFFFu;
	}
	Check("sidebar: the four strips built", strips);

	bool buttons = true;
	for (SelectClass const & button : SelectClass::Buttons) {
		buttons = buttons && button.ID == 0 && button.X == 0 && button.Y == 0 && button.Width == 0x3C
			&& button.Height == 0x30 && button.Flags == 0x19 && !button.IsSticky && button.Strip == nullptr
			&& button.Slot == 0 && !button.IsMouseOver;
	}
	Check("select buttons: 240 of 0x3C by 0x30, flags 0x19", buttons);
}

// Lends the radar part two buffers FreePictures frees.
void Lend(RadarClass & radar, void *& first, void *& second)
{
	first = ::operator new(16);
	second = ::operator new(16);
	radar.unknown_123C = static_cast<decltype(radar.unknown_123C)>(first);
	radar.unknown_1274 = static_cast<decltype(radar.unknown_1274)>(second);
}

template<class Layer>
void TestDelete(char const * name)
{
	Layer * const layer = new Layer;
	void * first = nullptr;
	void * second = nullptr;
	Lend(*layer, first, second);
	void * const table = layer->unknown_1258;
	FreedCount = 0;
	Watching = true;
	delete layer;
	Watching = false;
	char what[96];
	std::snprintf(what, sizeof(what), "%s: the pictures freed", name);
	Check(what, WasFreed(first) && WasFreed(second) && WasFreed(table));
	std::snprintf(what, sizeof(what), "%s: the block freed", name);
	Check(what, WasFreed(layer));
}

void TestDeletes()
{
	INoticeSink * const sink = Planning::unknown_AC4B80;
	TestDelete<RadarClass>("radar");
	TestDelete<PowerClass>("power");
	TestDelete<SidebarClass>("sidebar");
	TestDelete<TabClass>("tab");
	TestDelete<ScrollClass>("scroll");
	TestDelete<MouseClass>("mouse");
	Planning::unknown_AC4B80 = sink;

	// A tab layer leaves the planning mode's sink pointing at it.
	TabClass * const tab = new TabClass;
	Check("tab: the sink set to the new layer", Planning::unknown_AC4B80 == static_cast<INoticeSink *>(tab));
	delete tab;
	Planning::unknown_AC4B80 = sink;

	GScreenClass * const screen = new GScreenClass;
	Check("gscreen: built", screen->ScreenShakeX == 0 && screen->ScreenShakeY == 0 && screen->RedrawBitfield == 2);
	Check("gscreen: slot 3 answers 0", screen->IsCellMapped(CellStruct{3, 4}) == 0);
	FreedCount = 0;
	Watching = true;
	delete screen;
	Watching = false;
	Check("gscreen: the block freed", FreedCount == 1 && WasFreed(screen));
}

} // namespace

int main()
{
	TestTheMapObject();
	TestDeletes();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
