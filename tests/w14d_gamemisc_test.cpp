// The movie queries, the window placement helpers and the mouse's second
// surface (wave 14a, dialog pass).
// VERIFIES 0x5C0980 (Game::IsMoviePlaying)
// VERIFIES 0x5C09A0 (Game::BlitMovie)
// VERIFIES 0x776D80 (Game::OnWindowMoving)
// VERIFIES 0x777080 (Game::CenterWindowIn)
// VERIFIES 0x7B90C0 (WWMouseClass::func_3C)
//
// Expected values by hand from the disassembly.
#include "fakes.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "platform/mouse.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "shell/gamewindow.h"
#include "ui/wwmouseclass.h"

#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool Same(RectangleStruct const & a, RectangleStruct const & b)
{
	return a.X == b.X && a.Y == b.Y && a.Width == b.Width && a.Height == b.Height;
}

void TestMovie()
{
	Check("nothing plays", !Game::IsMoviePlaying());
	int vqa = 0;
	Game::CurrentVQA = &vqa;
	Check("a VQA plays", Game::IsMoviePlaying());
	Game::CurrentVQA = nullptr;
	FakeMovieHandle movie;
	Game::BlitMovie();
	Check("no movie: no blit", movie.Blits == 0);
	Game::CurrentMovie = &movie;
	Check("a movie plays", Game::IsMoviePlaying());
	Game::BlitMovie();
	Game::BlitMovie();
	Check("slot 10 twice", movie.Blits == 2);
	Game::CurrentMovie = nullptr;
}

int metricsAsked = 0;

int Metrics(int index)
{
	++metricsAsked;
	return index == 0x10 ? 800 : index == 0x11 ? 600 : -1;
}

void TestOnWindowMoving()
{
	Platform::SystemMetricsHandler = Metrics;
	LTRBStruct rect{10, 20, 110, 220};
	metricsAsked = 0;
	Check("inside: false", !Game::OnWindowMoving(&rect) && rect.Left == 10 && rect.Top == 20 && rect.Right == 110
		&& rect.Bottom == 220 && metricsAsked == 2);
	rect = LTRBStruct{-30, -5, 70, 95};
	Check("left and top moved", Game::OnWindowMoving(&rect) && rect.Left == 0 && rect.Top == 0 && rect.Right == 100
		&& rect.Bottom == 100);
	rect = LTRBStruct{750, 10, 850, 110};
	metricsAsked = 0;
	Check("right moved back", Game::OnWindowMoving(&rect) && rect.Left == 700 && rect.Right == 800 && rect.Top == 10
		&& metricsAsked == 4);
	rect = LTRBStruct{10, 550, 110, 650};
	metricsAsked = 0;
	Check("bottom moved up", Game::OnWindowMoving(&rect) && rect.Top == 500 && rect.Bottom == 600 && rect.Left == 10
		&& metricsAsked == 4);
	// Wider than the screen: left 0 first, then right back to 800.
	rect = LTRBStruct{-100, 0, 900, 100};
	Check("too wide", Game::OnWindowMoving(&rect) && rect.Left == -200 && rect.Right == 800);
	Platform::SystemMetricsHandler = nullptr;
}

struct Window
{
	LTRBStruct Client;
	Point2D Screen; // where the client area's corner is
};

Window outerWindow{{0, 0, 300, 200}, {50, 40}};
Window innerWindow{{0, 0, 101, 60}, {7, 9}};
void * const outerHandle = &outerWindow;
void * const innerHandle = &innerWindow;

struct Placement
{
	void * Window = nullptr;
	void * After = reinterpret_cast<void *>(1);
	int X = 0;
	int Y = 0;
	int Width = 0;
	int Height = 0;
	unsigned Flags = 0;
	int Count = 0;
} placed;

int ClientRect(void * window, LTRBStruct * rect)
{
	*rect = static_cast<Window *>(window)->Client;
	return 1;
}

int ToScreen(void * window, Point2D * point)
{
	point->X += static_cast<Window *>(window)->Screen.X;
	point->Y += static_cast<Window *>(window)->Screen.Y;
	return 1;
}

