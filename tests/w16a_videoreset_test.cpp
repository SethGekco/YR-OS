// What a display mode switch lays out again (wave 16a): the tab layer's
// Init_IO (the command bar and its two thumb buttons) with the art flag's
// getter, and OwnerDraw::UpdateControlPosition for a dialog. Expected
// values by hand from the disassembly. The sidebar layer's Init_IO
// (0x6A5310) is real since wave 16b; the display layer's (0x4A8930), which
// it reaches first, and UpdateControlPosition's callback (0x60C0C0) are
// seams: handlers record them.
// VERIFIES 0x6D03A0
// VERIFIES 0x72F430
// VERIFIES 0x60C4A0
#include "w12u_shapespy.h"

#include "display/displayclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/sidebarpalette.h"
#include "graphics/surface.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "scenario/scenarioclass.h"
#include "sidebar/sidebarclass.h"
#include "ui/tooltipmanager.h"
#include "ui/ownerdraw.h"
#include "ui/shapebuttonclass.h"

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

// The display layer's Init_IO calls (the seam the sidebar layer reaches).
std::vector<DisplayClass *> sidebarCalls;

// A thumb button as Init_IO leaves it.
bool Thumb(ShapeButtonClass const & button, unsigned id, int x, int y, SHPStruct * shape, ConvertClass * drawer)
{
	return button.ID == id && button.X == x && button.Y == y && button.ShapeData == shape && button.Width == 22
		&& button.Height == 14 && button.Drawer == drawer && !button.IsOn && button.ToggleType == 0
		&& button.Flags == 5;
}

void TestInitIO()
{
	Pending::Handler display(0x4A8930, [](DisplayClass * self) { sidebarCalls.push_back(self); });
	// What the sidebar layer's part reads: the player's side, the sidebar
	// surface (InitGUI measures it) and a tool tip manager (the radar
	// layer's InitGUI adds its tips unchecked); the sidebar hidden and no
	// LAN or internet game, so it stops after the layout.
	static ScenarioClass theScenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &theScenario;
	Surface * const savedSidebar = DSurface::Sidebar;
	BSurface sidebarSurface(168, 400);
	DSurface::Sidebar = &sidebarSurface;
	ToolTipManager tips;
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	TabClass & tab = TabClass::Instance;
	tab.IsSidebarActive = false;
	ShapeButtonClass & open = InitialValues::g_b0ccb0;
	ShapeButtonClass & closed = InitialValues::g_b0cc40;

	// The art not loaded: the sidebar layer's part only.
	TabClass::unknown_B0FC0C = false;
	Check("art flag: clear", !TabClass::IsArtLoaded());
	open.ID = 7;
	tab.Init_IO();
	Check("not loaded: the sidebar layer's, the buttons untouched", sidebarCalls.size() == 1
		&& sidebarCalls[0] == &DisplayClass::Instance && open.ID == 7);

	// Armageddon mode: the same.
	TabClass::unknown_B0FC0C = true;
	Check("art flag: set", TabClass::IsArtLoaded());
	Unsorted::ArmageddonMode = true;
	tab.Init_IO();
	Check("Armageddon: the sidebar layer's only", sidebarCalls.size() == 2 && open.ID == 7);
	Unsorted::ArmageddonMode = false;

	// Loaded: the command bar laid out (one named slot) and both thumbs.
	RectangleStruct openPlace{600, 700, 30, 40};
	RectangleStruct closedPlace{610, 720, 50, 60};
	RectangleStruct cell{620, 0, 20, 10};
	RectangleStruct * const savedOpen = TabClass::unknown_B0FC60;
	RectangleStruct * const savedClosed = TabClass::unknown_B0FC64;
	RectangleStruct * const savedCell = TabClass::unknown_B0FC68;
	void * const savedThumb = TabClass::unknown_B0FA90;
	TabClass::unknown_B0FC60 = &openPlace;
	TabClass::unknown_B0FC64 = &closedPlace;
	TabClass::unknown_B0FC68 = &cell;
	ShapeSpy::Palette palette;
	ConvertClass * const savedPal = FileSystem::SIDEBAR_PAL;
	FileSystem::SIDEBAR_PAL = palette.Get();
	ShapeSpy::Sprite thumb(22, 14, 1);
	TabClass::unknown_B0FA90 = thumb.Get();
	ShapeSpy::Sprite command(18, 12, 1);
	TabClass::CommandButtonShapes[0] = command.Get();
	TabClass::CommandButtonStep = 25;
	TabClass::CommandButtonY = 705;
	for (int & slot : ShapeButtonClass::ButtonSlots) {
		slot = -1;
	}
	ShapeButtonClass::ButtonSlots[0] = 0;
	open.IsOn = true;
	open.ToggleType = 2;
	open.Flags = 0;
	closed.IsOn = true;
	closed.ToggleType = 1;
	closed.ID = 3;
	tab.Init_IO();
	Check("loaded: the sidebar layer's first", sidebarCalls.size() == 3);
	Check("loaded: the command bar laid out", ShapeButtonClass::Buttons[0].ID == 0xD6
		&& ShapeButtonClass::Buttons[0].X == 620 && ShapeButtonClass::Buttons[0].Y == 705
		&& ShapeButtonClass::Buttons[0].ShapeData == command.Get());
	Check("loaded: the open thumb, id 0xF0 at its place", Thumb(open, 0xF0, 600, 700, thumb.Get(), palette.Get()));
	Check("loaded: the closed thumb, id 0xF1 at its place", Thumb(closed, 0xF1, 610, 720, thumb.Get(), palette.Get()));

	for (ShapeButtonClass & button : ShapeButtonClass::Buttons) {
		button.SetShape(nullptr, 0, 0);
		button.Drawer = nullptr;
	}
	open.SetShape(nullptr, 0, 0);
	closed.SetShape(nullptr, 0, 0);
	open.Drawer = nullptr;
	closed.Drawer = nullptr;
	ShapeButtonClass::ButtonSlots[0] = -1;
	TabClass::CommandButtonShapes[0] = nullptr;
	TabClass::CommandButtonStep = 0;
	TabClass::CommandButtonY = 0;
	FileSystem::SIDEBAR_PAL = savedPal;
	TabClass::unknown_B0FA90 = savedThumb;
	TabClass::unknown_B0FC60 = savedOpen;
	TabClass::unknown_B0FC64 = savedClosed;
	TabClass::unknown_B0FC68 = savedCell;
	TabClass::unknown_B0FC0C = false;
	ToolTipManager::GameInstance = savedTips;
	DSurface::Sidebar = savedSidebar;
	ScenarioClass::Instance = savedScenario;
}

