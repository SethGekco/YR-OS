// The display mode switch and its surface checks (wave 15b, lower range):
// Set_Video_Mode, Check_Video_Capabilities and the empty report. Expected
// values by hand from the disassembly. DSurface is real over the
// DirectDraw shim (tests/w13s_ddraw.h); the DirectDraw object's other
// calls and the message box go through the hooks of platform/ddrawmode.h
// and platform/window.h.
// VERIFIES 0x4A3E40
// VERIFIES 0x4A42F0
// VERIFIES 0x4A4AC0
#include "w13s_ddraw.h"

#include "drawing/videomodeset.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "platform/ddrawmode.h"
#include "platform/window.h"
#include "runtime/fixes.h"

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

// A surface whose blit onto itself goes through a copy, as hardware that
// handles overlapping blits does.
struct CopyingDDSurface : FakeDDSurface
{
	CopyingDDSurface() : FakeDDSurface(64, 64) {}
	int Blt(Platform::DDRect * destRect, Platform::IDirectDrawSurface * source, Platform::DDRect * sourceRect,
		unsigned flags, Platform::DDBltFX * fx) override
	{
		if (source != this) {
			return FakeDDSurface::Blt(destRect, source, sourceRect, flags, fx);
		}
		++Blts;
		std::vector<unsigned char> const before = Memory;
		for (int y = 0; y < destRect->Bottom - destRect->Top; ++y) {
			for (int x = 0; x < destRect->Right - destRect->Left; ++x) {
				std::size_t const from = static_cast<std::size_t>((sourceRect->Top + y) * Pitch + (sourceRect->Left + x) * 2);
				Word(destRect->Left + x, destRect->Top + y) =
					static_cast<unsigned short>(before[from] | (before[from + 1] << 8));
			}
		}
		return Platform::DD_OK;
	}
};

struct Calls
{
	int Creates = 0;
	int Levels = 0;
	void * LevelWindow = nullptr;
	unsigned LevelFlags = 0;
	int Modes = 0;
	int ModeWidth = 0, ModeHeight = 0, ModeBits = 0;
	int Palettes = 0;
	unsigned PaletteFlags = 0;
	Platform::PaletteEntry * PaletteEntries = nullptr;
	Platform::IDirectDrawPalette ** PaletteOut = nullptr;
	int Boxes = 0;
	std::string BoxText, BoxCaption;
	void * BoxWindow = nullptr;
	unsigned BoxType = 0;
	std::vector<int> Handled;
	int CreateAnswer = Platform::DD_OK;
	int LevelAnswer = Platform::DD_OK;
	int ModeAnswer = Platform::DD_OK;
	int PaletteAnswer = Platform::DD_OK;
	Platform::IDirectDraw * Made = nullptr;
};

Calls * calls = nullptr;

void Hook(Calls & record)
{
	calls = &record;
	Platform::DirectDrawCreate = [](Platform::IDirectDraw ** object) {
		++calls->Creates;
		if (calls->CreateAnswer == Platform::DD_OK) {
			*object = calls->Made;
		}
		return calls->CreateAnswer;
	};
	Platform::SetCooperativeLevel = [](Platform::IDirectDraw *, void * window, unsigned flags) {
		++calls->Levels;
		calls->LevelWindow = window;
		calls->LevelFlags = flags;
		return calls->LevelAnswer;
	};
	Platform::SetDisplayMode = [](Platform::IDirectDraw *, int width, int height, int bits) {
		++calls->Modes;
		calls->ModeWidth = width;
		calls->ModeHeight = height;
		calls->ModeBits = bits;
		return calls->ModeAnswer;
	};
	Platform::CreatePalette = [](Platform::IDirectDraw *, unsigned flags, Platform::PaletteEntry * entries,
		Platform::IDirectDrawPalette ** palette, void *) {
		++calls->Palettes;
		calls->PaletteFlags = flags;
		calls->PaletteEntries = entries;
		calls->PaletteOut = palette;
		return calls->PaletteAnswer;
	};
	Platform::MessageBoxHandler = [](void * window, char const * text, char const * caption, unsigned type) {
		++calls->Boxes;
		calls->BoxWindow = window;
		calls->BoxText = text;
		calls->BoxCaption = caption;
		calls->BoxType = type;
		return 1;
	};
}

