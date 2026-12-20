// Library Performance's renderer and helper threads (performancegpu.cpp):
// the settings and when the stand-in DirectDraw takes the platform's place;
// the stand-in's surfaces (descriptions, locks, colour fills, copies,
// clipped, onto themselves, stretched) against plain loops, with and
// without helpers; the helpers sharing rows out exactly once; its caps,
// display mode and modes. The OpenGL drawing itself (a thread with a
// context on the game's window) needs a window and a graphics card: it is
// run in the game, not here.

#include "graphics/surface.h"
#include "ini/cciniclass.h"
#include "library/library.h"
#include "library/performance.h"
#include "library/performancegpu.h"
#include "platform/ddraw.h"
#include "platform/ddrawmode.h"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

namespace P = Library::Performance;
using Platform::DD_OK;

void Choose(bool chosen, char const * renderer, char const * threads)
{
	Library::Clear();
	if (chosen) {
		Library::Select(Library::Id::Performance);
	}
	CCINIClass ini;
	if (renderer != nullptr) {
		ini.WriteString("Performance", "Renderer", renderer);
	}
	if (threads != nullptr) {
		ini.WriteString("Performance", "Threads", threads);
	}
	P::Video_Settings(ini);
}

void TestSettings()
{
	int (*const stock)(Platform::IDirectDraw **) = Platform::DirectDrawCreate;
	Choose(false, "OpenGL", nullptr);
	Check("unchosen: DirectDraw stays", !P::Gpu_Renderer() && Platform::DirectDrawCreate == stock);
	Choose(true, nullptr, nullptr);
	Check("chosen, Renderer= not given: DirectDraw stays", !P::Gpu_Renderer() && Platform::DirectDrawCreate == stock);
	Choose(true, "opengl", nullptr);
	Check("Renderer=OpenGL: the stand-in in place", P::Gpu_Renderer() && Platform::DirectDrawCreate != stock);
	Platform::IDirectDraw * object = nullptr;
	Check("its DirectDrawCreate makes an object", Platform::DirectDrawCreate(&object) == DD_OK && object != nullptr);
	Check("its SetDisplayMode takes 16 bits", Platform::SetDisplayMode(object, 800, 600, 16) == DD_OK);
	Check("... not 8", Platform::SetDisplayMode(object, 800, 600, 8) != DD_OK);
	Platform::DDSurfaceDesc mode{};
	Check("its display mode: the one set, 5-6-5", Platform::GetDisplayMode(object, &mode) == DD_OK && mode.Width == 800
		&& mode.Height == 600 && mode.PixelFormat.RGBBitCount == 16 && mode.PixelFormat.RBitMask == 0xF800
		&& mode.PixelFormat.GBitMask == 0x07E0 && mode.PixelFormat.BBitMask == 0x001F);
	int modes = 0;
	Platform::EnumDisplayModes(object, 0, nullptr, &modes, [](Platform::DDSurfaceDesc * desc, void * context) {
		if (desc->PixelFormat.RGBBitCount == 16 && desc->Width > 0) {
			++*static_cast<int *>(context);
		}
		return 1;
	});
	Check("modes listed", modes > 0);
	Platform::DDSurfaceDesc wanted{};
	wanted.Size = 0x6C;
	wanted.Flags = Platform::DDSD_CAPS;
	wanted.Caps = Platform::DDSCAPS_PRIMARYSURFACE;
	Platform::IDirectDrawSurface * screen = nullptr;
	Check("a primary surface the mode's size", object->CreateSurface(&wanted, &screen, nullptr) == DD_OK
		&& screen != nullptr);
	Platform::DDSurfaceDesc desc{};
	screen->GetSurfaceDesc(&desc);
	Check("... 800 x 600, a primary", desc.Width == 800 && desc.Height == 600
		&& (desc.Caps & Platform::DDSCAPS_PRIMARYSURFACE) != 0);
	screen->Release();
	Check("its Release lets go of the object", Platform::ReleaseDirectDraw(object) == 0);
	Library::Clear();
	Check("Library::Clear: DirectDraw back", !P::Gpu_Renderer() && Platform::DirectDrawCreate == stock);
	// A windowed game keeps DirectDraw.
	DSurface::WindowedMode = true;
	Choose(true, "OpenGL", nullptr);
	Check("-WIN: DirectDraw stays", !P::Gpu_Renderer());
	DSurface::WindowedMode = false;
	Library::Clear();
}

