// VERIFIES 0x4F4780
// VERIFIES 0x4F45B0
// The screen copy (wave 14b, lower range): GScreenClass::
// UpdatePrimarySurface, which shows a surface on DSurface::Primary at the
// game window's corner, and GScreenClass slot 17 (vt_entry_44), which
// shows DSurface::Composite unless the chrono effect draws its snapshot.
//
// Expected values by hand from the disassembly: the window's client
// corner is (30, 20) on the screen; the surface shown is 640 x 400 and
// DSurface::Primary 800 x 600. The sidebar shift is the smaller of the
// sidebar surface's width and WindowBounds.Width less the picture's width
// (0 when not positive); the shake moves the picture right or down and
// shortens it (left or up: the source moves instead), the uncovered strip
// filled black; a zoom of 2 shows the middle (160, 100, 320, 200), one of
// 1.5 (106, 66, 426, 266) (640 / 1.5 and 400 / 1.5 truncated); while the
// tactical view is shown the bottom strip's 32 rows are left off.
#include "fakes.h"

#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "platform/sleep.h"
#include "platform/windowops.h"
#include "sidebar/sidebarclass.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "ui/wwmouseclass.h"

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

bool Same(RectangleStruct const & rect, int x, int y, int width, int height)
{
	return rect.X == x && rect.Y == y && rect.Width == width && rect.Height == height;
}

// A surface that records what is filled and copied onto it.
struct Screen : Surface
{
	Screen(int width, int height) : Surface(width, height) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	bool FillRectEx(RectangleStruct const & clip, RectangleStruct const & rect, unsigned color) override
	{
		Fills.push_back(Fill{clip, rect, color});
		return true;
	}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, unknown1, unknown2});
		return true;
	}
	struct Fill
	{
		RectangleStruct Clip;
		RectangleStruct Rect;
		unsigned Color;
	};
	struct Copy
	{
		RectangleStruct To;
		Surface * From;
		RectangleStruct FromRect;
		bool Flag1;
		bool Flag2;
	};
	std::vector<Fill> Fills;
	std::vector<Copy> Copies;
};

bool clientOk = true;
bool screenOk = true;

int ClientRect(void * window, LTRBStruct * rect)
{
	(void)window;
	if (!clientOk) {
		return 0;
	}
	*rect = LTRBStruct{0, 0, 640, 400};
	return 1;
}

int ClientToScreen(void * window, Point2D * point)
{
	(void)window;
	if (!screenOk) {
		return 0;
	}
	point->X += 30;
	point->Y += 20;
	return 1;
}

std::vector<unsigned> sleeps;
void RecordSleep(unsigned milliseconds)
{
	sleeps.push_back(milliseconds);
}

Screen primary(800, 600);
Screen picture(640, 400);
Screen sidebar(168, 400);
RectangleStruct strip{0, 568, 632, 32};

// The plain screen: the sidebar on the right, no shake, no tactical view.
void Plain()
{
	primary.Fills.clear();
	primary.Copies.clear();
	clientOk = true;
	screenOk = true;
	GameOptionsClass::Instance.SidebarMode = true;
	Unsorted::ArmageddonMode = false;
	MapClass::Instance.ScreenShakeX = 0;
	MapClass::Instance.ScreenShakeY = 0;
	TacticalClass::Instance = nullptr;
	Unsorted::TacticalActive = false;
	Unsorted::WSDialogCount = 0;
	DisplayClass::KeepBottomStrip = false;
}

