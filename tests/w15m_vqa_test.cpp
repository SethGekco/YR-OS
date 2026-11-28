// The VQA movie library's converted functions (movie/vqalibrary.h) and the
// game's VQA movie (movie/vqaclass.h), wave 15b, middle range. The
// library's open, close, play and seek are converted since wave 16b: the
// seeks and the movie's open, pause and close run on real movies (built
// by tests/w16m_vqafixture.h), with the movie's real clock and sound
// handler (the lower range's 0x4116A0 and 0x411820, converted by it in
// wave 17b; the seams closed in the same wave). Expected values by hand
// from the disassembly (the
// sums are worked in the comments); the colour table entries by hand from
// the shifts of 0x748220's jump table.
#include "game/gameoptionsclass.h"
#include "mix/mixfileclass.h"
#include "movie/binkplayer.h"
#include "movie/moviesubtitles.h"
#include "audio/vqasound.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "runtime/crc.h"
#include "runtime/fixes.h"
#include "platform/time.h"
#include "runtime/tickclock.h"

#include "w16m_vqafixture.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

// --- 0x7BE640, 0x7BE660, 0x7C3230 ---------------------------------------------

void TestDefaultConfig()
{
	VQAConfig config;
	std::memset(static_cast<void *>(&config), 0xCD, sizeof(config));
	VQA::DefaultConfig(&config);
	// The 34 ints at 0x84E738: 0 x8, -1 x6, 0 x3, 1, 6, 3, 0, 0, -1, 0x800,
	// -1, 0x7FFF7FFF, 0, 0, -1, 0 x5.
	Check("default: the handlers null", config.StreamHandler == nullptr && config.MemoryHandler == nullptr
		&& config.EventHandler == nullptr && config.Unknown0C == 0 && config.Timer == nullptr && config.Unknown14 == 0
		&& config.SoundHandler == nullptr && config.Unknown1C == nullptr);
	Check("default: six -1s", config.Unknown20 == -1 && config.Unknown24 == -1 && config.Unknown28 == -1
		&& config.Unknown2C == -1 && config.Unknown30 == -1 && config.Unknown34 == -1);
	Check("default: the middle", config.TimerRate == 0 && config.Unknown3C == 0 && config.DrawFlags == 0
		&& config.OptionFlags == 1 && config.Unknown48 == 6 && config.Unknown4C == 3 && config.Unknown50 == 0
		&& config.Unknown54 == 0 && config.Unknown58 == -1 && config.Unknown5C == 0x800 && config.Unknown60 == -1);
	Check("default: the end", config.Volume == 0x7FFF7FFF && config.Unknown68 == 0 && config.UserData == nullptr
		&& config.Unknown70 == -1 && config.Unknown74 == 0 && config.Unknown78 == 0 && config.Unknown7C == 0
		&& config.Unknown80 == 0 && config.SoundLatency == 0);
}

void Drawer(void const *, void const *, void *, int, int, int) {}

void TestClearMarkAndDrawers()
{
	VQAHandle handle;
	handle.Mark6D0 = 5;
	VQA::ClearMark(&handle);
	Check("mark: -1", handle.Mark6D0 == -1);
	Check("drawers: -1", VQA::SetDrawers(&handle, &Drawer, nullptr) == -1);
	Check("drawers: the first kept, the null one the no-op", handle.Drawer1 == &Drawer && handle.Drawer2 == &VQA::NoDrawer);
	VQA::SetDrawers(&handle, nullptr, &Drawer);
	Check("drawers: the other way", handle.Drawer1 == &VQA::NoDrawer && handle.Drawer2 == &Drawer);
}

// --- 0x7C3270 -------------------------------------------------------------------

VQAHandle Picture(unsigned flags)
{
	VQAHandle handle;
	handle.ImageWidth = 100;
	handle.ImageHeight = 50;
	handle.X = 10;
	handle.Y = 6;
	handle.Config.DrawFlags = flags;
	return handle;
}

