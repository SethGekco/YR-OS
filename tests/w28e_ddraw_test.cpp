// The DirectDraw shims' Windows paths (wave 28e): platform/ddraw.h (the
// DirectDraw object's, surfaces' and clipper's methods), ddrawmode.h
// (DirectDrawCreate and the method hooks) and ddrawpalette.h (the palette
// and SurfaceSetPalette). On Windows each default is checked against what
// DirectDraw answers directly for the same call on the real object behind
// the adapter (platform/directxnative.h), or the effect it leaves (pixels,
// a clipper's window, a surface's palette), on this test's own window and
// surfaces, all released. The prefix's null display driver gives
// DirectDraw, off-screen surfaces and a primary surface that cannot be
// locked. On the host the host's stand-ins. Expected values by hand.
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"
#include "platform/ddrawpalette.h"

#include <cstdio>
#include <cstring>
#include <vector>

#ifdef _WIN32
#include "platform/directxnative.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX 1
#include <windows.h>
#include <ddraw.h>
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// A test's double of the DirectDraw object: the hooks answer for it as on
// the host.
class DoubleDirectDraw final : public Platform::IDirectDraw
{
public:
	int CreateSurface(Platform::DDSurfaceDesc *, Platform::IDirectDrawSurface ** surface, void *) override
	{
		*surface = nullptr;
		return 1;
	}
};

void Host_Stand_Ins(Platform::IDirectDraw * object)
{
	Check("SetCooperativeLevel stand-in", Platform::SetCooperativeLevel(object, nullptr, 8) == 0);
	Check("SetDisplayMode stand-in", Platform::SetDisplayMode(object, 640, 480, 16) == 0);
	Platform::IDirectDrawPalette * palette = nullptr;
	Check("CreatePalette stand-in", Platform::CreatePalette(object, 0x44, Platform::PaletteEntries, &palette, nullptr) == 0);
	Check("CreatePalette stand-in leaves the palette", palette == nullptr);
	Check("RestoreDisplayMode stand-in", Platform::RestoreDisplayMode(object) == 0);
	Check("ReleaseDirectDraw stand-in", Platform::ReleaseDirectDraw(object) == 0);
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	Check("GetDisplayMode stand-in", Platform::GetDisplayMode(object, &desc) == 0 && desc.Width == 0);
	int calls = 0;
	Check("EnumDisplayModes stand-in",
		Platform::EnumDisplayModes(object, 0, nullptr, &calls,
			[](Platform::DDSurfaceDesc *, void * context) {
				++*static_cast<int *>(context);
				return 1;
			})
				== 0
			&& calls == 0);
	Check("SurfaceSetPalette stand-in", Platform::SurfaceSetPalette(nullptr, nullptr) == 0);
}

#ifdef _WIN32

struct Mode
{
	unsigned Width;
	unsigned Height;
	unsigned Bits;
};

// A converted-style callback (cdecl) the trampoline hands each mode to.
int Collect_Mode(Platform::DDSurfaceDesc * desc, void * context)
{
	static_cast<std::vector<Mode> *>(context)->push_back(
		{desc->Width, desc->Height, desc->PixelFormat.RGBBitCount});
	return DDENUMRET_OK;
}

HRESULT WINAPI Collect_Native_Mode(LPDDSURFACEDESC desc, LPVOID context)
{
	static_cast<std::vector<Mode> *>(context)->push_back(
		{desc->dwWidth, desc->dwHeight, desc->ddpfPixelFormat.dwRGBBitCount});
	return DDENUMRET_OK;
}

// The 32-bit pixel at (x, y) of `surface`, read through DirectDraw directly,
// without its top byte (a video-memory surface's fill sets it).
unsigned Pixel(Platform::IDirectDrawSurface * surface, int x, int y)
{
	::IDirectDrawSurface * const real = Platform::Native::Of(surface);
	DDSURFACEDESC desc;
	std::memset(&desc, 0, sizeof(desc));
	desc.dwSize = sizeof(desc);
	if (real == nullptr || real->Lock(nullptr, &desc, DDLOCK_WAIT, nullptr) != DD_OK) {
		return 0xDEADBEEF;
	}
	unsigned value;
	std::memcpy(&value, static_cast<char *>(desc.lpSurface) + y * desc.lPitch + x * 4, 4);
	real->Unlock(desc.lpSurface);
	return value & 0x00FFFFFF;
}

