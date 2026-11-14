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