void TestSetDrawBuffer()
{
	char buffer[4];
	{
		// The image's own size, centered: (100 - 100) >> 1 = 0.
		VQAHandle handle = Picture(0);
		handle.Flags = 0x1;
		Check("draw: accepted", VQA::SetDrawBuffer(&handle, buffer, 0, 0, -1, -1) == -1);
		Check("draw: the image's size, at 0", handle.DrawWidth == 100 && handle.DrawHeight == 50 && handle.DrawX == 0
			&& handle.DrawY == 0 && handle.DrawOffset == 0);
		Check("draw: the buffer twice, flag 0x10", handle.DrawBuffer == buffer && handle.Buffer == buffer
			&& handle.Flags == 0x11);
	}
	{
		// 640 x 400: (640 - 100) >> 1 = 270, (400 - 50) >> 1 = 175; offset
		// 175 * 640 + 270 = 112270.
		VQAHandle handle = Picture(0);
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, -1, -1);
		Check("draw: centered", handle.DrawX == 270 && handle.DrawY == 175 && handle.DrawOffset == 112270);
		Check("draw: no buffer, none kept", handle.DrawBuffer == nullptr && handle.Buffer == nullptr);
		// Two bytes a pixel: 350 * 640 + 540 = 224540; the place itself not
		// doubled.
		handle.HeaderColorMode = 1;
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, -1, -1);
		Check("draw: 16-bit offset", handle.DrawX == 270 && handle.DrawOffset == 224540);
		handle.HeaderColorMode = 4;
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, -1, -1);
		Check("draw: mode 4 the same", handle.DrawOffset == 224540);
	}
	{
		// The header's place (flag 8), halved with flag 0x40.
		VQAHandle handle = Picture(0x8);
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, -1, -1);
		Check("draw: the header's place", handle.DrawX == 10 && handle.DrawY == 6 && handle.DrawOffset == 6 * 640 + 10);
		handle.Config.DrawFlags = 0x48;
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, -1, -1);
		Check("draw: the header's place halved", handle.DrawX == 5 && handle.DrawY == 3);
	}
	{
		// Flag 0x40 alone: (640 - 50) >> 1 = 295, (400 - 25) >> 1 = 187.
		VQAHandle handle = Picture(0x40);
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, -1, -1);
		Check("draw: centered at half size", handle.DrawX == 295 && handle.DrawY == 187);
		// A place given is halved toward zero: 30 -> 15, -7 -> -3, which
		// is refused; the place is kept anyway, the sizes are not.
		handle.DrawWidth = 1;
		Check("draw: refused", VQA::SetDrawBuffer(&handle, buffer, 640, 400, 30, -7) == -0x18);
		Check("draw: the refused place kept, nothing else", handle.DrawX == 15 && handle.DrawY == -3
			&& handle.DrawWidth == 1 && handle.DrawBuffer == nullptr);
	}
	{
		// Mirrored: 0x20 from the right and bottom, 0x30 from the bottom.
		VQAHandle handle = Picture(0x20);
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, 10, 20);
		Check("draw: from the right and bottom", handle.DrawX == 630 && handle.DrawY == 380
			&& handle.DrawOffset == 380 * 640 + 630);
		handle.Config.DrawFlags = 0x30;
		VQA::SetDrawBuffer(&handle, nullptr, 640, 400, 10, 20);
		Check("draw: from the bottom", handle.DrawX == 10 && handle.DrawY == 380);
		// Mirrored from the bottom: y 1 is row 399, y 0 row 400 (refused).
		Check("draw: the last row", VQA::SetDrawBuffer(&handle, nullptr, 640, 400, 5, 1) == -1
			&& handle.DrawX == 5 && handle.DrawY == 399);
		Check("draw: past the last row", VQA::SetDrawBuffer(&handle, nullptr, 640, 400, 5, 0) == -0x18
			&& handle.DrawY == 400);
		handle.Config.DrawFlags = 0x20;
		Check("draw: x 0 mirrored is 640, refused", VQA::SetDrawBuffer(&handle, nullptr, 640, 400, 0, 1) == -0x18);
	}
	{
		// A buffer narrower than the picture: (60 - 100) wraps, >> 1 is
		// 0x7FFFFFEC, not below 60.
		VQAHandle handle = Picture(0);
		Check("draw: too narrow", VQA::SetDrawBuffer(&handle, buffer, 60, 400, -1, -1) == -0x18
			&& handle.DrawX == 0x7FFFFFEC);
	}
}

// --- 0x7C3430, 0x7C34B0 ---------------------------------------------------------

VQAMarker Markers[2] = {{10, 20}, {30, 99}};

VQAHandle Movie()
{
	VQAHandle handle;
	handle.Frames = 100;
	handle.MarkerCount = 2;
	handle.Markers = Markers;
	handle.RangeStart = 5;
	handle.RangeEnd = 60;
	return handle;
}

void TestPlayRange()
{
	VQAHandle handle = Movie();
	Check("range: start past the end", VQA::PlayRange(&handle, 100, 10, 1, 0) == -0x17);
	Check("range: end past the end", VQA::PlayRange(&handle, 1, 100, 1, 0) == -0x17);
	Check("range: backwards", VQA::PlayRange(&handle, 10, 10, 1, 0) == -0x17);
	Check("range: bad modes", VQA::PlayRange(&handle, 1, 10, 1, 3) == -0x17 && VQA::PlayRange(&handle, 1, 10, 1, -1) == -0x17);
	Check("range: nothing changed", handle.RangeStart == 5 && handle.LoopCount == 0);
	// Mode 0 without flag 0x80.
	Check("range: mode 0", VQA::PlayRange(&handle, -4, 50, -5, 0) == -1);
	Check("range: mode 0 kept", handle.RangeStart == -4 && handle.Unknown144 == -4 && handle.Unknown140 == 50
		&& handle.LoopCount == -1 && handle.RangeEnd == 60 && handle.StopFrame == 0);
	// Mode 1 with nothing looping becomes mode 2: a seek to the start, on
	// a real movie of 50 frames: frame 7 next, frames 7 .. 9 loaded into the
	// three frame buffers.
	W16m::Use(W16m::Plain(50).Build());
	VQAConfig config = W16m::Config();
	VQAHandle * movie = nullptr;
	if (VQA::Open("RANGE", &config, &movie) != -1) {
		Check("range: opened", false);
		return;
	}
	Check("range: mode 1 seeks", VQA::PlayRange(movie, 7, 40, 2, 1) == -1);
	Check("range: mode 2's fields", movie->RangeStart == 7 && movie->LoopCount == 2 && movie->RangeEnd == 40
		&& movie->StopFrame == 40 && movie->DrawNode->Frame == 7 && movie->LoadFrame == 10);
	// Without the frame table the seek fails (-6): -0x17, nothing moved.
	auto * const offsets = movie->FrameOffsets;
	movie->FrameOffsets = nullptr;
	Check("range: a failed seek", VQA::PlayRange(movie, 8, 40, 2, 2) == -0x17 && movie->DrawNode->Frame == 7);
	movie->FrameOffsets = offsets;
	VQA::Close(movie);
	// Mode 1 with a loop and flag 0x80: queued behind the range playing.
	handle = Movie();
	handle.LoopCount = 3;
	handle.Flags = 0x80;
	Check("range: queued", VQA::PlayRange(&handle, 70, 80, 4, 1) == -1);
	Check("range: queued fields", handle.Unknown13C == 70 && handle.Unknown138 == 60 && handle.RangeStart == 5
		&& handle.QueuedEnd == 80 && handle.QueuedCount == 4 && handle.LoopCount == 3);
	// Mode 0 with flag 0x80: the end playing now is the old one.
	handle = Movie();
	handle.Flags = 0x80;
	VQA::PlayRange(&handle, 70, 80, 4, 0);
	Check("range: flag 0x80, mode 0", handle.Unknown13C == 70 && handle.Unknown138 == 80 && handle.RangeStart == 70
		&& handle.LoopCount == 4 && handle.RangeEnd == 60 && handle.QueuedEnd == 0);
}

