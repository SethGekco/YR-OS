// The primary surface (wave 17a): DSurface::Create_Primary and the two
// DirectDraw helpers it calls, the hardware's capabilities as bits and the
// report of a DirectDraw answer. A fake DirectDraw object, clipper and
// surfaces (tests/w13s_ddraw.h's surface, with the attached back buffer
// added) record what is asked. Expected values by hand from the
// disassembly (the translucency masks by hand from the shifts: 5-6-5 gives
// 0x7BEF, 0x39E7 and 0x18E3; 5-5-5 0x3DEF, 0x1CE7 and 0x0C63).
// VERIFIES 0x4BA770
// VERIFIES 0x4A3DD0
// VERIFIES 0x4A4620
#include "drawing/drawing.h"
#include "drawing/videomodeset.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "platform/ddraw.h"
#include "platform/ddrawpalette.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "w13s_ddraw.h"

#include <cstdio>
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

// A surface that hands out an attached back buffer.
struct ChainSurface : FakeDDSurface
{
	using FakeDDSurface::FakeDDSurface;

	int GetAttachedSurface(Platform::DDSCaps * caps, Platform::IDirectDrawSurface ** attached) override
	{
		++Attaches;
		AskedCaps = caps->Caps;
		if (AttachAnswer != Platform::DD_OK) {
			return AttachAnswer;
		}
		*attached = Back;
		return Platform::DD_OK;
	}

	Platform::IDirectDrawSurface * Back = nullptr;
	int AttachAnswer = Platform::DD_OK;
	int Attaches = 0;
	unsigned AskedCaps = 0;
};

struct Clip : Platform::IDirectDrawClipper
{
	unsigned Release() override
	{
		++Releases;
		return 0;
	}
	int SetHWnd(unsigned flags, void * window) override
	{
		++HWnds;
		Flags = flags;
		Window = window;
		return HWndAnswer;
	}
	int Releases = 0;
	int HWnds = 0;
	unsigned Flags = 99;
	void * Window = nullptr;
	int HWndAnswer = Platform::DD_OK;
};

struct Draw : Platform::IDirectDraw
{
	int CreateClipper(unsigned flags, Platform::IDirectDrawClipper ** clipper, void * outer) override
	{
		++Clippers;
		ClipperFlags = flags;
		ClipperOuter = outer;
		if (ClipperAnswer != Platform::DD_OK) {
			return ClipperAnswer;
		}
		*clipper = &TheClipper;
		return Platform::DD_OK;
	}
	int CreateSurface(Platform::DDSurfaceDesc * desc, Platform::IDirectDrawSurface ** surface, void * outer) override
	{
		++Creates;
		Asked = *desc;
		SurfaceOuter = outer;
		*surface = CreateAnswer == Platform::DD_OK ? Next : nullptr;
		return CreateAnswer;
	}
	int GetCaps(Platform::DDCaps * driverCaps, Platform::DDCaps * helCaps) override
	{
		++CapsCalls;
		CapsSize = driverCaps->Size;
		HelGiven = helCaps != nullptr;
		if (CapsAnswer != Platform::DD_OK) {
			return CapsAnswer;
		}
		driverCaps->Caps = HardwareCaps;
		return Platform::DD_OK;
	}

	Clip TheClipper;
	Platform::IDirectDrawSurface * Next = nullptr;
	Platform::DDSurfaceDesc Asked;
	int CreateAnswer = Platform::DD_OK;
	int ClipperAnswer = Platform::DD_OK;
	int CapsAnswer = Platform::DD_OK;
	unsigned HardwareCaps = 0;
	int Creates = 0;
	int Clippers = 0;
	int CapsCalls = 0;
	unsigned CapsSize = 0;
	bool HelGiven = true;
	unsigned ClipperFlags = 99;
	void * ClipperOuter = reinterpret_cast<void *>(1);
	void * SurfaceOuter = reinterpret_cast<void *>(1);
};

struct Box
{
	void * Window = nullptr;
	std::string Text;
	std::string Caption;
	unsigned Type = 99;
};

std::vector<Box> Boxes;
std::vector<int> Handled;
char GameWindow = 0;
char ActiveWindow = 0;

int RecordBox(void * window, char const * text, char const * caption, unsigned type)
{
	Boxes.push_back(Box{window, text, caption, type});
	return 1;
}

