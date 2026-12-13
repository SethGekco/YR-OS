#include "platform/ddrawmode.h"

#ifdef _WIN32
#include "platform/directxnative.h"

#include <cstdint>
#include <cstring>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ddraw.h>
#endif

namespace Platform {

namespace {

#ifdef _WIN32

// The display modes' callback (a __stdcall LPDDENUMMODESCALLBACK) and its
// context, for the trampoline below.
struct EnumModes
{
	EnumModesCallback Callback;
	void * Context;
};

// Hands DirectDraw's call on to the converted callback, with a copy of the
// mode's description (the same 0x6C bytes).
HRESULT WINAPI Enum_Modes_Trampoline(LPDDSURFACEDESC desc, LPVOID context)
{
	auto const * const modes = static_cast<EnumModes const *>(context);
	DDSurfaceDesc copy;
	static_assert(sizeof(copy) == sizeof(DDSURFACEDESC));
	std::memcpy(static_cast<void *>(&copy), desc, sizeof(copy));
	return modes->Callback(&copy, modes->Context);
}

#endif

// Each default below is the real call on Windows, on the DirectDraw object
// DirectDrawCreate made (platform/directxnative.h); on an object that is not
// real (a test's double) and on the host, the stand-in each header comment
// names.

int NoDirectDraw(IDirectDraw ** object)
{
#ifdef _WIN32
	// DirectDrawCreate (0x7C89D4): no GUID (the primary display driver), no
	// outer object, as the three callers push.
	::IDirectDraw * made = nullptr;
	// DirectDrawDriver (library Gamma 1's DirectX.Force) as the GUID's
	// special values, DDCREATE_HARDWAREONLY 1 and DDCREATE_EMULATIONONLY 2.
	GUID * const driver = DirectDrawDriver == 1 || DirectDrawDriver == 2
		? reinterpret_cast<GUID *>(static_cast<std::uintptr_t>(DirectDrawDriver))
		: nullptr;
	HRESULT const result = ::DirectDrawCreate(driver, &made, nullptr);
	*object = Native::Adopt(made);
	return result;
#else
	(void)object;
	return static_cast<int>(0x80004005u); // E_FAIL
#endif
}

int NoCooperativeLevel(IDirectDraw * object, void * window, unsigned flags)
{
#ifdef _WIN32
	if (::IDirectDraw * const real = Native::Of(object)) {
		return real->SetCooperativeLevel(static_cast<HWND>(window), flags);
	}
#endif
	(void)object;
	(void)window;
	(void)flags;
	return DD_OK;
}

int NoDisplayMode(IDirectDraw * object, int width, int height, int bits)
{
#ifdef _WIN32
	if (::IDirectDraw * const real = Native::Of(object)) {
		return real->SetDisplayMode(static_cast<DWORD>(width), static_cast<DWORD>(height), static_cast<DWORD>(bits));
	}
#endif
	(void)object;
	(void)width;
	(void)height;
	(void)bits;
	return DD_OK;
}

int NoPalette(IDirectDraw * object, unsigned flags, PaletteEntry * entries, IDirectDrawPalette ** palette, void * outer)
{
#ifdef _WIN32
	if (::IDirectDraw * const real = Native::Of(object)) {
		::IDirectDrawPalette * made = nullptr;
		HRESULT const result = real->CreatePalette(flags, reinterpret_cast<PALETTEENTRY *>(entries), &made,
			static_cast<IUnknown *>(outer));
		*palette = Native::Adopt(made);
		return result;
	}
#endif
	(void)object;
	(void)flags;
	(void)entries;
	(void)palette;
	(void)outer;
	return DD_OK;
}

int NoRestoreDisplayMode(IDirectDraw * object)
{
#ifdef _WIN32
	if (::IDirectDraw * const real = Native::Of(object)) {
		return real->RestoreDisplayMode();
	}
#endif
	(void)object;
	return DD_OK;
}

unsigned NoRelease(IDirectDraw * object)
{
#ifdef _WIN32
	// The adapter holds the one reference DirectDrawCreate gave; it goes
	// with it (the callers forget the object after this call).
	if (::IDirectDraw * const real = Native::Of(object)) {
		unsigned const left = real->Release();
		delete object;
		return left;
	}
#endif
	(void)object;
	return 0;
}

int NoGetDisplayMode(IDirectDraw * object, DDSurfaceDesc * desc)
{
#ifdef _WIN32
	if (::IDirectDraw * const real = Native::Of(object)) {
		DDSURFACEDESC native;
		static_assert(sizeof(native) == sizeof(*desc));
		std::memcpy(&native, desc, sizeof(native));
		HRESULT const result = real->GetDisplayMode(&native);
		std::memcpy(static_cast<void *>(desc), &native, sizeof(native));
		return result;
	}
#endif
	(void)object;
	(void)desc;
	return DD_OK;
}

int NoEnumDisplayModes(IDirectDraw * object, unsigned flags, DDSurfaceDesc * desc, void * context,
	EnumModesCallback callback)
{
#ifdef _WIN32
	if (::IDirectDraw * const real = Native::Of(object)) {
		DDSURFACEDESC native;
		if (desc != nullptr) {
			std::memcpy(&native, desc, sizeof(native));
		}
		EnumModes modes{callback, context};
		return real->EnumDisplayModes(flags, desc != nullptr ? &native : nullptr, &modes, &Enum_Modes_Trampoline);
	}
#endif
	(void)object;
	(void)flags;
	(void)desc;
	(void)context;
	(void)callback;
	return DD_OK;
}

} // namespace

int (*DirectDrawCreate)(IDirectDraw ** object) = NoDirectDraw;
int DirectDrawDriver = 0;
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
