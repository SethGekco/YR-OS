#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion: stands in for the Win32 window timer and
// cursor calls the tool tip manager imports (SetTimer, KillTimer,
// GetCursorPos, ScreenToClient). There is no window or message queue here,
// so each call keeps the state the game could observe and counts what it was
// asked, for the tests.
// Wave 28b: on Windows (_WIN32) SetTimer and KillTimer are made as well
// (the WM_TIMER comes), and the cursor is GetCursorPos (0x7E13C0) with
// ScreenToClient (0x7E1458) for the client position. Modelling: a
// position a test sets (any but the corner) answers first there, as a
// handler would; the game never sets one.
namespace Platform {

// SetTimer(window, id, delay, null): the timer `id` of `window` runs (a
// WM_TIMER would come after `milliseconds`); setting it again replaces the
// delay. One timer is kept, the last set.
void Timer_Set(void * window, unsigned id, unsigned milliseconds);

// KillTimer(window, id): the timer stops when it is the one running.
void Timer_Kill(void * window, unsigned id);

extern bool Timer_Running;
extern void * Timer_Window;
extern unsigned Timer_ID;
extern unsigned Timer_Delay;
extern int Timer_Sets;
extern int Timer_Kills;

// GetCursorPos then ScreenToClient(window): the cursor in the window's
// client area. Here the screen is the client area: the answer is
// Cursor_ScreenPosition, which the tests set.
Point2D Cursor_ClientPosition(void * window);

extern Point2D Cursor_ScreenPosition;

// GetCursorPos (0x7E13C0): the cursor on the screen, Cursor_ScreenPosition;
// answers 1 (TRUE).
int Get_Cursor_Pos(Point2D * point);

} // namespace Platform
