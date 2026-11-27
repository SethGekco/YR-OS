#pragma once

// Platform shim, not a conversion: the DirectDraw pieces the converted
// display mode switch (Set_Video_Mode, 0x4A42F0) uses, kept apart from
// platform/ddraw.h (another range's file) as platform/ddrawpalette.h is.
// There is no DirectDraw on the host: each call goes through a hook a test
// or a later display layer replaces.

#include "platform/ddraw.h"
#include "platform/ddrawpalette.h"

namespace Platform {

// SetCooperativeLevel flags and CreatePalette capabilities the code passes.
constexpr unsigned DDSCL_FULLSCREEN = 0x1;
constexpr unsigned DDSCL_NORMAL = 0x8;
constexpr unsigned DDSCL_EXCLUSIVE = 0x10;
constexpr unsigned DDPCAPS_8BIT = 0x4;
constexpr unsigned DDPCAPS_ALLOW256 = 0x40;

// DirectDrawCreate (0x7C89D4, the import's thunk) with no GUID and no
// outer object: an HRESULT, the new object in `object` on DD_OK. By
// default it fails (E_FAIL, 0x80004005) and stores nothing.
extern int (*DirectDrawCreate)(IDirectDraw ** object);

// IDirectDraw::SetCooperativeLevel (+0x50), SetDisplayMode (+0x54, the
// DirectDraw 1 form: width, height, bits) and CreatePalette (+0x14).
// platform/ddraw.h does not declare these methods, so the calls go through
// these hooks; by default each answers DD_OK and does nothing
// (CreatePalette leaves `palette`). MERGE: declare them in IDirectDraw and
// call them instead.
extern int (*SetCooperativeLevel)(IDirectDraw * object, void * window, unsigned flags);
extern int (*SetDisplayMode)(IDirectDraw * object, int width, int height, int bits);
extern int (*CreatePalette)(IDirectDraw * object, unsigned flags, PaletteEntry * entries,
	IDirectDrawPalette ** palette, void * outer);

// IDirectDraw::RestoreDisplayMode (+0x4C) and IUnknown::Release (+0x08,
// the references left), for DirectDrawWrap::Restore (0x4A44F0). As above:
// by default RestoreDisplayMode answers DD_OK and Release 0, and neither
// does anything (the object is not freed). MERGE: as above.
extern int (*RestoreDisplayMode)(IDirectDraw * object);
extern unsigned (*ReleaseDirectDraw)(IDirectDraw * object);

// IDirectDraw::GetDisplayMode (+0x30): the current display mode into
// `desc` (its Size set to 0x6C by the caller), for Video_Memory_Size
// (0x4A4130; wave 23b). By default it answers DD_OK and stores nothing.
// MERGE: as above.
extern int (*GetDisplayMode)(IDirectDraw * object, DDSurfaceDesc * desc);

// The callback IDirectDraw::EnumDisplayModes calls for each mode (a
// __stdcall LPDDENUMMODESCALLBACK: the mode's description and the
// caller's context): nonzero goes on, 0 stops.
using EnumModesCallback = int (*)(DDSurfaceDesc * desc, void * context);

// IDirectDraw::EnumDisplayModes (+0x20): `callback` called with `context`
// for each display mode matching `desc` (null: every mode), `flags` the
// DDEDM bits. By default it answers DD_OK and calls nothing. MERGE: as
// above.
extern int (*EnumDisplayModes)(IDirectDraw * object, unsigned flags, DDSurfaceDesc * desc, void * context,
	EnumModesCallback callback);

} // namespace Platform
