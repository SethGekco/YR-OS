// The Bink movie player (see movie/binkplayer.h), wave 15b, middle range.

#include "movie/binkplayer.h"

#include "movie/moviescreen.h"

#include "audio/audiocontroller.h"
#include "file/rawfileclass.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "mix/mixfileclass.h"
#include "pending/seams_middle.h"
#include "platform/bink.h"
#include "platform/com.h"
#include "platform/file.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fpu.h"
#include "ui/inputmanagerclass.h"

#include <cstdint>
#include <new>

float BinkPlayer::LastVolume = 0.0f; // 0x89C490

namespace {

MovieSubtitlesFields const * Fields(MovieSubtitles const * subtitles)
{
	return reinterpret_cast<MovieSubtitlesFields const *>(subtitles);
}

// The subtitles freed (0x6C9AE0) and their object deleted (0x7C8B3D: the
// 0x34 bytes MovieSubtitles_Load took with operator new; the object has
// no destructor of its own to run).
void FreeSubtitles(MovieSubtitles *& subtitles)
{
	if (subtitles != nullptr) {
		Seam::MovieSubtitles_Free(subtitles); // 0x6C9AE0
		::operator delete(static_cast<void *>(subtitles)); // 0x7C8B3D
		subtitles = nullptr;
	}
}

// The movie's volume from the voice volume (BinkSetVolume's 0 .. 32768).
// A float times a float is exact in the x87's 53 bits: no chopping.
void SetVolume(Platform::BinkMovie * movie, float volume)
{
	Platform::Bink_Set_Volume(movie, FPU::Ftol(static_cast<double>(volume) * 32768.0)); // 0x7E3A70
}

// The pixel format BinkCopyToBuffer writes for the primary surface
// (BinkDDSurfaceType of its DirectDraw surface, +0x1C). Deliberate guard:
// without a primary surface the type of no surface is asked (the
// original read through the null pointer).
int PrimarySurfaceType()
{
	DSurface * const primary = static_cast<DSurface *>(DSurface::Primary); // 0x887308
	return Platform::Bink_DD_Surface_Type(primary != nullptr ? primary->VideoSurfacePtr : nullptr); // 0x7E15A8
}

} // namespace

// Not game functions: movie/moviescreen.h.
Point2D MovieScreen::WindowCorner()
{
	LTRBStruct client{0, 0, 0, 0};
	Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4, 0xB73550
	Point2D corner{client.Left, client.Top};
	Platform::Client_To_Screen(Game::hWnd, &corner); // 0x7E14B8
	return corner;
}

RectangleStruct MovieScreen::ClipArea(RectangleStruct const & bounds, int x, int y, int width, int height)
{
	RectangleStruct const empty{0, 0, 0, 0};
	if (bounds.Width <= 0 || bounds.Height <= 0 || width <= 0 || height <= 0) {
		return empty;
	}
	if (x < bounds.X) {
		width += x - bounds.X;
		x = bounds.X;
	}
	if (width < 1) {
		return empty;
	}
	if (y < bounds.Y) {
		height += y - bounds.Y;
		y = bounds.Y;
	}
	if (height < 1) {
		return empty;
	}
	if (x + width > bounds.X + bounds.Width) {
		width = bounds.X + bounds.Width - x;
	}
	if (width < 1) {
		return empty;
	}
	if (y + height > bounds.Y + bounds.Height) {
		height = bounds.Y + bounds.Height - y;
	}
	if (height < 1) {
		return empty;
	}
	return RectangleStruct{x, y, width, height};
}

// gamemd 0x432690 BinkPlayer::BinkPlayer(const char *) (?)
BinkPlayer::BinkPlayer(char const * name)
{
	// The original sets CannotSkip, Movie, Target, Subtitles, FrameDue,
	// File and Playing; the other fields wait for Open (they start at
	// zero here).
	Open(name);
}

// gamemd 0x4326C0 BinkPlayer::BinkPlayer(const char *, Surface *) (?)
BinkPlayer::BinkPlayer(char const * name, Surface * surface)
	: Target(surface)
{
	Open(name);
}

// gamemd 0x432700 BinkPlayer::~BinkPlayer() (?)
BinkPlayer::~BinkPlayer()
{
	FreeSubtitles(Subtitles);
	if (Movie != nullptr) {
		Platform::Bink_Close(Movie); // 0x7E15A4
		Movie = nullptr;
	}
	if (File != Platform::InvalidFileHandle) {
		Platform::File_Close(File); // CloseHandle 0x7E11E0
		File = Platform::InvalidFileHandle;
	}
}

// gamemd 0x432A60 BinkPlayer::Close() (?)
void BinkPlayer::Close()
{
	// The destructor's body again at its own address; nothing calls it.
	FreeSubtitles(Subtitles);
	if (Movie != nullptr) {
		Platform::Bink_Close(Movie);
		Movie = nullptr;
	}
	if (File != Platform::InvalidFileHandle) {
		Platform::File_Close(File);
		File = Platform::InvalidFileHandle;
	}
}