void TestPlayMarker()
{
	VQAHandle handle = Movie();
	Check("marker: past the list", VQA::PlayMarker(&handle, 2, 1, 0) == -0x17 && handle.Marker == 0);
	Check("marker: negative", VQA::PlayMarker(&handle, -1, 1, 0) == -0x17);
	Check("marker: the second", VQA::PlayMarker(&handle, 1, 2, 0) == -1);
	Check("marker: its frames", handle.Marker == 1 && handle.RangeStart == 30 && handle.Unknown140 == 99
		&& handle.LoopCount == 2);
	// A refused range still leaves the marker.
	handle.Marker = 0;
	Check("marker: a bad mode", VQA::PlayMarker(&handle, 1, 2, 5) == -0x17 && handle.Marker == 1);
	// No markers with option bit 1.
	handle.MarkerCount = 0;
	handle.Config.OptionFlags = 1;
	Check("marker: none", VQA::PlayMarker(&handle, 0, 2, 0) == -0x17);
}

// --- 0x7C35C0, 0x7C3690, 0x7C3710, 0x7C3860 ---------------------------------

void TestReset()
{
	VQAHandle handle;
	handle.HeaderFrames = 50;
	handle.Unknown14 = handle.Unknown18 = handle.Unknown20 = handle.Unknown24 = 7;
	handle.Unknown2C = handle.Unknown38 = handle.Unknown7A0 = handle.Unknown7C4 = 7;
	handle.Flags = 0xFF;
	handle.LoopCount = 9;
	handle.Unknown7BC = 0xFFFFFFFF;
	Check("reset: -1", VQA::Reset(&handle) == -1);
	Check("reset: the last frame", handle.StopFrame == 49 && handle.RangeEnd == 49 && handle.Unknown140 == 49);
	Check("reset: zeros", handle.Unknown14 == 0 && handle.Unknown18 == 0 && handle.Unknown20 == 0
		&& handle.Unknown24 == 0 && handle.Flags == 0 && handle.LoopCount == 0 && handle.Unknown2C == 0
		&& handle.Unknown7A0 == 0 && handle.Unknown7C4 == 0 && handle.Unknown38 == 0);
	Check("reset: -1s", handle.Marker == -1 && handle.RangeStart == -1 && handle.QueuedEnd == -1
		&& handle.QueuedCount == -1 && handle.Unknown13C == -1 && handle.Unknown138 == -1 && handle.Unknown144 == -1
		&& handle.Unknown28 == -1 && handle.Unknown7A4 == -1 && handle.Unknown710 == -1 && handle.Unknown708 == -1
		&& handle.Unknown70C == -1);
	Check("reset: bits 7 .. 10 cleared", handle.Unknown7BC == 0xFFFFF87F);
}

void TestStopAndInfo()
{
	VQAHandle handle;
	handle.HeaderFrames = 50;
	handle.StopFrame = 12;
	Check("stop: 0 refused", VQA::SetStop(&handle, 0) == -1 && handle.StopFrame == 12);
	Check("stop: past the end refused", VQA::SetStop(&handle, 51) == -1 && handle.StopFrame == 12);
	Check("stop: the old one answered", VQA::SetStop(&handle, 50) == 12 && handle.StopFrame == 50);
	int width = 0;
	int height = 0;
	int mode = 0;
	handle.BlockWidth = 4;
	handle.BlockHeight = 2;
	handle.HeaderColorMode = 1;
	Check("info: -1", VQA::GetBlockInfo(&handle, &width, &height, &mode) == -1);
	Check("info: block and mode", width == 4 && height == 2 && mode == 1);
}

void TestLargestMarkerSpan()
{
	// Ten frames; the high bits of an offset are flags (masked off); the
	// offsets count words.
	unsigned offsets[10] = {0x40000000u, 100, 250, 400, 0x80000000u | 600, 700, 900, 1000, 1200, 1500};
	VQAMarker markers[3] = {{0, 2}, {4, 6}, {5, 9}};
	VQAHandle handle;
	handle.Frames = 10;
	handle.FrameOffsets = offsets;
	handle.Markers = markers;
	Check("span: no markers", VQA::LargestMarkerSpan(&handle, 5000) == 0);
	handle.MarkerCount = 2;
	// 0..2: 400 * 2 - 0 = 800; 4..6: 1000 * 2 - 600 * 2 = 800.
	Check("span: two markers", VQA::LargestMarkerSpan(&handle, 5000) == 800);
	handle.MarkerCount = 3;
	// 5..9 ends on the last frame: 5000 - 1400 = 3600; without a stream
	// end 1500 * 2 - 1400 = 1600; a stream end too small gives -1300.
	Check("span: to the stream's end", VQA::LargestMarkerSpan(&handle, 5000) == 3600);
	Check("span: to the last frame", VQA::LargestMarkerSpan(&handle, 0) == 1600);
	Check("span: a negative span ignored", VQA::LargestMarkerSpan(&handle, 100) == 800);
}