Platform::IDirectDrawSurface * Offscreen(Platform::IDirectDraw * dd, unsigned width, unsigned height, unsigned caps)
{
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	desc.Flags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT;
	desc.Width = width;
	desc.Height = height;
	desc.Caps = caps;
	Platform::IDirectDrawSurface * surface = nullptr;
	int const made = dd->CreateSurface(&desc, &surface, nullptr);
	Check("CreateSurface off-screen", made == DD_OK && surface != nullptr);
	return surface;
}

void Surfaces(Platform::IDirectDraw * dd, HWND window)
{
	// Two off-screen surfaces as DSurface makes them (system memory; 3D
	// device and plain, 0x2040).
	Platform::IDirectDrawSurface * a = Offscreen(dd, 64, 32, DDSCAPS_SYSTEMMEMORY);
	Platform::IDirectDrawSurface * b = Offscreen(dd, 64, 32, DDSCAPS_3DDEVICE | DDSCAPS_OFFSCREENPLAIN);
	if (a == nullptr || b == nullptr) {
		return;
	}
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	Check("GetSurfaceDesc", a->GetSurfaceDesc(&desc) == DD_OK);
	Check("GetSurfaceDesc size", desc.Width == 64 && desc.Height == 32 && desc.PixelFormat.RGBBitCount == 32);
	Check("GetSurfaceDesc caps", (desc.Caps & DDSCAPS_SYSTEMMEMORY) != 0);

	// Lock hands out the pixels; what is written there is the surface's.
	Platform::DDSurfaceDesc locked{};
	locked.Size = 0x6C;
	Check("Lock", a->Lock(nullptr, &locked, DDLOCK_WAIT, nullptr) == DD_OK && locked.Surface != nullptr);
	Check("Lock pitch", locked.Pitch >= 64 * 4 && locked.Width == 64);
	if (locked.Surface != nullptr) {
		unsigned const value = 0x00ABCDEF;
		std::memcpy(static_cast<char *>(locked.Surface) + 3 * locked.Pitch + 5 * 4, &value, 4);
		Check("Unlock", a->Unlock(locked.Surface) == DD_OK);
	}
	Check("Lock wrote the pixel", Pixel(a, 5, 3) == 0x00ABCDEF);

	// A part of the surface: Surface points at the rectangle's corner.
	Platform::DDRect part{4, 2, 8, 6};
	Platform::DDSurfaceDesc partial{};
	partial.Size = 0x6C;
	Check("Lock a rectangle", a->Lock(&part, &partial, DDLOCK_WAIT, nullptr) == DD_OK);
	if (partial.Surface != nullptr) {
		unsigned value;
		std::memcpy(&value, static_cast<char *>(partial.Surface) + 1 * partial.Pitch + 1 * 4, 4);
		Check("Lock a rectangle's corner", value == 0x00ABCDEF);
		a->Unlock(partial.Surface);
	}

	// A colour fill (DDBLTFX of 100 bytes, the fill colour at +0x50).
	Platform::DDRect fill{10, 4, 20, 8};
	Platform::DDBltFX fx;
	fx.Size = 100;
	fx.FillColor = 0x00123456;
	Check("Blt colour fill", b->Blt(&fill, nullptr, nullptr, DDBLT_WAIT | DDBLT_COLORFILL, &fx) == DD_OK);
	Check("Blt filled inside", Pixel(b, 10, 4) == 0x00123456 && Pixel(b, 19, 7) == 0x00123456);
	Check("Blt left outside", Pixel(b, 20, 8) != 0x00123456 && Pixel(b, 9, 4) != 0x00123456);

	// A copy from b to a.
	Platform::DDRect from{10, 4, 14, 6};
	Platform::DDRect to{30, 10, 34, 12};
	Check("Blt copy", a->Blt(&to, b, &from, DDBLT_WAIT, nullptr) == DD_OK);
	Check("Blt copied", Pixel(a, 30, 10) == 0x00123456 && Pixel(a, 33, 11) == 0x00123456);

	// A source that is not real is refused, not handed on.
	class DoubleSurface final : public Platform::IDirectDrawSurface
	{
	public:
		unsigned Release() override { return 0; }
		int Blt(Platform::DDRect *, IDirectDrawSurface *, Platform::DDRect *, unsigned, Platform::DDBltFX *) override { return 0; }
		int GetBltStatus(unsigned) override { return 0; }
		int GetSurfaceDesc(Platform::DDSurfaceDesc *) override { return 0; }
		int IsLost() override { return 0; }
		int Lock(Platform::DDRect *, Platform::DDSurfaceDesc *, unsigned, void *) override { return 0; }
		int Restore() override { return 0; }
		int SetClipper(Platform::IDirectDrawClipper *) override { return 0; }
		int Unlock(void *) override { return 0; }
	} other;
	Check("Blt from a double", a->Blt(&to, &other, &from, DDBLT_WAIT, nullptr) == static_cast<int>(0x88760082u));

	// Status, loss and restoring answer as DirectDraw does.
	::IDirectDrawSurface * const realA = Platform::Native::Of(a);
	Check("GetBltStatus", a->GetBltStatus(DDGBS_CANBLT) == realA->GetBltStatus(DDGBS_CANBLT));
	Check("GetBltStatus done", a->GetBltStatus(DDGBS_ISBLTDONE) == realA->GetBltStatus(DDGBS_ISBLTDONE));
	Check("IsLost", a->IsLost() == DD_OK && realA->IsLost() == DD_OK);
	Check("Restore", a->Restore() == realA->Restore());

	// A GDI device context on the surface: what GDI draws is the surface's.
	void * dc = nullptr;
	Check("GetDC", a->GetDC(&dc) == DD_OK && dc != nullptr);
	if (dc != nullptr) {
		::SetPixel(static_cast<HDC>(dc), 40, 20, RGB(0x11, 0x22, 0x33));
		Check("ReleaseDC", a->ReleaseDC(dc) == DD_OK);
		Check("GetDC drew", Pixel(a, 40, 20) == 0x00112233);
	}

	// A clipper following the window, given to the surface.
	Check("no clipper yet", Platform::Clipper == nullptr);
	Check("CreateClipper", dd->CreateClipper(0, &Platform::Clipper, nullptr) == DD_OK && Platform::Clipper != nullptr);
	if (Platform::Clipper != nullptr) {
		Check("SetHWnd", Platform::Clipper->SetHWnd(0, window) == DD_OK);
		Check("SetClipper", a->SetClipper(Platform::Clipper) == DD_OK);
		::IDirectDrawClipper * held = nullptr;
		Check("the clipper is the surface's", realA->GetClipper(&held) == DD_OK && held != nullptr);
		if (held != nullptr) {
			HWND clipped = nullptr;
			held->GetHWnd(&clipped);
			Check("the clipper follows the window", clipped == window);
			held->Release();
		}
		Check("SetClipper null", a->SetClipper(nullptr) == DD_OK);
		Check("clipper Release", Platform::Clipper->Release() == 0);
		Platform::Clipper = nullptr;
	}

	Check("surface Release", a->Release() == 0);
	Check("surface Release 2", b->Release() == 0);
}