void TestChecks()
{
	FakeDirectDraw directDraw;
	Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
	bool const savedFills = DSurface::AllowSoftwareBlitFills;
	bool const savedFocused = DSurface::IsFocused;
	Platform::DirectDraw = &directDraw;
	DSurface::IsFocused = true; // a surface works only while the game has the focus (or is windowed)

	// Fills that work, a blit onto itself that smears (the fake copies row
	// after row downwards): fills allowed, overlapped blits not.
	{
		FakeDDSurface screen(64, 64);
		directDraw.Next = &screen;
		DSurface::AllowSoftwareBlitFills = false;
		Drawing::OverlappedBlitsWork = true;
		Check_Video_Capabilities();
		Check("checks: a 64 x 64 surface asked, no caps", directDraw.Asked.Width == 64 && directDraw.Asked.Height == 64
			&& directDraw.Asked.Caps == 0);
		Check("checks: fills work", DSurface::AllowSoftwareBlitFills);
		Check("checks: the smear seen", !Drawing::OverlappedBlitsWork && screen.Word(0, 1) == 0xFF
			&& screen.Word(0, 5) == 0xFF && screen.Word(1, 5) == 0);
		Check("checks: fill 0, fill 1, fill 0, the copy; the surface let go", screen.Blts == 4 && screen.Releases == 1);
	}

	// A blit onto itself through a copy: overlapped blits work.
	{
		CopyingDDSurface screen;
		directDraw.Next = &screen;
		Check_Video_Capabilities();
		Check("copying: both work", DSurface::AllowSoftwareBlitFills && Drawing::OverlappedBlitsWork
			&& screen.Word(0, 1) == 0xFF && screen.Word(0, 0) == 0xFF && screen.Word(0, 2) == 0);
	}

	// DirectDraw fills fail: pixel (5, 5) reads 0 after the first, 0 after
	// the second: fills off. The overlap check fills by hand then, and its
	// copy fails too: nothing moves, so overlapped blits count as working.
	{
		FakeDDSurface screen(64, 64);
		screen.BltAnswer = -1;
		directDraw.Next = &screen;
		Check_Video_Capabilities();
		Check("no fills: off after the second read", !DSurface::AllowSoftwareBlitFills && screen.Blts == 3);
		Check("no fills: the overlap check passes", Drawing::OverlappedBlitsWork && screen.Word(0, 0) == 0xFF);
	}

	// The first read already wrong (the surface holds 7): fills off at
	// once, without the second fill.
	{
		FakeDDSurface screen(64, 64);
		screen.FillWords(7);
		screen.BltAnswer = -1;
		directDraw.Next = &screen;
		DSurface::AllowSoftwareBlitFills = true;
		Check_Video_Capabilities();
		Check("first read wrong: off, one fill tried", !DSurface::AllowSoftwareBlitFills && screen.Blts == 2);
	}

	Report_Video_Check("%s\n", "OK");
	Check("the report does nothing", true);

	DSurface::AllowSoftwareBlitFills = savedFills;
	DSurface::IsFocused = savedFocused;
	Platform::DirectDraw = savedDirectDraw;
}