void Reset()
{
	Boxes.clear();
	Handled.clear();
	Drawing::DirectDrawErrorHandler = nullptr;
	Platform::Clipper = nullptr;
	Platform::PaletteSurface = nullptr;
	DSurface::AllowSoftwareBlitFills = true;
	Game::CanStretchBlit = false;
	Drawing::ColorMode = -1;
	Drawing::RedShiftLeft = Drawing::RedShiftRight = 99;
	Drawing::GreenShiftLeft = Drawing::GreenShiftRight = 99;
	Drawing::BlueShiftLeft = Drawing::BlueShiftRight = 99;
	Drawing::HalfbrightMask = Drawing::QuarterbrightMask = Drawing::EighthbrightMask = 0x5555;
}

// A 16-bit surface with the masks given.
void Masks(FakeDDSurface & surface, unsigned red, unsigned green, unsigned blue)
{
	surface.RedMask = red;
	surface.GreenMask = green;
	surface.BlueMask = blue;
}

void TestCaps()
{
	Reset();
	Platform::DirectDraw = nullptr;
	Check("caps: no DirectDraw, 0", Video_Hardware_Caps() == 0 && Boxes.empty());

	Draw draw;
	Platform::DirectDraw = &draw;
	draw.HardwareCaps = 0;
	Check("caps: none", Video_Hardware_Caps() == 0 && draw.CapsCalls == 1 && draw.CapsSize == 0x13C && !draw.HelGiven);
	draw.HardwareCaps = 0xFFFFFFFFu;
	Check("caps: all seven", Video_Hardware_Caps() == 0x7F);
	unsigned const bits[7] = {0x40, 0x80, 0x10000, 0x8000000, 0x4000000, 0x2000000, 0x200};
	bool each = true;
	for (int i = 0; i < 7; ++i) {
		draw.HardwareCaps = bits[i];
		each = each && Video_Hardware_Caps() == (1 << i);
	}
	Check("caps: each bit", each);
	draw.HardwareCaps = ~(0x40u | 0x80u | 0x10000u | 0x8000000u | 0x4000000u | 0x2000000u | 0x200u);
	Check("caps: the other bits give nothing", Video_Hardware_Caps() == 0);

	// A failure: the box, then the handler.
	draw.CapsAnswer = static_cast<int>(0x80004005u);
	draw.HardwareCaps = 0xFFFFFFFFu;
	Check("caps: failed, 0", Video_Hardware_Caps() == 0);
	Check("caps: failed, the box", Boxes.size() == 1 && Boxes[0].Window == &GameWindow
		&& Boxes[0].Text == "DDRAW.DLL Error code = 80004005" && Boxes[0].Caption == "Direct X" && Boxes[0].Type == 0x30);
	Drawing::DirectDrawErrorHandler = [](int error) { Handled.push_back(error); };
	Check("caps: failed with a handler, 0", Video_Hardware_Caps() == 0);
	Check("caps: the handler instead of the box", Boxes.size() == 1 && Handled.size() == 1
		&& Handled[0] == static_cast<int>(0x80004005u));
	Platform::DirectDraw = nullptr;
}

void TestReport()
{
	Reset();
	Report_DirectDraw_Result(Platform::DD_OK, false);
	Check("report: OK, quiet", Boxes.empty());
	Report_DirectDraw_Result(Platform::DD_OK, true);
	Check("report: OK, the note", Boxes.size() == 1 && Boxes[0].Window == &GameWindow
		&& Boxes[0].Text == "Direct Draw operation processed without error" && Boxes[0].Caption == "Note"
		&& Boxes[0].Type == 0);
	Report_DirectDraw_Result(Platform::DDERR_SURFACELOST, false);
	Check("report: an error, the box", Boxes.size() == 2 && Boxes[1].Text == "DDRAW.DLL Error code = 887601C2"
		&& Boxes[1].Caption == "Direct X" && Boxes[1].Type == 0x30);
	Drawing::DirectDrawErrorHandler = [](int error) { Handled.push_back(error); };
	Report_DirectDraw_Result(Platform::DDERR_SURFACELOST, true);
	Check("report: an error, the handler", Boxes.size() == 2 && Handled.size() == 1
		&& Handled[0] == Platform::DDERR_SURFACELOST);
	Report_DirectDraw_Result(Platform::DD_OK, true);
	Check("report: OK with a handler, still the note", Boxes.size() == 3 && Boxes[2].Caption == "Note"
		&& Handled.size() == 1);
}

