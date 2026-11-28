#pragma once

// The palette of the 8-bit screen and the fade toward another one: free
// functions of the executable's palette code, named by behavior after the
// Westwood library's (?).

#include "convert/bytepalette.h"

// The palette the screen shows now (0x89F990), as Set_Palette last set it.
extern BytePalette CurrentPalette; // 0x89F990

// (?) Makes `palette` the screen's: copied into CurrentPalette (unless it
// is CurrentPalette itself) and, with a DirectDraw object and a primary
// surface, written into the PALETTEENTRY table (the flags bytes kept);
// with a DirectDraw palette, that palette is attached to the surface the
// first time and given all 256 entries.
void Set_Palette(BytePalette const & palette);

// (?) Fades the screen from CurrentPalette to `palette` over `delay` ticks
// of the system clock (SystemTimer, 16 ms each), calling `callback` (if
// any) while it waits for the clock; ends with `palette` set. Nothing at
// all unless the primary surface has one byte per pixel (slot 28).
void Fade_Palette_To(BytePalette const & palette, int delay, void (*callback)());

// (?) Waits for the primary surface's blits (the same module of the
// executable, 0x4A4830): asks the surface's DirectDraw interface
// (Platform::PaletteSurface) for its blit status (GetBltStatus,
// DDGBS_ISBLTDONE) until it answers DD_OK or DDERR_SURFACELOST; any other
// answer (still drawing) asks again. Modelling: nothing without the
// interface, which exists whenever the game runs (DirectDraw set up before
// any caller; the executable calls through it unchecked); only a build
// without a DirectDraw device (the tests) has none. Named by behavior.
void Wait_Blit();
