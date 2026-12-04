// The scroll layer of the map object (wave 18g): its update, the mouse
// tracked over the battlefield, the edge and right-drag scrolling, the
// right button's slots, the window's mouse messages and slot 8. The older
// ScrollClass members (CancelBand, DraggingInProgress) are in
// sidebarclass.cpp.
#include "sidebar/sidebarclass.h"

#include "display/displayclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "planning/planningtokenclass.h"
#include "platform/mouse.h"
#include "platform/windowops.h"
#include "platform/wintimer.h"
#include "rules/rulesclass.h"
#include "runtime/fpu.h"
#include "runtime/math.h"
#include "runtime/systemtimer.h"
#include "tactical/screendirection.h"
#include "tactical/tacticalclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdlib>

namespace {

// The window messages WindowMessage takes.
constexpr unsigned WM_LBUTTONDOWN = 0x201;
constexpr unsigned WM_LBUTTONUP = 0x202;
constexpr unsigned WM_RBUTTONDOWN = 0x204;
constexpr unsigned WM_RBUTTONUP = 0x205;
constexpr unsigned WM_CAPTURECHANGED = 0x215;

// GetSystemMetrics' SM_CXDRAG and SM_CYDRAG.
constexpr int SM_CXDRAG = 0x44;
constexpr int SM_CYDRAG = 0x45;

// SetCapture (import 0x7E13FC): the window takes the mouse. The platform
// shim has no call for it; the state it keeps is set here (NEEDS: a
// Platform::Mouse_SetCapture).
void SetCapture(void * window)
{
	Platform::Mouse_CaptureWindow = window;
}

// SetCursorPos (import 0x7E144C): the cursor goes to (x, y) on the screen;
// what GetCursorPos then answers is the shim's Cursor_ScreenPosition
// (NEEDS: a Platform::Set_Cursor_Pos).
void SetCursorPos(int x, int y)
{
	Platform::Cursor_ScreenPosition = Point2D{x, y};
}

// The message's point (the low and the high word of lParam, signed) in
// the battlefield's frame.
Point2D MessagePoint(int lParam)
{
	return Point2D{static_cast<short>(lParam & 0xFFFF) - DSurface::ViewBounds.X,
		static_cast<short>((static_cast<unsigned>(lParam) >> 16) & 0xFFFF) - DSurface::ViewBounds.Y};
}

} // namespace

// gamemd 0x692240 ScrollClass::EdgeScrollTimer initializer (?)
// gamemd 0x692270 ScrollClass::EdgeScrollTimer exit routine (?)
// The timer started on the system clock with no time left; the clock word
// is not written. Its exit routine (0x692270) only sets a guard bit.
CDTimerClass ScrollClass::EdgeScrollTimer{static_cast<int>(SystemTimer::GetTime()), 0, 0}; // 0xB05638
unsigned ScrollClass::EdgeScrollFacing = 0;    // 0xB05690
unsigned ScrollClass::EdgeScrollDirection = 0; // 0xB0565C
int const ScrollClass::EdgeScrollSteps[9] = {0x1C0, 0x180, 0x140, 0x100, 0xC0, 0x80, 0x40, 0x20, 0x10}; // 0x83E748
int const ScrollClass::DragCursors[16] = {0x3D, 0x3E, 0x40, 0x3F, 0x42, 0x3D, 0x41, 0x3D,
	0x44, 0x45, 0x3D, 0x3D, 0x43, 0x3D, 0x3D, 0x3D}; // 0x83E790
int ScrollClass::LastDragDirection = -1; // 0x83E76C

