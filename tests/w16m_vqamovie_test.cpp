// The VQA library's movie path (movie/vqalibrary.h): opening, loading,
// playing, skipping, seeking and closing whole movies built in memory
// (tests/w16m_vqafixture.h), and the game's VQA movie's play loop and next
// frame (VQAClass::Play 0x759940, AdvanceFrame 0x759C30) over a movie file,
// wave 16b, middle range. The movie's sound clock and sound handler are the
// real ones since wave 17b (the lower range's 0x4116A0 and 0x411820): the
// handler, told there is no sound, hands the movie the clock without sound
// (0x412540); the class tests check that and then give the opened movie
// the fixture's stepped clock back. Expected values by hand from the disassembly:
// the sizes are summed in the comments, the pictures come from the
// fixture's PlainPicture (worked by hand from the blocks).
#include "audio/vqasound.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "ui/inputmanagerclass.h"

#include "w16m_vqafixture.h"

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

using W16m::ByteList;

bool Same(unsigned char const * buffer, ByteList const & expected)
{
	return std::memcmp(buffer, expected.data(), expected.size()) == 0;
}

// --- 0x7C2590, 0x7C2C60 and what they call -------------------------------------

void TestOpenAndClose()
{
	W16m::Use(W16m::Plain(5).Build());
	W16m::LiveBlocks = 0;
	VQAConfig config = W16m::Config();
	VQAHandle * handle = nullptr;
	Check("open: accepted", VQA::Open("PLAIN.VQA", &config, &handle) == -1 && handle != nullptr);
	if (handle == nullptr) {
		return;
	}
	Check("open: the stream opened with the name", W16m::Stream.IsOpen && W16m::Stream.Name == "PLAIN.VQA");
	// The header: 5 frames of 8 x 4 in 4 x 2 blocks, 2 across and 2 down.
	Check("open: the header", handle->Frames == 5 && handle->Width == 8 && handle->Height == 4
		&& handle->BlocksAcross == 2 && handle->BlocksDown == 2);
	// 8-bit 4 x 2 blocks: the first drawer DrawBlocks4x2, no second; the
	// frames advanced by StepFrame and shown by PresentFrame.
	Check("open: the drawers", handle->Drawer1 == &VQA::DrawBlocks4x2 && handle->Drawer2 == &VQA::NoDrawer
		&& handle->Loader == &VQA::StepFrame && handle->Presenter == &VQA::PresentFrame);
	// No PINF: a group per key frame (one); the play stops after the last.
	Check("open: groups and stop", handle->GroupCount == 1 && handle->StopFrame == 4 && handle->RangeEnd == 4);
	// Three frame buffers preloaded: frames 0, 1 and 2.
	Check("open: preloaded", handle->Unknown14 == 3 && handle->LoadFrame == 3 && handle->LastLoaded == 2);
	// Frame 0 carries the palette: loaded (1) with a palette (4); its
	// codebook the 32 bytes of four entries, as read (8: to translate).
	VQAFrameNode const * const first = handle->DrawNode;
	Check("open: the first frame", first->Frame == 0 && first->Flags == 5 && first->Codebook->Size == 32
		&& first->Codebook->Flags == 8);
	ByteList const palette = W16m::Palette();
	Check("open: the palette taken", handle->PaletteSize == 0x300
		&& std::memcmp(handle->Palette, palette.data(), 0x300) == 0 && (handle->DrawFlags2 & 1) != 0);
	// The handle 2,012, the shared codebook 132 ((16 x 8 + 4) & ~3), three
	// codebooks of 136 + 36 = 172 (516), the frame table 12, three frame
	// buffers of 1,084 (3,252) and the chunk table 20: 5,944 bytes in ten
	// blocks.
	Check("open: the memory", handle->MemoryUsed == 5944 && W16m::LiveBlocks == 10);
	VQA::Close(handle);
	Check("close: all given back", W16m::LiveBlocks == 0 && !W16m::Stream.IsOpen);

	// The refusals.
	handle = nullptr;
	Check("open: no configuration", VQA::Open("X", nullptr, &handle) == -0x11 && handle == nullptr);
	config = W16m::Config();
	config.Timer = nullptr;
	Check("open: no clock", VQA::Open("X", &config, &handle) == -0xF);
	config = W16m::Config();
	config.TimerRate = 0;
	Check("open: no clock rate", VQA::Open("X", &config, &handle) == -0x10);
	config = W16m::Config();
	W16m::Stream.FailOpen = true;
	Check("open: the stream refuses", VQA::Open("X", &config, &handle) == -3 && W16m::LiveBlocks == 0);
	W16m::Use(ByteList(64, 'x'));
	Check("open: not a FORM", VQA::Open("X", &config, &handle) == -7 && W16m::LiveBlocks == 0);
	ByteList bad = W16m::Plain(5).Build();
	bad[19] = 0x2C; // VQHD's size (big-endian at 16) 0x2C, not 0x2A
	W16m::Use(bad);
	Check("open: a bad header size", VQA::Open("X", &config, &handle) == -7 && W16m::LiveBlocks == 0);
	// Quirk: a movie of fewer frames than frame buffers is refused (Preload
	// answers -2, the end, which Open takes as a failure).
	W16m::Use(W16m::Plain(2).Build());
	Check("open: fewer frames than buffers", VQA::Open("X", &config, &handle) == -4 && W16m::LiveBlocks == 0);
}

