#include "platform/ddrawmode.h"

namespace Platform {

namespace {

int NoDirectDraw(IDirectDraw ** object)
{
	(void)object;
	return static_cast<int>(0x80004005u); // E_FAIL
}

int NoCooperativeLevel(IDirectDraw * object, void * window, unsigned flags)
{
	(void)object;
	(void)window;
	(void)flags;
	return DD_OK;
}

int NoDisplayMode(IDirectDraw * object, int width, int height, int bits)
{
	(void)object;
	(void)width;
	(void)height;
	(void)bits;
	return DD_OK;
}

int NoPalette(IDirectDraw * object, unsigned flags, PaletteEntry * entries, IDirectDrawPalette ** palette, void * outer)
{
	(void)object;
	(void)flags;
	(void)entries;
	(void)palette;
	(void)outer;
	return DD_OK;
}

int NoRestoreDisplayMode(IDirectDraw * object)
{
	(void)object;
	return DD_OK;
}

unsigned NoRelease(IDirectDraw * object)
{
	(void)object;
	return 0;
}

int NoGetDisplayMode(IDirectDraw * object, DDSurfaceDesc * desc)
{
	(void)object;
	(void)desc;
	return DD_OK;
}

int NoEnumDisplayModes(IDirectDraw * object, unsigned flags, DDSurfaceDesc * desc, void * context,
	EnumModesCallback callback)
{
	(void)object;
	(void)flags;
	(void)desc;
	(void)context;
	(void)callback;
	return DD_OK;
}

} // namespace

int (*DirectDrawCreate)(IDirectDraw ** object) = NoDirectDraw;
int (*SetCooperativeLevel)(IDirectDraw * object, void * window, unsigned flags) = NoCooperativeLevel;
int (*SetDisplayMode)(IDirectDraw * object, int width, int height, int bits) = NoDisplayMode;
int (*CreatePalette)(IDirectDraw * object, unsigned flags, PaletteEntry * entries, IDirectDrawPalette ** palette,
	void * outer) = NoPalette;
int (*RestoreDisplayMode)(IDirectDraw * object) = NoRestoreDisplayMode;
unsigned (*ReleaseDirectDraw)(IDirectDraw * object) = NoRelease;
int (*GetDisplayMode)(IDirectDraw * object, DDSurfaceDesc * desc) = NoGetDisplayMode;
int (*EnumDisplayModes)(IDirectDraw * object, unsigned flags, DDSurfaceDesc * desc, void * context,
	EnumModesCallback callback) = NoEnumDisplayModes;

} // namespace Platform