// gamemd 0x432750 BinkPlayer::Open(const char *) (?)
bool BinkPlayer::Open(char const * name)
{
	Close(); // inline in the original
	LastFrame = 0; // +0x30

	if (Audio::HasDevice()) { // 0x407000
		// BinkOpenDirectSound's address (the import at 0x7E1594) and the
		// DirectSound object (0x40A7A0).
		Platform::Bink_Set_Sound_System(&Platform::Bink_Open_Direct_Sound,
			reinterpret_cast<unsigned long>(Seam::Audio_DirectSound())); // 0x7E1590
	}

	bool loose;
	{
		RawFileClass probe(name); // 0x65CA80, destroyed by 0x65CA00
		loose = probe.Exists(false) == true; // slot 5
	}
	if (loose) {
		Movie = Platform::Bink_Open(name, 0); // 0x7E159C
	} else {
		// In a mix file: the mix file opened again by its own name
		// (CreateFileA for reading, random access), placed at the movie's
		// offset, and the handle given to Bink.
		MixFileClass * mixfile = nullptr;
		int offset = 0;
		if (MixFileClass::Offset(name, nullptr, &mixfile, &offset, nullptr)) { // 0x5B4430
			File = Platform::File_Open(mixfile->FileName, Platform::FileOpenMode::Read); // +0x0C; 0x7E11BC
			if (File != Platform::InvalidFileHandle) {
				Platform::File_Seek(File, offset, 0); // SetFilePointer 0x7E11C0
				Movie = Platform::Bink_Open(reinterpret_cast<void const *>(static_cast<std::intptr_t>(File)),
					Platform::BinkFileHandle);
			}
		}
	}
	if (Movie == nullptr) {
		// The reason is logged (0x4068E0 with 0x818B2C, dropped).
		Platform::Bink_Get_Error(); // 0x7E1598
		return false;
	}

	LastVolume = GameOptionsClass::Instance.VoiceVolume; // 0xA8EB9C
	SetVolume(Movie, LastVolume);
	// Whole divisions. Deliberate guard: a movie of fewer than one frame
	// a second (or of no frame rate) divides by zero in the original;
	// FrameTime is 0 here.
	unsigned const perSecond = Movie->FrameRateDiv != 0 ? Movie->FrameRate / Movie->FrameRateDiv : 0;
	FrameTime = perSecond != 0 ? 60 / perSecond : 0; // +0x24
	Subtitles = Seam::MovieSubtitles_Load(name); // 0x6C99D0

	int const width = static_cast<int>(Movie->Width);
	int const height = static_cast<int>(Movie->Height);
	int x = 0;
	int y = 0;
	if (Target == nullptr) {
		if (Subtitles != nullptr && Fields(Subtitles)->Lines != nullptr) {
			// With lines to show: centred on Hidden (the subtitles are
			// drawn over the frames there).
			Target = DSurface::Hidden; // 0x88730C
			x = (Target->GetWidth() - width) / 2;
			y = (Target->GetHeight() - height) / 2;
		} else {
			// Straight onto the screen, centred in the window's client
			// area (GetClientRect only: the corner is added when drawn).
			Target = DSurface::Primary; // 0x887308
			LTRBStruct client{0, 0, 0, 0}; // deliberate: zero when the call fails
			Platform::Get_Client_Rect(Game::hWnd, &client); // 0x7E14C4
			x = ((client.Right - client.Left) - width) / 2;
			y = ((client.Bottom - client.Top) - height) / 2;
		}
	}
	// Deliberate guard: without a surface (no primary surface) the area is
	// empty; the original read the rectangle through the null pointer.
	if (Target != nullptr) {
		RectangleStruct bounds{};
		Area = MovieScreen::ClipArea(*Target->GetRect(&bounds), x, y, width, height); // slot 30
	} else {
		Area = RectangleStruct{0, 0, 0, 0};
	}
	SurfaceType = PrimarySurfaceType();
	return true;
}

// gamemd 0x432AB0 BinkPlayer::SetPosition(int, int) (?)
void BinkPlayer::SetPosition(int x, int y)
{
	RectangleStruct bounds{};
	Area = MovieScreen::ClipArea(*Target->GetRect(&bounds), x, y, static_cast<int>(Movie->Width),
		static_cast<int>(Movie->Height));
}

// gamemd 0x432BD0 BinkPlayer::GoToFrame(unsigned) (?)
void BinkPlayer::GoToFrame(unsigned frame)
{
	Platform::Bink_Goto(Movie, frame, 1); // 0x7E15AC
	LastFrame = 0;
}