// gamemd 0x692290 ScrollClass::ScrollClass()
ScrollClass::ScrollClass()
	: TabClass() // 0x6CFE20
{
	unknown_int_5548 = 0;       // +0x5548
	unknown_byte_554C = false;  // +0x554C
	unknown_int_5550 = 0;       // +0x5550
	unknown_int_5554 = 0;       // +0x5554
	unknown_byte_5558 = false;  // +0x5558
	unknown_byte_555A = false;  // +0x555A
	unknown_byte_5559 = true;   // +0x5559
	// Then the vtables: 0x7F1094 (+0x00) and 0x7F108C (+0x5518).
}

// gamemd 0x6938F0 ScrollClass::~ScrollClass() (deleting)
ScrollClass::~ScrollClass()
{
	// The deleting form destroys each strip's cameos, the last strip
	// first (Runtime::DestroyArray 0x40AFD0 with BuildType's destructor
	// 0x40D260, a bare `ret`), runs the radar layer's destructor
	// (0x652C00) and frees the object (0x7C8B3D) for bit 0 of its flag:
	// `delete` of a ScrollClass here. The bases' own destructors run after
	// this empty body.
}

// gamemd 0x6922E0 ScrollClass::Update(int const &, Point2D const &)
void ScrollClass::Update(int const & key, Point2D const & mouse)
{
	TrackMouse(); // 0x692F30
	TabClass::Update(key, mouse); // 0x6D0680
}

// gamemd 0x692F30 ScrollClass::TrackMouse() (?)
void ScrollClass::TrackMouse()
{
	if (Unsorted::UserInputLocked) { // 0xA8ED9C
		return;
	}
	Point2D buffer;
	WWMouseClass::Instance->GetCoords(&buffer); // slot 13 (+0x34); 0x887640
	Point2D point{buffer.X - DSurface::ViewBounds.X, buffer.Y - DSurface::ViewBounds.Y}; // 0x886FA0, 0x886FA4
	if (Planning::UpdateHoverCursor(point.X, point.Y)) { // 0x63AB60
		return;
	}
	if (unknown_byte_555A) { // +0x555A compared with 1
		if (InputManagerClass::IsKeyPressed(1)) { // 0x54F5C0 on 0x87F770
			DisplayClass::Instance.LeftMouseButtonDown(point); // 0x4AC380 on 0x87F7E8
			return;
		}
		if (InputManagerClass::IsKeyPressed(2)) {
			Instance.DragScroll(&point); // 0x693440 on 0x87F7E8
		}
		return;
	}
	// The next two on `this`, ConvertAction on 0x87F7E8.
	CellStruct cell;
	CoordStruct coords;
	ObjectClass * object;
	bool fogged;
	bool shrouded;
	if (ProcessClickCoords(&point, &cell, &coords, &object, &fogged, &shrouded)) { // 0x692300
		int const action = DecideAction(cell, object, 1); // 0x692610
		DisplayClass::Instance.ConvertAction(cell, shrouded, object, action, false); // 0x4AAE90 on 0x87F7E8
	}
	if (unknown_byte_5559 && !Unsorted::ArmageddonMode) { // +0x5559; 0xA8ED6B
		EdgeScroll(&point); // 0x692B60
	}
}

