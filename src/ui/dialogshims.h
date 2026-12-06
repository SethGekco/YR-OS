#pragma once

// Platform shims, not conversions: stand in for the Win32 calls the
// owner-drawn dialog code imports that no platform shim covers yet (wave
// 17a, shell pass). MERGE: kept with the dialog code until the platform
// shims take them.
#include "platform/windowops.h"
#include "runtime/structures.h"

#include <cstdint>

// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's. RegisterClassA and CreateDialogParamA are given
// __stdcall trampolines of the procedures (platform/windowprocedures.h),
// and CallWindowProcA reaches an owner-draw procedure named by its
// executable address through its trampoline. The host's defaults (every
// window enabled, rectangles validated, a steady clock for GetTickCount)
// are stand-ins.
namespace Platform {

// GetTickCount (0x7E1138): milliseconds from a monotonic clock, wrapping
// at 2^32 like the original; a test installs TickCountHandler to answer
// instead.
unsigned Get_Tick_Count();
extern unsigned (*TickCountHandler)();

// IsWindowEnabled (0x7E14E8): nonzero when `window` takes input. There is
// no window here: the handler a test installs answers; without one every
// window is enabled (1).
int Is_Window_Enabled(void * window);
extern int (*WindowEnabledHandler)(void * window);

// ValidateRect (0x7E1478): takes `rect` (null: the whole client area) of
// `window` out of its update region; nonzero on success. There is no
// window here: the handler a test installs answers; without one it is 1.
int Validate_Rect(void * window, void const * rect);
extern int (*ValidateRectHandler)(void * window, void const * rect);

// GetClassNameA (0x7E14DC): `window`'s class name into `buffer` (at most
// `size` bytes with the terminator); the length copied, 0 on failure.
// There is no window here: the handler a test installs answers; without
// one 0 and an empty name (for a buffer of at least a byte).
int Get_Class_Name(void * window, char * buffer, int size);
extern int (*ClassNameHandler)(void * window, char * buffer, int size);

// ---- More of them for the dialogs' set-up (wave 19a, foundation). A
// window procedure the executable names is a code address here
// (std::uintptr_t): the procedures are not converted.

// The WNDCLASSA RegisterClassA is given (0x28 bytes in the executable).
struct WindowClass
{
	unsigned Style = 0;           // +0x00
	std::uintptr_t Procedure = 0; // +0x04  the WNDPROC's address
	int ClassExtra = 0;           // +0x08
	int WindowExtra = 0;          // +0x0C
	void * Instance = nullptr;    // +0x10
	void * Icon = nullptr;        // +0x14
	void * Cursor = nullptr;      // +0x18
	void * Background = nullptr;  // +0x1C
	char const * MenuName = nullptr;  // +0x20
	char const * ClassName = nullptr; // +0x24
};

// RegisterClassA (0x7E14D8): the class `windowClass` describes registered;
// its atom, 0 on failure. Without a handler 0.
unsigned short Register_Class(WindowClass const * windowClass);
extern unsigned short (*RegisterClassHandler)(WindowClass const * windowClass);

// CreateWindowExA (0x7E14D4): a window of class `className` with the
// styles, place and size given, a child of `parent` (`menu` its id for a
// child); the window, null on failure (and without a handler).
void * Create_Window_Ex(unsigned exStyle, char const * className, char const * windowName, unsigned style, int x,
	int y, int width, int height, void * parent, void * menu, void * instance, void * param);
extern void * (*CreateWindowExHandler)(unsigned exStyle, char const * className, char const * windowName,
	unsigned style, int x, int y, int width, int height, void * parent, void * menu, void * instance, void * param);

// CreateDialogParamA (0x7E1508): a modeless dialog of `instance` from the
// dialog template resource `name` (an integer id when its high word is 0),
// owned by `parent`, its messages to `proc`, `param` the WM_INITDIALOG
// lParam; the dialog's window, null on failure (and without a handler).
void * Create_Dialog_Param(void * instance, char const * name, void * parent, DialogProc proc, std::intptr_t param);
extern void * (*CreateDialogParamHandler)(void * instance, char const * name, void * parent, DialogProc proc,
	std::intptr_t param);

// ChildWindowFromPointEx (0x7E13B8): the child window of `parent` at
// `point` (in its client area), skipping by `flags` (1 CWP_SKIPINVISIBLE);
// `parent` itself when no child is there but the point is inside it, null
// outside it (and without a handler).
void * Child_Window_From_Point(void * parent, Point2D point, unsigned flags);
extern void * (*ChildWindowFromPointHandler)(void * parent, Point2D point, unsigned flags);

// GetStockObject (0x7E1094): the stock GDI object `index` (4 BLACK_BRUSH);
// null without a handler.
void * Get_Stock_Object(int index);
extern void * (*StockObjectHandler)(int index);

// CallWindowProcA (0x7E1488): `message` handed to the window procedure at
// `procedure` for `window`; what it answers. The procedures are not
// converted: without a handler 0.
std::intptr_t Call_Window_Proc(std::uintptr_t procedure, void * window, unsigned message, std::uintptr_t wParam,
	std::intptr_t lParam);
extern std::intptr_t (*CallWindowProcHandler)(std::uintptr_t procedure, void * window, unsigned message,
	std::uintptr_t wParam, std::intptr_t lParam);

// ---- Wave 24d (dialogs): the tab order.

// GetNextDlgTabItem (0x7E14F0): the control of `dialog` before (`previous`
// nonzero) or after `control` in the tab order (WS_TABSTOP); `control`
// itself when it is the only one. There is no window here: the handler a
// test installs answers; without one null.
void * Get_Next_Dialog_Tab_Item(void * dialog, void * control, int previous);
extern void * (*NextDialogTabItemHandler)(void * dialog, void * control, int previous);

} // namespace Platform