// What the window calls saw.
struct Seen
{
	std::vector<std::string> Order;
	void * Moved = nullptr;
	RectangleStruct Place{};
	int Repaint = -1;
	void * Parent = nullptr;
	Platform::EnumChildProc Proc = nullptr;
	std::intptr_t Param = 0;
	void * PositionedAtEnum = nullptr;
	std::vector<std::intptr_t> ChildParams;
};
Seen seen;
char dialog = 0;
char childA = 0;
char childB = 0;

void TestUpdateControlPosition()
{
	Platform::MoveWindowHandler = [](void * window, int x, int y, int width, int height, int repaint) {
		seen.Order.push_back("move");
		seen.Moved = window;
		seen.Place = RectangleStruct{x, y, width, height};
		seen.Repaint = repaint;
		return 1;
	};
	// Two children: the callback (the seam) for each while it answers 1.
	Platform::EnumChildWindowsHandler = [](void * parent, Platform::EnumChildProc proc, std::intptr_t param) {
		seen.Order.push_back("enumerate");
		seen.Parent = parent;
		seen.Proc = proc;
		seen.Param = param;
		seen.PositionedAtEnum = OwnerDraw::PositionedDialog;
		if (proc(&childA, param) == 0) {
			return 1;
		}
		proc(&childB, param);
		return 1;
	};
	std::vector<void *> children;
	Pending::Handler callback(0x60C0C0, [&children](void * control, std::intptr_t param) {
		children.push_back(control);
		seen.ChildParams.push_back(param);
		return 1;
	});
	int const savedWidth = Drawing::RenderWidth;
	int const savedHeight = Drawing::RenderHeight;
	Drawing::RenderWidth = 1280;
	Drawing::RenderHeight = 1024;
	OwnerDrawLayoutSize base{800, 600};
	OwnerDraw::UpdateControlPosition(&dialog, &base);
	Check("position: moved, then the children", seen.Order == (std::vector<std::string>{"move", "enumerate"}));
	Check("position: to the origin at the render size, no repaint", seen.Moved == &dialog && seen.Place.X == 0
		&& seen.Place.Y == 0 && seen.Place.Width == 1280 && seen.Place.Height == 1024 && seen.Repaint == 0);
	Check("position: the dialog noted before the children", seen.PositionedAtEnum == &dialog
		&& OwnerDraw::PositionedDialog == &dialog);
	Check("position: the children of the dialog, the old size handed on", seen.Parent == &dialog
		&& seen.Proc == &OwnerDraw::UpdateControlPositionProc
		&& seen.Param == reinterpret_cast<std::intptr_t>(&base));
	Check("position: each child to the callback", children.size() == 2 && children[0] == &childA
		&& children[1] == &childB && seen.ChildParams[1] == reinterpret_cast<std::intptr_t>(&base));

	// MoveWindow failing changes nothing after it.
	seen = Seen{};
	Platform::MoveWindowHandler = [](void *, int, int, int, int, int) {
		seen.Order.push_back("move");
		return 0;
	};
	OwnerDraw::UpdateControlPosition(&childA, &base);
	Check("position: a failed move, the children all the same", seen.Order.size() == 2 && seen.Parent == &childA
		&& OwnerDraw::PositionedDialog == &childA);

	Platform::MoveWindowHandler = nullptr;
	Platform::EnumChildWindowsHandler = nullptr;
	OwnerDraw::PositionedDialog = nullptr;
	Drawing::RenderWidth = savedWidth;
	Drawing::RenderHeight = savedHeight;
}

} // namespace

int main()
{
	TestInitIO();
	TestUpdateControlPosition();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
