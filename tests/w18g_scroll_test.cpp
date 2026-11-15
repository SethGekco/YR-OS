// The scroll layer of the map object (wave 18g): the right button's two
// slots, the right-drag scroll, the edge scroll, the mouse tracked over the
// battlefield, the window's mouse messages and slot 8, on the wave 10a
// world. Expected values by hand from the disassembly; the edge scroll's
// facings from a small Python model (scratch w18g_atan_model.py: the game's
// table atan2 of the window's centre to the aimed corner, the float table
// built as Math's, less a quarter turn, times -10430.06, truncated; the
// 16-bit word's eighth): west 0xC001 (way 6), north-east 0x263E (way 1),
// north-west 0xD9C2 (way 7). The view's scroll box is that
// of the scan test (MapRect 10 wide, VisibleRect {1, 1, 8, 8}, a 100 x 50
// view: TacticalCoord1 from (-190, 130) to (190, 455)). The scroll method
// (GameOptionsClass, 0x5FBF70) is a pending seam: its handler answers it.
// VERIFIES 0x693880
// VERIFIES 0x693840
// VERIFIES 0x693440
// VERIFIES 0x692B60
// VERIFIES 0x692240
// VERIFIES 0x692F30
// VERIFIES 0x6930A0
// VERIFIES 0x40D270
#include "w10a_world.h"
#include "w12a_typerules.h"

#include "convert/bytepalette.h"
#include "convert/convertclass.h"
#include "display/displayclass.h"
#include "display/displaytacticalclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/initialvalues.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "planning/planningtokenclass.h"
#include "platform/keyboard.h"
#include "platform/mouse.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "runtime/systemtimer.h"
#include "sidebar/sidebarclass.h"
#include "tactical/screendirection.h"
#include "ui/gadgetclass.h"
#include "ui/tooltipmanager.h"
#include "ui/wwmouseclass.h"

#include <cstring>

using namespace W10a;

namespace {

World * world = nullptr;

void * const Window = reinterpret_cast<void *>(0x1234);

struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void ShowCursor() override { ++Shows; }
	void GetCoords(Point2D * buffer) const override
	{
		++Asked;
		*buffer = At;
	}
	int Shows = 0;
	mutable int Asked = 0;
	Point2D At{};
};

Mouse * mouse = nullptr;

// A 16-bit surface for the mouse palette ConvertAction colours.
class FakeSurface : public Surface
{
public:
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	int GetBytesPerPixel() const override { return 2; }
};

// The scroll box of the scan test and a view at `x`, `y`.
void ScrollBox(int x, int y)
{
	DisplayClass & map = DisplayClass::Instance;
	map.MapRect = RectangleStruct{0, 0, 10, 10};
	map.VisibleRect = RectangleStruct{1, 1, 8, 8};
	DSurface::ViewBounds = RectangleStruct{0, 0, 100, 50};
	world->Tactical.TacticalCoord1 = Point2D{x, y};
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
}

Point2D Moved() { return world->Tactical.TacticalCoord2; }

bool MovedBy(int x, int y) { return Moved().X == x && Moved().Y == y; }

// The cursor shown next (UpdateCursor refuses nothing then).
void CursorFree()
{
	DisplayClass::CursorShown = false;
	DisplayClass::Instance.MouseCursorIndex = 0;
	DisplayClass::Instance.MouseCursorLastIndex = 77;
}

void Expired(CDTimerClass & timer)
{
	timer.StartTime = -1;
	timer.Clock = 0;
	timer.TimeLeft = 0;
}

void Running(CDTimerClass & timer)
{
	timer.StartTime = static_cast<int>(SystemTimer::GetTime());
	timer.Clock = 0;
	timer.TimeLeft = 100000;
}