Platform::IDirectDrawSurface * Make(Platform::IDirectDraw * object, int width, int height)
{
	Platform::DDSurfaceDesc wanted{};
	wanted.Size = 0x6C;
	wanted.Flags = Platform::DDSD_CAPS | Platform::DDSD_WIDTH | Platform::DDSD_HEIGHT;
	wanted.Width = static_cast<unsigned>(width);
	wanted.Height = static_cast<unsigned>(height);
	wanted.Caps = Platform::DDSCAPS_OFFSCREENPLAIN | Platform::DDSCAPS_SYSTEMMEMORY;
	Platform::IDirectDrawSurface * surface = nullptr;
	object->CreateSurface(&wanted, &surface, nullptr);
	return surface;
}

struct Pixels
{
	std::uint8_t * Base = nullptr;
	int Pitch = 0;
	int Width = 0;
	int Height = 0;
	std::uint16_t & At(int x, int y) { return reinterpret_cast<std::uint16_t *>(Base + y * Pitch)[x]; }
};

Pixels Open(Platform::IDirectDrawSurface * surface)
{
	Platform::DDSurfaceDesc desc{};
	surface->Lock(nullptr, &desc, Platform::DDLOCK_WAIT, nullptr);
	surface->Unlock(nullptr);
	return Pixels{static_cast<std::uint8_t *>(desc.Surface), desc.Pitch, static_cast<int>(desc.Width),
		static_cast<int>(desc.Height)};
}

std::uint16_t Pattern(int x, int y)
{
	return static_cast<std::uint16_t>(x * 31 + y * 977 + 5);
}