// --- 0x7C2D00 and the frame steps ------------------------------------------------

struct Opened
{
	explicit Opened(W16m::Movie movie)
	{
		W16m::Use(movie.Build());
		W16m::LiveBlocks = 0;
		Config = W16m::Config();
		if (VQA::Open("M", &Config, &Handle) != -1) {
			Handle = nullptr;
		}
	}
	~Opened()
	{
		if (Handle != nullptr) {
			VQA::Close(Handle);
		}
	}
	VQAConfig Config;
	VQAHandle * Handle = nullptr;
};

void TestPlay()
{
	Opened movie(W16m::Plain(5));
	VQAHandle * const handle = movie.Handle;
	if (handle == nullptr) {
		Check("play: opened", false);
		return;
	}
	unsigned char buffer[32] = {};
	Check("play: the draw buffer", VQA::SetDrawBuffer(handle, buffer, 8, 4, 0, 0) == -1);
	// 15 frames a second on a 60-tick clock: frame f is due at tick 4f.
	Check("play: frame 0", VQA::Play(handle, 1, 0) == 0 && Same(buffer, W16m::PlainPicture(0)));
	Check("play: too early", VQA::Play(handle, 1, 0) == -10);
	W16m::Ticks = 4;
	Check("play: frame 1", VQA::Play(handle, 1, 0) == 1 && Same(buffer, W16m::PlainPicture(1)));
	W16m::Ticks = 8;
	Check("play: frame 2", VQA::Play(handle, 1, 0) == 2 && Same(buffer, W16m::PlainPicture(2)));
	// Frames 3 and 4 were loaded into the freed buffers; the next load
	// finds the end: loading done (4).
	W16m::Ticks = 12;
	Check("play: frame 3", VQA::Play(handle, 1, 0) == 3 && Same(buffer, W16m::PlainPicture(3))
		&& (handle->Flags & 4) != 0);
	W16m::Ticks = 16;
	Check("play: frame 4", VQA::Play(handle, 1, 0) == 4 && Same(buffer, W16m::PlainPicture(4)));
	W16m::Ticks = 20;
	Check("play: the end", VQA::Play(handle, 1, 0) == -2 && (handle->Flags & 6) == 6);
	Check("play: drawn and skipped", handle->Unknown18 == 5 && handle->Unknown1C == 0);
}