void TestRightButton()
{
	ScrollClass & scroll = ScrollClass::Instance;
	DisplayClass & display = DisplayClass::Instance;

	// The click (slot 44): refused while input is locked.
	Unsorted::UserInputLocked = true;
	scroll.unknown_int_5550 = 1;
	scroll.unknown_int_5554 = 2;
	scroll.unknown_byte_5558 = true;
	Point2D const press{30, 40};
	scroll.RightMouseButtonClick(&press);
	Check("click: locked, nothing", scroll.unknown_int_5550 == 1 && scroll.unknown_int_5554 == 2
		&& scroll.unknown_byte_5558 && mouse->Shows == 0);
	Unsorted::UserInputLocked = false;
	scroll.RightMouseButtonClick(&press);
	Check("click: the press kept, no drag, the cursor shown", scroll.unknown_int_5550 == 30
		&& scroll.unknown_int_5554 == 40 && !scroll.unknown_byte_5558 && mouse->Shows == 1);

	// The release (slot 49): after a drag the default cursor and the drag
	// forgotten; the display layer's release not run.
	scroll.unknown_byte_5558 = true;
	display.CurrentSWTypeIndex = 5;
	CursorFree();
	scroll.RightMouseButtonUp(0);
	Check("release after a drag: cursor 0, no drag", display.MouseCursorLastIndex == 0 && !scroll.unknown_byte_5558
		&& display.CurrentSWTypeIndex == 5);
	// Without a drag: the display layer's (the superweapon's aim dropped).
	CursorFree();
	scroll.RightMouseButtonUp(0);
	Check("release without a drag: the display layer's", display.CurrentSWTypeIndex == -1
		&& display.MouseCursorLastIndex == 0);
}

int DragMetric(int index)
{
	return index == 0x44 ? 4 : index == 0x45 ? 3 : 0;
}

int ClientCorner(void * window, Point2D * point)
{
	if (window == Window) {
		point->X += 100;
		point->Y += 200;
	}
	return 1;
}

void TestDragScroll()
{
	ScrollClass & scroll = ScrollClass::Instance;
	DisplayClass & display = DisplayClass::Instance;
	Platform::SystemMetricsHandler = DragMetric;
	Platform::ClientToScreenHandler = ClientCorner;
	Game::hWnd = Window;
	Drawing::RenderWidth = 400;
	Drawing::RenderHeight = 300;
	GameOptionsClass::Instance.ScrollRate = 3; // the rate 4
	int method = 0;
	int asked = 0;
	Pending::Handler scrollMethod(0x5FBF70, [&](GameOptionsClass * self) {
		++asked;
		return self == &GameOptionsClass::Instance ? method : -9;
	});
	// North and west blocked: the cursor row 9 (0x45).
	ScrollBox(-190, 130);
	display.DraggingRectangle = false;

	auto const start = [&](int x, int y) {
		scroll.unknown_int_5550 = x;
		scroll.unknown_int_5554 = y;
		scroll.unknown_byte_5558 = false;
		scroll.unknown_byte_554C = false;
		world->Tactical.TacticalCoord2 = Point2D{0, 0};
		CursorFree();
	};

	// Not active, or no battlefield (and not Armageddon): nothing.
	Game::IsActive = false;
	Unsorted::TacticalActive = true;
	start(50, 40);
	Point2D far{90, 40};
	scroll.DragScroll(&far);
	Check("drag: inactive game, nothing", !scroll.unknown_byte_5558 && asked == 0);
	Game::IsActive = true;
	Unsorted::TacticalActive = false;
	scroll.DragScroll(&far);
	Check("drag: no battlefield, nothing", !scroll.unknown_byte_5558 && asked == 0);
	Unsorted::TacticalActive = true;

	// Within twice the drag metrics (8 across, 6 down): no drag.
	Point2D near{58, 46};
	scroll.DragScroll(&near);
	Check("drag: within the metrics, nothing", !scroll.unknown_byte_5558 && asked == 0 && MovedBy(0, 0));

	// Past them while a band is dragged: the drag begins and slot 49 ends it
	// at once (the cursor reset, the drag forgotten); nothing scrolls.
	display.DraggingRectangle = true;
	Point2D past{59, 40};
	scroll.DragScroll(&past);
	Check("drag: a band, the release instead", !scroll.unknown_byte_5558 && !scroll.unknown_byte_554C
		&& display.MouseCursorLastIndex == 0 && asked == 0 && MovedBy(0, 0));
	display.DraggingRectangle = false;

	// Method 0: 1 / 4 of the distance (20 -> 5) east; the cursor of the
	// blocked ways (north and west: 9 -> 0x45); the direction remembered.
	start(50, 40);
	Point2D east{70, 40};
	Platform::Cursor_ScreenPosition = Point2D{-1, -1};
	scroll.DragScroll(&east);
	Point2D const press{50, 40};
	Check("drag: begun", scroll.unknown_byte_5558 && scroll.unknown_byte_554C && asked == 1);
	Check("drag: method 0, 5 east", MovedBy(5, 0));
	Check("drag: the blocked ways' cursor", display.MouseCursorLastIndex == 0x45 && display.MouseCursorIndex == 0x45);
	Check("drag: the direction remembered", ScrollClass::LastDragDirection == ScreenDirection8(&press, &east));
	Check("drag: method 0 leaves the cursor", Platform::Cursor_ScreenPosition.X == -1);

	// Method 1: 12 / 4 = 3 times (10, 5) -> 30 east, 15 south; the cursor
	// back at the press on the screen (the client corner 100, 200).
	method = 1;
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	Point2D southEast{60, 45};
	scroll.DragScroll(&southEast);
	Check("drag: method 1, 30 east and 15 south", MovedBy(30, 15));
	Check("drag: method 1, the cursor put back", Platform::Cursor_ScreenPosition.X == 150
		&& Platform::Cursor_ScreenPosition.Y == 240);

	// Method 2: the other way (5 west -> 15 east).
	method = 2;
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	Platform::Cursor_ScreenPosition = Point2D{-1, -1};
	Point2D west{45, 40};
	scroll.DragScroll(&west);
	Check("drag: method 2, reversed", MovedBy(15, 0) && Platform::Cursor_ScreenPosition.X == 150);

	// Any other method: no distance (the original's are stack words nothing
	// wrote), the cursor still set.
	method = 3;
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	CursorFree();
	scroll.DragScroll(&east);
	Check("drag: unknown method, no scroll", MovedBy(0, 0) && display.MouseCursorLastIndex == 0x45);

	// Near the left edge: at least 5, times 4 (2 -> 20 -> 5 at method 0).
	method = 0;
	start(5, 40);
	scroll.unknown_byte_5558 = true;
	scroll.unknown_byte_554C = true;
	Point2D left{3, 40};
	scroll.DragScroll(&left);
	Check("drag: the left edge pushes", MovedBy(-5, 0));
	// No move across at the left border column: -1 -> -20; down 0 at the
	// top row: -1 -> -20 (north, 5 each).
	start(0, 0);
	scroll.unknown_byte_5558 = true;
	scroll.unknown_byte_554C = true;
	Point2D corner{0, 0};
	scroll.DragScroll(&corner);
	Check("drag: the top-left corner pushes both ways", MovedBy(-5, -5));
	// Quirk kept: at the bottom it takes the height, not the last row.
	start(200, 299);
	scroll.unknown_byte_5558 = true;
	scroll.unknown_byte_554C = true;
	Point2D bottom{200, 299};
	scroll.DragScroll(&bottom);
	Check("drag: the last row does not count as the bottom", MovedBy(0, 0));
	start(200, 300);
	scroll.unknown_byte_5558 = true;
	scroll.unknown_byte_554C = true;
	Point2D below{200, 300};
	scroll.DragScroll(&below);
	Check("drag: the height counts, pushed south", MovedBy(0, 5));
	// The right border column: 1 -> 5 -> 20 east.
	start(399, 100);
	scroll.unknown_byte_5558 = true;
	scroll.unknown_byte_554C = true;
	Point2D right{399, 100};
	scroll.DragScroll(&right);
	Check("drag: the right border pushes east", MovedBy(5, 0));

	scroll.unknown_byte_5558 = false;
	scroll.unknown_byte_554C = false;
	Platform::SystemMetricsHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
}

