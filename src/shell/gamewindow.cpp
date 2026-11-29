#include "shell/gamewindow.h"

#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/redrawwindow.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "ui/wwmouseclass.h"

namespace {

// ClientToScreen on the two corners of a RECT (the original passes the
// RECT's address and the address of its Right as POINTs).
void Corners_To_Screen(void * window, LTRBStruct * rect)
{
	Point2D topLeft{rect->Left, rect->Top};
	Platform::Client_To_Screen(window, &topLeft); // 0x7E14B8
	rect->Left = topLeft.X;
	rect->Top = topLeft.Y;
	Point2D bottomRight{rect->Right, rect->Bottom};
	Platform::Client_To_Screen(window, &bottomRight);
	rect->Right = bottomRight.X;
	rect->Bottom = bottomRight.Y;
}

} // namespace

// gamemd 0x776D80 Game::OnWindowMoving(tagRECT*)
bool Game::OnWindowMoving(LTRBStruct * rect)
{
	bool moved = false;
	if (rect->Left < 0) {
		rect->Right -= rect->Left;
		rect->Left = 0;
		moved = true;
	}
	if (rect->Top < 0) {
		rect->Bottom -= rect->Top;
		rect->Top = 0;
		moved = true;
	}
	if (rect->Right > Platform::Get_System_Metrics(0x10)) { // SM_CXFULLSCREEN
		rect->Left += Platform::Get_System_Metrics(0x10) - rect->Right;
		rect->Right = Platform::Get_System_Metrics(0x10);
		moved = true;
	}
	if (rect->Bottom > Platform::Get_System_Metrics(0x11)) { // SM_CYFULLSCREEN
		rect->Top += Platform::Get_System_Metrics(0x11) - rect->Bottom;
		rect->Bottom = Platform::Get_System_Metrics(0x11);
		return true;
	}
	return moved;
}

// gamemd 0x777080 Game::CenterWindowIn(HWND, HWND)
void Game::CenterWindowIn(void * window, void * parent)
{
	// The rectangles are not cleared: when GetClientRect fails they keep
	// whatever the stack held (quirk kept).
	LTRBStruct outer;
	LTRBStruct inner;
	if constexpr (Fixes::Enabled) {
		// FIX CenterWindowRects: the executable's rectangles keep the stack's
		// garbage when GetClientRect fails, which C++ cannot reproduce; this
		// starts them at zero.
		outer = LTRBStruct{};
		inner = LTRBStruct{};
	}
	Platform::Get_Client_Rect(parent, &outer); // 0x7E14C4
	if (parent == Game::hWnd) {                // 0xB73550
		outer.Right = Drawing::RenderWidth;    // 0x8A00A4
		outer.Bottom = Drawing::RenderHeight;  // 0x8A00A8
	}
	Corners_To_Screen(parent, &outer);
	int const outerWidth = outer.Right - outer.Left;
	int const outerHeight = outer.Bottom - outer.Top;
	Platform::Get_Client_Rect(window, &inner);
	Corners_To_Screen(window, &inner);
	int const innerWidth = inner.Right - inner.Left;
	int const innerHeight = inner.Bottom - inner.Top;
	int x = (outerWidth - innerWidth + 1) / 2;  // cdq; sub; sar: toward zero
	int y = (outerHeight - innerHeight + 1) / 2;
	if (x < 0) {
		x = 0;
	}
	if (y < 0) {
		y = 0;
	}
	Platform::Set_Window_Pos(window, nullptr, x, y, -1, -1, 5); // 0x7E13F0; SWP_NOSIZE | SWP_NOZORDER
}

// gamemd 0x776E70 Game::ReleaseOrCaptureMouse(void *, unsigned short) (?)
// (?) no caller in the executable.
void Game::ReleaseOrCaptureMouse(void * window, unsigned short release)
{
	WWMouseClass * const mouse = WWMouseClass::Instance; // 0x887640
	if (mouse == nullptr) {
		return;
	}
	if (release == 0) {
		mouse->CaptureMouse(); // slot 6
		return;
	}
	mouse->ReleaseMouse(); // slot 5
	Platform::Redraw_Window(window, nullptr, nullptr, 0x587); // 0x7E142C
}