void Palettes(Platform::IDirectDraw * dd)
{
	// CreatePalette as Set_Video_Mode calls it (8-bit, all 256).
	Platform::PaletteEntry entries[256];
	for (int i = 0; i < 256; ++i) {
		entries[i].Red = static_cast<unsigned char>(i);
		entries[i].Green = static_cast<unsigned char>(255 - i);
		entries[i].Blue = static_cast<unsigned char>(i / 2);
	}
	Platform::IDirectDrawPalette * palette = nullptr;
	Check("CreatePalette", Platform::CreatePalette(dd, DDPCAPS_8BIT | DDPCAPS_ALLOW256, entries, &palette, nullptr) == DD_OK);
	::IDirectDrawPalette * const real = Platform::Native::Of(palette);
	Check("CreatePalette real", palette != nullptr && real != nullptr);
	if (real == nullptr) {
		return;
	}
	PALETTEENTRY read[256];
	real->GetEntries(0, 0, 256, read);
	Check("CreatePalette entries", read[7].peRed == 7 && read[7].peGreen == 248 && read[7].peBlue == 3);

	Platform::PaletteEntry two[2];
	two[0].Red = 0xA1;
	two[1].Blue = 0xB2;
	Check("SetEntries", palette->SetEntries(0, 100, 2, two) == DD_OK);
	real->GetEntries(0, 100, 2, read);
	Check("SetEntries wrote", read[0].peRed == 0xA1 && read[1].peBlue == 0xB2 && read[1].peRed == 0);

	// An 8-bit surface takes the palette.
	Platform::DDSurfaceDesc desc{};
	desc.Size = 0x6C;
	desc.Flags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
	desc.Width = 16;
	desc.Height = 16;
	desc.Caps = DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
	desc.PixelFormat.Size = 0x20;
	desc.PixelFormat.Flags = DDPF_RGB | DDPF_PALETTEINDEXED8;
	desc.PixelFormat.RGBBitCount = 8;
	Platform::IDirectDrawSurface * eight = nullptr;
	Check("CreateSurface 8-bit", dd->CreateSurface(&desc, &eight, nullptr) == DD_OK && eight != nullptr);
	if (eight != nullptr) {
		Check("SurfaceSetPalette", Platform::SurfaceSetPalette(eight, palette) == DD_OK);
		::IDirectDrawPalette * held = nullptr;
		Check("the palette is the surface's",
			Platform::Native::Of(eight)->GetPalette(&held) == DD_OK && held == real);
		if (held != nullptr) {
			held->Release();
		}
		Check("SurfaceSetPalette null", Platform::SurfaceSetPalette(eight, nullptr) == DD_OK);
		Check("8-bit surface Release", eight->Release() == 0);
	}
	Check("palette Release", palette->Release() == 0);
}

