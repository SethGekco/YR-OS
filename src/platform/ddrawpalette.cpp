#include "platform/ddrawpalette.h"

#ifdef _WIN32
#include "platform/directxnative.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ddraw.h>
#endif

namespace Platform {

IDirectDrawPalette * Palette = nullptr;    // 0x89FC90
PaletteEntry PaletteEntries[256];          // 0x89FC94
bool PaletteAttached = false;              // 0x8A0098
IDirectDrawSurface * PaletteSurface = nullptr; // 0x8A009C

namespace {

#ifdef _WIN32

// PALETTEENTRY is the same four bytes.
static_assert(sizeof(PaletteEntry) == sizeof(PALETTEENTRY));

class PaletteAdapter final : public IDirectDrawPalette
{
public:
	explicit PaletteAdapter(::IDirectDrawPalette * native) : Real(native) {}

	unsigned Release() override
	{
		unsigned const left = Real->Release();
		delete this;
		return left;
	}

	int SetEntries(unsigned flags, unsigned start, unsigned count, PaletteEntry const * entries) override
	{
		return Real->SetEntries(flags, start, count,
			reinterpret_cast<PALETTEENTRY *>(const_cast<PaletteEntry *>(entries)));
	}

	::IDirectDrawPalette * const Real;
};

#endif

int NoSetPalette(IDirectDrawSurface * surface, IDirectDrawPalette * palette)
{
#ifdef _WIN32
	// The real call on a surface DirectDraw made (IDirectDrawSurface::
	// SetPalette, +0x7C); a palette that is not real is refused
	// (DDERR_INVALIDOBJECT). A test's double surface: as on the host.
	if (::IDirectDrawSurface * const real = Native::Of(surface)) {
		::IDirectDrawPalette * realPalette = nullptr;
		if (palette != nullptr) {
			realPalette = Native::Of(palette);
			if (realPalette == nullptr) {
				return MAKE_DDHRESULT(130);
			}
		}
		return real->SetPalette(realPalette);
	}
#endif
	(void)surface;
	(void)palette;
	return DD_OK;
}

} // namespace

#ifdef _WIN32

namespace Native {

Platform::IDirectDrawPalette * Adopt(::IDirectDrawPalette * native)
{
	return native != nullptr ? new PaletteAdapter(native) : nullptr;
}

::IDirectDrawPalette * Of(Platform::IDirectDrawPalette * palette)
{
	auto * const adapter = dynamic_cast<PaletteAdapter *>(palette);
	return adapter != nullptr ? adapter->Real : nullptr;
}

} // namespace Native

#endif

int (*SurfaceSetPalette)(IDirectDrawSurface * surface, IDirectDrawPalette * palette) = NoSetPalette;

} // namespace Platform