void TestEdgeScroll()
{
	ScrollClass & scroll = ScrollClass::Instance;
	BSurface composite(632, 400);
	BSurface sidebar(168, 8);
	Surface * const savedComposite = DSurface::Composite;
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Composite = &composite;
	DSurface::Sidebar = &sidebar;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	GameOptionsClass::Instance.ScrollRate = 3; // the fastest speed 4
	world->Rules.ScrollMultiplier = 1.0;
	CDTimerClass & timer = ScrollClass::EdgeScrollTimer;
	// The screen's corner is the view's: the point is the screen's.
	ScrollBox(0, 200);

	// Mid-drag (unknown_byte_555A): nothing.
	scroll.unknown_byte_555A = true;
	ScrollClass::EdgeScrollFacing = 0x1234;
	Point2D atLeft{0, 300};
	scroll.EdgeScroll(&atLeft);
	Check("edge: while dragging, nothing", ScrollClass::EdgeScrollFacing == 0x1234 && MovedBy(0, 0));
	scroll.unknown_byte_555A = false;

	// The left edge, the middle row: aimed west (0xC001, way 6); slowest
	// speed 8 (16 pixels), the cursor 7, the timer restarted (its clock
	// word the window's half height) and the speed one up.
	scroll.unknown_int_5548 = 0;
	Expired(timer);
	CursorFree();
	scroll.EdgeScroll(&atLeft);
	Check("edge west: the facing", ScrollClass::EdgeScrollFacing == 0xC001 && ScrollClass::EdgeScrollDirection == 0xC0);
	Check("edge west: 16 west", MovedBy(-16, 0));
	Check("edge west: the cursor", DisplayClass::Instance.MouseCursorIndex == 7);
	Check("edge west: the timer restarted", timer.StartTime != -1 && timer.TimeLeft == 1 && timer.Clock == 300);
	Check("edge west: faster", scroll.unknown_int_5548 == 1);

	// Faster than the options allow: held at speed 4 (0xC0 = 192); the
	// timer running is left.
	scroll.unknown_int_5548 = 6;
	Running(timer);
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	scroll.EdgeScroll(&atLeft);
	Check("edge: held at the options' speed", MovedBy(-192, 0) && scroll.unknown_int_5548 == 4 && timer.TimeLeft == 100000);
	// The right button down: one slower (speed 5, 128), times the rules'
	// multiplier 1.25 -> 160.
	Platform::Keyboard_AsyncStates[2] = static_cast<short>(0x8000);
	world->Rules.ScrollMultiplier = 1.25;
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	scroll.EdgeScroll(&atLeft);
	Check("edge: the right button slows it, the multiplier", MovedBy(-160, 0) && scroll.unknown_int_5548 == 4);
	Platform::Keyboard_AsyncStates[2] = 0;
	world->Rules.ScrollMultiplier = 1.0;

	// The top-right corner (the sidebar's width counts): north-east (0x263E,
	// way 1), cursor 2.
	scroll.unknown_int_5548 = 0;
	Expired(timer);
	CursorFree();
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	Point2D topRight{799, 0};
	scroll.EdgeScroll(&topRight);
	Check("edge north-east: the facing", ScrollClass::EdgeScrollFacing == 0x263E && ScrollClass::EdgeScrollDirection == 0x26);
	Check("edge north-east: 16 each way", MovedBy(16, -16) && DisplayClass::Instance.MouseCursorIndex == 2);
	Check("edge north-east: the timer", timer.Clock == 300 && timer.TimeLeft == 1);

	// West blocked: the no-scroll cursor 15, nothing moved, the timer left.
	ScrollBox(-190, 200);
	scroll.unknown_int_5548 = 0;
	Expired(timer);
	CursorFree();
	scroll.EdgeScroll(&atLeft);
	Check("edge blocked: the cursor 15, no move", DisplayClass::Instance.MouseCursorIndex == 15 && MovedBy(0, 0)
		&& timer.StartTime == -1 && scroll.unknown_int_5548 == 0);
	ScrollBox(0, 200);

	// Inside, at rest: once the timer is out it restarts on the point's y,
	// the speed not below 0.
	Point2D inside{400, 250};
	scroll.unknown_int_5548 = 0;
	Expired(timer);
	ScrollClass::EdgeScrollFacing = 0x1234;
	scroll.EdgeScroll(&inside);
	Check("inside at rest: the timer restarted", timer.StartTime != -1 && timer.TimeLeft == 1 && timer.Clock == 250
		&& scroll.unknown_int_5548 == 0 && MovedBy(0, 0) && ScrollClass::EdgeScrollFacing == 0x1234);
	Running(timer);
	scroll.EdgeScroll(&inside);
	Check("inside at rest, the timer running: nothing", timer.TimeLeft == 100000 && scroll.unknown_int_5548 == 0);

	// Inside, still moving (speed 2 up): on the way kept (west), speed 6
	// (64); with the timer out it slows one and restarts on the point's y.
	ScrollClass::EdgeScrollDirection = 0xC0;
	scroll.unknown_int_5548 = 2;
	Expired(timer);
	CursorFree();
	scroll.EdgeScroll(&inside);
	Check("inside moving: 64 west, slower", MovedBy(-64, 0) && scroll.unknown_int_5548 == 1
		&& DisplayClass::Instance.MouseCursorIndex == 7 && timer.Clock == 250 && timer.TimeLeft == 1);
	// The timer running: the move, no slowing.
	scroll.unknown_int_5548 = 2;
	Running(timer);
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	scroll.EdgeScroll(&inside);
	Check("inside moving, the timer running", MovedBy(-64, 0) && scroll.unknown_int_5548 == 2 && timer.TimeLeft == 100000);

	scroll.unknown_int_5548 = 0;
	Expired(timer);
	DSurface::Composite = savedComposite;
	DSurface::Sidebar = savedSidebar;
	DSurface::WindowBounds = savedWindow;
}

