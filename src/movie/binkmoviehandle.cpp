// The Bink movie player handle (see movie/binkmoviehandle.h), wave 15b,
// middle range.

#include "movie/binkmoviehandle.h"

#include "movie/binkplayer.h"
#include "movie/movie.h"
#include "runtime/fixes.h"
#include "platform/bink.h"

namespace {

BinkPlayer * PlayerOf(MovieHandle const * handle)
{
	return static_cast<BinkPlayer *>(handle->Player); // +0x10
}

} // namespace

// gamemd 0x5C0510 BinkMovieHandle::BinkMovieHandle(BinkPlayer *) (?)
// The executable's constructor leaves the base's State alone, and Width
// and Height without a player (the member initializers here clear them).
BinkMovieHandle::BinkMovieHandle(BinkPlayer * player)
{
	Player = player;
	// The movie read unchecked (the fix BinkHandleNoMovie, noted where
	// InitMovieHandle makes the handle, leaves the size 0 without one).
	if (!Fixes::Enabled || (player != nullptr && player->Movie != nullptr)) {
		Width = static_cast<int>(player->Movie->Width);   // BinkPlayer +0x04, BinkMovie +0x00
		Height = static_cast<int>(player->Movie->Height); // +0x04
	}
}

// The destructor's body (0x5C0600) and the deleting destructor that has
// it in line (0x5C0A30, which then frees the object with its flag bit 0).
// gamemd 0x5C0600 BinkMovieHandle::~BinkMovieHandle() (?)
// gamemd 0x5C0A30 BinkMovieHandle::~BinkMovieHandle() (deleting) (?)
BinkMovieHandle::~BinkMovieHandle()
{
	delete PlayerOf(this); // +0x10; 0x432700, 0x7C8B3D
}

// gamemd 0x5C0580 BinkMovieHandle::AdvanceFrame() (?)
bool BinkMovieHandle::AdvanceFrame()
{
	return PlayerOf(this)->Update(); // 0x433040
}

// gamemd 0x5C0590 BinkMovieHandle::Waiting() (?)
bool BinkMovieHandle::Waiting()
{
	return PlayerOf(this)->CheckFrameDue() != 0; // 0x433020
}

// gamemd 0x5C0540 BinkMovieHandle::Pause(int) (?)
void BinkMovieHandle::Pause(int pause)
{
	PlayerOf(this)->Pause(static_cast<unsigned char>(pause) != 0); // 0x432C30 reads the byte
}

// gamemd 0x5C0550 BinkMovieHandle::Stop() (?)
void BinkMovieHandle::Stop()
{
	Game::CurrentMovie = this; // 0xABF3F8
	PlayerOf(this)->Play();    // 0x432C70
	Game::CurrentMovie = nullptr;
}

// gamemd 0x5C0570 BinkMovieHandle::FramesLeft() (?)
bool BinkMovieHandle::FramesLeft()
{
	return PlayerOf(this)->IsDone(); // 0x432C50
}

// gamemd 0x5C05A0 BinkMovieHandle::SetPosition(int, int) (?)
void BinkMovieHandle::SetPosition(int x, int y)
{
	PlayerOf(this)->SetPosition(x, y); // 0x432AB0
}

// gamemd 0x5C05D0 BinkMovieHandle::SeekToFrame(int) (?)
void BinkMovieHandle::SeekToFrame(int frame)
{
	PlayerOf(this)->GoToFrame(static_cast<unsigned>(frame)); // 0x432BD0
}

// gamemd 0x5C05C0 BinkMovieHandle::InitSubtitles(SubtitleCallback) (?)
void BinkMovieHandle::InitSubtitles(SubtitleCallback callback)
{
	PlayerOf(this)->SetSubtitleCallback(callback); // 0x432C10
}

// gamemd 0x5C05E0 BinkMovieHandle::Timing() (?)
int BinkMovieHandle::Timing()
{
	return static_cast<int>(PlayerOf(this)->FrameMilliseconds()); // 0x432BF0
}

// gamemd 0x5C05F0 BinkMovieHandle::Blit() (?)
void BinkMovieHandle::Blit()
{
	PlayerOf(this)->Redraw(); // 0x433060
}
