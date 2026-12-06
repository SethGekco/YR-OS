// Screen functions of wave 27, batch b14. Expected values by hand from the
// disassembly; the whitened pixels from a Python model of the disassembly
// (/tmp/w27b14_scratch/whiten.py, its three loops register by register):
// - 0x53B780 ChronoScreenEffect::Whiten(surface): nothing unless Status
//   (0xA9FAB0) is 3; else the surface's width (slot 31), height (slot 32)
//   less TopStripHeight (0x7F5BFC) rows, pitch (slot 29) and Lock(0, 0)
//   (slot 23) in that order; the amount Duration * 255 / FullDuration
//   (0xA9FA98, 0xA9FAA8; idiv) cut to a word; by the colour mode
//   (0x4BBC90): 1 the 5-5-6 words (red at 11, green at 6, blue six bits),
//   2 the 5-6-5 words, any other the 5-5-5 words (bit 15 dropped); each
//   channel c becomes c + ((full - c) * amount >> 8), shifted back and
//   or-ed unmasked (an amount over 256 runs into the next channel), the
//   word stored over the pixel; after each row both cursors skip
//   (pitch - 2 * width) / 2 words, the division toward zero; Unlock (slot
//   24) last, also for no rows.
// - 0x53BAD0 ChronoScreenEffect::Active(): Status != 0.
// - 0x52FFD0 Clear_Hidden_Surface(show): DSurface::Hidden (0x88730C)
//   filled with 0 (slot 6); with `show`, GScreenClass::UpdatePrimarySurface
//   (0x4F4780) of DSurface::Hidden, the whole surface, with the mouse
//   captured (CL 1): seen as the mouse's slot 15 and the 50 ms wait
//   around the copy to the primary surface (tests/w14l_screen_test.cpp
//   pins that function).
// VERIFIES 0x53B780
// VERIFIES 0x53BAD0
// VERIFIES 0x52FFD0
#include "fakes.h"

#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "map/mapclass.h"
#include "sidebar/sidebarclass.h"
#include "platform/sleep.h"
#include "platform/windowops.h"
#include "super/chronoscreeneffect.h"
#include "tactical/tacticalclass.h"
#include "ui/titlepicture.h"
#include "ui/wwmouseclass.h"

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

std::string Log;

// A 16-bit surface over the test's words, its calls logged.
struct Words : Surface
{
	Words(int width, int height, int pitch, unsigned short * words)
		: Surface(width, height), Pitch(pitch), Pixels(words)
	{
	}
	int GetWidth() const override
	{
		Log += "width;";
		return Width;
	}
	int GetHeight() const override
	{
		Log += "height;";
		return Height;
	}
	int GetPitch() const override
	{
		Log += "pitch;";
		return Pitch;
	}
	void * Lock(int x, int y) override
	{
		Log += "lock " + std::to_string(x) + " " + std::to_string(y) + ";";
		return Pixels;
	}
	bool Unlock() override
	{
		Log += "unlock;";
		return true;
	}
	bool Fill(unsigned color) override
	{
		Log += "fill " + std::to_string(color) + ";";
		return true;
	}
	bool CopyFromPart(RectangleStruct const *, Surface * source, RectangleStruct const *, bool, bool) override
	{
		Log += source == Copied ? "copy hidden;" : "copy other;";
		return true;
	}
	int Pitch;
	unsigned short * Pixels;
	Surface * Copied = nullptr;
};

bool Same(unsigned short const * got, std::vector<unsigned short> const & expected)
{
	for (std::size_t i = 0; i < expected.size(); ++i) {
		if (got[i] != expected[i]) {
			std::printf("  word %zu: got 0x%04X, expected 0x%04X\n", i, got[i], expected[i]);
			return false;
		}
	}
	return true;
}

std::vector<unsigned short> const Input{0x0000, 0xFFFF, 0x1234, 0x5555, 0x5555, 0x8000, 0x7FFF, 0xABCD, 0x5555, 0x5555,
	0x5555, 0x5555};

