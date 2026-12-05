// The VQA movie player (see movie/vqaplayer.h), wave 15b, middle range.

#include "movie/vqaplayer.h"

#include "audio/audiocontroller.h"
#include "display/displayclass.h"
#include "drawing/drawing.h"
#include "file/ccfileclass.h"
#include "graphics/surface.h"
#include "movie/movie.h"
#include "movie/binkplayer.h"
#include "movie/moviescreen.h"
#include "movie/vqaclass.h"
#include "movie/moviesubtitles.h"
#include "theme/themeclass.h"
#include "ui/wwmouseclass.h"

#include <new>

namespace {

VQAPlayer * Current()
{
	return static_cast<VQAPlayer *>(Game::CurrentVQA); // 0xABF3F4
}

bool IsZero(RectangleStruct const & rect)
{
	return rect.X == 0 && rect.Y == 0 && rect.Width == 0 && rect.Height == 0;
}

} // namespace

int VQAPlayer::UnknownABF3FC = 0; // 0xABF3FC

// gamemd 0x5C01F0 VQAPlayer::~VQAPlayer() (?)
VQAPlayer::~VQAPlayer()
{
	if (Movie != nullptr) {
		Movie->Close(); // 0x759E60
		delete Movie;   // 0x759510, 0x7C8B3D; not nulled
	}
	if (Subtitles != nullptr) {
		Subtitles->Free(); // 0x6C9AE0
		delete Subtitles;  // 0x7C8B3D
		Subtitles = nullptr;
	}
}

// gamemd 0x5BFAA0 VQAPlayer::Create(const char *, Surface *, RectangleStruct, RectangleStruct, int, char) (?)
VQAPlayer * VQAPlayer::Create(char const * name, Surface * surface, RectangleStruct source, RectangleStruct area,
	int volume, char flip)
{
	VQAPlayer * const player = new (std::nothrow) VQAPlayer; // 0x7C8E17 (0x4C bytes); 0x5C01A0 in line
	if (player == nullptr) {
		return nullptr;
	}
	bool exists;
	{
		CCFileClass file(name); // 0x4739F0
		exists = file.Exists(false); // slot 5
	}
	if (!exists) {
		return nullptr; // Quirk: the player is not freed
	}
	int flags = 0;
	if (!Audio::HasDevice()) { // 0x407000
		VQAClass::SetOption(3); // 0x75A7D0
	}
	if (VQAClass::Option(0)) { // 0x75A810
		flags = 1;
	}
	if (UnknownABF3FC == 1) {
		flags |= 2;
	}
	VQAClass::FrameCallback const onFrame = flip == 1 ? &FlipFrame : nullptr; // 0x5BF950
	player->Movie = new (std::nothrow) VQAClass(name, flags, &LockTarget, &UnlockTarget, onFrame, -1, -1); // 0x554 bytes; 0x5BF850, 0x5BF8B0
	if (player->Movie == nullptr) {
		delete player; // 0x5C01F0, 0x7C8B3D
		return nullptr;
	}
	player->Movie->SetVolume(volume); // 0x759830
	if (!player->Movie->Open()) { // 0x7597A0
		delete player;
		return nullptr;
	}
	int const width = player->Movie->GetWidth();   // 0x759F70
	int const height = player->Movie->GetHeight(); // 0x759F80
	int mode = player->Movie->GetColorMode();      // 0x759EA0
	if (mode == 4) {
		mode = 1;
	}
	if (IsZero(source)) {
		source = RectangleStruct{0, 0, width, height};
	}
	if (IsZero(area)) {
		area.Y = (surface->GetHeight() - height) / 2; // slot 32
		area.Width = width;
		area.X = (surface->GetWidth() - width) / 2;   // slot 31
		area.Height = height;
	}
	RectangleStruct const picture{0, 0, width, height};
	int const surfaceHeight = surface->GetHeight();
	int const surfaceWidth = surface->GetWidth();
	Drawing::Intersect(&player->Source, source, picture, nullptr, nullptr); // 0x421B60; +0x24
	// The surface's rectangle cut to `area` (in line).
	player->Area = MovieScreen::ClipArea(area, 0, 0, surfaceWidth, surfaceHeight); // +0x34
	if (mode == 1 || mode == 4) {
		player->Movie->SetPixelFormat(Drawing::GetColorMode()); // 0x4BBC90, 0x759F20
	}
	player->Target = surface; // +0x08
	int const bufferHeight = surface->GetHeight();      // slot 32
	int const pitch = surface->GetPitch();               // slot 29
	int const bytes = surface->GetBytesPerPixel();       // slot 28
	player->Movie->SetDrawBuffer(nullptr, pitch / bytes, bufferHeight, 0, 0); // 0x759EB0
	player->Subtitles = MovieSubtitles::Load(name); // 0x6C99D0; +0x48
	if (player->Subtitles != nullptr) {
		player->Movie->Subtitles = player->Subtitles; // +0x00
	}
	player->Opened = true; // +0x45
	return player;
}

