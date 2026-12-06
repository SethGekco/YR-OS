// VQAClass::PlayTo (0x759BC0, no caller in the executable): the target
// frame (-1: FrameCount - 1), the seek of GoToFrame in line unless the
// movie is at that frame, the frame stored whatever the seek answered (the
// -6 test is dead: both paths store it), Play(frame, false), then a current
// frame at or past FrameCount, compared unsigned, back to 0. Expected values
// by hand from the disassembly of 0x759BC0 and of the library calls it
// makes: VQA::SetStop (0x7C3690) sets the stop frame only for 1 ..
// Frames (so Play(0) leaves the stop where it was) and VQA::SeekFrame
// (0x7C30D0) answers -6, moving nothing, for a frame past the stop frame
// (+0x11C), while the reader (0x7BF740) stops reading past the stop
// frame but frames already loaded are drawn. The movie is the w16m plain
// movie (tests/w16m_vqafixture.h): five 8 x 4 frames at 15 a second,
// three frame buffers, read from memory
// through the fixture's stream; once opened it runs on the fixture's
// stepped clock (a tick a reading, a frame every four), so every frame is
// drawn in turn. The frames drawn are taken at the movie's lock (the frame
// the library is about to draw). Play is asked with cannotSkip false, so
// the input manager is lent; with the focus lost and Escape queued, Play
// draws nothing (the library is paused once) and answers 1, which leaves
// the frame PlayTo stored in view.
// VERIFIES 0x759BC0
#include "audio/vqasound.h"
#include "graphics/surface.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "ui/inputmanagerclass.h"

#include "w16m_vqafixture.h"

#include <cstdio>
#include <cstring>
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

unsigned char Picture[32];
VQAClass * Playing = nullptr;
std::vector<int> Drawn;

// The movie's lock: the frame about to be drawn noted.
void * LockPicture()
{
	if (Playing != nullptr && Playing->Handle != nullptr && Playing->Handle->DrawNode != nullptr) {
		Drawn.push_back(Playing->Handle->DrawNode->Frame);
	}
	return Picture;
}

void UnlockPicture() {}

std::vector<int> Frames(int first, int last)
{
	std::vector<int> frames;
	for (int f = first; f <= last; ++f) {
		frames.push_back(f);
	}
	return frames;
}

// A plain movie of five frames, opened from memory, on the stepped clock,
// drawing into Picture.
struct Movie
{
	Movie() : Class("W27B25.VQA", 0, &LockPicture, &UnlockPicture, nullptr, -1, -1)
	{
		W16m::Use(W16m::Plain(5).Build());
		Class.Config.StreamHandler = &W16m::StreamHandler;
		Class.Config.Unknown48 = 3; // three frame buffers (14 would refuse five frames)
		Opened = Class.Open();
		if (Opened) {
			// No sound in the movie: the handler gave the clock without
			// sound; the stepped clock in its place.
			NoSound = Class.Handle->Config.Timer == &VQASound::NoSoundClock;
			Class.Handle->Config.Timer = &W16m::Clock;
			Class.SetDrawBuffer(Picture, 8, 4, 0, 0);
		}
		W16m::Ticks = 0;
		W16m::TickStep = 1;
		Drawn.clear();
		std::memset(Picture, 0, sizeof(Picture));
		Playing = &Class;
	}
	~Movie()
	{
		Playing = nullptr;
		Class.Close();
	}
	VQAClass Class;
	bool Opened = false;
	bool NoSound = false;
};

bool Shows(int frame)
{
	W16m::ByteList const picture = W16m::PlainPicture(frame);
	return std::memcmp(Picture, picture.data(), picture.size()) == 0;
}