void TestTrackMouse()
{
	ScrollClass & scroll = ScrollClass::Instance;
	DisplayClass & display = DisplayClass::Instance;
	BSurface composite(632, 400);
	BSurface sidebar(168, 8);
	Surface * const savedComposite = DSurface::Composite;
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Composite = &composite;
	DSurface::Sidebar = &sidebar;
	RectangleStruct const savedWindow = DSurface::WindowBounds;
	DSurface::WindowBounds = RectangleStruct{0, 0, 800, 600};
	Drawing::RenderWidth = 800;
	Drawing::RenderHeight = 600;
	ScrollBox(0, 200);
	CDTimerClass & timer = ScrollClass::EdgeScrollTimer;

	// Locked: the mouse is not asked.
	Unsorted::UserInputLocked = true;
	mouse->Asked = 0;
	scroll.TrackMouse();
	Check("track: locked, nothing", mouse->Asked == 0);
	Unsorted::UserInputLocked = false;

	// Mid-drag with the left button down: the display layer's slot 47 (a
	// band begins more than 4 pixels from its start).
	scroll.unknown_byte_555A = true;
	Platform::Keyboard_AsyncStates[1] = static_cast<short>(0x8000);
	display.DraggingRectangle = false;
	display.unknown_bool_11D0 = true;
	display.unknown_11D4 = Point2D{0, 0};
	mouse->At = Point2D{10, 0};
	scroll.TrackMouse();
	Check("track: left held, the band begins", mouse->Asked == 1 && display.DraggingRectangle && !display.unknown_bool_11D0);
	Platform::Keyboard_AsyncStates[1] = 0;
	display.DraggingRectangle = false;

	// Mid-drag with the right button down: the drag scroll (begun past the
	// metrics; method 3 scrolls nothing).
	Pending::Handler scrollMethod(0x5FBF70, [](GameOptionsClass *) { return 3; });
	Platform::SystemMetricsHandler = DragMetric;
	Platform::Keyboard_AsyncStates[2] = static_cast<short>(0x8000);
	Game::IsActive = true;
	Unsorted::TacticalActive = true;
	scroll.unknown_int_5550 = 0;
	scroll.unknown_int_5554 = 0;
	scroll.unknown_byte_5558 = false;
	scroll.unknown_byte_554C = false;
	mouse->At = Point2D{100, 0};
	scroll.TrackMouse();
	Check("track: right held, the drag scroll", scroll.unknown_byte_5558 && scroll.unknown_byte_554C);
	// Neither button: nothing more.
	Platform::Keyboard_AsyncStates[2] = 0;
	scroll.unknown_byte_5558 = false;
	scroll.TrackMouse();
	Check("track: no button, nothing", !scroll.unknown_byte_5558);
	scroll.unknown_byte_555A = false;
	scroll.unknown_byte_554C = false;
	Platform::SystemMetricsHandler = nullptr;

	// Off the battlefield (a negative point: no cell, no action), edge
	// scrolling on: aimed north-west (0xD9C2).
	scroll.unknown_byte_5559 = true;
	scroll.unknown_int_5548 = 0;
	Expired(timer);
	ScrollClass::EdgeScrollFacing = 0x1234;
	mouse->At = Point2D{-5, 100};
	world->Tactical.TacticalCoord2 = Point2D{0, 0};
	scroll.TrackMouse();
	Check("track: the edge scroll", ScrollClass::EdgeScrollFacing == 0xD9C2 && MovedBy(-16, -16));
	// Edge scrolling off, or Armageddon: none.
	ScrollClass::EdgeScrollFacing = 0x1234;
	scroll.unknown_byte_5559 = false;
	scroll.TrackMouse();
	Check("track: edge scrolling off", ScrollClass::EdgeScrollFacing == 0x1234);
	scroll.unknown_byte_5559 = true;
	Unsorted::ArmageddonMode = true;
	scroll.TrackMouse();
	Check("track: Armageddon, no edge scroll", ScrollClass::EdgeScrollFacing == 0x1234);
	Unsorted::ArmageddonMode = false;
	scroll.unknown_byte_5559 = false;
	scroll.unknown_int_5548 = 0;
	Expired(timer);

	DSurface::Composite = savedComposite;
	DSurface::Sidebar = savedSidebar;
	DSurface::WindowBounds = savedWindow;
}