// gamemd 0x432BF0 BinkPlayer::FrameMilliseconds() (?)
unsigned BinkPlayer::FrameMilliseconds() const
{
	// Deliberate guard as in Open: no frame a second answers 0 where the
	// original divides by zero.
	unsigned const perSecond = Movie->FrameRateDiv != 0 ? Movie->FrameRate / Movie->FrameRateDiv : 0;
	return perSecond != 0 ? 1000 / perSecond : 0;
}

// gamemd 0x432C10 BinkPlayer::SetSubtitleCallback(void *) (?)
void BinkPlayer::SetSubtitleCallback(void * callback)
{
	if (Subtitles != nullptr) {
		Seam::MovieSubtitles_SetCallback(Subtitles, callback); // 0x6C9D30
	}
}

// gamemd 0x432C30 BinkPlayer::Pause(bool) (?)
void BinkPlayer::Pause(bool pause)
{
	Platform::Bink_Pause(Movie, pause ? 1 : 0); // 0x7E15B0, the byte widened
}

// gamemd 0x432C50 BinkPlayer::IsDone() (?)
bool BinkPlayer::IsDone() const
{
	return Movie->FrameNum >= Movie->Frames || Movie->FrameNum < LastFrame;
}

// gamemd 0x432C70 BinkPlayer::Play() (?)
void BinkPlayer::Play()
{
	if (Movie == nullptr) {
		// Logged (0x4068E0 with 0x818B2C and BinkGetError's reason, dropped).
		Platform::Bink_Get_Error();
		return;
	}
	InputManagerClass::Instance->DoSomething(); // 0x87F770, 0x54F720
	Playing = true;
	FrameDue = false;
	while (!(Movie->FrameNum >= Movie->Frames || Movie->FrameNum < LastFrame)) {
		++MessagePumpCount; // 0xAA0430
		Platform::Message message{};
		if (Peek_Message(&message, nullptr, 0, 0, 0) != 0) { // 0x53E770
			if (Get_Message(&message, nullptr, 0, 0) == 0) { // 0x53E730: WM_QUIT
				break;
			}
			Platform_TranslateMessage(&message); // 0x7E14BC
			Platform_DispatchMessage(&message);  // 0x7E14C0
			continue;
		}
		if (!Playing) {
			Platform::Sleep_For(33); // 0x7E11F0
		}
		if (Target == DSurface::Primary) {
			Point2D const corner = MovieScreen::WindowCorner();
			DrawFrame(Target, Area.X + corner.X, Area.Y + corner.Y);
		} else if (DrawFrame(Target, Area.X, Area.Y)) {
			// The frame drawn on the surface goes to the screen at the
			// window's place.
			Point2D const corner = MovieScreen::WindowCorner();
			RectangleStruct const screen{Area.X + corner.X, Area.Y + corner.Y, Area.Width, Area.Height};
			DSurface::Primary->CopyFromPart(&screen, Target, &Area, false, true); // slot 2
		}
		InputManagerClass & input = *InputManagerClass::Instance;
		if (input.Check() != 0 && !CannotSkip && input.Get() == 0x81B) { // 0x54F000, 0x54F050: Escape released
			break;
		}
	}
	InputManagerClass::Instance->DoSomething();
}

// gamemd 0x432E40 BinkPlayer::DrawFrame(Surface *, int, int) (?)
bool BinkPlayer::DrawFrame(Surface * surface, int x, int y)
{
	float const voice = GameOptionsClass::Instance.VoiceVolume; // 0xA8EB9C
	// fcomp's C3: equal, or unordered (a NaN), keeps the volume.
	if (!(LastVolume == voice || LastVolume != LastVolume || voice != voice)) {
		LastVolume = voice;
		SetVolume(Movie, LastVolume);
	}
	if (!DSurface::IsFocused) { // 0xA8ED80
		if (Playing) {
			// "lost focus" logged (0x818B50, dropped).
			Playing = false;
			Platform::Bink_Pause(Movie, 1);
		}
	} else if (!Playing) {
		// "got focus" logged (0x818B3C, dropped).
		Playing = true;
		Platform::Bink_Pause(Movie, 0);
		if (Target == DSurface::Primary) {
			Point2D const corner = MovieScreen::WindowCorner();
			DrawCurrent(Target, Area.X + corner.X, Area.Y + corner.Y, true);
		} else {
			DrawCurrent(Target, Area.X, Area.Y, true);
		}
	}
	if (!FrameDue && Platform::Bink_Wait(Movie) != 0) { // 0x7E15C0
		return false;
	}
	do {
		Platform::Bink_Do_Frame(Movie); // 0x7E15BC
		bool whole = false;
		FrameDue = false;
		if (Subtitles != nullptr) {
			whole = Seam::MovieSubtitles_Update(Subtitles, Movie->FrameNum * FrameTime); // 0x6C9C60
			if (whole) {
				EraseSubtitles(surface);
			}
		}
		void * const pixels = surface->Lock(0, 0); // slot 23
		if (pixels != nullptr) {
			int const pitch = surface->GetPitch();    // slot 29
			int const rows = surface->GetHeight();    // slot 32
			unsigned const flags = static_cast<unsigned>(SurfaceType) | (whole ? Platform::BinkCopyAll : 0);
			Platform::Bink_Copy_To_Buffer(Movie, pixels, pitch, static_cast<unsigned>(rows), static_cast<unsigned>(x),
				static_cast<unsigned>(y), flags); // 0x7E15B8
			surface->Unlock(); // slot 24
		}
		DrawSubtitles(surface);
		LastFrame = Movie->FrameNum;
		Platform::Bink_Next_Frame(Movie); // 0x7E15B4
	} while (Platform::Bink_Wait(Movie) == 0);
	return true;
}

