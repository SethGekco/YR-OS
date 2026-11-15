// The sidebar's page scroll (wave 18g): SidebarClass::ScrollPage on the
// wave 10a world. Expected values by hand from the disassembly. The rows
// are the sidebar height less StripTop, less 0x1A (0x12 for side 1) and 7,
// plus the sidebar's Y, over 50: 382 - 33 = 349 gives 6 rows, 382 - 25 =
// 357 gives 7; a page is that many rows, 1 for the observer. A redraw
// request (RedrawSidebar(0)) shows as the tactical view's Redrawing flag.
// VERIFIES 0x6A6AF0
#include "w10a_world.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "tactical/tacticalclass.h"

#include <cstdint>
#include <cstdio>

using namespace W10a;

int main()
{
	static World theWorld;
	static SidebarClass bar;
	ScenarioClass & scenario = *ScenarioClass::Instance;
	RectangleStruct const savedBounds = DSurface::SidebarBounds;
	int const savedTop = SidebarClass::StripTop;
	int const savedObserverRows = SidebarClass::ObserverRowCount;
	HouseClass * const savedObserver = HouseClass::Observer;
	DSurface::SidebarBounds = RectangleStruct{0, 0, 168, 382};
	SidebarClass::StripTop = 0;
	scenario.PlayerSideIndex = 0;
	HouseClass * const someone = reinterpret_cast<HouseClass *>(static_cast<std::uintptr_t>(0x1000));
	HouseClass::CurrentPlayer = someone;
	HouseClass::Observer = nullptr;
	bar.ActiveTabIndex = 2;
	StripClass & strip = bar.Tabs[2];

	// Up a page of the showing tab, a dialog open (not asked): 5 - 6.
	Unsorted::WSDialogCount = 1;
	strip.TopRowIndex = 3;
	strip.unknown_48 = 5;
	TacticalClass::Instance->Redrawing = false;
	Check("up: true", bar.ScrollPage(true, -1));
	Check("up: six rows up, a redraw", strip.unknown_48 == 0xFFFFFFFFu && TacticalClass::Instance->Redrawing);
	Unsorted::WSDialogCount = 0;

	// At the top: nothing.
	strip.TopRowIndex = 0;
	TacticalClass::Instance->Redrawing = false;
	Check("up at the top: false", !bar.ScrollPage(true, 2));
	Check("up at the top: untouched", strip.unknown_48 == 0xFFFFFFFFu && !TacticalClass::Instance->Redrawing);

	// Another tab named: its strip only.
	bar.Tabs[1].TopRowIndex = 1;
	bar.Tabs[1].unknown_48 = 0;
	Check("up, tab 1", bar.ScrollPage(true, 1) && bar.Tabs[1].unknown_48 == 0xFFFFFFFAu
		&& strip.unknown_48 == 0xFFFFFFFFu);

	// Down, 6 rows (side 0): (1 + 6) * 2 = 14 must be below CameoCount.
	strip.TopRowIndex = 1;
	strip.unknown_48 = 0;
	strip.CameoCount = 15;
	TacticalClass::Instance->Redrawing = false;
	Check("down, 15 cameos: six rows down", bar.ScrollPage(false, 2) && strip.unknown_48 == 6
		&& TacticalClass::Instance->Redrawing);
	strip.CameoCount = 14;
	TacticalClass::Instance->Redrawing = false;
	Check("down, 14 cameos: false", !bar.ScrollPage(false, 2) && strip.unknown_48 == 6
		&& !TacticalClass::Instance->Redrawing);

	// Side 1: 7 rows, (1 + 7) * 2 = 16.
	scenario.PlayerSideIndex = 1;
	strip.CameoCount = 16;
	Check("down, side 1, 16 cameos: false", !bar.ScrollPage(false, 2) && strip.unknown_48 == 6);
	strip.CameoCount = 17;
	Check("down, side 1, 17 cameos: seven rows", bar.ScrollPage(false, 2) && strip.unknown_48 == 13);

	// The observer: 6 rows / 2 + 2 = 5 must be below ObserverRowCount; the
	// page is one row either way.
	scenario.PlayerSideIndex = 0;
	HouseClass::Observer = someone;
	strip.TopRowIndex = 2;
	strip.CameoCount = 0;
	SidebarClass::ObserverRowCount = 6;
	Check("down, observer, 6: one row", bar.ScrollPage(false, 2) && strip.unknown_48 == 14);
	SidebarClass::ObserverRowCount = 5;
	Check("down, observer, 5: false", !bar.ScrollPage(false, 2) && strip.unknown_48 == 14);
	Check("up, observer: one row", bar.ScrollPage(true, 2) && strip.unknown_48 == 13);

	DSurface::SidebarBounds = savedBounds;
	SidebarClass::StripTop = savedTop;
	SidebarClass::ObserverRowCount = savedObserverRows;
	HouseClass::CurrentPlayer = nullptr;
	HouseClass::Observer = savedObserver;
	scenario.PlayerSideIndex = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
