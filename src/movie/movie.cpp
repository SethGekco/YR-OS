#include "movie/movie.h"

#include "audio/audiocontroller.h"
#include "file/ccfileclass.h"
#include "game/gameoptionsclass.h"
#include "display/displayclass.h"
#include "graphics/surface.h"
#include "library/delta6.h"
#include "library/gamma10.h"
#include "library/library.h"
#include "map/mapclass.h"
#include "messagelist/messagelistclass.h"
#include "movie/binkplayer.h"
#include "movie/moviehandle.h"
#include "movie/vqaclass.h"
#include "movie/vqaplayer.h"
#include "platform/stricmp.h"
#include "radar/radarclass.h"
#include "runtime/fixes.h"
#include "runtime/fpu.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"
#include "ui/wwmouseclass.h"

#include <cstring>

// gamemd 0x5BF7D0 MovieInfo::Array initializer (?)
// gamemd 0x5BF810 MovieInfo::Array exit routine (?)
// The exit routine runs the vector's destructor in line: the vtable
// 0x7EE0D4 (VectorClass's), the block freed when the vector owns it, then
// IsAllocated and Capacity cleared. The _strdup names are not freed.
DynamicVectorClass<char const *> MovieInfo::Array;

// The tables at 0x832C20, 0x832C30 and 0x832CA0 (each entry 12 bytes; the
// four bytes after the Allied end mark are padding).
MovieUnlockableInfo MovieUnlockableInfo::Common[1] = {
	{"A00_F00E", "Name:IntroMovie", -1}, // no disc needed
};
MovieUnlockableInfo MovieUnlockableInfo::Allied[9] = {
	{"A01_F00e", "Name:All01MD", 2},
	{"A02_F00e", "Name:All02MD", 2},
	{"A03_F00e", "Name:All03MD", 2},
	{"A04_F00e", "Name:All04MD", 2},
	{"A05_F00e", "Name:All05MD", 2},
	{"A06_F00e", "Name:All06MD", 2},
	{"A07_F00e", "Name:All07MD", 2},
	{"A08_F00e", "Name:AllFinalMovie", 2},
	{nullptr, nullptr, 0},
};
MovieUnlockableInfo MovieUnlockableInfo::Soviet[9] = {
	{"S01_F00e", "Name:Sov01MD", 2},
	{"S02_F00e", "Name:Sov02MD", 2},
	{"S03_F00e", "Name:Sov03MD", 2},
	{"S04_F00e", "Name:Sov04MD", 2},
	{"S05_F00e", "Name:Sov05MD", 2},
	{"S06_F00e", "Name:Sov06MD", 2},
	{"S07_F00e", "Name:Sov07MD", 2},
	{"S08_F00e", "Name:SovFinalMovie", 2},
	{nullptr, nullptr, 0},
};

namespace {

// The hidden surface cleared and shown, the mouse drawn
// (GScreenClass::UpdatePrimarySurface with the mouse captured).
void ShowClearedHidden()
{
	DSurface::Hidden->Fill(0); // 0x88730C; slot 6
	DisplayClass::UpdatePrimarySurface(true, DSurface::Hidden, nullptr); // 0x4F4780
}

// The sound set-up around a movie: the music and announcer held
// (HoldAudioForMovie's body in line), the effects paused, the primary
// buffer at 44,100 Hz, 16 bits, two channels; and its undoing.
void BeginMovieSound()
{
	Game::HoldAudioForMovie(); // 0x5BF580's body in line
	Audio::PauseEffects(); // 0x406EA0
	Audio::SetPrimaryFormat(0xAC44, 16, 2); // 0x40A7C0
}

void EndMovieSound()
{
	Audio::RestorePrimaryFormat(); // 0x40A850
	Audio::ResumeEffects(); // 0x406EC0
	Game::ResumeAudioAfterMovie(); // 0x5BF530's body in line
}

} // namespace

bool Game::CanStretchBlit = false; // 0x8A0DEE