int Position(void * window, void * after, int x, int y, int width, int height, unsigned flags)
{
	placed = Placement{window, after, x, y, width, height, flags, placed.Count + 1};
	return 1;
}

void TestCenterWindowIn()
{
	Platform::ClientRectHandler = ClientRect;
	Platform::ClientToScreenHandler = ToScreen;
	Platform::WindowPosHandler = Position;
	// (300 - 101 + 1) / 2 = 100, (200 - 60 + 1) / 2 = 70; the parent's
	// place on the screen (50, 40) is not added.
	Game::CenterWindowIn(innerHandle, outerHandle);
	Check("centred", placed.Count == 1 && placed.Window == innerHandle && placed.After == nullptr && placed.X == 100
		&& placed.Y == 70 && placed.Width == -1 && placed.Height == -1 && placed.Flags == 5);
	// The game's window: the display mode's size instead of its client
	// area: (640 - 101 + 1) / 2 = 270, (480 - 60 + 1) / 2 = 210.
	void * const savedWindow = Game::hWnd;
	Game::hWnd = outerHandle;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::CenterWindowIn(innerHandle, outerHandle);
	Check("the game's window: the mode's size", placed.X == 270 && placed.Y == 210);
	Game::hWnd = savedWindow;
	Drawing::RenderWidth = 0;
	Drawing::RenderHeight = 0;
	// Bigger than the parent: held at 0. (300 - 400 + 1) / 2 = -49 -> 0;
	// toward zero: (200 - 59 + 1) / 2 = 71.
	innerWindow.Client = LTRBStruct{0, 0, 400, 59};
	Game::CenterWindowIn(innerHandle, outerHandle);
	Check("held at 0", placed.X == 0 && placed.Y == 71);
	innerWindow.Client = LTRBStruct{0, 0, 302, 203};
	Game::CenterWindowIn(innerHandle, outerHandle);
	Check("odd negatives toward zero", placed.X == 0 && placed.Y == 0);
	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	Platform::WindowPosHandler = nullptr;
}

// A surface that records what is copied into it.
struct Recording : BSurface
{
	Recording(int width, int height) : BSurface(width, height) {}
	bool CopyFromPart(RectangleStruct const * toRect, Surface * source, RectangleStruct const * fromRect, bool unknown1,
		bool unknown2) override
	{
		Copies.push_back(Copy{*toRect, source, *fromRect, unknown1, unknown2});
		return true;
	}
	struct Copy
	{
		RectangleStruct To;
		Surface * Source;
		RectangleStruct From;
		bool Unknown1;
		bool Unknown2;
	};
	std::vector<Copy> Copies;
};

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
};