// gamemd 0x433020 BinkPlayer::CheckFrameDue() (?)
int BinkPlayer::CheckFrameDue()
{
	int const wait = Platform::Bink_Wait(Movie); // 0x7E15C0
	if (wait == 0) {
		FrameDue = true;
	}
	return wait;
}

// gamemd 0x433040 BinkPlayer::Update() (?)
bool BinkPlayer::Update()
{
	return DrawFrame(Target, Area.X, Area.Y);
}

// gamemd 0x433060 BinkPlayer::Redraw() (?)
void BinkPlayer::Redraw()
{
	int x = Area.X;
	int y = Area.Y;
	if (Target == DSurface::Primary) {
		Point2D const corner = MovieScreen::WindowCorner();
		x += corner.X;
		y += corner.Y;
	}
	Surface * const surface = Target;
	EraseSubtitles(surface);
	void * const pixels = surface->Lock(0, 0);
	if (pixels != nullptr) {
		int const pitch = surface->GetPitch();
		int const rows = surface->GetHeight();
		Platform::Bink_Copy_To_Buffer(Movie, pixels, pitch, static_cast<unsigned>(rows), static_cast<unsigned>(x),
			static_cast<unsigned>(y), static_cast<unsigned>(SurfaceType) | Platform::BinkCopyAll);
		surface->Unlock();
	}
	DrawSubtitles(surface);
}

// gamemd 0x4331F0 BinkPlayer::DrawCurrent(Surface *, int, int, bool) (?)
void BinkPlayer::DrawCurrent(Surface * surface, int x, int y, bool whole)
{
	if (whole) {
		EraseSubtitles(surface);
	}
	void * const pixels = surface->Lock(0, 0);
	if (pixels != nullptr) {
		int const pitch = surface->GetPitch();
		int const rows = surface->GetHeight();
		unsigned const flags = static_cast<unsigned>(SurfaceType) | (whole ? Platform::BinkCopyAll : 0);
		Platform::Bink_Copy_To_Buffer(Movie, pixels, pitch, static_cast<unsigned>(rows), static_cast<unsigned>(x),
			static_cast<unsigned>(y), flags);
		surface->Unlock();
	}
	DrawSubtitles(surface);
}

// gamemd 0x433270 BinkPlayer::DrawSubtitles(Surface *) (?)
void BinkPlayer::DrawSubtitles(Surface * surface)
{
	if (Subtitles == nullptr) {
		return;
	}
	MovieSubtitlesFields const & fields = *Fields(Subtitles);
	if (fields.Lines == nullptr || fields.Drawn.Width <= 0 || fields.Drawn.Height <= 0) {
		return;
	}
	RectangleStruct size{};
	fields.Picture->GetRect(&size); // slot 30
	RectangleStruct const dest{Area.X + fields.Drawn.X + (Area.Width - size.Width) / 2,
		Area.Y + fields.Drawn.Y + (Area.Height - size.Height), fields.Drawn.Width, fields.Drawn.Height};
	surface->CopyFromPart(&dest, fields.Picture, &fields.Drawn, true, true); // slot 2
}

// gamemd 0x433330 BinkPlayer::EraseSubtitles(Surface *) (?)
void BinkPlayer::EraseSubtitles(Surface * surface)
{
	if (Subtitles == nullptr) {
		return;
	}
	MovieSubtitlesFields const & fields = *Fields(Subtitles);
	if (fields.Lines == nullptr || fields.Previous.Width <= 0 || fields.Previous.Height <= 0) {
		return;
	}
	RectangleStruct size{};
	fields.Picture->GetRect(&size);
	RectangleStruct const dest{fields.Previous.X + (Area.Width - size.Width) / 2 + Area.X,
		fields.Previous.Y + (Area.Height - size.Height) + Area.Y, fields.Previous.Width, fields.Previous.Height};
	surface->FillRect(dest, 0); // slot 5
}