// Without a DirectDraw object the executable calls CreateSurface through
// null (a fault): only FIX PrimaryNoDirectDraw answers null.
void TestNoDirectDraw()
{
	if constexpr (Fixes::Enabled) {
		// FIX PrimaryNoDirectDraw
		Reset();
		Platform::DirectDraw = nullptr;
		DSurface * back = reinterpret_cast<DSurface *>(1);
		Check("no DirectDraw: null", DSurface::Create_Primary(&back) == nullptr);
		Check("no DirectDraw: nothing more", back == reinterpret_cast<DSurface *>(1) && Boxes.empty()
			&& !Game::CanStretchBlit && !DSurface::AllowSoftwareBlitFills);
	}
}

void TestCreateFails()
{
	Reset();
	Draw draw;
	Platform::DirectDraw = &draw;
	draw.HardwareCaps = 0x200 | 0x4000000; // stretch, colour fill
	draw.CreateAnswer = Platform::DDERR_SURFACELOST;
	Check("fails: null", DSurface::Create_Primary(nullptr) == nullptr);
	Check("fails: the primary asked for", draw.Creates == 1 && draw.Asked.Size == 0x6C && draw.Asked.Flags == 1
		&& draw.Asked.Caps == 0x200 && draw.Asked.BackBufferCount == 0 && draw.SurfaceOuter == nullptr);
	Check("fails: reported", Boxes.size() == 1 && Boxes[0].Text == "DDRAW.DLL Error code = 887601C2");
	Check("fails: the capabilities taken first", Game::CanStretchBlit && DSurface::AllowSoftwareBlitFills);
	Check("fails: nothing else", draw.Clippers == 0 && Platform::PaletteSurface == nullptr
		&& Drawing::ColorMode == -1);

	// A chain asked for, with the handler.
	Drawing::DirectDrawErrorHandler = [](int error) { Handled.push_back(error); };
	DSurface * back = reinterpret_cast<DSurface *>(1);
	draw.HardwareCaps = 0;
	Check("fails, chain: null", DSurface::Create_Primary(&back) == nullptr);
	Check("fails, chain: a flipping chain of one back buffer", draw.Asked.Flags == 0x21 && draw.Asked.Caps == 0x218
		&& draw.Asked.BackBufferCount == 1);
	Check("fails, chain: the handler, the back buffer left", Handled.size() == 1 && Boxes.size() == 1
		&& back == reinterpret_cast<DSurface *>(1));
	Check("fails, chain: no stretching, no hardware fills", !Game::CanStretchBlit && !DSurface::AllowSoftwareBlitFills);
	Platform::DirectDraw = nullptr;
}

void Test565()
{
	Reset();
	Draw draw;
	Platform::DirectDraw = &draw;
	draw.HardwareCaps = 0x200 | 0x4000000;
	ChainSurface primary(800, 600, 0, 16, 0x4000 | 0x200);
	Masks(primary, 0xF800, 0x07E0, 0x001F);
	draw.Next = &primary;
	Platform::ActiveWindowHandler = [] { return static_cast<void *>(&ActiveWindow); };

	DSurface * const made = DSurface::Create_Primary(nullptr);
	Check("565: made", made != nullptr && made->VideoSurfacePtr == &primary);
	if (made == nullptr) {
		return;
	}
	Check("565: no chain, no attached surface asked", draw.Asked.Flags == 1 && draw.Asked.Caps == 0x200
		&& primary.Attaches == 0);
	Check("565: the description read again", primary.DescCalls == 1 && made->VideoSurfaceDescription->Size == 0x6C
		&& made->VideoSurfaceDescription->Width == 800);
	Check("565: the surface", made->Width == 800 && made->Height == 600 && made->BytesPerPixel == 2
		&& made->IsAllocated && made->IsInVideoRam);
	Check("565: noted for the palette", Platform::PaletteSurface == &primary);
	Check("565: the clipper, on the active window, given to the surface", draw.Clippers == 1 && draw.ClipperFlags == 0
		&& draw.ClipperOuter == nullptr && Platform::Clipper == &draw.TheClipper && draw.TheClipper.HWnds == 1
		&& draw.TheClipper.Flags == 0 && draw.TheClipper.Window == &ActiveWindow && primary.SetClippers == 1
		&& primary.LastClipper == &draw.TheClipper);
	Check("565: the pixel format copied", Platform::PrimaryPixelFormat.RGBBitCount == 16
		&& Platform::PrimaryPixelFormat.RBitMask == 0xF800 && Platform::PrimaryPixelFormat.GBitMask == 0x07E0
		&& Platform::PrimaryPixelFormat.BBitMask == 0x001F);
	Check("565: the shifts", Drawing::RedShiftLeft == 11 && Drawing::RedShiftRight == 3 && Drawing::GreenShiftLeft == 5
		&& Drawing::GreenShiftRight == 2 && Drawing::BlueShiftLeft == 0 && Drawing::BlueShiftRight == 3);
	Check("565: the masks", Drawing::HalfbrightMask == 0x7BEF && Drawing::QuarterbrightMask == 0x39E7
		&& Drawing::EighthbrightMask == 0x18E3);
	Check("565: colour mode 2", Drawing::ColorMode == 2);
	Check("565: no box", Boxes.empty());

	// Deleted, the primary lets go of the clipper.
	delete made;
	Check("565: deleted, the clipper dropped", primary.LastClipper == nullptr && draw.TheClipper.Releases == 1
		&& Platform::Clipper == nullptr && primary.Releases == 1);
	Platform::DirectDraw = nullptr;
}