int LParam(int x, int y)
{
	return static_cast<int>((static_cast<unsigned>(y) << 16) | (static_cast<unsigned>(x) & 0xFFFF));
}

// What the tactical view makes of a position (plus the view's corner).
bool Over(Point2D const & pixel, int x, int y)
{
	Point2D const screen{pixel.X + DSurface::ViewBounds.X, pixel.Y + DSurface::ViewBounds.Y};
	CellStruct cell;
	world->Tactical.CoordsToCell(&cell, &screen);
	CoordStruct coords;
	world->Tactical.ClientToCoords(&coords, screen);
	return cell.X == x && cell.Y == y && coords.X / 256 == x && coords.Y / 256 == y;
}

// A view position over the cell (x, y) (the plain view of the click test).
bool FindPixel(int x, int y, Point2D & out)
{
	for (int py = 0; py < 400; ++py) {
		for (int px = 0; px < 640; ++px) {
			Point2D const pixel{px, py};
			if (Over(pixel, x, y)) {
				out = pixel;
				return true;
			}
		}
	}
	return false;
}

void TestWindowMessage()
{
	ScrollClass & scroll = ScrollClass::Instance;
	DisplayClass & display = DisplayClass::Instance;
	// The world's own map (the scroll box's rectangles put back).
	display.MapRect = RectangleStruct{0, 0, 4, 11};
	display.VisibleRect = RectangleStruct{-10, -2, 30, 30};
	DSurface::ViewBounds = RectangleStruct{0, 0, 640, 400};
	Matrix3D & m = world->Tactical.IsoTransformMatrix;
	std::memset(&m, 0, sizeof(m));
	m.row[0][0] = 16.0f;
	m.row[1][1] = 16.0f;
	m.row[2][2] = 1.0f;
	Point2D over55{0, 0};
	Check("window: a view position over (5, 5)", FindPixel(5, 5, over55));
	world->At(5, 5).AltFlags = 0; // shrouded: the click counts, with no object
	Game::hWnd = Window;
	Unsorted::TacticalActive = true;
	Game::ScenarioStarted = true;
	Game::IsActive = true;
	Unsorted::UserInputLocked = false;
	unsigned const captureChanged = 0x215;
	unsigned const rightDown = 0x204;
	unsigned const rightUp = 0x205;
	unsigned const leftUp = 0x202;
	unsigned const wParam = 0;
	int const other = 0x5678;
	int const own = 0x1234;

	// The capture taken by another window mid-drag: the band given up (the
	// display layer's, then the drag and the capture).
	auto const dragging = [&] {
		scroll.unknown_byte_555A = true;
		display.DraggingRectangle = true;
		DisplayClass::BandJustEnded = false;
		Platform::Mouse_CaptureWindow = Window;
		CursorFree();
	};
	dragging();
	scroll.WindowMessage(Window, captureChanged, wParam, own);
	Check("capture to this window: nothing", scroll.unknown_byte_555A && display.DraggingRectangle
		&& Platform::Mouse_CaptureWindow == Window);
	int releases = Platform::Mouse_CaptureReleases;
	scroll.WindowMessage(Window, captureChanged, wParam, other);
	Check("capture lost: the band given up", !scroll.unknown_byte_555A && !display.DraggingRectangle
		&& DisplayClass::BandJustEnded && display.MouseCursorLastIndex == 0);
	Check("capture lost: released", Platform::Mouse_CaptureWindow == nullptr && Platform::Mouse_CaptureReleases == releases + 1);
	Platform::Mouse_CaptureWindow = Window;
	scroll.WindowMessage(Window, captureChanged, wParam, other);
	Check("capture lost, no drag: nothing", Platform::Mouse_CaptureWindow == Window);
	// Under the input lock the capture message still counts.
	dragging();
	Unsorted::UserInputLocked = true;
	scroll.WindowMessage(Window, captureChanged, wParam, other);
	Check("capture lost, locked: still given up", !scroll.unknown_byte_555A);
	// Any other message under the lock: nothing.
	dragging();
	scroll.unknown_byte_5558 = true;
	scroll.WindowMessage(Window, rightUp, wParam, LParam(5, 5));
	Check("locked: other messages refused", scroll.unknown_byte_555A && scroll.unknown_byte_5558);
	Unsorted::UserInputLocked = false;
	scroll.unknown_byte_5558 = false;

	// The guards, each refusing the capture message.
	auto const refused = [&](char const * what) {
		dragging();
		scroll.WindowMessage(Window, captureChanged, wParam, other);
		Check(what, scroll.unknown_byte_555A);
	};
	Unsorted::TacticalActive = false;
	refused("guard: no battlefield");
	Unsorted::TacticalActive = true;
	Game::ScenarioStarted = false;
	refused("guard: the scenario not started");
	Unsorted::ArmageddonMode = true;
	dragging();
	scroll.WindowMessage(Window, captureChanged, wParam, other);
	Check("guard: not started, Armageddon goes on", !scroll.unknown_byte_555A);
	Unsorted::ArmageddonMode = false;
	Game::ScenarioStarted = true;
	Game::IsActive = false;
	refused("guard: the game inactive");
	Game::IsActive = true;
	TacticalClass::Instance = nullptr;
	refused("guard: no tactical view");
	TacticalClass::Instance = &world->Tactical;
	WWMouseClass::Instance = nullptr;
	refused("guard: no mouse");
	WWMouseClass::Instance = mouse;

	// The right button up: the planning manager told first.
	Planning::RightButtonIsDown = true;
	scroll.unknown_byte_555A = false;
	scroll.unknown_byte_5558 = true;
	scroll.WindowMessage(Window, rightUp, wParam, LParam(5, 5));
	Check("right up, no drag: the planner only", !Planning::RightButtonIsDown && scroll.unknown_byte_5558);
	// After a scroll drag: the default cursor, the band given up, released.
	dragging();
	scroll.unknown_byte_5558 = true;
	display.CurrentSWTypeIndex = 5;
	releases = Platform::Mouse_CaptureReleases;
	scroll.WindowMessage(Window, rightUp, wParam, LParam(5, 5));
	Check("right up after a scroll drag", !scroll.unknown_byte_5558 && !scroll.unknown_byte_555A
		&& !display.DraggingRectangle && DisplayClass::BandJustEnded && display.MouseCursorLastIndex == 0
		&& display.CurrentSWTypeIndex == 5);
	Check("right up: released", Platform::Mouse_CaptureWindow == nullptr && Platform::Mouse_CaptureReleases == releases + 1);
	// Without one: the display layer's release.
	dragging();
	scroll.unknown_byte_5558 = false;
	scroll.WindowMessage(Window, rightUp, wParam, LParam(5, 5));
	Check("right up, no scroll drag: the display layer's", display.CurrentSWTypeIndex == -1 && !scroll.unknown_byte_555A);

	// The right button down: the planner told; mid-drag nothing more.
	Planning::RightButtonIsDown = false;
	dragging();
	scroll.unknown_int_5550 = -7;
	scroll.WindowMessage(Window, rightDown, wParam, LParam(over55.X, over55.Y));
	Check("right down mid-drag: the planner only", Planning::RightButtonIsDown && scroll.unknown_int_5550 == -7);
	// Off the battlefield (x -3): nothing.
	scroll.unknown_byte_555A = false;
	Platform::Mouse_CaptureWindow = nullptr;
	scroll.WindowMessage(Window, rightDown, wParam, LParam(-3, 10));
	Check("right down off the field: nothing", !scroll.unknown_byte_555A && scroll.unknown_int_5550 == -7
		&& Platform::Mouse_CaptureWindow == nullptr);
	// Over a cell: the press kept (RightMouseButtonClick in line), the
	// capture taken, the drag flagged.
	scroll.unknown_byte_5558 = true;
	int const shows = mouse->Shows;
	scroll.WindowMessage(Window, rightDown, wParam, LParam(over55.X, over55.Y));
	Check("right down over a cell: the press", scroll.unknown_int_5550 == over55.X && scroll.unknown_int_5554 == over55.Y
		&& !scroll.unknown_byte_5558 && mouse->Shows == shows + 1);
	Check("right down over a cell: captured", Platform::Mouse_CaptureWindow == Window && scroll.unknown_byte_555A);

	// The left button up without a drag: nothing.
	scroll.unknown_byte_555A = false;
	releases = Platform::Mouse_CaptureReleases;
	scroll.WindowMessage(Window, leftUp, wParam, LParam(over55.X, over55.Y));
	Check("left up, no drag: nothing", Platform::Mouse_CaptureReleases == releases);

	// The left button down over a cell (a shrouded one, no object, nothing
	// selected): the action shown, a band may start at the point, the
	// capture taken, the drag flagged.
	// What ConvertAction needs: the player's house (kept: the executable's
	// houses live on) and the mouse palette (16-bit).
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::CurrentPlayer = new HouseClass;
	FakeSurface surface;
	BytePalette bytes{};
	ConvertClass palette(bytes, bytes, &surface, 1, true);
	ConvertClass * const savedPalette = WWMouseClass::MousePalette;
	WWMouseClass::MousePalette = &palette;
	unsigned const leftDown = 0x201;
	display.unknown_bool_11D0 = false;
	display.unknown_11D4 = Point2D{-1, -1};
	Platform::Mouse_CaptureWindow = nullptr;
	scroll.WindowMessage(Window, leftDown, wParam, LParam(over55.X, over55.Y));
	Check("left down over a cell: a band may start there", display.unknown_bool_11D0
		&& display.unknown_11D4.X == over55.X && display.unknown_11D4.Y == over55.Y);
	Check("left down over a cell: captured", Platform::Mouse_CaptureWindow == Window && scroll.unknown_byte_555A);
	// Again mid-drag: nothing more.
	display.unknown_bool_11D0 = false;
	scroll.WindowMessage(Window, leftDown, wParam, LParam(over55.X, over55.Y));
	Check("left down mid-drag: nothing", !display.unknown_bool_11D0 && scroll.unknown_byte_555A);
	// Off the field: nothing.
	scroll.unknown_byte_555A = false;
	Platform::Mouse_CaptureWindow = nullptr;
	scroll.WindowMessage(Window, leftDown, wParam, LParam(-3, 10));
	Check("left down off the field: nothing", !scroll.unknown_byte_555A && Platform::Mouse_CaptureWindow == nullptr);

	// The left button up mid-drag: the display layer's release over the
	// cell (no object, no band: the band's start forgotten), the drag ended
	// and the capture released.
	scroll.unknown_byte_555A = true;
	display.unknown_bool_11D0 = true;
	Platform::Mouse_CaptureWindow = Window;
	releases = Platform::Mouse_CaptureReleases;
	scroll.WindowMessage(Window, leftUp, wParam, LParam(over55.X, over55.Y));
	Check("left up mid-drag: the display layer's release", !display.unknown_bool_11D0);
	Check("left up mid-drag: ended, released", !scroll.unknown_byte_555A && Platform::Mouse_CaptureWindow == nullptr
		&& Platform::Mouse_CaptureReleases == releases + 1);
	HouseClass::CurrentPlayer = savedPlayer;
	WWMouseClass::MousePalette = savedPalette;

	scroll.unknown_byte_555A = false;
	display.DraggingRectangle = false;
	Platform::Mouse_CaptureWindow = nullptr;
	world->Reset();
}