void TestWindow()
{
	Plain();
	clientOk = false;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("window: no client area, nothing", primary.Copies.empty() && primary.Fills.empty());
	Plain();
	screenOk = false;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("window: no screen corner, nothing", primary.Copies.empty());

	Plain();
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("plain: one copy, nothing filled", primary.Copies.size() == 1 && primary.Fills.empty());
	if (primary.Copies.size() == 1) {
		Screen::Copy const & copy = primary.Copies[0];
		Check("plain: the whole picture at the window's corner", copy.From == &picture
			&& Same(copy.To, 30, 20, 640, 400) && Same(copy.FromRect, 0, 0, 640, 400));
		Check("plain: no dialog, the flags false and true", !copy.Flag1 && copy.Flag2);
	}
	// A part of it; a part larger than the picture is cut to its size.
	Plain();
	RectangleStruct part{10, 20, 100, 50};
	DisplayClass::UpdatePrimarySurface(false, &picture, &part);
	Check("part: that part", primary.Copies.size() == 1 && Same(primary.Copies[0].FromRect, 10, 20, 100, 50)
		&& Same(primary.Copies[0].To, 30, 20, 640, 400));
	Plain();
	RectangleStruct large{5, 6, 700, 500};
	DisplayClass::UpdatePrimarySurface(false, &picture, &large);
	Check("part: no larger than the picture", primary.Copies.size() == 1
		&& Same(primary.Copies[0].FromRect, 5, 6, 640, 400));
	// A modal dialog open: the last flag false.
	Plain();
	Unsorted::WSDialogCount = 1;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("dialog: the last flag false", primary.Copies.size() == 1 && !primary.Copies[0].Flag2);
}

void TestSidebar()
{
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &sidebar;

	// 800 wide, a 640 picture: room 160, the sidebar 168: moved 160.
	Plain();
	GameOptionsClass::Instance.SidebarMode = false;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("sidebar: moved by the room", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 190, 20, 640, 400));
	// A narrower sidebar: its width.
	Plain();
	GameOptionsClass::Instance.SidebarMode = false;
	sidebar.Width = 100;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("sidebar: moved by its width", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 130, 20, 640, 400));
	sidebar.Width = 168;
	// No room: not moved.
	Plain();
	GameOptionsClass::Instance.SidebarMode = false;
	DSurface::WindowBounds = RectangleStruct{0, 0, 600, 600};
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("sidebar: no room, not moved", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 30, 20, 640, 400));
	// 0xA8ED6B set: not moved.
	Plain();
	GameOptionsClass::Instance.SidebarMode = false;
	Unsorted::ArmageddonMode = true;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("sidebar: 0xA8ED6B set, not moved", primary.Copies.size() == 1
		&& Same(primary.Copies[0].To, 30, 20, 640, 400));

	Plain();
	DSurface::WindowBounds = savedWindow;
	DSurface::Sidebar = savedSidebar;
}

void TestShake()
{
	DisplayClass::BottomStripRect = &strip;

	// Right by 5: the picture moves and loses 5 columns; the 5 columns
	// left of it are black, as tall as the picture less the strip.
	Plain();
	MapClass::Instance.ScreenShakeX = 5;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("shake right: moved and shortened", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 35, 20, 635, 400)
		&& Same(primary.Copies[0].FromRect, 0, 0, 635, 400));
	Check("shake right: the gap on its left black", primary.Fills.size() == 1
		&& Same(primary.Fills[0].Rect, 30, 20, 5, 368) && Same(primary.Fills[0].Clip, 0, 0, 800, 600)
		&& primary.Fills[0].Color == 0);
	// Left by 5: the source moves; the gap is right of the picture.
	Plain();
	MapClass::Instance.ScreenShakeX = -5;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("shake left: the source moves", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 30, 20, 635, 400)
		&& Same(primary.Copies[0].FromRect, 5, 0, 635, 400));
	Check("shake left: the gap on its right", primary.Fills.size() == 1 && Same(primary.Fills[0].Rect, 665, 20, 5, 368));
	// Down by 4 and up by 4.
	Plain();
	MapClass::Instance.ScreenShakeY = 4;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("shake down: moved and shortened", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 30, 24, 640, 396)
		&& Same(primary.Copies[0].FromRect, 0, 0, 640, 396));
	Check("shake down: the gap above", primary.Fills.size() == 1 && Same(primary.Fills[0].Rect, 30, 20, 640, 4));
	Plain();
	MapClass::Instance.ScreenShakeY = -4;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("shake up: the source moves", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 30, 20, 640, 396)
		&& Same(primary.Copies[0].FromRect, 0, 4, 640, 396));
	Check("shake up: the gap below", primary.Fills.size() == 1 && Same(primary.Fills[0].Rect, 30, 416, 640, 4));
	// Both: two gaps.
	Plain();
	MapClass::Instance.ScreenShakeX = 2;
	MapClass::Instance.ScreenShakeY = 3;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("shake both: two gaps, sideways first", primary.Fills.size() == 2 && Same(primary.Fills[0].Rect, 30, 20, 2, 368)
		&& Same(primary.Fills[1].Rect, 30, 20, 640, 3));
	Plain();
}