void TestFunc3C()
{
	BSurface own{16, 16};
	BSurface target{20, 10};
	BSurface sidebar{6, 4};
	Recording background{8, 8};
	Recording kept58{8, 8};
	Recording kept6C{8, 8};
	Mouse mouse;
	mouse.Captured = true;
	mouse.DrawSurface = &own;
	mouse.SavedBackground = &background;
	mouse.Buffer58 = &kept58;
	mouse.Buffer6C = &kept6C;
	mouse.SavedRect = RectangleStruct{2, 1, 4, 3};
	bool const savedMode = GameOptionsClass::Instance.SidebarMode;
	RectangleStruct const savedView = DSurface::ViewBounds;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	Surface * const savedSidebar = DSurface::Sidebar;
	int const locks = Platform::Mouse_LocksTaken;

	// Sidebar mode, not alternate: no shift.
	GameOptionsClass::Instance.SidebarMode = true;
	mouse.func_3C(&target, false);
	Check("kept: SavedRect", Same(mouse.Rect2, RectangleStruct{2, 1, 4, 3}));
	Check("Buffer58 takes it", kept58.Copies.size() == 1 && Same(kept58.Copies[0].To, RectangleStruct{0, 0, 4, 3})
		&& kept58.Copies[0].Source == &target && Same(kept58.Copies[0].From, RectangleStruct{2, 1, 4, 3})
		&& !kept58.Copies[0].Unknown1 && kept58.Copies[0].Unknown2);
	Check("SavedBackground takes it", background.Copies.size() == 1
		&& Same(background.Copies[0].To, RectangleStruct{0, 0, 4, 3}) && Same(background.Copies[0].From, RectangleStruct{2, 1, 4, 3}));
	Check("under the mutex", Platform::Mouse_LocksTaken == locks + 1 && Platform::Mouse_LockDepth == 0);

	// Alternate in sidebar mode: -ViewBounds.Width (3): X -1, so
	// SavedBackground takes x 0 of the surface at its own x 1.
	DSurface::ViewBounds = RectangleStruct{0, 0, 3, 100};
	background.Copies.clear();
	mouse.func_3C(&target, true);
	Check("Rect3 moved", Same(mouse.Rect3, RectangleStruct{-1, 1, 4, 3}) && kept6C.Copies.size() == 1
		&& Same(kept6C.Copies[0].From, RectangleStruct{-1, 1, 4, 3}));
	Check("the left part", background.Copies.size() == 1 && Same(background.Copies[0].To, RectangleStruct{1, 0, 4, 3})
		&& Same(background.Copies[0].From, RectangleStruct{0, 1, 4, 3}));
	// Moved left by SavedBackground's width or more: the plain copy.
	DSurface::ViewBounds = RectangleStruct{0, 0, 10, 100};
	background.Copies.clear();
	mouse.func_3C(&target, true);
	Check("far left: the plain copy", Same(mouse.Rect3, RectangleStruct{-8, 1, 4, 3}) && background.Copies.size() == 1
		&& Same(background.Copies[0].To, RectangleStruct{0, 0, 4, 3})
		&& Same(background.Copies[0].From, RectangleStruct{-8, 1, 4, 3}));

	// Not sidebar mode: the larger of 20 - WindowBounds.Width and -6.
	GameOptionsClass::Instance.SidebarMode = false;
	DSurface::Sidebar = &sidebar;
	DSurface::WindowBounds = RectangleStruct{0, 0, 30, 10};
	mouse.func_3C(&target, false);
	Check("-6 wins over -10", mouse.Rect2.X == 2 - 6);
	DSurface::WindowBounds = RectangleStruct{0, 0, 16, 10};
	mouse.func_3C(&target, false);
	Check("4 wins over -6", mouse.Rect2.X == 2 + 4);
	// Alternate outside sidebar mode: no shift.
	mouse.func_3C(&target, true);
	Check("alternate, no sidebar mode", mouse.Rect3.X == 2);

	// Without the kept picture: its width becomes 0, nothing copied.
	mouse.Buffer58 = nullptr;
	background.Copies.clear();
	mouse.func_3C(&target, false);
	Check("no Buffer58", mouse.Rect2.Width == 0 && background.Copies.empty());
	mouse.Buffer58 = &kept58;
	// Hidden, not captured, the mouse's own surface, no sidebar surface
	// (FIX WWMouseKeepNoSidebar: the executable reads through null, so only
	// the fixed build is asked that one): nothing.
	size_t const before = kept58.Copies.size();
	mouse.RefCount = -1;
	mouse.func_3C(&target, false);
	mouse.RefCount = 0;
	mouse.Captured = false;
	mouse.func_3C(&target, false);
	mouse.Captured = true;
	mouse.func_3C(&own, false);
	mouse.func_3C(nullptr, false);
	DSurface::Sidebar = nullptr;
	if constexpr (Fixes::Enabled) {
		mouse.func_3C(&target, false);
	}
	Check("nothing", kept58.Copies.size() == before && mouse.Rect2.Width == 0);

	GameOptionsClass::Instance.SidebarMode = savedMode;
	DSurface::ViewBounds = savedView;
	DSurface::WindowBounds = savedWindow;
	DSurface::Sidebar = savedSidebar;
	// The kept pictures are the test's own: cleared before the real
	// destructor (0x7B88D0) deletes them.
	mouse.SavedBackground = nullptr;
	mouse.Buffer58 = nullptr;
	mouse.Buffer6C = nullptr;
}

} // namespace

int main()
{
	TestMovie();
	TestOnWindowMoving();
	TestCenterWindowIn();
	TestFunc3C();
	if (failures != 0) {
		std::printf("w14d_gamemisc_test: %d failure(s)\n", failures);
		return 1;
	}
	std::printf("w14d_gamemisc_test: all passed\n");
	return 0;
}