// --- 0x7C3910, 0x7C3950, 0x7C3960, 0x7C3990 --------------------------------------

unsigned Ticks = 0;
int RateDuringTimer = 0;

unsigned Timer(VQAHandle * handle)
{
	if (RateDuringTimer != 0) {
		handle->Config.TimerRate = RateDuringTimer;
	}
	return Ticks;
}

void TestTime()
{
	VQAHandle handle;
	handle.Config.Timer = &Timer;
	handle.Config.TimerRate = 1000;
	Ticks = 2500; // 2500 * 60 / 1000 = 150
	handle.TimeBase = 7;
	Check("time: 7 + 150", VQA::GetTime(&handle) == 157 && VQA::GetPlayTime(&handle) == 157);
	VQA::SetTime(&handle, 1000);
	Check("time: set", handle.TimeBase == 850 && VQA::GetTime(&handle) == 1000);
	VQA::AddTime(&handle, -100);
	Check("time: moved back", handle.TimeBase == 750 && VQA::GetTime(&handle) == 900);
	// The product wraps: 0x05000000 * 60 = 0x12C000000 -> 0x2C000000,
	// / 1000 = 738197.
	handle.TimeBase = 0;
	Ticks = 0x05000000u;
	Check("time: wrapped", VQA::GetTime(&handle) == 738197u);
	// A timer that changes the rate: GetTime divides by the new one,
	// GetPlayTime by the one read before.
	Ticks = 2500;
	RateDuringTimer = 500;
	Check("time: the rate read after", VQA::GetTime(&handle) == 300);
	handle.Config.TimerRate = 1000;
	Check("time: the rate read before", VQA::GetPlayTime(&handle) == 150 && handle.Config.TimerRate == 500);
	RateDuringTimer = 0;
}

// --- 0x748220, 0x748360, 0x748380 ------------------------------------------------

void TestColorTable()
{
	VQA::FreeColorTable();
	Check("table: none", VQA::ColorTable == nullptr);
	// Entry (r, g, b) = (31, 0, 1) of format 0: 31 << 10 | 1.
	Check("table: format 0", VQA::BuildColorTable(0) && VQA::ColorTable[(31 << 10) | 1] == 0x7C01);
	// (1, 2, 3) at 0x443: format 1 0x800 | 0x80 | 6, format 2 | 3, format 3
	// 0x800 | 0x40 | 3.
	Check("table: format 1", VQA::BuildColorTable(1) && VQA::ColorTable[0x443] == 0x886);
	Check("table: format 3", VQA::BuildColorTable(3) && VQA::ColorTable[0x443] == 0x843);
	Check("table: format 2", VQA::BuildColorTable(2) && VQA::ColorTable[0x443] == 0x883);
	// 0x7FFF: 31 << 11 | 31 << 6 | 31.
	unsigned short pixels[3] = {0x443, 0x7FFF, 0x0001};
	VQA::TranslateColors(pixels, 2);
	Check("translate: two pixels", pixels[0] == 0x883 && pixels[1] == 0xFFDF && pixels[2] == 0x0001);
	VQA::TranslateColors(pixels, 0);
	VQA::TranslateColors(pixels, -1);
	Check("translate: none", pixels[0] == 0x883);
	Check("table: format 4 refused, a table kept", !VQA::BuildColorTable(4) && VQA::ColorTable != nullptr);
	VQA::FreeColorTable();
	Check("table: freed", VQA::ColorTable == nullptr);
	if constexpr (Fixes::Enabled) {
		// FIX VQATranslateNoTable: the executable reads through the null table.
		VQA::TranslateColors(pixels, 1);
		Check("translate: no table, nothing", pixels[0] == 0x883);
	}
}

// --- VQAClass: 0x75A790, 0x75A7D0, 0x75A810 -------------------------------------

struct OptionScope
{
	OptionScope()
	{
		std::memcpy(Saved, VQAClass::Options, sizeof(Saved));
	}
	~OptionScope()
	{
		std::memcpy(VQAClass::Options, Saved, sizeof(Saved));
	}
	unsigned char Saved[3];
};

void TestOptions()
{
	OptionScope scope;
	VQAClass::Options[0] = 0xFF;
	VQAClass::Options[1] = 0xFF;
	VQAClass::Options[2] = 0xFF;
	VQAClass::ClearOptions();
	// Bits 0 .. 17 cleared, bits 18 .. 23 kept, then option 6.
	Check("options: cleared but 6", VQAClass::Options[0] == 0x40 && VQAClass::Options[1] == 0
		&& VQAClass::Options[2] == 0xFC);
	Check("options: 6 set, 3 not", VQAClass::Option(6) && !VQAClass::Option(3));
	VQAClass::SetOption(3);
	VQAClass::SetOption(17);
	Check("options: 3 and 17", VQAClass::Options[0] == 0x48 && VQAClass::Options[2] == 0xFE && VQAClass::Option(3)
		&& VQAClass::Option(17) && !VQAClass::Option(16));
	VQAClass::ClearOption(3);
	Check("options: 3 cleared", !VQAClass::Option(3));
}