void TestSurfaces(char const * label)
{
	Platform::IDirectDraw * const object = P::Make_Soft_DirectDraw(1024, 768);
	Platform::IDirectDrawSurface * const big = Make(object, 1024, 768);
	Platform::IDirectDrawSurface * const small = Make(object, 100, 50);
	Pixels bigPixels = Open(big);
	Pixels smallPixels = Open(small);
	std::string const prefix = std::string(label) + ": ";
	auto check = [&](char const * what, bool ok) { Check((prefix + what).c_str(), ok); };

	Platform::DDSurfaceDesc desc{};
	check("an offscreen surface its own size", big->GetSurfaceDesc(&desc) == DD_OK && desc.Width == 1024
		&& desc.Height == 768 && desc.Pitch >= 2048 && desc.PixelFormat.RGBBitCount == 16);
	Platform::DDRect part{10, 20, 30, 40};
	Platform::DDSurfaceDesc locked{};
	big->Lock(&part, &locked, Platform::DDLOCK_WAIT, nullptr);
	check("a lock of a part: its first pixel", locked.Surface == &bigPixels.At(10, 20));
	big->Unlock(nullptr);

	// A colour fill of the whole surface (shared out: 786,432 pixels).
	Platform::DDBltFX fx{};
	fx.Size = 100;
	fx.FillColor = 0x1234;
	check("a whole fill answers DD_OK", big->Blt(nullptr, nullptr, nullptr, Platform::DDBLT_COLORFILL, &fx) == DD_OK);
	bool all = true;
	for (int y = 0; y < 768; ++y) {
		for (int x = 0; x < 1024; ++x) {
			all = all && bigPixels.At(x, y) == 0x1234;
		}
	}
	check("... every pixel", all);
	// A fill partly off the surface: only the part on it.
	Platform::DDRect off{1000, -5, 1100, 3};
	fx.FillColor = 0xABCD;
	big->Blt(&off, nullptr, nullptr, Platform::DDBLT_COLORFILL, &fx);
	check("a fill clipped to the surface", bigPixels.At(1000, 0) == 0xABCD && bigPixels.At(1023, 2) == 0xABCD
		&& bigPixels.At(999, 0) == 0x1234 && bigPixels.At(1000, 3) == 0x1234);

	// A copy: the small surface's pattern to (200, 300).
	for (int y = 0; y < 50; ++y) {
		for (int x = 0; x < 100; ++x) {
			smallPixels.At(x, y) = Pattern(x, y);
		}
	}
	Platform::DDRect to{200, 300, 300, 350};
	big->Blt(&to, small, nullptr, Platform::DDBLT_WAIT, nullptr);
	bool copied = true;
	for (int y = 0; y < 50; ++y) {
		for (int x = 0; x < 100; ++x) {
			copied = copied && bigPixels.At(200 + x, 300 + y) == Pattern(x, y);
		}
	}
	check("a copy", copied && bigPixels.At(199, 300) == 0x1234 && bigPixels.At(300, 300) == 0x1234);
	// A copy hanging off the target's left: the source moves with it.
	Platform::DDRect left{-10, 0, 90, 50};
	big->Blt(&left, small, nullptr, Platform::DDBLT_WAIT, nullptr);
	check("a copy clipped on the left", bigPixels.At(0, 0) == Pattern(10, 0) && bigPixels.At(89, 49) == Pattern(99, 49));

	// The whole big surface's pattern, then a copy onto itself overlapping
	// (down and right by 3), shared out.
	for (int y = 0; y < 768; ++y) {
		for (int x = 0; x < 1024; ++x) {
			bigPixels.At(x, y) = Pattern(x, y);
		}
	}
	Platform::DDRect from{0, 0, 1000, 700};
	Platform::DDRect onto{3, 3, 1003, 703};
	big->Blt(&onto, big, &from, Platform::DDBLT_WAIT, nullptr);
	bool moved = true;
	for (int y = 3; y < 703; ++y) {
		for (int x = 3; x < 1003; ++x) {
			moved = moved && bigPixels.At(x, y) == Pattern(x - 3, y - 3);
		}
	}
	check("a copy onto itself, overlapping", moved && bigPixels.At(0, 0) == Pattern(0, 0));

	// Stretched: the small surface doubled into 200 x 100.
	Platform::DDRect doubled{0, 0, 200, 100};
	big->Blt(&doubled, small, nullptr, Platform::DDBLT_WAIT, nullptr);
	bool stretched = true;
	for (int y = 0; y < 100; ++y) {
		for (int x = 0; x < 200; ++x) {
			stretched = stretched && bigPixels.At(x, y) == Pattern(x / 2, y / 2);
		}
	}
	check("a stretched copy: each pixel twice each way", stretched);
	// Halved onto itself.
	for (int y = 0; y < 768; ++y) {
		for (int x = 0; x < 1024; ++x) {
			bigPixels.At(x, y) = Pattern(x, y);
		}
	}
	Platform::DDRect whole{0, 0, 1024, 768};
	Platform::DDRect half{0, 0, 512, 384};
	big->Blt(&half, big, &whole, Platform::DDBLT_WAIT, nullptr);
	bool halved = true;
	for (int y = 0; y < 384; ++y) {
		for (int x = 0; x < 512; ++x) {
			halved = halved && bigPixels.At(x, y) == Pattern(x * 2, y * 2);
		}
	}
	check("halved onto itself", halved && bigPixels.At(600, 500) == Pattern(600, 500));

	Platform::DDCaps caps{};
	caps.Size = 0x13C;
	object->GetCaps(&caps, nullptr);
	check("caps: blits, stretched ones and colour fills", (caps.Caps & 0x40) != 0 && (caps.Caps & 0x200) != 0
		&& (caps.Caps & 0x4000000) != 0 && caps.VidMemFree > 0);
	small->Release();
	big->Release();
	delete object;
}

struct Counting
{
	std::vector<std::atomic<int>> * Seen;
};

void Count_Rows(int first, int last, void * context)
{
	auto & seen = *static_cast<Counting *>(context)->Seen;
	for (int i = first; i < last; ++i) {
		++seen[static_cast<std::size_t>(i)];
	}
}

void TestHelpers()
{
	Choose(true, nullptr, "4");
	Check("Threads=4: three helpers", P::Helpers() == 3);
	std::vector<std::atomic<int>> seen(1001);
	Counting counting{&seen};
	for (int round = 0; round < 50; ++round) {
		P::Parallel_Rows(1001, &Count_Rows, &counting);
	}
	bool once = true;
	for (auto const & count : seen) {
		once = once && count == 50;
	}
	Check("each row once a job, 50 jobs", once);
	TestSurfaces("with helpers");
	Choose(true, nullptr, "1");
	Check("Threads=1: none", P::Helpers() == 0);
	Library::Clear();
	Check("Library::Clear: none", P::Helpers() == 0);
	TestSurfaces("alone");
}

} // namespace

int main()
{
	TestSettings();
	TestHelpers();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