// gamemd 0x692B60 ScrollClass::EdgeScroll(Point2D const *) (?)
void ScrollClass::EdgeScroll(Point2D const * point)
{
	if (unknown_byte_555A) { // +0x555A compared with 1
		return;
	}
	int const x = point->X + DSurface::ViewBounds.X; // 0x886FA0
	int const y = point->Y + DSurface::ViewBounds.Y; // 0x886FA4
	int const sidebarWidth = DSurface::Sidebar->GetWidth();     // slot 31 (+0x7C); 0x887300
	int const right = DSurface::Composite->GetWidth() + sidebarWidth - 1; // 0x88731C
	int const bottom = DSurface::Composite->GetHeight() - 1;     // slot 32 (+0x80)
	bool const atEdge = y <= 0 || x <= 0 || x >= right || y >= bottom;
	// gamemd 0x692F20 ScrollClass::EdgeScroll static exit routine (?)
	// A function-local static's guard (bit 0 of 0xB05628) is set here once
	// with an empty exit routine (0x692F20): nothing it guards is used.
	bool scrolling = false;
	// The stack word the timers' clock words take: the screen's y, or the
	// window's half height once the facing was worked out.
	int clockWord = y;
	bool aim = atEdge;
	bool move = atEdge || unknown_int_5548 != 0;
	if (aim) {
		scrolling = true;
		int const width = Drawing::RenderWidth;   // 0x8A00A4
		int const height = Drawing::RenderHeight; // 0x8A00A8
		// The thresholds as the x87 has them (chopped); the screen's
		// coordinates compared exactly.
		int targetX;
		if (x < FPU::Chop_Multiply(width, 0.16)) { // 0x83E738
			targetX = 0;
		} else if (x <= FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, 0.16), width)) { // 0x7E1718
			targetX = width / 2;
		} else {
			targetX = width - 1;
		}
		int targetY;
		if (y < FPU::Chop_Multiply(height, 0.21)) { // 0x83E740
			targetY = 0;
		} else if (y <= FPU::Chop_Multiply(FPU::Chop_Subtract(1.0, 0.21), height)) {
			targetY = height / 2;
		} else {
			targetY = height - 1;
		}
		int const centreX = DSurface::WindowBounds.Width / 2;  // 0x886FB8
		int const centreY = DSurface::WindowBounds.Height / 2; // 0x886FBC
		clockWord = centreY;
		// fisub: exact differences of integers.
		double const angle = Math::atan2(static_cast<double>(centreY - targetY),
			static_cast<double>(targetX - centreX)); // 0x4CAE30
		int const facing = FPU::Ftol(FPU::Chop_Multiply(FPU::Chop_Subtract(angle, 1.5707963267948966), // 0x7E2820
			-10430.060040584269)); // 0x7E2818; 0x7C5F00
		// The facing's word over the stack word that held the height.
		unsigned const word = (static_cast<unsigned>(height) & 0xFFFF0000u) | (static_cast<unsigned>(facing) & 0xFFFFu);
		EdgeScrollFacing = word; // 0xB05690
		EdgeScrollDirection = (((word >> 7) + 1) >> 1) & 0xFF; // 0xB0565C
	}
	if (move) {
		// The eighth of the facing (its 8-bit form shifted into a word's
		// high byte; the upper half of the dword plays no part).
		int const way = static_cast<int>((((EdgeScrollDirection << 8) >> 12) + 1) >> 1) & 7;
		int speed = 8 - unknown_int_5548; // +0x5548
		int const fastest = GameOptionsClass::Instance.ScrollRate + 1; // 0xA8EB70
		if (speed < fastest) {
			speed = fastest;
			unknown_int_5548 = 8 - speed;
		}
		if (InputManagerClass::IsKeyPressed(2)) { // 0x54F5C0
			++speed;
			if (speed < 4) {
				speed = 4;
			} else if (speed > 8) {
				speed = 8;
			}
		}
		// Slots 41 and 19 of `this`.
		int distance = 1;
		if (!ScrollMap(way, &distance, false)) { // slot 41 (+0xA4): 0x4A9840
			UpdateCursor(way + 9, false); // slot 19 (+0x4C)
		} else {
			UpdateCursor(way + 1, false);
			distance = FPU::Ftol(FPU::Chop_Multiply(EdgeScrollSteps[speed], RulesClass::Instance->ScrollMultiplier)); // +0x5B8
			ScrollMap(way, &distance, true);
			// The timer's time left on the system clock (inlined; the
			// arithmetic of 0x4F1B20).
			if (EdgeScrollTimer.GetSystemTimeLeft() == 0) {
				if (!scrolling) {
					goto settle;
				}
				EdgeScrollTimer.StartTime = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
				EdgeScrollTimer.Clock = clockWord; // a stack word
				EdgeScrollTimer.TimeLeft = 1;
				++unknown_int_5548;
			}
		}
		if (scrolling) {
			return;
		}
	}
