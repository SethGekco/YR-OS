// The screen drawn for a frame, GScreenClass::Render (wave 14a). Expected
// values by hand from the disassembly. The tactical passes (0x6D3D10) are
// real since wave 19g and run on the stage of tests/w19g_view.h over an
// empty map: a redraw's pass 1 draws the fogged objects of the whole view
// (0x4D1890, real since wave 19a, seen through the stage's probe and
// logged "fogged"; it draws only with a game window, which is lent for
// the stage's life), pass 2 the laser draws and the rad beams
// (LaserDrawClass::DrawAll, 0x550240, real since wave 19b, seen through
// the stage's probe laser, whose house-colour line (0x5509F0, real since
// wave 20a) the composite surface is asked to draw and tells the stage of:
// logged "lasers"; RadBeam::DrawAll, 0x6591B0,
// real since wave 19b, is counted by the stage's probe beam, and a frame
// of it drawn after the lasers is logged "beams" after their entry); pass
// 0 and an unasked pass 1 leave no entry. The multiplayer debug text
// (0x55F1E0, converted in wave 15a) logs through the fake mouse it hides
// first; the tab layer (0x6D0A20, converted in wave 15g) runs on
// the w15g_tabstage.h stage, whose radar seam logs it; the mouse, the button list
// and the game's tool tip manager are fakes that do the same. The map
// object's slot 17 (0x4F45B0, converted in wave 14b: DisplayClass::
// vt_entry_44) shows the composite surface, asking the window's client
// rectangle first: that ask writes the log entry and answers 0 (no
// window), so nothing is drawn. The surfaces are only compared, never drawn
// on (the composite one is a real surface, which slot 17 asks for its size;
// a BSurface draws no laser line).
// VERIFIES 0x4F4480
#include "display/displayclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/windowops.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "ui/gadgetclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"
#include "w15g_tabstage.h"
#include "w19g_view.h"

#include <algorithm>
#include <cstdint>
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

std::vector<std::string> events;

Surface * Fake(unsigned id)
{
	return reinterpret_cast<Surface *>(static_cast<std::uintptr_t>(id));
}

W19gView::SeesLasers<BSurface> CompositeSurface(4, 4);
Surface * const Composite = &CompositeSurface;
Surface * const Temp = Fake(0x2000);
// A real surface since wave 15g: the tab layer (converted) asks it its
// rectangle and size.
BSurface SidebarSurface(8, 8);
Surface * const Sidebar = &SidebarSurface;

std::string Name(Surface * surface)
{
	return surface == Composite ? "composite" : surface == Sidebar ? "sidebar" : surface == Temp ? "temp" : "other";
}

std::string Flag(bool value)
{
	return value ? "1" : "0";
}

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	// The multiplayer debug text hides the mouse before its panel: that is
	// its log entry (without a font, a "Grey" scheme or connections it
	// draws nothing to see).
	void HideCursor() override { events.push_back("debug"); }
	void ShowCursor() override {}
	void func_3C(Surface * surface, bool alternate) override
	{
		events.push_back("cursor " + Name(surface) + " " + Flag(alternate));
	}
	void func_40(Surface * surface, bool alternate) override
	{
		// The temporary surface is the composite one by now.
		events.push_back("restore " + Name(surface) + " " + Flag(alternate) + " temp=" + Name(DSurface::Temp));
	}
};

struct Buttons : GadgetClass
{
	void DrawAll(bool forced) override { events.push_back("buttons " + Flag(forced)); }
};

struct Tips : ToolTipManager
{
	void Draw(bool onSidebar) override { events.push_back("tip " + Flag(onSidebar)); }
};

Mouse mouse;

W19gView::Stage * beamStage = nullptr;

std::vector<std::string> Render(int bitfield)
{
	events.clear();
	MapClass::Instance.RedrawBitfield = bitfield;
	DSurface::Temp = Temp;
	int const beams = beamStage->BeamFrames();
	MapClass::Instance.Render();
	// The rad beams' frames this render, seen through the stage's probe:
	// one drawn after the lasers' note is logged right after it.
	if (beamStage->BeamFrames() != beams) {
		auto const lasers = std::find(events.begin(), events.end(), std::string("lasers"));
		bool const inPlace = lasers != events.end() && beamStage->BeamFramesAtLasers() == beams
			&& beamStage->BeamFrames() == beams + 1;
		events.insert(inPlace ? lasers + 1 : events.end(), inPlace ? "beams" : "beams out of place");
	}
	return events;
}