// --- VQAClass: 0x759260, 0x759510 ------------------------------------------------

void * LockStub()
{
	return nullptr;
}
void UnlockStub() {}
void FrameStub() {}

void TestConstructor()
{
	OptionScope scope;
	short const savedLatency = GameOptionsClass::Instance.SoundLatency;
	VQAClass::ClearOptions(); // only 6
	GameOptionsClass::Instance.SoundLatency = -2;
	{
		VQAClass movie("INTRO.VQA", 0, &LockStub, &UnlockStub, &FrameStub, 11, 12);
		VQAConfig const & config = movie.Config;
		Check("make: the name", std::string(movie.Name) == "INTRO.VQA");
		Check("make: the draw flags", config.DrawFlags == 0x5);
		// 1 | 8; no 0x20, no 4; option 3 unset: | 1.
		Check("make: the option flags", config.OptionFlags == 0x9);
		Check("make: the handlers", config.StreamHandler == &VQAClass::FileStream && config.MemoryHandler == &VQAClass::Memory
			&& config.EventHandler == &VQAClass::Event);
		// Option 4 unset: the sound clock (0x4116A0); the sound handler
		// 0x411820.
		Check("make: the clock and sound", config.Timer == &VQASound::Clock
			&& config.SoundHandler == &VQASound::Handler);
		// The draw buffer null (the original's points into its stack frame).
		Check("make: the numbers", config.UserData == &movie && config.Unknown1C == nullptr && config.Unknown20 == -1
			&& config.Unknown24 == -1 && config.Unknown28 == 0 && config.Unknown2C == 0 && config.Unknown0C == 0
			&& config.Unknown30 == 11 && config.Unknown34 == 12 && config.Unknown48 == 0xE && config.Unknown4C == -1
			&& config.TimerRate == 60 && config.Unknown5C == 0x2000 && config.Volume == 0x7FFF7FFF);
		// Option 4 unset: the latency, its 16 bits.
		Check("make: the latency", config.SoundLatency == 0xFFFE);
		Check("make: the fields", movie.Lock == &LockStub && movie.Unlock == &UnlockStub && movie.OnFrame == &FrameStub
			&& movie.PixelFormat == -1 && movie.Flags == 0 && movie.Subtitles == nullptr && !movie.IsOpen
			&& !movie.FileOpen && !movie.Paused && movie.Width == 0 && movie.CurrentFrame == 0);
	}
	VQAClass::SetOption(0xF);
	VQAClass::SetOption(1);
	VQAClass::SetOption(0xA);
	VQAClass::SetOption(0xC);
	VQAClass::SetOption(0x11);
	VQAClass::SetOption(3);
	VQAClass::SetOption(4);
	{
		VQAClass movie("CLIP", 7, nullptr, nullptr, nullptr, -1, -1);
		Check("make: other draw flags", movie.Config.DrawFlags == 0xC0);
		// 1 | 8 | 0x20 | 0x100 | 4, bit 1 off: 0x12C.
		Check("make: other option flags", movie.Config.OptionFlags == 0x12C);
		Check("make: from an archive, option 3", movie.Config.StreamHandler == &VQAClass::MixStream
			&& movie.Config.Unknown48 == 1 && movie.Config.SoundLatency == 0);
		// Option 4: the clock without sound (0x412540, a jump to 0x4E24A0,
		// real since wave 17a): 1,300 ms after its base, 78 ticks (a few
		// more if the machine is slow).
		TickClock::Base = Platform_TimeGetTime() - 1300u;
		unsigned const ticks = movie.Config.Timer != nullptr ? movie.Config.Timer(nullptr) : 0;
		Check("make: option 4, the system clock", movie.Config.Timer != nullptr
			&& movie.Config.Timer == &VQASound::NoSoundClock && ticks >= 78 && ticks < 90);
		TickClock::Base = 0;
	}
	// The destructor frees the colour table.
	{
		VQAClass movie("X", 0, nullptr, nullptr, nullptr, -1, -1);
		VQA::BuildColorTable(0);
	}
	Check("unmake: the colour table freed", VQA::ColorTable == nullptr);
	GameOptionsClass::Instance.SoundLatency = savedLatency;
	if constexpr (Fixes::Enabled) {
		// FIX VQANameBound: the executable copies past the buffer.
		std::string const longName(400, 'N');
		VQAClass movie(longName.c_str(), 0, nullptr, nullptr, nullptr, -1, -1);
		Check("make: a long name cut", std::strlen(movie.Name) == 262);
	}
}

// --- VQAClass: 0x759540, 0x759FB0, 0x75A120 ---------------------------------------

char const LooseName[] = "w15mvqa.bin";
char const ArchiveName[] = "w15mvqa.mix";

void WriteFile(char const * name, char const * bytes, std::size_t count)
{
	std::FILE * const file = std::fopen(name, "wb");
	std::fwrite(bytes, 1, count, file);
	std::fclose(file);
}