settle:
	if (EdgeScrollTimer.GetSystemTimeLeft() != 0) {
		return;
	}
	if (--unknown_int_5548 < 0) {
		++unknown_int_5548;
	}
	EdgeScrollTimer.StartTime = static_cast<int>(SystemTimer::GetTime());
	EdgeScrollTimer.Clock = clockWord; // a stack word: the screen's y here
	EdgeScrollTimer.TimeLeft = 1;
}

// gamemd 0x693440 ScrollClass::DragScroll(Point2D const *) (?)
void ScrollClass::DragScroll(Point2D const * point)
{
	if (!Game::IsActive) { // 0xA8E9A0
		return;
	}
	if (!Unsorted::TacticalActive && !Unsorted::ArmageddonMode) { // 0xA8E378, 0xA8ED6B
		return;
	}
	if (!unknown_byte_5558) { // +0x5558
		int const dragX = Platform::Get_System_Metrics(SM_CXDRAG); // GetSystemMetrics 0x7E13EC
		bool begun = std::abs(point->X - unknown_int_5550) > dragX * 2;
		if (!begun) {
			int const dragY = Platform::Get_System_Metrics(SM_CYDRAG);
			begun = std::abs(point->Y - unknown_int_5554) > dragY * 2;
		}
		if (begun) {
			unknown_byte_5558 = true;
		}
	}
	if (!unknown_byte_5558) {
		return;
	}
	if (!unknown_byte_554C) { // +0x554C
		if (DraggingRectangle) { // +0x11CF
			// Slot 49 (+0xC4) on `this` with a point (-1, -1), which the
			// slot does not read.
			RightMouseButtonUp(0);
		} else {
			unknown_byte_554C = true;
		}
	}
	if (!unknown_byte_554C) {
		return;
	}
	int dx = point->X - unknown_int_5550;
	int dy = point->Y - unknown_int_5554;
	Point2D const press{unknown_int_5550, unknown_int_5554};
	int const way = ScreenDirection8(&press, point); // 0x75F230
	if (way != LastDragDirection) {
		LastDragDirection = way; // 0x83E76C
	}
	int const width = Drawing::RenderWidth;   // 0x8A00A4
	int const height = Drawing::RenderHeight; // 0x8A00A8
	if (dx == 0) {
		if (unknown_int_5550 == 0) {
			dx = -1;
		} else if (unknown_int_5550 >= width - 1) {
			dx = 1;
		}
	}
	if (dy == 0) {
		if (unknown_int_5554 == 0) {
			dy = -1;
		} else if (unknown_int_5554 >= height) { // quirk kept: the height, not the last row
			dy = 1;
		}
	}
	if (unknown_int_5550 < 10 && dx < 0) {
		if (dx > -5) {
			dx = -5;
		}
		dx <<= 2;
	} else if (unknown_int_5550 > width - 10 && dx > 0) {
		if (dx < 5) {
			dx = 5;
		}
		dx <<= 2;
	}
	if (unknown_int_5554 < 10 && dy < 0) {
		if (dy > -5) {
			dy = -5;
		}
		dy <<= 2;
	} else if (unknown_int_5554 > height - 10 && dy > 0) {
		if (dy < 5) {
			dy = 5;
		}
		dy <<= 2;
	}
	// The distances: in the original, for a method outside 0..2 they are
	// stack words nothing wrote; 0 here (no scroll).
	int across = 0;
	int down = 0;
	int const method = GameOptionsClass::Instance.GetScrollMethod(); // 0x5FBF70 on 0xA8EB60
	if (method == 0 || method == 1 || method == 2) {
		if (method == 2) {
			dx = -dx;
			dy = -dy;
		}
		int const rate = GameOptionsClass::Instance.ScrollRate + 1; // 0xA8EB70
		double const scale = FPU::Chop_Divide(method == 0 ? 1.0 : 12.0, rate); // fdivr 0x7E1718 / 0x7ED8D8
		across = std::abs(FPU::Ftol(FPU::Chop_Multiply(dx, scale))); // 0x7C5F00
		down = std::abs(FPU::Ftol(FPU::Chop_Multiply(dy, scale)));
		if (method != 0 && across + down > 0) {
			Point2D corner{0, 0};
			Platform::Client_To_Screen(Game::hWnd, &corner); // ClientToScreen 0x7E14B8; 0xB73550
			::SetCursorPos(DSurface::ViewBounds.X + corner.X + unknown_int_5550,
				unknown_int_5554 + DSurface::ViewBounds.Y + corner.Y);
		}
	}
	// The ways the view cannot go (north, east, south, west: bit 0 to 3).
	DisplayClass & display = DisplayClass::Instance; // ScrollMap on 0x87F7E8, called directly
	int blocked = 0;
	for (int direction = 0; direction < 8; direction += 2) {
		int distance = 1;
		if (!display.ScrollMap(direction, &distance, false)) { // 0x4A9840
			blocked |= 1 << (direction / 2);
		}
	}
	if (dx > 0) {
		display.ScrollMap(2, &across, true);
	} else if (dx < 0) {
		display.ScrollMap(6, &across, true);
	}
	if (dy > 0) {
		display.ScrollMap(4, &down, true);
	} else if (dy < 0) {
		display.ScrollMap(0, &down, true);
	}
	SetCursor(DragCursors[blocked], true); // slot 18 (+0x48) of `this`
}

