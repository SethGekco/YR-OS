// The game window's focus restored (wave 24b, upper range, fork A):
// MainWindow::Focus_Restore, which the window procedure calls when the
// game gets the focus back (WM_ACTIVATEAPP; tests/w24a_wndproc_test.cpp
// drives it through there). The surfaces are DSurfaces without a
// DirectDraw surface (RestoreIfLost answers whether the window may draw:
// windowed or focused), recording their fills; the mouse records its
// captures; the window calls go to recording handlers. Expected values by
// hand from the disassembly of 0x777420.
#include "audio/audiocontroller.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/windowops.h"
#include "shell/mainwindow.h"
#include "sidebar/sidebarclass.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <string>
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

// A surface that records its fills (Fills: each fill's colour; Rects:
// the width of each FillRect's rectangle).
struct Filled : DSurface
{
	bool Fill(unsigned color) override
	{
		Fills.push_back(static_cast<int>(color));
		return true;
	}
	bool FillRect(RectangleStruct const & rect, unsigned color) override
	{
		Rects.push_back(rect.Width);
		Fills.push_back(static_cast<int>(color));
		return true;
	}
	std::vector<int> Fills;
	std::vector<int> Rects;
};

// The mouse: its captures counted.
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override {}
	void ShowCursor() override {}
	void CaptureMouse() override { ++Captures; }
	void func_44(int *, int *) override {}
	void func_3C(Surface *, bool) override {}
	void func_40(Surface *, bool) override {}
	int Captures = 0;
};

Filled Alternate;
Filled Hidden;
Filled Composite;
Filled Tile;
Filled Sidebar;
Filled Primary;
Mouse TheMouse;

std::vector<std::string> Calls;
char Window = 0;
char Dialog = 0;

void Clear()
{
	for (Filled * const each : {&Alternate, &Hidden, &Composite, &Tile, &Sidebar, &Primary}) {
		each->Fills.clear();
		each->Rects.clear();
	}
	Calls.clear();
	TheMouse.Captures = 0;
	SidebarClass::CameosChanged = false;
	MapClass::Instance.RedrawBitfield = 0;
	MapClass::Instance.Redraws = 0;
}

std::string Name(void const * window)
{
	return window == &Window ? "game" : window == &Dialog ? "dialog" : window == nullptr ? "null" : "other";
}

bool Filled_All()
{
	return Composite.Fills == std::vector<int>{0} && Tile.Fills == std::vector<int>{0}
		&& Sidebar.Fills == std::vector<int>{0} && Primary.Fills == std::vector<int>{0}
		&& Primary.Rects == std::vector<int>{1024} && Alternate.Fills.empty() && Hidden.Fills.empty()
		&& Composite.Rects.empty();
}

bool Filled_None()
{
	for (Filled const * const each : {&Alternate, &Hidden, &Composite, &Tile, &Sidebar, &Primary}) {
		if (!each->Fills.empty()) {
			return false;
		}
	}
	return true;
}