void TestPlain()
{
	using V = std::vector<std::string>;
	V const full = Render(2);
	Check("render: a full redraw", full == V{
		"restore composite 0 temp=composite",
		"fogged",
		"tab 1",
		"lasers",
		"beams",
		"cursor composite 0",
		"slot17 temp=composite",
	});
	Check("render: the bitfield cleared, the temporary surface back",
		MapClass::Instance.RedrawBitfield == 0 && DSurface::Temp == Temp);
	Check("render: a partial redraw", Render(1) == V{
		"restore composite 0 temp=composite", "fogged", "tab 0", "lasers", "beams", "cursor composite 0",
		"slot17 temp=composite"});
	Check("render: no redraw asked", Render(0) == V{
		"restore composite 0 temp=composite", "tab 0", "lasers", "beams", "cursor composite 0",
		"slot17 temp=composite"});
	// Any other value is a redraw, not a full one.
	Check("render: another mode", Render(5) == V{
		"restore composite 0 temp=composite", "fogged", "tab 0", "lasers", "beams", "cursor composite 0",
		"slot17 temp=composite"});
	Check("render: cleared again", MapClass::Instance.RedrawBitfield == 0);

	// The chrono screen effect: no tactical pass, no tab layer; the
	// bitfield is cleared all the same.
	ChronoScreenEffect::Status = 3;
	Check("render: under the chrono effect", Render(2) == V{
		"restore composite 0 temp=composite", "cursor composite 0", "slot17 temp=composite"});
	Check("render: the chrono effect clears the bitfield too", MapClass::Instance.RedrawBitfield == 0);
	ChronoScreenEffect::Status = 0;
}

void TestExtras()
{
	using V = std::vector<std::string>;
	ChronoScreenEffect::Status = 1; // keeps the log short

	// A pending sidebar cursor picture goes back onto the sidebar surface
	// and is forgotten; not in Armageddon mode.
	MapClass::SidebarCursorPending = true;
	Unsorted::ArmageddonMode = true;
	Check("render: no sidebar picture in Armageddon mode", Render(0) == V{
		"restore composite 0 temp=composite", "cursor composite 0", "slot17 temp=composite"});
	Check("render: still pending", MapClass::SidebarCursorPending);
	Unsorted::ArmageddonMode = false;
	Check("render: the sidebar picture", Render(0) == V{
		"restore composite 0 temp=composite", "restore sidebar 1 temp=composite", "cursor composite 0",
		"slot17 temp=composite"});
	Check("render: no longer pending", !MapClass::SidebarCursorPending);

	// The buttons (not forced), the game's tool tip (not on the sidebar)
	// and the debug text, in that order, before the cursor.
	Buttons buttons;
	Tips tips;
	DisplayClass::Buttons = &buttons;
	ToolTipManager::GameInstance = &tips;
	Unsorted::EnableMPDebug = true;
	Unsorted::DrawMPDebugStats = true;
	SessionClass::Instance.GameMode = 3;
	// The panel reads the first node's Time unchecked (FIX MPDebugNoNode
	// guards it): one node.
	NodeNameType debugNode{};
	NodeNameType::Array.AddItem(&debugNode);
	Check("render: buttons, tip and debug text", Render(0) == V{
		"restore composite 0 temp=composite", "buttons 0", "tip 0", "debug", "cursor composite 0",
		"slot17 temp=composite"});
	NodeNameType::Array.Clear();
	SessionClass::Instance.GameMode = 0;
	Unsorted::DrawMPDebugStats = false;
	Unsorted::EnableMPDebug = false;
	ToolTipManager::GameInstance = nullptr;
	DisplayClass::Buttons = nullptr;
	Check("render: without them", Render(0) == V{
		"restore composite 0 temp=composite", "cursor composite 0", "slot17 temp=composite"});
	ChronoScreenEffect::Status = 0;
}

} // namespace

int main()
{
	DSurface::Composite = Composite;
	DSurface::Sidebar = Sidebar;
	WWMouseClass::Instance = &mouse;
	TacticalClass view{};
	TacticalClass::Instance = &view;
	// The view the tactical passes draw: the composite surface's size.
	DSurface::ViewBounds = RectangleStruct{0, 0, 4, 4};
	void * const savedWindow = Game::hWnd;
	int windowStandIn = 0;
	Game::hWnd = &windowStandIn;
	W19gView::Stage stage([](std::string const & what) { events.push_back(what); });
	beamStage = &stage;
	// The tab layer (TabClass::Draw, converted in wave 15g) runs on the
	// stage; with the sidebar inactive its radar seam (0x653100) gets the
	// layer's own `full`, which is logged as the layer's entry.
	W15gTabStage tab([](bool full) { events.push_back("tab " + Flag(full)); });
	Platform::ClientRectHandler = [](void *, LTRBStruct *) {
		events.push_back("slot17 temp=" + Name(DSurface::Temp));
		return 0;
	};

	TestPlain();
	TestExtras();

	Platform::ClientRectHandler = nullptr;
	Game::hWnd = savedWindow;
	DSurface::ViewBounds = RectangleStruct{};
	TacticalClass::Instance = nullptr;
	WWMouseClass::Instance = nullptr;
	DSurface::Composite = nullptr;
	DSurface::Sidebar = nullptr;
	DSurface::Temp = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
