#pragma once

// Platform shim, not a conversion: the DirectDraw palette pieces the
// converted Set_Palette (0x4A4780) uses, kept apart from platform/ddraw.h
// (another range's file). The executable keeps one IDirectDrawPalette for
// the 8-bit primary surface and a PALETTEENTRY table it fills from the game
// palette. There is no DirectDraw on the host: the pointers stay null until
// a test or a later display layer installs objects. On Windows (wave 28e)
// the palette CreatePalette's default makes is an adapter to the real one.

#include "platform/ddraw.h"

namespace Platform {

// PALETTEENTRY: red, green, blue and the flags byte, four bytes.
struct PaletteEntry
{
	unsigned char Red = 0;   // +0x00
	unsigned char Green = 0; // +0x01
	unsigned char Blue = 0;  // +0x02
	unsigned char Flags = 0; // +0x03
};

class IDirectDrawPalette
{
public:
	virtual ~IDirectDrawPalette() = default;
	virtual unsigned Release() = 0; // +0x08
	// +0x18: entries `start` .. `start + count - 1` of the palette from
	// `entries` (`flags` must be 0).
	virtual int SetEntries(unsigned flags, unsigned start, unsigned count, PaletteEntry const * entries) = 0;
};

// The palette object (0x89FC90), its entry table (0x89FC94, 256 entries),
// whether it has been attached to the surface (0x8A0098) and the primary
// surface's DirectDraw interface (0x8A009C; DSurface::Create_Primary,
// 0x4BA770, stores it).
extern IDirectDrawPalette * Palette;     // 0x89FC90
extern PaletteEntry PaletteEntries[256]; // 0x89FC94
extern bool PaletteAttached;             // 0x8A0098
extern IDirectDrawSurface * PaletteSurface; // 0x8A009C

// IDirectDrawSurface::SetPalette (+0x7C of the surface's COM vtable).
// platform/ddraw.h, another range's file, does not declare that method, so
// the call goes through this hook: by default it answers DD_OK and does
// nothing (no DirectDraw here); a test or a display layer replaces it.
// On Windows (wave 28e) the default, on a surface the real DirectDraw made,
// is the real call, with the real palette CreatePalette made
// (platform/ddrawmode.h; a palette that is not real answers
// DDERR_INVALIDOBJECT); on any other surface, as on the host.
// MERGE: declare `virtual int SetPalette(IDirectDrawPalette * palette) = 0;
// // +0x7C` in IDirectDrawSurface and call it instead.
extern int (*SurfaceSetPalette)(IDirectDrawSurface * surface, IDirectDrawPalette * palette);

} // namespace Platform