void TestReadChunk()
{
	WriteFile(LooseName, "0123456789", 10);
	{
		VQAClass movie(LooseName, 0, nullptr, nullptr, nullptr, -1, -1);
		Check("chunk: four", movie.ReadChunk(4) == -1);
		Check("chunk: the buffer", movie.FileOpen && movie.StreamSize == 10 && movie.StreamPos == 4
			&& std::memcmp(movie.StreamBuffer, "0123", 4) == 0);
		// More than is left: the rest.
		Check("chunk: the rest", movie.ReadChunk(100) == -2);
		Check("chunk: closed", !movie.FileOpen && movie.StreamPos == 10
			&& std::memcmp(movie.StreamBuffer, "0123456789", 10) == 0);
		std::free(movie.StreamBuffer);
	}
	{
		VQAClass movie(LooseName, 0, nullptr, nullptr, nullptr, -1, -1);
		Check("chunk: all at once", movie.ReadChunk(0) == -2 && movie.StreamPos == 10);
		std::free(movie.StreamBuffer);
	}
	VQAClass missing("w15mnone.bin", 0, nullptr, nullptr, nullptr, -1, -1);
	Check("chunk: no file", missing.ReadChunk(4) == -4 && !missing.FileOpen && missing.StreamBuffer == nullptr);
}

int Id(char const * upperName)
{
	CRCEngine crc;
	return static_cast<int>(crc(upperName, static_cast<int>(std::strlen(upperName))));
}

void TestStreamHandlers()
{
	WriteFile(LooseName, "0123456789", 10);
	VQAClass movie(LooseName, 0, nullptr, nullptr, nullptr, -1, -1);
	char name[] = "w15mvqa.bin";
	Check("file: 1 and 2 answer 0", movie.FileHandler(1, nullptr, 0) == 0 && movie.FileHandler(2, nullptr, 0) == 0);
	Check("file: 6 and others answer 1", movie.FileHandler(6, nullptr, 0) == 1 && movie.FileHandler(10, nullptr, 0) == 1
		&& movie.FileHandler(0, nullptr, 0) == 1);
	Check("file: open", movie.FileHandler(3, name, 0) == 0 && movie.FileOpen);
	char bytes[16] = {};
	Check("file: read", movie.FileHandler(5, bytes, 4) == 0 && std::memcmp(bytes, "0123", 4) == 0);
	int size = 0;
	Check("file: size", movie.FileHandler(9, &size, 0) == 0 && size == 10);
	auto const mode = [](FileSeekMode seek) { return reinterpret_cast<void *>(static_cast<std::uintptr_t>(seek)); };
	Check("file: seek", movie.FileHandler(7, mode(FileSeekMode::Set), 6) == 0);
	Check("file: read after the seek", movie.FileHandler(5, bytes, 2) == 0 && std::memcmp(bytes, "67", 2) == 0);
	Check("file: a seek to 0 counts as failed", movie.FileHandler(7, mode(FileSeekMode::Set), 0) == 1);
	Check("file: a short read", movie.FileHandler(5, bytes, 100) == 1);
	// Command 8: the byte before the place is there (9), not (10).
	Check("file: long enough", movie.FileHandler(8, mode(FileSeekMode::Set), 10) == 0);
	Check("file: too short", movie.FileHandler(8, mode(FileSeekMode::Set), 11) == 1);
	Check("file: place 0 counts as failed", movie.FileHandler(8, mode(FileSeekMode::Set), 0) == 1);
	Check("file: close", movie.FileHandler(4, nullptr, 0) == 0 && !movie.FileOpen);
	Check("file: a missing file", movie.FileHandler(3, const_cast<char *>("w15mnone.bin"), 0) == 1 && !movie.FileOpen);
	// Through the handle's thunk.
	VQAHandle handle;
	handle.Config.UserData = &movie;
	Check("file: the thunk", VQAClass::FileStream(&handle, 3, name, 0) == 0 && movie.FileOpen);
	VQAClass::FileStream(&handle, 4, nullptr, 0);

	// An archive on disk: "ab" before the body (FileStartOffset 2), the
	// movie at 4 in the body: 6 into the file.
	WriteFile(ArchiveName, "abCDEFGHIJKL", 12);
	MixHeaderData header{Id("CLIP.VQA"), 4, 3};
	MixFileClass archive;
	archive.FileName = ArchiveName;
	archive.CountFiles = 1;
	archive.Headers = &header;
	archive.FileStartOffset = 2;
	MixFileClass::MIXes.AddTail(&archive);
	VQAClass clip("CLIP.VQA", 1, nullptr, nullptr, nullptr, -1, -1);
	Check("mix: open", clip.MixHandler(3, nullptr, 0) == 0 && clip.FileOpen);
	Check("mix: at the movie", clip.MixHandler(5, bytes, 2) == 0 && std::memcmp(bytes, "GH", 2) == 0);
	Check("mix: the others as the file's", clip.MixHandler(1, nullptr, 0) == 0 && clip.MixHandler(6, nullptr, 0) == 1
		&& clip.MixHandler(9, &size, 0) == 0 && size == 12);
	Check("mix: close", clip.MixHandler(4, nullptr, 0) == 0 && !clip.FileOpen);
	handle.Config.UserData = &clip;
	Check("mix: the thunk", VQAClass::MixStream(&handle, 3, nullptr, 0) == 0 && clip.FileOpen);
	clip.MixHandler(4, nullptr, 0);
	VQAClass stray("NONE.VQA", 1, nullptr, nullptr, nullptr, -1, -1);
	Check("mix: not in an archive", stray.MixHandler(3, nullptr, 0) == 1 && !stray.FileOpen);
	archive.Unlink();
	archive.FileName = nullptr;
	archive.Headers = nullptr;
	std::remove(ArchiveName);
	std::remove(LooseName);
}

