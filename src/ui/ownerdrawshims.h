#pragma once

// Platform shims, not conversions: stand in for the Win32 calls the
// owner-draw window procedures (OwnerDraw::DefaultHandlerProc and the
// others, wave 25b) import that no platform shim covers yet. There is no
// window here: each answers through the handler a test installs, and
// without one as said at each. MERGE: kept with the owner-draw code until
// the platform shims take them.
#include "runtime/structures.h"

#include <cstdint>

// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's. IntersectRect is Windows' own there.
namespace Platform {

// GetUpdateRect (0x7E139C): the smallest rectangle around `window`'s update
// region into `rect` (when not null), `erase` asking for WM_ERASEBKGND
// first; nonzero when the region is not empty. Without a handler 0 and an
// empty rectangle.
int Get_Update_Rect(void * window, LTRBStruct * rect, int erase);
extern int (*UpdateRectHandler)(void * window, LTRBStruct * rect, int erase);

// GetWindow (0x7E14C8): the window in relation `command` to `window` (2
// GW_HWNDNEXT, 3 GW_HWNDPREV, 5 GW_CHILD, ...); null without a handler.
void * Get_Window(void * window, unsigned command);
extern void * (*GetWindowHandler)(void * window, unsigned command);

// GetFocus (0x7E13A0): the window with the keyboard focus; null without a
// handler.
void * Get_Focus();
extern void * (*GetFocusHandler)();

// LockWindowUpdate (0x7E145C): drawing in `window` stopped (null: allowed
// again); nonzero on success, 1 without a handler.
int Lock_Window_Update(void * window);
extern int (*LockWindowUpdateHandler)(void * window);

// BringWindowToTop (0x7E14CC): `window` to the top of the Z order; nonzero
// on success, 1 without a handler.
int Bring_Window_To_Top(void * window);
extern int (*BringWindowToTopHandler)(void * window);

// GetBkColor, GetBkMode, GetTextColor (0x7E1080, 0x7E1084, 0x7E1088): the
// device context's background colour, mode and text colour. Without a
// handler 0xFFFFFF (white), 2 (OPAQUE) and 0 (black), a new context's.
unsigned Get_Bk_Color(void * dc);
int Get_Bk_Mode(void * dc);
unsigned Get_Text_Color(void * dc);
extern unsigned (*BkColorHandler)(void * dc);
extern int (*BkModeHandler)(void * dc);
extern unsigned (*TextColorHandler)(void * dc);

// IntersectRect (0x7E147C): the overlap of `a` and `b` into `out`; 0 and
// an empty `out` (all zero) when they do not overlap or either is empty
// (a right at or left of its left, a bottom at or above its top). Pure: no
// handler.
int Intersect_Rect(LTRBStruct * out, LTRBStruct const * a, LTRBStruct const * b);

// WindowFromPoint (0x7E1468): the window at the screen point `point`;
// null without a handler.
void * Window_From_Point(Point2D point);
extern void * (*WindowFromPointHandler)(Point2D point);

// ScreenToClient (0x7E1458): `point` made relative to `window`'s client
// area; nonzero on success. Without a handler the point is left as it is
// (the screen is the client area here) and 1 answered.
int Screen_To_Client(void * window, Point2D * point);
extern int (*ScreenToClientHandler)(void * window, Point2D * point);

} // namespace Platform

namespace Platform {

// CreateSolidBrush (0x7E1078; wave 26, the combo box's drop window): a
// GDI brush of the COLORREF `color`. Without a handler none (null).
void * Create_Solid_Brush(unsigned color);
extern void * (*CreateSolidBrushHandler)(unsigned color);

} // namespace Platform