void TestSkip()
{
	Opened movie(W16m::Plain(5));
	VQAHandle * const handle = movie.Handle;
	if (handle == nullptr) {
		Check("skip: opened", false);
		return;
	}
	unsigned char buffer[32] = {};
	VQA::SetDrawBuffer(handle, buffer, 8, 4, 0, 0);
	VQA::Play(handle, 1, 0);
	// At tick 12 frame 3 is due: frames 1 and 2 are let go (their gap from
	// the last drawn, 1 and 2, within 15 / 3 - 1 = 4), frame 3 drawn.
	W16m::Ticks = 12;
	Check("skip: frame 3", VQA::Play(handle, 1, 0) == 3 && Same(buffer, W16m::PlainPicture(3)));
	Check("skip: two skipped", handle->Unknown1C == 2 && handle->Unknown18 == 2);
}

void TestPause()
{
	Opened movie(W16m::Plain(5));
	VQAHandle * const handle = movie.Handle;
	if (handle == nullptr) {
		Check("pause: opened", false);
		return;
	}
	unsigned char buffer[32] = {};
	VQA::SetDrawBuffer(handle, buffer, 8, 4, 0, 0);
	VQA::Play(handle, 1, 0);
	// Mode 2 at tick 2: paused (0x40), the clock kept; -14 without the
	// step flag.
	W16m::Ticks = 2;
	Check("pause: paused", VQA::Play(handle, 2, 0) == -14 && (handle->Flags & 0x40) != 0);
	// Resumed at tick 200: the clock is back at 2, where it stopped, so
	// frame 1 (due at 4) is two ticks away.
	W16m::Ticks = 200;
	Check("pause: resumed, too early", VQA::Play(handle, 1, 0) == -10 && (handle->Flags & 0x40) == 0);
	W16m::Ticks = 202;
	Check("pause: frame 1", VQA::Play(handle, 1, 0) == 1 && Same(buffer, W16m::PlainPicture(1)));
	// Mode 3 (like 0) runs the loop until the movie ends, waiting on the
	// clock (a tick a reading here): frames 2, 3 and 4 drawn, then -2.
	W16m::TickStep = 1;
	Check("pause: mode 3 to the end", VQA::Play(handle, 3, 0) == -2 && handle->Unknown18 == 5
		&& Same(buffer, W16m::PlainPicture(4)));
}

// --- 0x7C30D0 -----------------------------------------------------------------

void TestSeek()
{
	Opened movie(W16m::Plain(5));
	VQAHandle * const handle = movie.Handle;
	if (handle == nullptr) {
		Check("seek: opened", false);
		return;
	}
	unsigned char buffer[32] = {};
	VQA::SetDrawBuffer(handle, buffer, 8, 4, 0, 0);
	Check("seek: past the stop", VQA::SeekFrame(handle, 5, 0) == -6);
	// To frame 3: its group's codebook (eight frames a codebook: frame 0's)
	// read again, frames 3 and 4 loaded, the clock at 3 x 4 = 12.
	Check("seek: frame 3", VQA::SeekFrame(handle, 3, 0) == 3 && handle->DrawNode->Frame == 3);
	Check("seek: the clock", VQA::GetTime(handle) == 12);
	Check("seek: drawn", VQA::Play(handle, 1, 0) == 3 && Same(buffer, W16m::PlainPicture(3)));
	W16m::Ticks = 4;
	Check("seek: then frame 4", VQA::Play(handle, 1, 0) == 4 && Same(buffer, W16m::PlainPicture(4)));
	// Back to frame 1.
	Check("seek: back", VQA::SeekFrame(handle, 1, 0) == 1);
	Check("seek: frame 1 drawn", VQA::Play(handle, 1, 0) == 1 && Same(buffer, W16m::PlainPicture(1)));
}

// --- A blank movie of any size -----------------------------------------------------