// Three across, three tall less a strip of one: two rows; a pitch of ten
// bytes skips two words after each row.
bool Whitened(int mode, int duration, std::vector<unsigned short> const & expected)
{
	unsigned short words[12];
	for (std::size_t i = 0; i < 12; ++i) {
		words[i] = Input[i];
	}
	Words surface(3, 3, 10, words);
	Drawing::ColorMode = mode;
	ChronoScreenEffect::Duration = duration;
	ChronoScreenEffect::FullDuration = 255;
	Log.clear();
	ChronoScreenEffect::Whiten(&surface);
	bool const calls = Log == "width;height;pitch;lock 0 0;unlock;";
	if (!calls) {
		std::printf("  calls: %s\n", Log.c_str());
	}
	return calls && Same(words, expected);
}

void TestWhiten()
{
	int const savedMode = Drawing::ColorMode;
	int const savedStrip = ChronoScreenEffect::TopStripHeight;
	int const savedStatus = ChronoScreenEffect::Status;
	ChronoScreenEffect::TopStripHeight = 1;

	// Not the whitening phase: nothing asked, nothing changed.
	for (int status : {0, 1, 2, 4, -1}) {
		ChronoScreenEffect::Status = status;
		unsigned short words[12];
		for (std::size_t i = 0; i < 12; ++i) {
			words[i] = Input[i];
		}
		Words surface(3, 3, 10, words);
		Log.clear();
		ChronoScreenEffect::Whiten(&surface);
		Check("whiten: another phase, nothing", Log.empty() && Same(words, Input));
	}

	ChronoScreenEffect::Status = 3;
	Check("whiten: 5-5-5, half", Whitened(0, 128, {0x3DEF, 0x7FFF, 0x4719, 0x5555, 0x5555, 0x3DEF, 0x7FFF, 0x53D6,
		0x5555, 0x5555, 0x5555, 0x5555}));
	Check("whiten: 5-5-5, double (channels run over)", Whitened(0, 510, {0xF7BD, 0x7FFF, 0xE5A9, 0x5555, 0x5555, 0xF7BD,
		0x7FFF, 0xCFF0, 0x5555, 0x5555, 0x5555, 0x5555}));
	Check("whiten: mode 3 is 5-5-5", Whitened(3, 128, {0x3DEF, 0x7FFF, 0x4719, 0x5555, 0x5555, 0x3DEF, 0x7FFF, 0x53D6,
		0x5555, 0x5555, 0x5555, 0x5555}));
	Check("whiten: mode 1, 5-5-6, half", Whitened(1, 128, {0x7BDF, 0xFFFF, 0x84F9, 0x5555, 0x5555, 0xBBDF, 0xBFFF, 0xD5E6,
		0x5555, 0x5555, 0x5555, 0x5555}));
	Check("whiten: mode 1, double", Whitened(1, 510, {0xEF7D, 0xFFFF, 0xDD49, 0x5555, 0x5555, 0x6F7D, 0x77FF, 0x4BF0,
		0x5555, 0x5555, 0x5555, 0x5555}));
	Check("whiten: mode 2, 5-6-5, half", Whitened(2, 128, {0x7BEF, 0xFFFF, 0x8519, 0x5555, 0x5555, 0xBBEF, 0xBFFF, 0xD5D6,
		0x5555, 0x5555, 0x5555, 0x5555}));
	Check("whiten: mode 2, double", Whitened(2, 510, {0xEFBD, 0xFFFF, 0xDDA9, 0x5555, 0x5555, 0x6FBD, 0x77FF, 0x4BF0,
		0x5555, 0x5555, 0x5555, 0x5555}));
	// Nothing left: the amount 0.
	Check("whiten: amount 0, unchanged", Whitened(2, 0, Input));

	// A pitch one byte short of the row: (1 - 4) / 2 is -1 toward zero,
	// so the second row starts on the first row's last pixel, whitened
	// twice.
	{
		unsigned short words[4] = {0x0000, 0x1234, 0x7FFF, 0x5555};
		Words surface(2, 2, 1, words);
		ChronoScreenEffect::TopStripHeight = 0;
		Drawing::ColorMode = 0;
		ChronoScreenEffect::Duration = 128;
		Log.clear();
		ChronoScreenEffect::Whiten(&surface);
		Check("whiten: a short pitch steps back one word", Same(words, {0x3DEF, 0x637C, 0x7FFF, 0x5555}));
		ChronoScreenEffect::TopStripHeight = 1;
	}

	// No rows (the height no more than the strip): locked and unlocked,
	// nothing written.
	{
		unsigned short words[12];
		for (std::size_t i = 0; i < 12; ++i) {
			words[i] = Input[i];
		}
		Words surface(3, 1, 10, words);
		Log.clear();
		ChronoScreenEffect::Whiten(&surface);
		Check("whiten: no rows, locked and unlocked", Log == "width;height;pitch;lock 0 0;unlock;" && Same(words, Input));
	}

	ChronoScreenEffect::Status = savedStatus;
	ChronoScreenEffect::TopStripHeight = savedStrip;
	Drawing::ColorMode = savedMode;
}