// gamemd 0x5BED40 Game::PlayMovie(const char*, int, char, char, char, char)
void Game::PlayMovie(char const * name, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2,
	char setState1)
{
	char file[0x100]{}; // the file name found (the original's stack buffer)
	if (!FindMovieFile(name, file, 1)) { // 0x5C0640
		return;
	}
	if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
		return;
	}
	if constexpr (Library::Points) {
		// LIBRARY Gamma10 (Ares 0.E): a listed movie unlocked.
		Library::Gamma10::Movie_Played(name);
	}
	InputManagerClass::Instance->DoSomething(); // 0x54F720 on 0x87F770, unchecked
	char const * const extension = std::strrchr(file, '.'); // 0x7C8DF0
	if (extension != nullptr && Platform_Stricmp(extension, ".BIK") == 0) { // 0x7C8D20, 0x82D9CC
		// The log line (0x4068E0, 0x82D9B4) is dropped.
		WWMouseClass::Instance->HideCursor(); // 0x887640; slot 3
		if (useHiddenSurface2 != 0) {
			ShowClearedHidden();
		}
		BinkPlayer player(file); // 0x432690
		if (setState1 == 1) {
			player.CannotSkip = true; // +0x00
		}
		BeginMovieSound();
		player.Play(); // 0x432C70
		EndMovieSound();
		if (useHiddenSurface1 == 1) {
			ShowClearedHidden();
		}
		InputManagerClass::Instance->DoSomething();
		WWMouseClass::Instance->ShowCursor(); // slot 4
		MapClass::Instance.RedrawSidebar(2); // 0x87F7E8; 0x4F42F0
		return; // ~BinkPlayer (0x432700)
	}
	InputManagerClass::Instance->DoSomething();
	// The voice volume (a float) times 255.0 (0x7EAA50): exact in 53 bits.
	int const volume = FPU::Ftol(static_cast<double>(GameOptionsClass::Instance.VoiceVolume) * 255.0); // 0xA8EB9C
	VQAPlayer * const player = VQAPlayer::Create(file, DSurface::Alternate, RectangleStruct{0, 0, 0, 0},
		RectangleStruct{0, 0, 0, 0}, volume, 1); // 0x887310; 0x5BFAA0
	if (player == nullptr) {
		return;
	}
	if (player->Movie->GetWidth() < 0x140 && player->Movie->GetHeight() < 0xC8) { // 0x759F70, 0x759F80
		VQAPlayer::Free(player); // 0x5BFF00
		delete player;           // 0x5C01F0, 0x7C8B3D
		return;
	}
	bool const stretch = stretchMovie == 1 && GameOptionsClass::Instance.StretchMovies; // 0xA8EB94 compared with 1
	if (CanStretchBlit && stretch) { // 0x8A0DEE compared with 1
		int const width = player->Source.Width;   // +0x2C
		int const height = player->Source.Height; // +0x30
		RectangleStruct const & window = DSurface::WindowBounds; // 0x886FB0
		if (width < window.Width && height < window.Height) { // 0x886FB8, 0x886FBC
			player->Area.Width = window.Width; // +0x3C
			// fild/fidiv/fild/fmul under the game's chopping, then _ftol.
			double const scale = FPU::Chop_Divide(static_cast<double>(window.Width), static_cast<double>(width));
			player->Area.Height = FPU::Ftol(FPU::Chop_Multiply(static_cast<double>(height), scale)); // +0x40
			player->Area.X = 0; // +0x34
			player->Area.Y = (window.Height - player->Area.Height) / 2; // +0x38
			// The log line (0x4068E0, 0x82D990) is dropped.
		}
	}
	WWMouseClass::Instance->HideCursor();
	if (useHiddenSurface2 != 0) {
		ShowClearedHidden();
	}
	BeginMovieSound();
	player->Play(true, queueTheme, false); // 0x5BFF60
	EndMovieSound();
	VQAPlayer::Free(player); // 0x5BFF00
	delete player;           // 0x5C01F0, 0x7C8B3D
	if (useHiddenSurface1 == 1) {
		ShowClearedHidden();
	}
	WWMouseClass::Instance->ShowCursor();
	MapClass::Instance.RedrawSidebar(2);
	InputManagerClass::Instance->DoSomething();
}

// gamemd 0x5BF360 Game::ShowSubtitleLine(SubTitle const *) (?)
void Game::ShowSubtitleLine(SubTitle const * line)
{
	if (line == nullptr) {
		return;
	}
	MessageListClass::Instance.AddMessage(nullptr, 0, line->Text, 0, 0x4046, static_cast<int>(line->Duration), false); // 0xA8BC60; 0x5D3BA0
}

// gamemd 0x5BECC0 Game::Mirror_Table(unsigned char *) (?)
void Game::Mirror_Table(unsigned char * table)
{
	for (int row = 0; row < 0xFF; ++row) {
		for (int col = row + 1; col < 0x100; ++col) {
			table[row * 0x100 + col] = table[col * 0x100 + row];
		}
	}
}

// gamemd 0x5BED20 Game::PlayMovie(char const *, int, char, char, char) (?)
void Game::PlayMovie(char const * name, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2)
{
	PlayMovie(name, queueTheme, useHiddenSurface1, stretchMovie, useHiddenSurface2, 1); // 0x5BED40
}