void TestBlank()
{
	// 32 x 8 of 8 x 4 = 32 blocks, the pointers LCW-filled (VPTZ): every
	// block entry 0, whose rows are 1 2 3 4 and 5 6 7 8.
	Opened movie(W16m::Blank(32, 8, 4));
	VQAHandle * const handle = movie.Handle;
	if (handle == nullptr) {
		Check("blank: opened", false);
		return;
	}
	std::vector<unsigned char> buffer(32 * 8, 0xEE);
	VQA::SetDrawBuffer(handle, buffer.data(), 32, 8, 0, 0);
	Check("blank: frame 0", VQA::Play(handle, 1, 0) == 0);
	bool ok = true;
	for (int y = 0; y < 8; ++y) {
		for (int x = 0; x < 32; ++x) {
			ok = ok && buffer[static_cast<std::size_t>(y * 32 + x)] == 1 + (y & 1) * 4 + (x & 3);
		}
	}
	Check("blank: the picture", ok);
}

// --- VQAClass: 0x759940, 0x759C30 ------------------------------------------------

char const ClipName[] = "w16mclip.vqa";

unsigned char Picture[32];
int Locks = 0;
int Unlocks = 0;
int Frames = 0;

void * LockPicture()
{
	++Locks;
	return Picture;
}
void UnlockPicture()
{
	++Unlocks;
}
void CountFrame()
{
	++Frames;
}

// The counts and the stepped clock start over.
struct ClassState
{
	ClassState()
	{
		W16m::Ticks = 0;
		W16m::TickStep = 0;
		Locks = 0;
		Unlocks = 0;
		Frames = 0;
		std::memset(Picture, 0, sizeof(Picture));
	}
};

// An opened movie without sound runs on the clock the sound handler gave
// it (0x412540, the real time); the fixture's stepped clock takes its
// place. True when the handler had given the clock without sound.
bool StepClock(VQAClass & movie)
{
	if (movie.Handle == nullptr) {
		return false;
	}
	bool const noSound = movie.Handle->Config.Timer == &VQASound::NoSoundClock && movie.Handle->Config.TimerRate == 60;
	movie.Handle->Config.Timer = &W16m::Clock;
	return noSound;
}

// A movie of the clip file with three frame buffers (the constructor's 14
// would refuse a five-frame movie) and the picture as its draw buffer.
struct ClassMovie
{
	ClassMovie() : Movie(ClipName, 0, &LockPicture, &UnlockPicture, &CountFrame, -1, -1)
	{
		Movie.Config.Unknown48 = 3;
	}
	~ClassMovie()
	{
		Movie.Close();
	}
	VQAClass Movie;
};

void TestClassPlay()
{
	ClassState state;
	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = true;
	VQAClass::ClearOptions();
	{
		ClassMovie made;
		VQAClass & movie = made.Movie;
		Check("class: opened", movie.Open() && movie.FrameCount == 5 && movie.GetWidth() == 8 && movie.GetHeight() == 4);
		// No sound in the file: the sound handler told so (command 1), the
		// clock without sound given.
		Check("class: no sound", StepClock(movie));
		movie.SetDrawBuffer(Picture, 8, 4, 0, 0);
		// The clock moves a tick a reading: every frame comes in turn, none
		// skipped; the loop ends with the movie (-2): 0.
		W16m::TickStep = 1;
		int const pumps = MessagePumpCount;
		Check("class: played through", movie.Play(-1, true) == 0);
		Check("class: every frame", Frames == 5 && movie.CurrentFrame == 5 && Same(Picture, W16m::PlainPicture(4))
			&& Locks == 5 && Unlocks == 5 && movie.Handle->Unknown1C == 0);
		Check("class: the pump ran", MessagePumpCount - pumps >= 5);
		// The palette (frame 0's) came through the event handler: scaled,
		// then handed to the screen, the flag cleared.
		Check("class: the palette", !movie.PaletteChanged && movie.Palette[1] == 4 && movie.Palette[0x3F] == 0xFC);
	}
	{
		// Up to frame 2 only: the end clamped to the frames, then the stop.
		ClassMovie made;
		VQAClass & movie = made.Movie;
		movie.Open();
		StepClock(movie);
		movie.SetDrawBuffer(Picture, 8, 4, 0, 0);
		W16m::Ticks = 0;
		W16m::TickStep = 1;
		Frames = 0;
		Check("class: to frame 2", movie.Play(2, true) == 0 && Frames == 3 && movie.CurrentFrame == 3
			&& Same(Picture, W16m::PlainPicture(2)));
	}
	DSurface::IsFocused = savedFocus;
}