void TestActive()
{
	int const saved = ChronoScreenEffect::Status;
	ChronoScreenEffect::Status = 0;
	Check("active: 0, no", !ChronoScreenEffect::Active());
	for (int status : {1, 2, 3, -1, 0x100}) {
		ChronoScreenEffect::Status = status;
		Check("active: not 0, yes", ChronoScreenEffect::Active());
	}
	ChronoScreenEffect::Status = saved;
}

// --- 0x52FFD0 ---------------------------------------------------------------

struct Mouse : WWMouseClass
{
	void func_3C(Surface * surface, bool unknown) override
	{
		Log += surface == DSurface::Hidden ? "mouse hidden" : "mouse other";
		Log += unknown ? " 1;" : " 0;";
	}
};

int ClientRect(void *, LTRBStruct * rect)
{
	*rect = LTRBStruct{0, 0, 640, 400};
	return 1;
}

int ClientToScreen(void *, Point2D *)
{
	return 1;
}

void RecordSleep(unsigned milliseconds)
{
	Log += "sleep " + std::to_string(milliseconds) + ";";
}

void TestClearHidden()
{
	unsigned short none[1] = {};
	Words hidden(640, 400, 1280, none);
	Words primary(800, 600, 1600, none);
	primary.Copied = &hidden;
	Surface * const savedHidden = DSurface::Hidden;
	Surface * const savedPrimary = DSurface::Primary;
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	DSurface::Hidden = &hidden;
	DSurface::Primary = &primary;
	Mouse mouse;
	WWMouseClass::Instance = &mouse;
	Platform::ClientRectHandler = ClientRect;
	Platform::ClientToScreenHandler = ClientToScreen;
	Platform::SleepHandler = RecordSleep;
	GameOptionsClass::Instance.SidebarMode = true;
	Unsorted::ArmageddonMode = false;
	MapClass::Instance.ScreenShakeX = 0;
	MapClass::Instance.ScreenShakeY = 0;
	TacticalClass * const savedTactical = TacticalClass::Instance;
	TacticalClass::Instance = nullptr;
	Unsorted::TacticalActive = false;
	Unsorted::WSDialogCount = 0;

	Log.clear();
	Clear_Hidden_Surface(false);
	Check("clear hidden: filled black, not shown", Log == "fill 0;");

	Log.clear();
	Clear_Hidden_Surface(true);
	// UpdatePrimarySurface asks the surface's size (no rectangle given).
	Check("clear hidden, shown: filled, then shown with the mouse captured",
		Log == "fill 0;height;width;mouse hidden 0;copy hidden;sleep 50;");
	if (Log != "fill 0;height;width;mouse hidden 0;copy hidden;sleep 50;") {
		std::printf("  calls: %s\n", Log.c_str());
	}

	Platform::ClientRectHandler = nullptr;
	Platform::ClientToScreenHandler = nullptr;
	Platform::SleepHandler = nullptr;
	TacticalClass::Instance = savedTactical;
	WWMouseClass::Instance = savedMouse;
	DSurface::Hidden = savedHidden;
	DSurface::Primary = savedPrimary;
}

} // namespace

int main()
{
	TestWhiten();
	TestActive();
	TestClearHidden();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