// VERIFIES 0x777420
void TestRestore()
{
	DSurface::Alternate = &Alternate;
	DSurface::Hidden = &Hidden;
	DSurface::Composite = &Composite;
	Game::TileSurface = &Tile;
	DSurface::Sidebar = &Sidebar;
	DSurface::Primary = &Primary;
	DSurface::WindowBounds = RectangleStruct{0, 0, 1024, 768};
	WWMouseClass::Instance = &TheMouse;
	Game::hWnd = &Window;
	UI::TopDialog = &Dialog;
	DSurface::WindowedMode = false;
	DSurface::IsFocused = true;
	Game::ScenarioStarted = false;
	Unsorted::ArmageddonMode = false;
	Unsorted::CurrentFrame = 0;

	// Full screen, focused, no scenario: the hold let go, the mouse
	// captured again, every surface filled, the cameos changed, the
	// sidebar redrawn, the window invalidated, the dialog on top active
	// with the focus.
	Clear();
	Audio::PrimaryHolds = 2;
	MainWindow::MouseCaptured = true;
	MainWindow::Focus_Restore();
	Check("restore: the hold let go", Audio::PrimaryHolds == 1);
	Check("restore: the mouse captured", TheMouse.Captures == 1);
	Check("restore: the surfaces filled", Filled_All());
	Check("restore: the cameos changed", SidebarClass::CameosChanged);
	Check("restore: the sidebar redrawn", MapClass::Instance.RedrawBitfield == 2 && MapClass::Instance.Redraws == 1);
	Check("restore: the window calls", Calls == std::vector<std::string>{"invalidate game null 0", "active dialog",
		"focus dialog"});

	// A started scenario: no fills up to frame 16 (the cameos changed
	// still), fills from frame 17.
	Clear();
	Audio::PrimaryHolds = 0;
	Game::ScenarioStarted = true;
	Unsorted::CurrentFrame = 16;
	MainWindow::Focus_Restore();
	Check("scenario, frame 16: no fills", Filled_None() && SidebarClass::CameosChanged);
	Check("no hold: none let go", Audio::PrimaryHolds == 0);
	Clear();
	Unsorted::CurrentFrame = 17;
	MainWindow::Focus_Restore();
	Check("scenario, frame 17: filled", Filled_All() && SidebarClass::CameosChanged);
	Clear();
	Unsorted::CurrentFrame = -5;
	MainWindow::Focus_Restore();
	Check("scenario, a negative frame: no fills (signed)", Filled_None());
	Game::ScenarioStarted = false;
	Unsorted::CurrentFrame = 0;

	// Not restored (full screen without the focus): no fills, the
	// cameos unchanged; the rest still done.
	Clear();
	DSurface::IsFocused = false;
	MainWindow::Focus_Restore();
	Check("not restored: nothing filled", Filled_None() && !SidebarClass::CameosChanged);
	Check("not restored: the rest", MapClass::Instance.RedrawBitfield == 2 && Calls.size() == 3);
	DSurface::IsFocused = true;

	// Windowed: the surfaces left alone.
	Clear();
	DSurface::WindowedMode = true;
	MainWindow::Focus_Restore();
	Check("windowed: nothing filled", Filled_None() && !SidebarClass::CameosChanged && Calls.size() == 3);
	DSurface::WindowedMode = false;

	// Some surfaces missing: the others filled.
	Clear();
	DSurface::Composite = nullptr;
	DSurface::Sidebar = nullptr;
	MainWindow::Focus_Restore();
	Check("missing surfaces: the others filled", Tile.Fills == std::vector<int>{0}
		&& Primary.Fills == std::vector<int>{0} && Composite.Fills.empty() && Sidebar.Fills.empty()
		&& !SidebarClass::CameosChanged);
	DSurface::Composite = &Composite;
	DSurface::Sidebar = &Sidebar;

	// The mouse: not captured before, Armageddon mode, or no mouse: no
	// capture.
	Clear();
	MainWindow::MouseCaptured = false;
	MainWindow::Focus_Restore();
	Check("mouse not captured before: none", TheMouse.Captures == 0);
	MainWindow::MouseCaptured = true;
	Unsorted::ArmageddonMode = true;
	MainWindow::Focus_Restore();
	Check("Armageddon mode: no capture", TheMouse.Captures == 0);
	Unsorted::ArmageddonMode = false;
	WWMouseClass::Instance = nullptr;
	MainWindow::Focus_Restore();
	Check("no mouse: nothing", TheMouse.Captures == 0);
	WWMouseClass::Instance = &TheMouse;

	// No dialog on top: only the invalidation.
	Clear();
	UI::TopDialog = nullptr;
	MainWindow::Focus_Restore();
	Check("no dialog: invalidated only", Calls == std::vector<std::string>{"invalidate game null 0"});

	DSurface::Alternate = nullptr;
	DSurface::Hidden = nullptr;
	DSurface::Composite = nullptr;
	Game::TileSurface = nullptr;
	DSurface::Sidebar = nullptr;
	DSurface::Primary = nullptr;
	WWMouseClass::Instance = nullptr;
	Game::hWnd = nullptr;
	MainWindow::MouseCaptured = false;
	DSurface::IsFocused = false;
	Audio::PrimaryHolds = 0;
}

} // namespace

int main()
{
	Platform::InvalidateRectHandler = [](void * window, void const * rect, int erase) {
		Calls.push_back("invalidate " + Name(window) + " " + Name(rect) + " " + std::to_string(erase));
		return 1;
	};
	Platform::SetActiveWindowHandler = [](void * window) -> void * {
		Calls.push_back("active " + Name(window));
		return nullptr;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		Calls.push_back("focus " + Name(window));
		return nullptr;
	};
	TestRestore();
	Platform::InvalidateRectHandler = nullptr;
	Platform::SetActiveWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w24u_a_focus_test: all passed\n");
	return 0;
}