void Modes(Platform::IDirectDraw * dd, HWND window)
{
	::IDirectDraw * const real = Platform::Native::Of(dd);

	Platform::DDSurfaceDesc mode{};
	mode.Size = 0x6C;
	DDSURFACEDESC direct;
	std::memset(&direct, 0, sizeof(direct));
	direct.dwSize = sizeof(direct);
	Check("GetDisplayMode", Platform::GetDisplayMode(dd, &mode) == DD_OK && real->GetDisplayMode(&direct) == DD_OK);
	Check("GetDisplayMode mode", mode.Width == direct.dwWidth && mode.Height == direct.dwHeight && mode.Width != 0
		&& mode.PixelFormat.RGBBitCount == direct.ddpfPixelFormat.dwRGBBitCount && mode.Pitch == direct.lPitch
		&& mode.PixelFormat.RBitMask == direct.ddpfPixelFormat.dwRBitMask);

	std::vector<Mode> modes;
	std::vector<Mode> directModes;
	Check("EnumDisplayModes", Platform::EnumDisplayModes(dd, 0, nullptr, &modes, &Collect_Mode) == DD_OK);
	real->EnumDisplayModes(0, nullptr, &directModes, &Collect_Native_Mode);
	bool same = modes.size() == directModes.size() && !modes.empty();
	for (std::size_t i = 0; same && i < modes.size(); ++i) {
		same = modes[i].Width == directModes[i].Width && modes[i].Height == directModes[i].Height
			&& modes[i].Bits == directModes[i].Bits;
	}
	Check("EnumDisplayModes modes", same);
	// Only the modes `desc` describes.
	Platform::DDSurfaceDesc only{};
	only.Size = 0x6C;
	only.Flags = DDSD_WIDTH | DDSD_HEIGHT;
	only.Width = mode.Width;
	only.Height = mode.Height;
	modes.clear();
	Check("EnumDisplayModes filtered", Platform::EnumDisplayModes(dd, 0, &only, &modes, &Collect_Mode) == DD_OK);
	bool matching = !modes.empty();
	for (Mode const & m : modes) {
		matching = matching && m.Width == mode.Width && m.Height == mode.Height;
	}
	Check("EnumDisplayModes filtered modes", matching);

	Platform::DDCaps caps{};
	caps.Size = 0x13C;
	DDCAPS directCaps;
	std::memset(&directCaps, 0, sizeof(directCaps));
	directCaps.dwSize = 0x13C;
	Check("GetCaps", dd->GetCaps(&caps, nullptr) == DD_OK && real->GetCaps(&directCaps, nullptr) == DD_OK);
	Check("GetCaps caps", caps.Caps == directCaps.dwCaps && caps.VidMemTotal == directCaps.dwVidMemTotal
		&& caps.Size == 0x13C);
	Check("WaitForVerticalBlank", dd->WaitForVerticalBlank(1, nullptr) == DD_OK);

	// The primary surface (Create_Primary's, windowed): the display's size;
	// it locks as DirectDraw locks it directly.
	Platform::DDSurfaceDesc primaryDesc{};
	primaryDesc.Size = 0x6C;
	primaryDesc.Flags = DDSD_CAPS;
	primaryDesc.Caps = DDSCAPS_PRIMARYSURFACE;
	Platform::IDirectDrawSurface * primary = nullptr;
	Check("CreateSurface primary", dd->CreateSurface(&primaryDesc, &primary, nullptr) == DD_OK && primary != nullptr);
	if (primary != nullptr) {
		Platform::DDSurfaceDesc got{};
		got.Size = 0x6C;
		primary->GetSurfaceDesc(&got);
		Check("primary size", got.Width == mode.Width && got.Height == mode.Height);
		Platform::DDSurfaceDesc locked{};
		locked.Size = 0x6C;
		DDSURFACEDESC directLocked;
		std::memset(&directLocked, 0, sizeof(directLocked));
		directLocked.dwSize = sizeof(directLocked);
		int const lockedResult = primary->Lock(nullptr, &locked, DDLOCK_WAIT, nullptr);
		if (lockedResult == DD_OK) {
			Check("primary Unlock", primary->Unlock(locked.Surface) == DD_OK);
		}
		HRESULT const directResult = Platform::Native::Of(primary)->Lock(nullptr, &directLocked, DDLOCK_WAIT, nullptr);
		Check("primary Lock as DirectDraw", lockedResult == directResult && locked.Width == mode.Width);
		if (directResult == DD_OK) {
			Platform::Native::Of(primary)->Unlock(directLocked.lpSurface);
		}
		// Not a flipping chain: no back buffer.
		Platform::DDSCaps back;
		back.Caps = DDSCAPS_BACKBUFFER;
		Platform::IDirectDrawSurface * attached = primary;
		Check("GetAttachedSurface none", primary->GetAttachedSurface(&back, &attached) == DDERR_NOTFOUND && attached == nullptr);
		Check("primary Release", primary->Release() == 0);
	}

	// Full screen, as Set_Video_Mode asks: the current mode set again and
	// restored, and a flipping primary with its back buffer.
	Check("SetCooperativeLevel exclusive",
		Platform::SetCooperativeLevel(dd, window, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN) == DD_OK);
	Check("SetDisplayMode", Platform::SetDisplayMode(dd, static_cast<int>(mode.Width), static_cast<int>(mode.Height),
		static_cast<int>(mode.PixelFormat.RGBBitCount)) == DD_OK);
	primaryDesc.Flags = DDSD_CAPS | DDSD_BACKBUFFERCOUNT;
	primaryDesc.Caps = DDSCAPS_PRIMARYSURFACE | DDSCAPS_FLIP | DDSCAPS_COMPLEX;
	primaryDesc.BackBufferCount = 1;
	primary = nullptr;
	Check("CreateSurface flipping", dd->CreateSurface(&primaryDesc, &primary, nullptr) == DD_OK && primary != nullptr);
	if (primary != nullptr) {
		Platform::DDSCaps back;
		back.Caps = DDSCAPS_BACKBUFFER;
		Platform::IDirectDrawSurface * attached = nullptr;
		Check("GetAttachedSurface", primary->GetAttachedSurface(&back, &attached) == DD_OK && attached != nullptr);
		if (attached != nullptr) {
			Platform::DDSurfaceDesc backDesc{};
			backDesc.Size = 0x6C;
			attached->GetSurfaceDesc(&backDesc);
			Check("back buffer", (backDesc.Caps & DDSCAPS_BACKBUFFER) != 0 && backDesc.Width == mode.Width);
			// Release answers DirectDraw's count: one more than after a
			// reference taken directly is let go.
			DDSCAPS directBack;
			directBack.dwCaps = DDSCAPS_BACKBUFFER;
			::IDirectDrawSurface * found = nullptr;
			Platform::Native::Of(primary)->GetAttachedSurface(&directBack, &found);
			unsigned const first = attached->Release();
			unsigned const second = found != nullptr ? found->Release() : 99;
			Check("back buffer Release", first == second + 1);
		}
		Check("flipping Release", primary->Release() == 0);
	}
	Check("RestoreDisplayMode", Platform::RestoreDisplayMode(dd) == DD_OK);
	Check("SetCooperativeLevel normal", Platform::SetCooperativeLevel(dd, window, DDSCL_NORMAL) == DD_OK);
	// A real call that fails answers DirectDraw's error: no window for
	// full screen.
	Check("SetCooperativeLevel refused", Platform::SetCooperativeLevel(dd, nullptr, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN)
		== real->SetCooperativeLevel(nullptr, DDSCL_EXCLUSIVE | DDSCL_FULLSCREEN));
}