// --- VQAClass: the rest -----------------------------------------------------------

char const PlayName[] = "w15mplay.vqa";

void TestOpenAndPlay()
{
	OptionScope scope;
	VQAClass::ClearOptions();
	// The movie's clock (the sound clock 0x4116A0 without option 4) and its
	// sound handler (0x411820) are the real ones: a movie without sound is
	// told so (command 1) and runs on the clock without sound (0x412540).
	std::remove(PlayName);
	{
		// No file: the library refuses (-3), no handle.
		VQAClass missing(PlayName, 0, nullptr, nullptr, nullptr, -1, -1);
		Check("open: refused", !missing.Open() && !missing.IsOpen && missing.Handle == nullptr);
	}
	// A real movie of 20 frames of 8 x 4 (tests/w16m_vqafixture.h).
	W16m::WriteMovie(PlayName, W16m::Plain(20).Build());
	VQAClass movie(PlayName, 0, nullptr, nullptr, nullptr, -1, -1);
	Check("open: accepted", movie.Open() && movie.IsOpen && movie.Handle != nullptr && movie.FileOpen);
	VQAHandle * const opened = movie.Handle;
	Check("open: no sound, the clock without sound", opened != nullptr && opened->Config.Timer == &VQASound::NoSoundClock
		&& opened->Config.TimerRate == 60);
	if (opened == nullptr) {
		std::remove(PlayName);
		return;
	}
	Check("open: the movie's numbers", movie.FrameCount == 20 && movie.GetColorMode() == 0 && movie.GetWidth() == 8
		&& movie.GetHeight() == 4);
	Check("volume: the old one", movie.SetVolume(100) == 0x7FFF7FFF && movie.Config.Volume == 100);
	Check("volume: -1 keeps it", movie.SetVolume(-1) == 100 && movie.Config.Volume == 100);
	// Seeking: the library's seek moves the next frame drawn.
	movie.CurrentFrame = 3;
	movie.GoToFrame(3);
	Check("goto: there already", opened->DrawNode->Frame == 0);
	movie.GoToFrame(7);
	Check("goto: seeks", opened->DrawNode->Frame == 7 && movie.CurrentFrame == 7);
	// Past the last frame (19) the seek answers -6: the frame kept.
	movie.GoToFrame(25);
	Check("goto: -6 keeps the frame", opened->DrawNode->Frame == 7 && movie.CurrentFrame == 7);
	movie.SavedFrame = 30;
	Check("restore: -6", !movie.RestoreFrame() && movie.CurrentFrame == 7);
	movie.SavedFrame = 12;
	Check("restore: back", movie.RestoreFrame() && movie.CurrentFrame == 12 && opened->DrawNode->Frame == 12);
	movie.IsOpen = false;
	movie.SavedFrame = 2;
	Check("restore: not open, true", movie.RestoreFrame() && movie.CurrentFrame == 12 && opened->DrawNode->Frame == 12);
	// Pausing: only an open movie not paused yet is told (the library's
	// mode 2: paused, 0x40).
	movie.Pause();
	Check("pause: not open", (opened->Flags & 0x40) == 0 && movie.Paused);
	movie.Unpause();
	movie.IsOpen = true;
	movie.Pause();
	Check("pause: mode 2", (opened->Flags & 0x40) != 0 && movie.Paused);
	opened->Flags &= ~0x40u;
	movie.Pause();
	Check("pause: once", (opened->Flags & 0x40) == 0);
	movie.Unpause();
	Check("unpause", !movie.Paused);
	// Closing: the library closes the stream (the file let go).
	movie.Close();
	Check("close: open", !movie.FileOpen);
	movie.IsOpen = false;
	movie.FileOpen = true;
	movie.Close();
	Check("close: not open", movie.FileOpen);
	movie.FileOpen = false;
	std::remove(PlayName);

	// The rest on a handle of the test's own (100 frames, two markers).
	VQAHandle handle = Movie();
	handle.Width = 320;
	handle.Height = 200;
	movie.Handle = &handle;
	movie.FrameCount = 100;
	movie.IsOpen = true;
	// A marker with a loop playing: queued (mode 1); a count below 0 is -1.
	handle.LoopCount = 2;
	Check("marker: queued", movie.PlayMarker(0, -3) && handle.QueuedEnd == 20 && handle.QueuedCount == -1);
	Check("marker: past the list", !movie.PlayMarker(5, 1));
	// The range clamped into the movie, mode 0.
	Check("range: clamped", movie.PlayRange(-5, 200, -2) && handle.RangeStart == 0 && handle.Unknown140 == 99
		&& handle.LoopCount == -1);
	Check("range: backwards refused", !movie.PlayRange(50, 40, 1));
	// Resetting: the library's reset, then the subtitles rewound.
	handle.HeaderFrames = 100;
	movie.Reset();
	Check("reset: no subtitles", handle.Marker == -1 && handle.StopFrame == 99);
	// The subtitles rewound (MovieSubtitles::Rewind, wave 16v): back to the
	// first line, none current.
	MovieSubtitles subtitles;
	SubTitle line;
	subtitles.NextLine = 3;
	subtitles.CurrentLine = &line;
	movie.Subtitles = &subtitles;
	movie.Reset();
	Check("reset: the subtitles rewound", subtitles.NextLine == 0 && subtitles.CurrentLine == nullptr);
	movie.Subtitles = nullptr;
	// The draw buffer: -1 sizes are the kept ones, -1 places 0.
	char buffer[4];
	handle.ImageWidth = 100;
	handle.ImageHeight = 50;
	Check("buffer: accepted", movie.SetDrawBuffer(buffer, 640, 400, -1, -1) && movie.DrawWidth == 640
		&& movie.DrawHeight == 400 && handle.DrawX == 0 && handle.DrawY == 0 && handle.DrawBuffer == buffer);
	Check("buffer: refused", !movie.SetDrawBuffer(nullptr, -1, -1, 700, 5) && handle.DrawX == 700
		&& movie.DrawWidth == 640);
	// Translating: with a pixel format only; the frame is saved either way.
	unsigned short pixels[2] = {0x443, 0x443};
	VQA::BuildColorTable(2);
	movie.CurrentFrame = 30;
	movie.TranslateColors(pixels, 4);
	Check("translate: no format", pixels[0] == 0x443 && movie.SavedFrame == 30);
	movie.SetPixelFormat(2);
	movie.CurrentFrame = 31;
	movie.TranslateColors(pixels, 3); // 3 bytes: one pixel
	Check("translate: one pixel", movie.PixelFormat == 2 && pixels[0] == 0x883 && pixels[1] == 0x443
		&& movie.SavedFrame == 31);
	VQA::FreeColorTable();
}