// gamemd 0x5BF180 Game::PlayMovieInHidden(char const *) (?)
void Game::PlayMovieInHidden(char const * name)
{
	MovieHandle * const movie = OwnerDraw::InitMovieHandle(name, DSurface::Hidden, nullptr); // 0x88730C; 0x5C07D0
	if (movie == nullptr) {
		return;
	}
	ShowClearedHidden(); // slot 6 with 0, then 0x4F4780
	InputManagerClass::Instance->DoSomething(); // 0x54F720 on 0x87F770, unchecked
	HoldAudioForMovie(); // 0x5BF580's body in line (it tests AudioHeldForMovie, 0xABF35C)
	movie->Stop(); // slot 4: the movie plays through
	ResumeAudioAfterMovie(); // 0x5BF530's body in line
	InputManagerClass::Instance->DoSomething();
	delete movie; // slot 0 with 1
}

// gamemd 0x5BF2B0 Game::PlayMovieInSidebar(char const *, bool) (?)
void Game::PlayMovieInSidebar(char const * name, bool pauseGame)
{
	if (SessionClass::Instance.GameMode != 0) { // 0xA8B238
		return;
	}
	MovieHandle * const movie = OwnerDraw::InitMovieHandle(name, DSurface::Sidebar, nullptr); // 0x887300; 0x5C07D0
	if (movie == nullptr) {
		return;
	}
	movie->SetPosition(RadarClass::Instance.unknown_11F0 - 3, RadarClass::Instance.unknown_11F4 - 1); // 0x8809D8, 0x8809DC; slot 6
	movie->InitSubtitles(&ShowSubtitleLine); // slot 8; 0x5BF360
	movie->State = pauseGame; // +0x04
	InGameMovies.AddItem(movie); // in line; the movie is not freed when the list cannot grow
}

// gamemd 0x5BF390 Game::PlayMovieInSidebar(int, bool) (?)
void Game::PlayMovieInSidebar(int index, bool pauseGame)
{
	if (index < 0 || index >= MovieInfo::Array.Count) { // 0xABF3A0
		return;
	}
	char const * const name = MovieInfo::Array.Items[index]; // 0xABF394
	// LIBRARY Delta6 (Phobos 0.5's fix): in any game mode (trigger
	// actions 100 and 117, the callers).
	if (SessionClass::Instance.GameMode != 0 // 0xA8B238
		&& !(Library::Points && Library::Delta6::In_Series())) {
		return;
	}
	MovieHandle * const movie = OwnerDraw::InitMovieHandle(name, DSurface::Sidebar, nullptr); // 0x887300; 0x5C07D0
	if (movie == nullptr) {
		return;
	}
	movie->SetPosition(RadarClass::Instance.unknown_11F0 - 3, RadarClass::Instance.unknown_11F4 - 1); // 0x8809D8, 0x8809DC; slot 6
	movie->InitSubtitles(&ShowSubtitleLine); // slot 8; 0x5BF360
	movie->State = pauseGame; // +0x04
	InGameMovies.AddItem(movie); // in line; the movie is not freed when the list cannot grow
}

// gamemd 0x5BF260 Game::PlayMovieByIndex(int, int, char, char, char) (?)
void Game::PlayMovieByIndex(int index, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2)
{
	(void)queueTheme; // EDX is overwritten with -1 before the call
	if (index < 0 || index >= MovieInfo::Array.Count) { // 0xABF3A0
		return;
	}
	bool const active = Unsorted::TacticalActive; // 0xA8E378
	Unsorted::TacticalActive = false;
	PlayMovie(MovieInfo::Array.Items[index], -1, useHiddenSurface1, stretchMovie, useHiddenSurface2, 0); // 0xABF394
	Unsorted::TacticalActive = active;
}

