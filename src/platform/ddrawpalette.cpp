#include "platform/ddrawpalette.h"

namespace Platform {

IDirectDrawPalette * Palette = nullptr;    // 0x89FC90
PaletteEntry PaletteEntries[256];          // 0x89FC94
bool PaletteAttached = false;              // 0x8A0098
IDirectDrawSurface * PaletteSurface = nullptr; // 0x8A009C

namespace {

int NoSetPalette(IDirectDrawSurface * surface, IDirectDrawPalette * palette)
{
	(void)surface;
	(void)palette;
	return DD_OK;
}

} // namespace

int (*SurfaceSetPalette)(IDirectDrawSurface * surface, IDirectDrawPalette * palette) = NoSetPalette;

} // namespace Platform