void TestInitIO()
{
	// Slot 8 is the tab layer's (a jump): with the art not loaded only the
	// sidebar layer's part, which leaves the battlefield's gadget as the
	// whole button list (the display layer's Init_IO).
	BSurface sidebarSurface(168, 400);
	Surface * const savedSidebar = DSurface::Sidebar;
	DSurface::Sidebar = &sidebarSurface;
	ToolTipManager tips;
	ToolTipManager * const savedTips = ToolTipManager::GameInstance;
	ToolTipManager::GameInstance = &tips;
	GadgetClass * const savedButtons = DisplayClass::Buttons;
	GadgetClass probe;
	DisplayClass::Buttons = &probe;
	TabClass::Instance.IsSidebarActive = false;
	TabClass::unknown_B0FC0C = false;
	InitialValues::g_b0ccb0.ID = 7;
	ScrollClass::Instance.Init_IO();
	Check("Init_IO: the tab layer's", DisplayClass::Buttons == &DisplayTacticalClass::Instance
		&& InitialValues::g_b0ccb0.ID == 7);
	DisplayTacticalClass::Instance.LinkClass::Zap();
	DisplayClass::Buttons = savedButtons;
	ToolTipManager::GameInstance = savedTips;
	DSurface::Sidebar = savedSidebar;
}

} // namespace

int main()
{
	RulesToTheEnd();
	static World theWorld;
	world = &theWorld;
	static Mouse theMouse;
	mouse = &theMouse;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = mouse;
	// The edge scroll timer's initializer: started on the system clock
	// with nothing left.
	Check("timer initializer", ScrollClass::EdgeScrollTimer.StartTime != -1 && ScrollClass::EdgeScrollTimer.TimeLeft == 0);
	TestRightButton();
	TestDragScroll();
	TestEdgeScroll();
	TestTrackMouse();
	TestWindowMessage();
	TestInitIO();
	WWMouseClass::Instance = savedMouse;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