void TestClassAdvance()
{
	ClassState state;
	bool const savedFocus = DSurface::IsFocused;
	bool const savedPausedOnce = VQAClass::PausedOnce;
	DSurface::IsFocused = true;
	VQAClass::PausedOnce = false;
	VQAClass::ClearOptions();
	{
		ClassMovie made;
		VQAClass & movie = made.Movie;
		movie.Open();
		StepClock(movie);
		movie.SetDrawBuffer(Picture, 8, 4, 0, 0);
		char done = 9;
		Check("advance: frame 0", movie.AdvanceFrame(&done) && done == 0 && movie.AdvanceStarted && movie.CurrentFrame == 1
			&& Same(Picture, W16m::PlainPicture(0)));
		// Too early (-10): not done.
		Check("advance: too early", !movie.AdvanceFrame(&done) && done == 0 && movie.CurrentFrame == 1);
		W16m::Ticks = 4;
		Check("advance: frame 1", movie.AdvanceFrame(&done) && movie.CurrentFrame == 2 && Same(Picture, W16m::PlainPicture(1)));
		// Paused with the focus: unpaused, then the frame.
		movie.Paused = true;
		W16m::Ticks = 8;
		Check("advance: unpaused", movie.AdvanceFrame(&done) && !movie.Paused && movie.CurrentFrame == 3);
		// The focus lost: the library paused once (0x40), Paused set.
		DSurface::IsFocused = false;
		Check("advance: focus lost", !movie.AdvanceFrame(&done) && done == 0 && movie.Paused && VQAClass::PausedOnce
			&& (movie.Handle->Flags & 0x40) != 0);
		// Quirk: PausedOnce stays; unpaused by hand and the focus lost
		// again, nothing is paused.
		movie.Paused = false;
		movie.Handle->Flags &= ~0x40u;
		Check("advance: not paused again", !movie.AdvanceFrame(&done) && !movie.Paused
			&& (movie.Handle->Flags & 0x40) == 0);
		DSurface::IsFocused = true;
		W16m::Ticks = 12;
		Check("advance: frame 3", movie.AdvanceFrame(&done) && movie.CurrentFrame == 4);
		W16m::Ticks = 16;
		Check("advance: frame 4", movie.AdvanceFrame(&done) && movie.CurrentFrame == 5);
		// The end (-2): done.
		W16m::Ticks = 20;
		Check("advance: done", !movie.AdvanceFrame(&done) && done == 1);
	}
	DSurface::IsFocused = savedFocus;
	VQAClass::PausedOnce = savedPausedOnce;
}

} // namespace

int main()
{
	if (!W16m::WriteMovie(ClipName, W16m::Plain(5).Build())) {
		std::printf("FAIL cannot write %s\n", ClipName);
		return 1;
	}
	// VERIFIES 0x7C2590
	// VERIFIES 0x7C2C60
	// VERIFIES 0x7BD690
	// VERIFIES 0x7BDF80
	// VERIFIES 0x7BE670
	// VERIFIES 0x7C0490
	// VERIFIES 0x7BF740
	// VERIFIES 0x7C0C80
	TestOpenAndClose();
	// VERIFIES 0x7C2D00
	// VERIFIES 0x7BEA40
	// VERIFIES 0x7BEA80
	// VERIFIES 0x7BEE20
	// VERIFIES 0x7BEFE0
	// VERIFIES 0x7BF0B0
	// VERIFIES 0x7BE940
	// VERIFIES 0x7C3750
	// VERIFIES 0x7BF470
	TestPlay();
	TestSkip();
	TestPause();
	// VERIFIES 0x7C30D0
	// VERIFIES 0x7C0530
	// VERIFIES 0x7C0740
	TestSeek();
	TestBlank();
	// VERIFIES 0x759940
	TestClassPlay();
	// VERIFIES 0x759C30
	TestClassAdvance();
	std::remove(ClipName);
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