void Real_DirectDraw()
{
	// DirectDrawCreate as the executable calls it, against the real call.
	::IDirectDraw * direct = nullptr;
	HRESULT const directResult = ::DirectDrawCreate(nullptr, &direct, nullptr);
	Check("DirectDrawCreate directly", directResult == DD_OK && direct != nullptr);
	if (direct != nullptr) {
		direct->Release();
	}
	Platform::IDirectDraw * dd = nullptr;
	Check("DirectDrawCreate", Platform::DirectDrawCreate(&dd) == directResult && dd != nullptr);
	if (dd == nullptr) {
		return;
	}
	Check("DirectDrawCreate real", Platform::Native::Of(dd) != nullptr);

	HWND const window = ::CreateWindowExA(0, "STATIC", "w28e", WS_POPUP | WS_VISIBLE, 0, 0, 320, 200, nullptr, nullptr,
		::GetModuleHandleA(nullptr), nullptr);
	Check("window", window != nullptr);
	Check("SetCooperativeLevel", Platform::SetCooperativeLevel(dd, window, DDSCL_NORMAL) == DD_OK);

	Modes(dd, window);
	Surfaces(dd, window);
	Palettes(dd);

	Check("ReleaseDirectDraw", Platform::ReleaseDirectDraw(dd) == 0);
	::DestroyWindow(window);
}

#endif

} // namespace

int main()
{
	// Each default with a test's double: the host's answers (on Windows,
	// the real calls are only made on real objects).
	DoubleDirectDraw doubled;
	Host_Stand_Ins(&doubled);

#ifdef _WIN32
	Real_DirectDraw();
	Check("left no DirectDraw", Platform::DirectDraw == nullptr && Platform::Clipper == nullptr);
#else
	// The host has no DirectDraw: DirectDrawCreate fails (E_FAIL) and
	// stores nothing.
	Platform::IDirectDraw * dd = &doubled;
	Check("DirectDrawCreate host", Platform::DirectDrawCreate(&dd) == static_cast<int>(0x80004005u) && dd == &doubled);
#endif

	// An installed hook comes first.
	auto * const saved = Platform::SetCooperativeLevel;
	Platform::SetCooperativeLevel = [](Platform::IDirectDraw *, void *, unsigned flags) { return static_cast<int>(flags) + 1; };
	Check("hook first", Platform::SetCooperativeLevel(nullptr, nullptr, 0x10) == 0x11);
	Platform::SetCooperativeLevel = saved;

	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("w28e_ddraw: ok\n");
	return 0;
}