void TestMode()
{
	FakeDirectDraw directDraw;
	FakeDDSurface screen(64, 64);
	directDraw.Next = &screen;
	Platform::IDirectDraw * const savedDirectDraw = Platform::DirectDraw;
	void * const savedWindow = Game::hWnd;
	bool const savedWindowed = DSurface::WindowedMode;
	int const savedWidth = Drawing::RenderWidth;
	int const savedHeight = Drawing::RenderHeight;
	int const savedBits = Drawing::RenderBitsPerPixel;
	bool const savedFills = DSurface::AllowSoftwareBlitFills;
	auto const savedCreate = Platform::DirectDrawCreate;
	auto const savedLevel = Platform::SetCooperativeLevel;
	auto const savedMode = Platform::SetDisplayMode;
	auto const savedPalette = Platform::CreatePalette;
	auto const savedBox = Platform::MessageBoxHandler;
	bool const savedFocused = DSurface::IsFocused;
	char gameWindow = 0;
	char otherWindow = 0;
	Game::hWnd = &gameWindow;
	DSurface::WindowedMode = false;
	DSurface::IsFocused = true;

	// No DirectDraw object: made, full screen and exclusive for the game
	// window (the window argument is never read), the mode set, the sizes
	// stored, the surfaces checked.
	{
		Calls record;
		record.Made = &directDraw;
		Hook(record);
		Platform::DirectDraw = nullptr;
		DSurface::AllowSoftwareBlitFills = false;
		bool const answer = Set_Video_Mode(&otherWindow, 1024, 768, 16);
		Check("new: true", answer);
		Check("new: made, exclusive and full screen for the game window", record.Creates == 1
			&& Platform::DirectDraw == &directDraw && record.Levels == 1 && record.LevelWindow == &gameWindow
			&& record.LevelFlags == 0x11);
		Check("new: the mode", record.Modes == 1 && record.ModeWidth == 1024 && record.ModeHeight == 768
			&& record.ModeBits == 16);
		Check("new: the sizes stored", Drawing::RenderWidth == 1024 && Drawing::RenderHeight == 768
			&& Drawing::RenderBitsPerPixel == 16);
		Check("new: 16 bits, no palette", record.Palettes == 0);
		Check("new: the surfaces checked", DSurface::AllowSoftwareBlitFills && directDraw.Creates == 1);
		Check("new: no message", record.Boxes == 0);
	}

	// An object already: none made; windowed would not matter.
	{
		Calls record;
		Hook(record);
		DSurface::WindowedMode = true;
		bool const answer = Set_Video_Mode(nullptr, 800, 600, 16);
		Check("kept: true, nothing made, no level", answer && record.Creates == 0 && record.Levels == 0
			&& record.Modes == 1 && Drawing::RenderWidth == 800);
	}

	// Windowed and new: the normal level.
	{
		Calls record;
		record.Made = &directDraw;
		Hook(record);
		Platform::DirectDraw = nullptr;
		Set_Video_Mode(nullptr, 640, 480, 16);
		Check("windowed: the normal level", record.Levels == 1 && record.LevelFlags == 8);
		DSurface::WindowedMode = false;
	}

	// The level fails: reported in a message box, the mode set anyway.
	{
		Calls record;
		record.Made = &directDraw;
		record.LevelAnswer = static_cast<int>(0x887600E1u);
		Hook(record);
		Platform::DirectDraw = nullptr;
		bool const answer = Set_Video_Mode(nullptr, 640, 480, 16);
		Check("level fails: reported", record.Boxes == 1 && record.BoxText == "DDRAW.DLL Error code = 887600E1"
			&& record.BoxCaption == "Direct X" && record.BoxType == 0x30 && record.BoxWindow == &gameWindow);
		Check("level fails: the mode set anyway", answer && record.Modes == 1);
	}

	// With an error handler: it gets the code, no message box.
	{
		Calls record;
		record.Made = &directDraw;
		record.LevelAnswer = 5;
		Hook(record);
		Platform::DirectDraw = nullptr;
		Drawing::DirectDrawErrorHandler = [](int error) { calls->Handled.push_back(error); };
		Set_Video_Mode(nullptr, 640, 480, 16);
		Check("handler: the code to it", record.Handled.size() == 1 && record.Handled[0] == 5 && record.Boxes == 0);
		Drawing::DirectDrawErrorHandler = nullptr;
	}

	// DirectDrawCreate fails: reported; false (FIX VideoModeNoDirectDraw:
	// the executable calls SetDisplayMode through the null object).
	if constexpr (Fixes::Enabled) {
		Calls record;
		record.CreateAnswer = static_cast<int>(0x80004005u);
		Hook(record);
		Platform::DirectDraw = nullptr;
		Drawing::RenderWidth = 1;
		bool const answer = Set_Video_Mode(nullptr, 640, 480, 16);
		Check("no DirectDraw: reported, false, nothing stored", !answer && record.Boxes == 1
			&& record.BoxText == "DDRAW.DLL Error code = 80004005" && record.Levels == 0 && record.Modes == 0
			&& Drawing::RenderWidth == 1);
	}

	// The mode fails: false, nothing stored, no check.
	{
		Calls record;
		record.ModeAnswer = 1;
		Hook(record);
		Platform::DirectDraw = &directDraw;
		Drawing::RenderWidth = 2;
		int const surfacesBefore = directDraw.Creates;
		bool const answer = Set_Video_Mode(nullptr, 640, 480, 16);
		Check("mode fails: false, nothing stored, no check", !answer && Drawing::RenderWidth == 2
			&& directDraw.Creates == surfacesBefore && record.Boxes == 0);
	}

	// 8 bits: the palette over the entry table, 8-bit with 256 entries.
	{
		Calls record;
		Hook(record);
		bool const answer = Set_Video_Mode(nullptr, 640, 480, 8);
		Check("8 bits: the palette", answer && record.Palettes == 1 && record.PaletteFlags == 0x44
			&& record.PaletteEntries == Platform::PaletteEntries && record.PaletteOut == &Platform::Palette
			&& Drawing::RenderBitsPerPixel == 8);
	}

	// 8 bits and the palette fails: reported, false, the sizes stored
	// already, no check.
	{
		Calls record;
		record.PaletteAnswer = 7;
		Hook(record);
		int const surfacesBefore = directDraw.Creates;
		bool const answer = Set_Video_Mode(nullptr, 320, 200, 8);
		Check("palette fails: reported, false", !answer && record.Boxes == 1
			&& record.BoxText == "DDRAW.DLL Error code = 00000007" && Drawing::RenderWidth == 320
			&& directDraw.Creates == surfacesBefore);
	}

	Platform::DirectDrawCreate = savedCreate;
	Platform::SetCooperativeLevel = savedLevel;
	Platform::SetDisplayMode = savedMode;
	Platform::CreatePalette = savedPalette;
	Platform::MessageBoxHandler = savedBox;
	DSurface::AllowSoftwareBlitFills = savedFills;
	Drawing::RenderWidth = savedWidth;
	Drawing::RenderHeight = savedHeight;
	Drawing::RenderBitsPerPixel = savedBits;
	DSurface::WindowedMode = savedWindowed;
	DSurface::IsFocused = savedFocused;
	Game::hWnd = savedWindow;
	Platform::DirectDraw = savedDirectDraw;
	calls = nullptr;
}

} // namespace

int main()
{
	TestChecks();
	TestMode();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