// gamemd 0x5BFF00 VQAPlayer::Free(VQAPlayer *) (?)
void VQAPlayer::Free(VQAPlayer * player)
{
	if (player == nullptr) {
		return;
	}
	if (player->Movie != nullptr) {
		player->Movie->Close(); // 0x759E60
		delete player->Movie;   // 0x759510, 0x7C8B3D
		player->Movie = nullptr;
	}
	if (player->Subtitles != nullptr) {
		player->Subtitles->Free(); // 0x6C9AE0
		delete player->Subtitles;  // 0x7C8B3D
		player->Subtitles = nullptr;
	}
	player->Opened = false; // +0x45
}

// gamemd 0x5BFF60 VQAPlayer::Play(bool, int, bool) (?)
void VQAPlayer::Play(bool hideMouse, int theme, bool cannotSkip)
{
	if (Game::CurrentVQA != nullptr) {
		return;
	}
	Opened = true;
	Game::CurrentVQA = this;
	int start = 0;
	int end = -1;
	int loops = 0;
	if (VQAClass::Option(2)) {
		start = StartFrame; // +0x10
		if (EndFrame >= 0) { // +0x14
			end = EndFrame;
		}
		loops = LoopCount; // +0x1C
		if (Mode == 1) { // +0x0C
			if (UseRange == 0) { // +0x18
				Movie->PlayMarker(Marker, loops); // +0x20; 0x759850
			} else {
				Movie->PlayRange(start, end, loops); // 0x759880
			}
		}
	}
	if (hideMouse) {
		WWMouseClass::Instance->HideCursor(); // 0x887640; slot 3
	}
	if (theme != -1) {
		ThemeClass::Instance.Queue(theme); // 0xA83D10; 0x720B20
	}
	for (;;) {
		if (Mode == 2 || start != 0) {
			Movie->GoToFrame(start); // 0x7598D0
		}
		int const result = Movie->Play(end, cannotSkip); // 0x759940
		if (Mode == 1) {
			loops = 0;
		}
		Movie->Reset(); // 0x759E80
		if (result == 1) {
			break; // Escape
		}
		if (loops > 0) {
			--loops;
		}
		if (loops == 0) {
			break;
		}
	}
	if (hideMouse) {
		WWMouseClass::Instance->ShowCursor(); // slot 4
	}
	Game::CurrentVQA = nullptr;
}

// gamemd 0x5C00C0 VQAPlayer::Pause(VQAPlayer *) (?)
void VQAPlayer::Pause(VQAPlayer * player)
{
	if (player != nullptr && player->Movie != nullptr) {
		player->Movie->Pause(); // 0x759E10, a jump
	}
}

// gamemd 0x5BF8C0 VQAPlayer::BlitFrame() (?)
void VQAPlayer::BlitFrame()
{
	if (VQAClass::Option(0xF)) { // 0x75A810
		return;
	}
	Point2D const corner = MovieScreen::WindowCorner(); // 0x7E14C4, 0x7E14B8
	VQAPlayer * const player = Current();
	RectangleStruct const screen{player->Area.X + corner.X, player->Area.Y + corner.Y, player->Area.Width,
		player->Area.Height}; // +0x34
	DSurface::Primary->CopyFromPart(&screen, player->Target, &player->Source, false, true); // 0x887308; slot 2
}