void * Locked = reinterpret_cast<void *>(0x1234);
int Unlocks = 0;
void * LockAnswer()
{
	return Locked;
}
void CountUnlock()
{
	++Unlocks;
}

void TestEventsAndMemory()
{
	VQAClass movie("E", 0, &LockAnswer, &CountUnlock, nullptr, -1, -1);
	VQAHandle handle;
	handle.Config.UserData = &movie;
	// A palette: only its first 256 bytes scaled by 4 (the quirk).
	unsigned char palette[0x300];
	for (int i = 0; i < 0x300; ++i) {
		palette[i] = static_cast<unsigned char>(i & 0x3F);
	}
	VQAClass::Event(&handle, 2, palette, 0);
	Check("event: the palette", movie.PaletteChanged && movie.Palette[1] == 4 && movie.Palette[0xFF] == 0xFC
		&& movie.Palette[0x100] == 0 && movie.Palette[0x101] == 1 && movie.Palette[0x2FF] == 0x3F);
	Check("event: lock", VQAClass::Event(&handle, 6, nullptr, 0) == Locked);
	VQAClass::Event(&handle, 7, nullptr, 0);
	Check("event: unlock", Unlocks == 1);
	movie.CurrentFrame = 4;
	Check("event: a frame", VQAClass::Event(&handle, 3, nullptr, 0) == nullptr && movie.SavedFrame == 4);
	void * const block = VQAClass::Memory(&handle, 2, nullptr, 16);
	Check("memory: allocated", block != nullptr);
	Check("memory: 4 and 5 answer the block", VQAClass::Memory(&handle, 4, block, 0) == block
		&& VQAClass::Memory(&handle, 5, block, 0) == block);
	int value = 0;
	Check("memory: 6 writes -1", VQAClass::Memory(&handle, 6, &value, 0) == nullptr && value == -1);
	Check("memory: freed", VQAClass::Memory(&handle, 3, block, 0) == nullptr);
	Check("memory: others null", VQAClass::Memory(&handle, 9, &value, 0) == nullptr);
}

} // namespace

int main()
{
	// VERIFIES 0x7BE640
	TestDefaultConfig();
	// VERIFIES 0x7BE660
	// VERIFIES 0x7C3230
	TestClearMarkAndDrawers();
	// VERIFIES 0x7C3270
	TestSetDrawBuffer();
	// VERIFIES 0x7C34B0
	TestPlayRange();
	// VERIFIES 0x7C3430
	TestPlayMarker();
	// VERIFIES 0x7C35C0
	TestReset();
	// VERIFIES 0x7C3690
	// VERIFIES 0x7C3710
	TestStopAndInfo();
	// VERIFIES 0x7C3860
	TestLargestMarkerSpan();
	// VERIFIES 0x7C3910
	// VERIFIES 0x7C3950
	// VERIFIES 0x7C3960
	// VERIFIES 0x7C3990
	TestTime();
	// VERIFIES 0x748220
	// VERIFIES 0x748360
	// VERIFIES 0x748380
	TestColorTable();
	// VERIFIES 0x75A790
	// VERIFIES 0x75A7D0
	// VERIFIES 0x75A810
	TestOptions();
	// VERIFIES 0x759260
	// VERIFIES 0x759510
	TestConstructor();
	// VERIFIES 0x759540
	TestReadChunk();
	// VERIFIES 0x759FB0
	// VERIFIES 0x75A120
	TestStreamHandlers();
	// VERIFIES 0x7597A0
	// VERIFIES 0x759830
	// VERIFIES 0x759850
	// VERIFIES 0x759880
	// VERIFIES 0x7598D0
	// VERIFIES 0x759900
	// VERIFIES 0x759E10
	// VERIFIES 0x759E50
	// VERIFIES 0x759E60
	// VERIFIES 0x759E80
	// VERIFIES 0x759EA0
	// VERIFIES 0x759EB0
	// VERIFIES 0x759F20
	// VERIFIES 0x759F30
	// VERIFIES 0x759F70
	// VERIFIES 0x759F80
	TestOpenAndPlay();
	TestEventsAndMemory();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
