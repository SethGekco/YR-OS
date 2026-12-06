#pragma once

// Platform shim, not a conversion: the GDI calls the debug pages draw with
// (game/debugpages.cpp). There is no GDI on the host: each call goes to the
// handler a test installs; without one GetDC answers no device context
// (null, so nothing is drawn) and every other call answers 0.
// Wave 28b: on Windows (_WIN32), without a handler, each call is the real
// one with the executable's arguments; what is said below of no handler
// is the host's.
namespace Platform {

// GetDC (0x7E13A4): the window's device context, null when there is none.
void * Get_DC(void * window);
extern void * (*GetDCHandler)(void * window);

// ReleaseDC (0x7E1464): nonzero when the context was let go.
int Release_DC(void * window, void * dc);
extern int (*ReleaseDCHandler)(void * window, void * dc);

// SetBkMode (0x7E1074): the earlier mode (2 is OPAQUE).
int Set_Bk_Mode(void * dc, int mode);
extern int (*SetBkModeHandler)(void * dc, int mode);

// SetBkColor (0x7E107C) and SetTextColor (0x7E106C): the earlier colour (a
// COLORREF).
unsigned Set_Bk_Color(void * dc, unsigned color);
extern unsigned (*SetBkColorHandler)(void * dc, unsigned color);
unsigned Set_Text_Color(void * dc, unsigned color);
extern unsigned (*SetTextColorHandler)(void * dc, unsigned color);

// SelectObject (0x7E105C): the object selected before (a font here).
void * Select_Object(void * dc, void * object);
extern void * (*SelectObjectHandler)(void * dc, void * object);

// TextOutA (0x7E1068): `count` characters of `text` at (x, y); nonzero on
// success.
int Text_Out(void * dc, int x, int y, char const * text, int count);
extern int (*TextOutHandler)(void * dc, int x, int y, char const * text, int count);

// DeleteObject (0x7E10AC): the GDI object (the debug pages' font) let go;
// nonzero on success.
int Delete_Object(void * object);
extern int (*DeleteObjectHandler)(void * object);

} // namespace Platform

namespace Platform {

// CreateDIBSection (0x7E1058): a device-independent bitmap on `dc` as
// `info` (a BITMAPINFO) describes it, the address of its pixels into
// `*bits`; null when none is made.
void * Create_DIB_Section(void * dc, void const * info, unsigned usage, void ** bits, void * section, unsigned offset);
extern void * (*CreateDIBSectionHandler)(void * dc, void const * info, unsigned usage, void ** bits, void * section,
	unsigned offset);

} // namespace Platform