// gamemd 0x5C00D0 VQAPlayer::Unpause(VQAPlayer *) (?)
void VQAPlayer::Unpause(VQAPlayer * player)
{
	if (player != nullptr && player->Movie != nullptr) {
		player->Movie->Unpause(); // 0x759E50, a jump
	}
}

// gamemd 0x5C00E0 VQAPlayer::BlitCurrent() (?)
void VQAPlayer::BlitCurrent()
{
	if (Game::CurrentVQA == nullptr) { // 0xABF3F4
		return;
	}
	DSurface::Alternate->Fill(0); // 0x887310; slot 6
	DisplayClass::UpdatePrimarySurface(false, DSurface::Alternate, nullptr); // 0x4F4780
	if (VQAClass::Option(0xF)) { // 0x75A810
		return;
	}
	Point2D const corner = MovieScreen::WindowCorner(); // 0x7E14C4, 0x7E14B8
	VQAPlayer * const player = Current();
	RectangleStruct const screen{player->Area.X + corner.X, player->Area.Y + corner.Y, player->Area.Width,
		player->Area.Height}; // +0x34
	DSurface::Primary->CopyFromPart(&screen, player->Target, &player->Source, false, true); // 0x887308; slot 2
}

// gamemd 0x5C0080 VQAPlayer::AdvanceFrame(char *) (?)
bool VQAPlayer::AdvanceFrame(char * done)
{
	if (Game::CurrentVQA != nullptr) {
		return false;
	}
	Game::CurrentVQA = this;
	bool const result = Movie->AdvanceFrame(done); // 0x759C30
	Game::CurrentVQA = nullptr;
	return result;
}

// gamemd 0x5BF850 VQAPlayer::LockTarget() (?)
void * VQAPlayer::LockTarget()
{
	Surface * const target = Current()->Target; // +0x08
	void * const pixels = target->Lock(0, 0); // slot 23
	VQAPlayer * const player = Current();
	int const x = player->Source.X; // +0x24
	int const y = player->Source.Y; // +0x28
	int const height = target->GetHeight();          // slot 32
	int const pitch = target->GetPitch();             // slot 29
	int const bytes = target->GetBytesPerPixel();     // slot 28
	player->Movie->SetDrawBuffer(nullptr, pitch / bytes, height, x, y); // 0x759EB0
	return pixels;
}

// gamemd 0x5BF8B0 VQAPlayer::UnlockTarget() (?)
void VQAPlayer::UnlockTarget()
{
	Current()->Target->Unlock(); // slot 24
}

// gamemd 0x5BF950 VQAPlayer::FlipFrame() (?)
void VQAPlayer::FlipFrame()
{
	if (VQAClass::Option(0xF)) {
		return;
	}
	VQAPlayer * player = Current();
	DSurface::Hidden->CopyFromPart(&player->Source, player->Target, &player->Source, false, true); // 0x88730C; slot 2
	player = Current();
	MovieSubtitles * const subtitles = player->Subtitles; // +0x48
	if (subtitles != nullptr) {
		if (subtitles->Lines != nullptr) {
			Surface * const picture = subtitles->Picture; // +0x10
			RectangleStruct rect;
			RectangleStruct const from = *picture->GetRect(&rect); // slot 30
			RectangleStruct to;
			to.X = (DSurface::Hidden->GetWidth() - from.Width) / 2; // slot 31
			to.Y = DSurface::Hidden->GetHeight() - from.Height;     // slot 32
			to.Width = from.Width;
			to.Height = from.Height;
			DSurface::Hidden->CopyFromPart(&to, picture, &from, true, true);
		}
	}
	Point2D const corner = MovieScreen::WindowCorner(); // 0x7E14C4, 0x7E14B8
	player = Current();
	RectangleStruct const screen{player->Area.X + corner.X, player->Area.Y + corner.Y, player->Area.Width,
		player->Area.Height}; // +0x34
	DSurface::Primary->CopyFromPart(&screen, DSurface::Hidden, &player->Source, false, true); // 0x887308
}
