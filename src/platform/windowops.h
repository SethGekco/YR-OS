#pragma once

#include "platform/systemcall.h"
#include "runtime/structures.h"

#include <cstdint>

// Platform shim, not a conversion: more of the Windows interfaces the
// dialog and shell code calls through the import table (wave 14a, dialog
// pass). There are no Windows windows on the host: each call goes to the
// handler a test installs; without one it answers what Windows answers for
// a window that does not exist (0 / false / null), and records nothing.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's. GetDriveTypeA answers for the real drive (the host's
// DRIVE_NO_ROOT_DIR is a stand-in: no drives, no CD); EnumChildWindows
// and CreateDialogIndirectParamA are given __stdcall trampolines
// (platform/windowprocedures.h), and SetWindowLongA and GetWindowLongA at
// GWL_WNDPROC (-4) translate the procedure both ways; WinHelpA starts
// Windows Help.
namespace Platform {

// InvalidateRect (0x7E149C): marks `rect` (the whole client area for null)
// of `window` for repainting; `erase` asks for the background too.
int Invalidate_Rect(void * window, void const * rect, int erase);
extern int (*InvalidateRectHandler)(void * window, void const * rect, int erase);

// GetDriveTypeA (0x7E125C): the kind of the drive whose root `root` names
// ("c:\\"): 5 is DRIVE_CDROM, 1 DRIVE_NO_ROOT_DIR (the answer without a
// handler).
unsigned Get_Drive_Type(char const * root);
extern unsigned (*DriveTypeHandler)(char const * root);

// GetSystemMetrics (0x7E13EC): the system measure `index` (0x10
// SM_CXFULLSCREEN and 0x11 SM_CYFULLSCREEN: the size of a maximized
// window's client area). 0 without a handler.
int Get_System_Metrics(int index);
extern int (*SystemMetricsHandler)(int index);

// GetClientRect (0x7E14C4): `window`'s client area, corner (0, 0), into
// `rect`; ClientToScreen (0x7E14B8): `point` moved from `window`'s client
// area to the screen. Both answer nonzero on success; without a handler 0
// and nothing is written.
int Get_Client_Rect(void * window, LTRBStruct * rect);
extern int (*ClientRectHandler)(void * window, LTRBStruct * rect);
int Client_To_Screen(void * window, Point2D * point);
extern int (*ClientToScreenHandler)(void * window, Point2D * point);

// SetWindowPos (0x7E13F0): moves and sizes `window` (`flags` 1
// SWP_NOSIZE, 4 SWP_NOZORDER and the rest of the SWP_ bits); nonzero on
// success, 0 without a handler.
int Set_Window_Pos(void * window, void * insertAfter, int x, int y, int width, int height, unsigned flags);
extern int (*WindowPosHandler)(void * window, void * insertAfter, int x, int y, int width, int height, unsigned flags);

// UpdateWindow (0x7E146C): paints what of `window` is
// waiting to be painted, now; nonzero on success, 0 without a handler.
int Update_Window(void * window);
extern int (*UpdateWindowHandler)(void * window);

// SetForegroundWindow (0x7E14D0): brings `window` to the front; nonzero
// on success, 0 without a handler.
int Set_Foreground_Window(void * window);
extern int (*ForegroundWindowHandler)(void * window);

// GetActiveWindow (0x7E13AC): the calling thread's active window; null
// without a handler.
void * Get_Active_Window();
extern void * (*ActiveWindowHandler)();

// SetActiveWindow (0x7E1428): `window` made the thread's active window;
// the window that was active, null without a handler.
void * Set_Active_Window(void * window);
extern void * (*SetActiveWindowHandler)(void * window);

// GetWindowLongA (0x7E1474): the window value at `index` (-8
// GWL_HWNDPARENT: the owner window); 0 without a handler.
std::intptr_t Get_Window_Long(void * window, int index);
extern std::intptr_t (*WindowLongHandler)(void * window, int index);

// GetWindowRect (0x7E13BC): `window`'s rectangle on the screen into
// `rect`; nonzero on success, without a handler 0 and nothing written.
int Get_Window_Rect(void * window, LTRBStruct * rect);
extern int (*WindowRectHandler)(void * window, LTRBStruct * rect);

// FindResourceA (0x7E122C), LoadResource (0x7E1230), LockResource
// (0x7E1228): the resource `name` (an integer id when its high word is 0)
// of `type` in `module`, its loaded handle, and the address of its data.
// Each answers null without a handler.
void * Find_Resource(void * module, char const * name, char const * type);
extern void * (*FindResourceHandler)(void * module, char const * name, char const * type);
void * Load_Resource(void * module, void * resource);
extern void * (*LoadResourceHandler)(void * module, void * resource);
void * Lock_Resource(void * loaded);
extern void * (*LockResourceHandler)(void * loaded);

// GetMenu (0x7E1404): `window`'s menu, null for none (and without a
// handler).
void * Get_Menu(void * window);
extern void * (*MenuHandler)(void * window);

// AdjustWindowRectEx (0x7E1400): `rect`, a client area, grown to the
// window rectangle for the styles `style` and `exStyle` and a menu when
// `menu` is set; nonzero on success. Without a handler 0, `rect` left as it
// is.
int Adjust_Window_Rect_Ex(LTRBStruct * rect, unsigned style, int menu, unsigned exStyle);
extern int (*AdjustWindowRectHandler)(LTRBStruct * rect, unsigned style, int menu, unsigned exStyle);

// MoveWindow (0x7E1398): `window` to (x, y), `width` x `height`, repainted
// when `repaint` is set; nonzero on success, 0 without a handler.
int Move_Window(void * window, int x, int y, int width, int height, int repaint);
extern int (*MoveWindowHandler)(void * window, int x, int y, int width, int height, int repaint);

// An EnumChildWindows callback (WNDENUMPROC, __stdcall in the executable):
// a child window and the caller's parameter; nonzero to go on.
using EnumChildProc = int (OPENYR_CALLBACK *)(void * window, std::intptr_t param);

// EnumChildWindows (0x7E14E4): `proc` called with each child window of
// `parent` (and theirs, depth first) and `param`, until it answers 0. The
// answer is not used by the game. Without a handler there are no children:
// `proc` is not called, 0.
int Enum_Child_Windows(void * parent, EnumChildProc proc, std::intptr_t param);
extern int (*EnumChildWindowsHandler)(void * parent, EnumChildProc proc, std::intptr_t param);

// A dialog procedure (DLGPROC, __stdcall in the executable): the dialog,
// the message, its two parameters; nonzero when the message was handled.
using DialogProc = std::intptr_t (OPENYR_CALLBACK *)(void * dialog, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

// CreateDialogIndirectParamA (0x7E1450): a modeless dialog of `instance`
// from the in-memory template `dialogTemplate`, owned by `parent`, its
// messages to `proc`, `param` the WM_INITDIALOG lParam; the dialog's
// window, null on failure (and without a handler).
void * Create_Dialog_Indirect(void * instance, void const * dialogTemplate, void * parent, DialogProc proc,
	std::intptr_t param);
extern void * (*CreateDialogIndirectHandler)(void * instance, void const * dialogTemplate, void * parent,
	DialogProc proc, std::intptr_t param);

// DestroyWindow (0x7E13F4): `window` and its children go; nonzero on
// success, 0 without a handler.
int Destroy_Window(void * window);
extern int (*DestroyWindowHandler)(void * window);

// SetFocus (0x7E13CC): the keyboard focus to `window`; the window that
// had it, null without a handler.
void * Set_Focus(void * window);
extern void * (*FocusHandler)(void * window);

// SetWindowLongA (0x7E1470): the window value at `index` (8 in a dialog:
// DWL_USER, the dialog's own value) set to `value`; the old value, 0
// without a handler.
std::intptr_t Set_Window_Long(void * window, int index, std::intptr_t value);
extern std::intptr_t (*SetWindowLongHandler)(void * window, int index, std::intptr_t value);

// EnableWindow (0x7E14A0): `window` takes input when `enable` is set;
// nonzero when it was disabled before, 0 without a handler.
int Enable_Window(void * window, int enable);
extern int (*EnableWindowHandler)(void * window, int enable);

// WinHelpA (0x7E1434): Windows Help for `window` from `file` (`command` 8
// HELP_WM_HELP: `data` the help id; 10 HELP_CONTEXTMENU: `data` the
// address of {control id, help id, 0, 0}); nonzero on success, 0 without
// a handler. GetWindowContextHelpId (0x7E1430): `window`'s help context
// id, 0 without a handler.
int Win_Help(void * window, char const * file, unsigned command, std::uintptr_t data);
extern int (*WinHelpHandler)(void * window, char const * file, unsigned command, std::uintptr_t data);
unsigned Get_Window_Context_Help_Id(void * window);
extern unsigned (*ContextHelpIdHandler)(void * window);

} // namespace Platform