// The masks given: the colour mode, the left and right shifts of red,
// green and blue.
struct Format
{
	unsigned Red, Green, Blue;
	int Mode;
	int Shifts[6];
};

void TestFormats()
{
	Format const formats[] = {
		{0x7C00, 0x03E0, 0x001F, 0, {10, 3, 5, 3, 0, 3}},  // 5-5-5
		{0xF800, 0x07C0, 0x003F, 1, {11, 3, 6, 3, 0, 2}},  // blue of 6 bits
		{0x1F800, 0x03E0, 0x001F, 1, {11, 2, 5, 3, 0, 3}}, // red of 6 bits
		{0x001F, 0x07E0, 0xF800, -1, {0, 3, 5, 2, 11, 3}}, // red and blue swapped
		{0xF800, 0x03E0, 0x001F, -1, {11, 3, 5, 3, 0, 3}}, // 5-5-5 with red at 11
		{0x7C00, 0x07E0, 0x001F, -1, {10, 3, 5, 2, 0, 3}}, // red at 10, green of 6 bits
		{0, 0, 0, -1, {16, 8, 16, 8, 16, 8}},             // no masks
	};
	int index = 0;
	for (Format const & format : formats) {
		Reset();
		Draw draw;
		Platform::DirectDraw = &draw;
		FakeDDSurface primary(4, 4);
		Masks(primary, format.Red, format.Green, format.Blue);
		draw.Next = &primary;
		DSurface * const made = DSurface::Create_Primary(nullptr);
		std::string const name = "format " + std::to_string(index);
		Check((name + ": made").c_str(), made != nullptr);
		Check((name + ": the mode").c_str(), Drawing::ColorMode == format.Mode);
		Check((name + ": the shifts").c_str(), Drawing::RedShiftLeft == format.Shifts[0]
			&& Drawing::RedShiftRight == format.Shifts[1] && Drawing::GreenShiftLeft == format.Shifts[2]
			&& Drawing::GreenShiftRight == format.Shifts[3] && Drawing::BlueShiftLeft == format.Shifts[4]
			&& Drawing::BlueShiftRight == format.Shifts[5]);
		if (index == 0) {
			Check("555: the masks", Drawing::HalfbrightMask == 0x3DEF && Drawing::QuarterbrightMask == 0x1CE7
				&& Drawing::EighthbrightMask == 0x0C63);
		}
		if (index == 6) {
			Check("no masks: the masks 0", Drawing::HalfbrightMask == 0 && Drawing::QuarterbrightMask == 0
				&& Drawing::EighthbrightMask == 0);
		}
		delete made;
		Platform::DirectDraw = nullptr;
		++index;
	}
}