void TestZoomAndStrip()
{
	TacticalClass tactical{};
	DisplayClass::BottomStripRect = &strip;

	// No zoom: as without a view.
	Plain();
	TacticalClass::Instance = &tactical;
	tactical.ZoomInFactor = 1.0;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("zoom 1: the whole picture", primary.Copies.size() == 1 && Same(primary.Copies[0].FromRect, 0, 0, 640, 400));
	Plain();
	TacticalClass::Instance = &tactical;
	tactical.ZoomInFactor = 2.0;
	RectangleStruct part{1, 2, 3, 4};
	DisplayClass::UpdatePrimarySurface(false, &picture, &part);
	Check("zoom 2: the middle half, whatever the rectangle", primary.Copies.size() == 1
		&& Same(primary.Copies[0].FromRect, 160, 100, 320, 200) && Same(primary.Copies[0].To, 30, 20, 640, 400));
	Plain();
	TacticalClass::Instance = &tactical;
	tactical.ZoomInFactor = 1.5;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("zoom 1.5: truncated", primary.Copies.size() == 1 && Same(primary.Copies[0].FromRect, 106, 66, 426, 266));

	// The tactical view shown: the strip's 32 rows off both.
	Plain();
	Unsorted::TacticalActive = true;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("strip: off both", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 30, 20, 640, 368)
		&& Same(primary.Copies[0].FromRect, 0, 0, 640, 368));
	Plain();
	Unsorted::TacticalActive = true;
	DisplayClass::KeepBottomStrip = true;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("strip: kept", primary.Copies.size() == 1 && Same(primary.Copies[0].To, 30, 20, 640, 400));
	Plain();
	Unsorted::TacticalActive = true;
	MapClass::Instance.ScreenShakeY = 2;
	DisplayClass::UpdatePrimarySurface(false, &picture, nullptr);
	Check("strip: kept while the screen shakes up or down", primary.Copies.size() == 1
		&& Same(primary.Copies[0].To, 30, 22, 640, 398));
	Plain();
}

void TestMouseAndSlot()
{
	// A captured mouse without a mouse object: no wait.
	Plain();
	sleeps.clear();
	Platform::SleepHandler = RecordSleep;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = nullptr;
	DisplayClass::UpdatePrimarySurface(true, &picture, nullptr);
	Check("mouse: none, copied without a wait", primary.Copies.size() == 1 && sleeps.empty());

	// Slot 17: the composite surface, unless the snapshot is drawn.
	Surface * const savedComposite = DSurface::Composite;
	DSurface::Composite = &picture;
	Plain();
	ChronoScreenEffect::DrawingSnapshot = false;
	DisplayClass::vt_entry_44();
	Check("slot 17: the composite surface shown", primary.Copies.size() == 1 && primary.Copies[0].From == &picture
		&& Same(primary.Copies[0].FromRect, 0, 0, 640, 400) && !ChronoScreenEffect::DrawingSnapshot);
	Plain();
	ChronoScreenEffect::DrawingSnapshot = true;
	DisplayClass::vt_entry_44();
	Check("slot 17: not while the snapshot is drawn", primary.Copies.empty() && ChronoScreenEffect::DrawingSnapshot);
	ChronoScreenEffect::DrawingSnapshot = false;

	DSurface::Composite = savedComposite;
	WWMouseClass::Instance = savedMouse;
	Platform::SleepHandler = nullptr;
}

} // namespace

int main()
{
	Surface * const savedPrimary = DSurface::Primary;
	DSurface::Primary = &primary;
	Platform::ClientRectHandler = ClientRect;
	Platform::ClientToScreenHandler = ClientToScreen;

	TestWindow();
	TestSidebar();
	TestShake();
	TestZoomAndStrip();
	TestMouseAndSlot();

	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	DSurface::Primary = savedPrimary;
	GameOptionsClass::Instance.SidebarMode = false;
	TacticalClass::Instance = nullptr;
	DisplayClass::BottomStripRect = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
