// The VQA movie player handle (see movie/vqmoviehandle.h), wave 15b,
// middle range.

#include "movie/vqmoviehandle.h"

#include "display/displayclass.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "movie/moviescreen.h"
#include "movie/vqaclass.h"
#include "movie/vqaplayer.h"
#include "movie/moviesubtitles.h"
#include "runtime/fixes.h"

namespace {

VQAPlayer * PlayerOf(MovieHandle const * handle)
{
	return static_cast<VQAPlayer *>(handle->Player); // +0x10
}

} // namespace

VQMovieHandle::VQMovieHandle(VQAPlayer * player)
{
	Done = false; // +0x14
	Player = player;
	Width = player->Movie->GetWidth();   // 0x759F70
	Height = player->Movie->GetHeight(); // 0x759F80
}

// gamemd 0x5C09B0 VQMovieHandle::~VQMovieHandle() (?)
VQMovieHandle::~VQMovieHandle()
{
	// The body 0x5C0490 in line: VQAPlayer::Free's body. The player block
	// is not freed (a leak of the original).
	VQAPlayer::Free(PlayerOf(this));
}

// gamemd 0x5C02F0 VQMovieHandle::AdvanceFrame() (?)
bool VQMovieHandle::AdvanceFrame()
{
	VQAPlayer * const player = PlayerOf(this);
	if (player->Movie->Paused) { // +0x550; read unchecked
		return false;
	}
	if (!player->Opened) { // +0x45
		return false;
	}
	// VQAPlayer::AdvanceFrame (0x5C0080) in line.
	return player->AdvanceFrame(reinterpret_cast<char *>(&Done)); // +0x14
}

// gamemd 0x5C0330 VQMovieHandle::Waiting() (?)
bool VQMovieHandle::Waiting()
{
	return false; // a bare ret: EAX as the caller left it
}

// gamemd 0x5C0280 VQMovieHandle::Pause(int) (?)
void VQMovieHandle::Pause(int pause)
{
	VQAPlayer * const player = PlayerOf(this);
	if (player == nullptr || player->Movie == nullptr) {
		return;
	}
	if (static_cast<unsigned char>(pause) != 0) { // the byte is tested
		player->Movie->Pause(); // 0x759E10
	} else {
		player->Movie->Unpause(); // 0x759E50
	}
}

// gamemd 0x5C02C0 VQMovieHandle::Stop() (?)
void VQMovieHandle::Stop()
{
	Game::CurrentMovie = this; // 0xABF3F8
	PlayerOf(this)->Play(true, -1, false); // 0x5BFF60
	Game::CurrentMovie = nullptr;
}

// gamemd 0x5C02E0 VQMovieHandle::FramesLeft() (?)
bool VQMovieHandle::FramesLeft()
{
	return Done; // +0x14
}

// gamemd 0x5C0340 VQMovieHandle::SetPosition(int, int) (?)
void VQMovieHandle::SetPosition(int x, int y)
{
	VQAPlayer * const player = PlayerOf(this);
	player->Source.X = x; // +0x24
	player->Source.Y = y; // +0x28
	player->Area = player->Source; // +0x34
}

// gamemd 0x5C03A0 VQMovieHandle::SeekToFrame(int) (?)
void VQMovieHandle::SeekToFrame(int frame)
{
	PlayerOf(this)->Movie->Reset();          // 0x759E80
	PlayerOf(this)->Movie->GoToFrame(frame); // 0x7598D0
}

// gamemd 0x5C0380 VQMovieHandle::InitSubtitles(SubtitleCallback) (?)
void VQMovieHandle::InitSubtitles(SubtitleCallback callback)
{
	MovieSubtitles * const subtitles = PlayerOf(this)->Subtitles; // +0x48
	// FIX VqSubtitlesNone: without subtitles the executable writes the
	// callback through the null pointer; this sets nothing then.
	if (!Fixes::Enabled || subtitles != nullptr) {
		subtitles->SetCallback(callback); // 0x6C9D30
	}
}

// gamemd 0x5C03C0 VQMovieHandle::Timing() (?)
int VQMovieHandle::Timing()
{
	return 0x21;
}

// gamemd 0x5C03D0 VQMovieHandle::Blit() (?)
void VQMovieHandle::Blit()
{
	if (Game::CurrentVQA == nullptr) { // 0xABF3F4
		return;
	}
	DSurface::Alternate->Fill(0); // 0x887310; slot 6
	DisplayClass::UpdatePrimarySurface(false, DSurface::Alternate, nullptr); // 0x4F4780
	if (VQAClass::Option(0xF)) {
		return;
	}
	Point2D const corner = MovieScreen::WindowCorner(); // 0x7E14C4, 0x7E14B8
	VQAPlayer * const player = static_cast<VQAPlayer *>(Game::CurrentVQA);
	RectangleStruct const screen{player->Area.X + corner.X, player->Area.Y + corner.Y, player->Area.Width,
		player->Area.Height}; // +0x34
	DSurface::Primary->CopyFromPart(&screen, player->Target, &player->Source, false, true); // 0x887308; slot 2
}