void TestChain()
{
	Reset();
	Draw draw;
	Platform::DirectDraw = &draw;
	ChainSurface primary(640, 480);
	FakeDDSurface back(640, 480, 0, 16, 0x4000);
	primary.Back = &back;
	draw.Next = &primary;
	DSurface * backBuffer = nullptr;
	DSurface * const made = DSurface::Create_Primary(&backBuffer);
	Check("chain: made", made != nullptr);
	Check("chain: the back buffer asked for", primary.Attaches == 1 && primary.AskedCaps == 4);
	Check("chain: a DSurface around it", backBuffer != nullptr && backBuffer != made
		&& backBuffer->VideoSurfacePtr == &back && backBuffer->Width == 640 && backBuffer->Height == 480
		&& backBuffer->IsInVideoRam && !backBuffer->IsAllocated);
	delete backBuffer;
	delete made;

	// GetAttachedSurface fails: the back buffer is left.
	ChainSurface lonely(32, 32);
	lonely.AttachAnswer = Platform::DDERR_SURFACELOST;
	draw.Next = &lonely;
	DSurface * untouched = reinterpret_cast<DSurface *>(1);
	DSurface * const second = DSurface::Create_Primary(&untouched);
	Check("chain, no back buffer: made", second != nullptr && lonely.Attaches == 1);
	Check("chain, no back buffer: left alone, no box", untouched == reinterpret_cast<DSurface *>(1) && Boxes.empty());
	delete second;
	Platform::DirectDraw = nullptr;
}

void TestClipperAndDescription()
{
	// SetHWnd fails: the clipper is kept but not given to the surface.
	Reset();
	Draw draw;
	Platform::DirectDraw = &draw;
	FakeDDSurface primary(16, 16);
	draw.Next = &primary;
	draw.TheClipper.HWndAnswer = Platform::DDERR_SURFACELOST;
	DSurface * made = DSurface::Create_Primary(nullptr);
	Check("SetHWnd fails: made, no SetClipper", made != nullptr && draw.TheClipper.HWnds == 1 && primary.SetClippers == 0
		&& Platform::Clipper == &draw.TheClipper);
	delete made;
	Check("SetHWnd fails: the clipper dropped with the primary", draw.TheClipper.Releases == 1
		&& Platform::Clipper == nullptr && primary.SetClippers == 1 && primary.LastClipper == nullptr);

	// CreateClipper fails: no SetHWnd.
	Reset();
	Draw second;
	Platform::DirectDraw = &second;
	FakeDDSurface other(16, 16);
	second.Next = &other;
	second.ClipperAnswer = Platform::DDERR_SURFACELOST;
	made = DSurface::Create_Primary(nullptr);
	Check("CreateClipper fails: made, nothing more", made != nullptr && second.Clippers == 1
		&& second.TheClipper.HWnds == 0 && other.SetClippers == 0 && Platform::Clipper == nullptr && Boxes.empty());
	delete made;

	// GetSurfaceDesc fails: the zeroed description is taken (no bytes per
	// pixel, no size), the shifts left.
	Reset();
	Draw third;
	Platform::DirectDraw = &third;
	FakeDDSurface blind(16, 16);
	Masks(blind, 0xF800, 0x07E0, 0x001F);
	blind.DescAnswer = Platform::DDERR_SURFACELOST;
	third.Next = &blind;
	made = DSurface::Create_Primary(nullptr);
	Check("no description: made anyway", made != nullptr && made->IsAllocated && made->Width == 0 && made->Height == 0
		&& made->BytesPerPixel == 0 && !made->IsInVideoRam && Platform::PaletteSurface == &blind);
	Check("no description: no shifts, no mode", Drawing::RedShiftLeft == 99 && Drawing::ColorMode == -1
		&& Drawing::HalfbrightMask == 0x5555 && Platform::PrimaryPixelFormat.RBitMask == 0);
	delete made;

	// Four bytes per pixel: the format copied, no shifts.
	Reset();
	Draw fourth;
	Platform::DirectDraw = &fourth;
	FakeDDSurface deep(16, 16, 0, 32);
	Masks(deep, 0xFF0000, 0xFF00, 0xFF);
	fourth.Next = &deep;
	made = DSurface::Create_Primary(nullptr);
	Check("32 bits: made", made != nullptr && made->BytesPerPixel == 4);
	Check("32 bits: the format copied, no shifts", Platform::PrimaryPixelFormat.RBitMask == 0xFF0000
		&& Platform::PrimaryPixelFormat.RGBBitCount == 32 && Drawing::RedShiftLeft == 99 && Drawing::ColorMode == -1);
	delete made;
	Platform::DirectDraw = nullptr;
}

} // namespace

int main()
{
	Game::hWnd = &GameWindow;
	Platform::MessageBoxHandler = RecordBox;
	TestCaps();
	TestReport();
	TestNoDirectDraw();
	TestCreateFails();
	Test565();
	TestFormats();
	TestChain();
	TestClipperAndDescription();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w17a_createprimary: all passed\n");
	return 0;
}