// gamemd 0x5C0640 Game::FindMovieFile(const char *, char *, int) (?)
bool Game::FindMovieFile(char const * name, char * found, int unused)
{
	(void)unused; // the stack argument (ret 4) is not read
	// The name is copied whole into a 0xB8-byte frame buffer.
	char buffer[0xB8];
	if constexpr (Fixes::Enabled) {
		// FIX MovieFindNameOverrun: the executable strcpys the name whole,
		// a longer one overrunning its frame; this cuts it so that four
		// bytes of extension still fit.
		std::strncpy(buffer, name, sizeof(buffer) - 5);
		buffer[sizeof(buffer) - 5] = '\0';
	} else {
		std::strcpy(buffer, name); // in line (repne scasb, rep movs)
	}
	// Cut at the first '.', or at the end.
	char * end = buffer;
	while (*end != '\0' && *end != '.') {
		++end;
	}
	*end = '\0';
	GameOptionsClass::Instance.UnlockMovie(buffer); // 0x5FBF80 on 0xA8EB60
	// The extension at 0x82419C, then the one at 0x8241A4; each file object
	// lives only for its question (its destructors inlined).
	std::strcpy(end, ".BIK");
	bool exists = CCFileClass(buffer).Exists(false); // 0x4739F0; slot 5
	if (!exists) {
		std::strcpy(end, ".VQA");
		exists = CCFileClass(buffer).Exists(false);
		if (!exists) {
			return false;
		}
	}
	if (found != nullptr) {
		std::strcpy(found, buffer);
	}
	return true;
}

void * Game::CurrentVQA = nullptr;           // 0xABF3F4
MovieHandle * Game::CurrentMovie = nullptr;  // 0xABF3F8

// gamemd 0x5BF520 Game::HasInGameMovies() (?)
bool Game::HasInGameMovies()
{
	return InGameMovies.Count > 0; // 0xB45B68
}

// gamemd 0x5C00B0 Game::IsVQAPlaying() (?)
bool Game::IsVQAPlaying()
{
	return CurrentVQA != nullptr; // 0xABF3F4
}

// gamemd 0x5C0980 Game::IsMoviePlaying()
bool Game::IsMoviePlaying()
{
	return CurrentVQA != nullptr || CurrentMovie != nullptr;
}

// gamemd 0x5C09A0 Game::BlitMovie()
void Game::BlitMovie()
{
	if (CurrentMovie != nullptr) {
		CurrentMovie->Blit(); // slot 10
	}
}

#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "audio/volumestruct.h"
#include "audio/voxclass.h"
#include "game/initialvalues.h"
#include "session/sessionclass.h"

DynamicVectorClass<MovieHandle *> & Game::InGameMovies = InitialValues::g_b45b58; // 0xB45B58
bool Game::AudioHeldForMovie = false; // 0xABF35C

namespace {

// The volume of the level sets at 0x87E758 and 0x87E750, in that order,
// fades to `level` (VolumeStruct::Fade, 0x407170). Modelling: the
// executable uses the two pointers unchecked, both made at the audio
// system's start, which is not converted here; a set not made yet is
// passed over.
void FadeLevels(int level)
{
	if (SessionClass::PausedLevels != nullptr) {
		SessionClass::PausedLevels->Volume.Fade(level); // +0x00
	}
	if (Audio::SpeechLevels2 != nullptr) {
		Audio::SpeechLevels2->Volume.Fade(level);
	}
}

} // namespace

// gamemd 0x5BF450 Game::StopInGameMovies() (?)
void Game::StopInGameMovies()
{
	// The count and the block are read anew each time round.
	for (int i = 0; i < InGameMovies.Count; ++i) { // 0xB45B68
		if (MovieHandle * const movie = InGameMovies.Items[i]) { // 0xB45B5C
			delete movie; // slot 0 with 1
		}
	}
	InGameMovies.DynamicVectorClass<MovieHandle *>::Clear(); // in line
	// ResumeAudioAfterMovie's body (0x5BF530) in line.
	ResumeAudioAfterMovie();
}

// gamemd 0x5BF500 Game::PauseInGameMovie(int) (?)
void Game::PauseInGameMovie(int pause)
{
	if (InGameMovies.Count > 0) {
		InGameMovies.Items[0]->Pause(pause); // slot 3
	}
}

// gamemd 0x5BF530 Game::ResumeAudioAfterMovie() (?)
void Game::ResumeAudioAfterMovie()
{
	if (!AudioHeldForMovie) {
		return;
	}
	AudioStream::UnholdAll(); // 0x408230
	AudioStream::ResumeAll(); // 0x4082F0
	AudioStream::FadeInAll(); // 0x4083D0
	FadeLevels(0x4000);
	VoxClass::Resume(); // 0x753620
	AudioHeldForMovie = false;
}

// gamemd 0x5BF580 Game::HoldAudioForMovie() (?)
void Game::HoldAudioForMovie()
{
	if (AudioHeldForMovie) {
		return;
	}
	VoxClass::Pause();      // 0x7535B0
	AudioStream::HoldAll();  // 0x408200
	AudioStream::PauseAll(); // 0x408270
	FadeLevels(0x2000);
	AudioHeldForMovie = true;
}