// gamemd 0x693840 ScrollClass::RightMouseButtonUp(DWORD)
void ScrollClass::RightMouseButtonUp(unsigned unused)
{
	if (unknown_byte_5558) { // +0x5558
		// Slot 18 (+0x48) of `this` with the mouse layer's MouseCursorIsMini
		// read by its address (0x884D44).
		SetCursor(0, DisplayClass::Instance.MouseCursorIsMini);
		unknown_byte_5558 = false;
		return;
	}
	DisplayClass::RightMouseButtonUp(unused); // 0x4AAD30 on `this`
}

// gamemd 0x693880 ScrollClass::RightMouseButtonClick(Point2D *)
void ScrollClass::RightMouseButtonClick(Point2D const * point)
{
	if (Unsorted::UserInputLocked) { // 0xA8ED9C
		return;
	}
	DisplayClass::RightMouseButtonClick(point); // 0x4AAD20, nothing
	unknown_int_5550 = point->X; // +0x5550
	unknown_int_5554 = point->Y; // +0x5554
	unknown_byte_5558 = false;   // +0x5558
	WWMouseClass::Instance->ShowCursor(); // slot 4 (+0x10); 0x887640
}

// gamemd 0x6930A0 ScrollClass::WindowMessage(HWND, UINT const &, WPARAM const &, LPARAM const &) (?)
void ScrollClass::WindowMessage(void * window, unsigned const & message, unsigned const & wParam, int const & lParam)
{
	(void)window;
	(void)wParam;
	if (!Unsorted::TacticalActive) { // 0xA8E378
		return;
	}
	if (!Game::ScenarioStarted && !Unsorted::ArmageddonMode) { // 0xA8ED5C, 0xA8ED6B
		return;
	}
	if (!Game::IsActive || TacticalClass::Instance == nullptr || WWMouseClass::Instance == nullptr) { // 0xA8E9A0, 0x887324, 0x887640
		return;
	}
	if (Unsorted::UserInputLocked && message != WM_CAPTURECHANGED) { // 0xA8ED9C
		return;
	}
	// ProcessClickCoords and DecideAction run on `this`, the rest on
	// 0x87F7E8 directly.
	DisplayClass & display = DisplayClass::Instance;
	CellStruct cell;
	CoordStruct coords;
	ObjectClass * object;
	bool fogged;
	bool shrouded;
	switch (message) {
	case WM_LBUTTONDOWN: {
		Point2D point = MessagePoint(lParam);
		if (!ProcessClickCoords(&point, &cell, &coords, &object, &fogged, &shrouded)) { // 0x692300
			return;
		}
		if (Planning::PickNodeAt(point.X, point.Y) || unknown_byte_555A) { // 0x63A5A0; +0x555A
			return;
		}
		int const action = DecideAction(cell, object, 1); // 0x692610
		display.ConvertAction(cell, shrouded, object, action, false); // 0x4AAE90
		display.LeftMouseButtonClick(&point); // 0x4AC310
		SetCapture(Game::hWnd); // 0xB73550
		unknown_byte_555A = true;
		return;
	}
	case WM_LBUTTONUP: {
		Point2D point = MessagePoint(lParam);
		if (Planning::ReleaseNodeAt(point.X, point.Y) || !unknown_byte_555A) { // 0x63A8E0
			return;
		}
		// The answer is not looked at: the outputs are written either way.
		ProcessClickCoords(&point, &cell, &coords, &object, &fogged, &shrouded);
		int const action = DecideAction(cell, object, 0);
		display.LeftMouseButtonUp(coords, cell, object, action, 0); // 0x4AB9B0
		unknown_byte_555A = false;
		Platform::Mouse_ReleaseCapture(); // ReleaseCapture 0x7E13F8
		return;
	}
	case WM_RBUTTONDOWN: {
		Point2D point = MessagePoint(lParam);
		Planning::RightButtonDown(point.X, point.Y); // 0x63AAC0
		if (unknown_byte_555A) {
			return;
		}
		if (!ProcessClickCoords(&point, &cell, &coords, &object, &fogged, &shrouded)) {
			return;
		}
		if (!Unsorted::UserInputLocked) {
			// RightMouseButtonClick in line, the fields by their addresses
			// (0x884D38, 0x884D3C, 0x884D40), DisplayClass's slot 44
			// (nothing) first.
			Instance.DisplayClass::RightMouseButtonClick(&point); // 0x4AAD20
			Instance.unknown_int_5550 = point.X;
			Instance.unknown_int_5554 = point.Y;
			Instance.unknown_byte_5558 = false;
			WWMouseClass::Instance->ShowCursor(); // slot 4 (+0x10)
		}
		SetCapture(Game::hWnd);
		unknown_byte_555A = true;
		return;
	}
	case WM_RBUTTONUP: {
		Point2D const point = MessagePoint(lParam);
		Planning::RightButtonUp(point.X, point.Y); // 0x63AB00
		if (!unknown_byte_555A) {
			return;
		}
		if (Instance.unknown_byte_5558) { // 0x884D40
			// Slot 18 (+0x48) of 0x87F7E8 with MouseCursorIsMini (0x884D44).
			display.SetCursor(0, display.MouseCursorIsMini);
			Instance.unknown_byte_5558 = false;
		} else {
			// Given a stack point nothing wrote; the slot does not read it.
			display.RightMouseButtonUp(0); // 0x4AAD30
		}
		DisplayClass::CancelBand(); // 0x4AEAD0 on `this`, called directly
		unknown_byte_555A = false;
		Platform::Mouse_ReleaseCapture();
		return;
	}
	case WM_CAPTURECHANGED:
		// lParam is the window taking the capture.
		if (reinterpret_cast<void *>(static_cast<std::intptr_t>(lParam)) != Game::hWnd && unknown_byte_555A) {
			CancelBand(); // slot 35 (+0x8C): 0x6938C0
		}
		return;
	default:
		return;
	}
}

// gamemd 0x40D270 ScrollClass::Init_IO()
void ScrollClass::Init_IO()
{
	TabClass::Init_IO(); // a jump to 0x6D03A0
}
