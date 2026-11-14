#pragma once

#include "runtime/structures.h"

#include <cstdint>

// Platform shim, not a conversion: more of the Windows interfaces the
// dialog and shell code calls through the import table (wave 14a, dialog
// pass). There are no Windows windows on the host: each call goes to the
// handler a test installs; without one it answers what Windows answers for
// a window that does not exist (0 / false / null), and records nothing.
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

} // namespace Platform