void TestPlayTo()
{
	{
		// At frame 0, to frame 2: the seek to 2 (within the stop, 4) loads
		// frames 2, 3 and 4 into the three buffers while the stop is still
		// 4; Play's stop, 2, comes after and only ends the reading (the
		// reader stops past the stop frame, 0x7BF981), so the frames
		// already loaded are drawn: 2 to 4, the current frame 5, then 0.
		Movie movie;
		VQAClass & m = movie.Class;
		Check("opened", movie.Opened && movie.NoSound && m.FrameCount == 5 && m.CurrentFrame == 0
			&& m.Handle->StopFrame == 4);
		m.PlayTo(2);
		Check("to 2: the seek, frames 2 to 4", Drawn == Frames(2, 4) && Shows(4));
		Check("to 2: the stop 2, the current frame 5 then 0", m.Handle->StopFrame == 2 && m.CurrentFrame == 0);

		// Past the stop (2) the seek answers -6 and moves nothing; the
		// frame is stored all the same (GoToFrame would keep 0). Play then
		// sets the stop to 4 and, the focus lost and Escape queued, draws
		// nothing (the library paused) and answers 1: the current frame
		// stays 4 (below 5).
		InputManagerClass & input = *InputManagerClass::Instance;
		DSurface::IsFocused = false;
		Drawn.clear();
		input.Put(0x81B);
		m.PlayTo(4);
		Check("to 4 past the stop: stored though the seek failed", m.CurrentFrame == 4 && Drawn.empty()
			&& m.Handle->StopFrame == 4);
		Check("to 4: Escape taken, the movie paused", input.Check() == 0 && m.Paused && (m.Handle->Flags & 0x40) != 0);
		// Frame 5 (past the stop, 4): -6 again, 5 stored, Play's end the
		// last frame (4); 5 is at FrameCount: 0.
		input.Put(0x81B);
		m.PlayTo(5);
		Check("to 5: at the frame count, 0", m.CurrentFrame == 0 && Drawn.empty() && m.Handle->StopFrame == 4);
		// A negative current frame equal to the target: no seek; after the
		// play the comparison is unsigned, so -3 becomes 0.
		m.CurrentFrame = -3;
		input.Put(0x81B);
		m.PlayTo(-3);
		Check("-3: unsigned, 0", m.CurrentFrame == 0 && Drawn.empty());
		DSurface::IsFocused = true;
	}
	{
		// The current frame already the target (set by hand, the library at
		// frame 0): no seek, so Play draws from 0 to the stop, 2.
		Movie movie;
		VQAClass & m = movie.Class;
		m.CurrentFrame = 2;
		m.PlayTo(2);
		Check("at 2 already: no seek, frames 0 to 2", Drawn == Frames(0, 2) && Shows(2) && m.CurrentFrame == 3
			&& m.Handle->StopFrame == 2);
	}
	{
		// To frame 0 from 0: no seek; Play(0) leaves the stop at 4
		// (SetStop takes 1 .. 5 only), so the whole movie plays; the
		// current frame 5 becomes 0.
		Movie movie;
		VQAClass & m = movie.Class;
		m.PlayTo(0);
		Check("to 0: the whole movie, back to 0", Drawn == Frames(0, 4) && Shows(4) && m.CurrentFrame == 0
			&& m.Handle->StopFrame == 4);
	}
	{
		// -1: the last frame, 4: the seek there, frame 4 alone, 5 becomes 0.
		Movie movie;
		VQAClass & m = movie.Class;
		m.PlayTo(-1);
		Check("to -1: the last frame", Drawn == Frames(4, 4) && Shows(4) && m.CurrentFrame == 0
			&& m.Handle->StopFrame == 4);
	}
}

} // namespace

int main()
{
	unsigned char savedOptions[3];
	std::memcpy(savedOptions, VQAClass::Options, sizeof(savedOptions));
	VQAClass::ClearOptions();
	bool const savedFocus = DSurface::IsFocused;
	DSurface::IsFocused = true;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	static InputManagerClass input;
	InputManagerClass::Instance = &input;
	TestPlayTo();
	InputManagerClass::Instance = savedInput;
	DSurface::IsFocused = savedFocus;
	std::memcpy(VQAClass::Options, savedOptions, sizeof(savedOptions));
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
