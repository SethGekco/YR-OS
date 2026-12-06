#pragma once

#include "core/basicstructures.h"

// Platform shim, not a conversion: the GDI calls that save, transform and
// restore a device context's state, which the owner-drawn dialogs' font
// maker imports (0x7760B0, wave 26). There is no GDI on the host: each
// call goes to the handler a test installs; without one it does nothing
// and answers what GDI answers for a device context that does not exist
// (0, and no point moved).
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// SaveDC (0x7E10A4): the context's state pushed; its level, 0 on failure.
int Save_DC(void * dc);
extern int (*SaveDCHandler)(void * dc);

// RestoreDC (0x7E108C): the state `level` (-1: the last saved) restored;
// nonzero on success.
int Restore_DC(void * dc, int level);
extern int (*RestoreDCHandler)(void * dc, int level);

// SetGraphicsMode (0x7E10A8): the mode (2 GM_ADVANCED) set; the one
// before, 0 on failure.
int Set_Graphics_Mode(void * dc, int mode);
extern int (*GraphicsModeHandler)(void * dc, int mode);

// ModifyWorldTransform (0x7E109C): the world transform changed by `xform`
// (an XFORM; null with `mode` 1 MWT_IDENTITY: reset); nonzero on success.
int Modify_World_Transform(void * dc, void const * xform, unsigned mode);
extern int (*WorldTransformHandler)(void * dc, void const * xform, unsigned mode);

// SetViewportOrgEx (0x7E1098) and SetWindowOrgEx (0x7E10A0): the viewport
// or window origin moved to (x, y), the one before into `old` (null: not
// asked); nonzero on success.
int Set_Viewport_Org(void * dc, int x, int y, Point2D * old);
extern int (*ViewportOrgHandler)(void * dc, int x, int y, Point2D * old);
int Set_Window_Org(void * dc, int x, int y, Point2D * old);
extern int (*WindowOrgHandler)(void * dc, int x, int y, Point2D * old);

// DPtoLP (0x7E1090): `count` points moved from device to logical units,
// in place; nonzero on success, without a handler 0 and the points left.
int DP_To_LP(void * dc, Point2D * points, int count);
extern int (*DPToLPHandler)(void * dc, Point2D * points, int count);

} // namespace Platform
