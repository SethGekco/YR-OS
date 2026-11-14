#include "movie/movie.h"

#include "file/ccfileclass.h"
#include "game/gameoptionsclass.h"
#include "movie/moviehandle.h"
#include "runtime/pending.h"

#include <cstring>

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

// pending 0x5BED40 Game::PlayMovie(const char*, int, char, char, char, char)
void Game::PlayMovie(char const * name, int queueTheme, char useHiddenSurface1, char stretchMovie, char useHiddenSurface2,
	char setState1)
{
	Pending::Call<void>(0x5BED40, name, queueTheme, useHiddenSurface1, stretchMovie, useHiddenSurface2, setState1);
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
	// The name is copied whole into a 0xB8-byte frame buffer (a longer
	// name overruns the original's frame; deliberate: here it is cut so
	// that four bytes of extension still fit).
	char buffer[0xB8];
	std::strncpy(buffer, name, sizeof(buffer) - 5);
	buffer[sizeof(buffer) - 5] = '\0';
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
// fades to `level` (VolumeStruct::Fade, 0x407170). Deliberate: the original
// uses the two pointers unchecked; a set not made yet (the audio system's
// start is not converted) is passed over here.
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
