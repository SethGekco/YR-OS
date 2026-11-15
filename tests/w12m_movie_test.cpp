// The movie look-up: which campaign movies count as seen, which file a
// movie name finds, and the trigger's play-by-number wrapper (wave 12b,
// middle range).
// VERIFIES 0x5FBF80 (GameOptionsClass::UnlockMovie (?))
// VERIFIES 0x5C0640 (Game::FindMovieFile (?))
// VERIFIES 0x5BF260 (Game::PlayMovieByIndex (?))
//
// Expected values by hand from the disassembly and the tables at 0x832C30
// and 0x832CA0. The files are members of an archive held in memory (the
// directory sorted by id as the archive's own is). Game::PlayMovie
// (0x5BED40) is converted since wave 15b and the VQA library since wave
// 16b: the played movies are real movies cut short after their frame table
// (tests/w16m_vqafixture.h), so the library opens them, tells the movie's
// sound handler (0x411820, real since wave 17b) there is no sound, then
// fails to load the first frames and refuses them; nothing plays. The
// archive holds one of the two movies at a time, so a movie made tells
// which name was looked up; a movie made shows as the player's allocation
// (a replacement operator new (nothrow) notes it, with the battlefield's
// state then) and as the colour table built before the play freed (the
// movie's destructor frees it).
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "movie/vqaplayer.h"
#include "runtime/crc.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"

#include "w16m_vqafixture.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

// The players made (VQAPlayer::Create's new (std::nothrow)), with the
// battlefield's state at the last; the allocation functions on malloc.
int PlayersMade = 0;
bool ActiveAtMade = true;

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void * operator new(std::size_t size, std::nothrow_t const &) noexcept
{
	if (size == sizeof(VQAPlayer)) {
		++PlayersMade;
		ActiveAtMade = Unsorted::TacticalActive;
	}
	return std::malloc(size != 0 ? size : 1);
}

void operator delete(void * pointer) noexcept
{
	std::free(pointer);
}

void operator delete(void * pointer, std::size_t) noexcept
{
	std::free(pointer);
}

void operator delete(void * pointer, std::nothrow_t const &) noexcept
{
	std::free(pointer);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

int Id(char const * upperName)
{
	CRCEngine crc;
	return static_cast<int>(crc(upperName, static_cast<int>(std::strlen(upperName))));
}

// --- 0x5FBF80 ---------------------------------------------------------------

void TestUnlock()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.LastUnlockedSovMovie = -1;
	options.LastUnlockedAllMovie = -1;
	// The third Soviet movie, in any case.
	options.UnlockMovie("s03_F00E");
	Check("unlock: Soviet 3", options.LastUnlockedSovMovie == 2 && options.LastUnlockedAllMovie == -1);
	// An earlier one does not lower it.
	options.UnlockMovie("S01_F00e");
	Check("unlock: never lowered", options.LastUnlockedSovMovie == 2);
	// The last Allied movie.
	options.UnlockMovie("A08_F00e");
	Check("unlock: Allied 8", options.LastUnlockedSovMovie == 2 && options.LastUnlockedAllMovie == 7);
	// The intro and anything else are in neither table: -1, nothing.
	options.UnlockMovie("A00_F00E");
	options.UnlockMovie("S01_F00e.BIK");
	Check("unlock: not in the tables", options.LastUnlockedSovMovie == 2 && options.LastUnlockedAllMovie == 7);
	// A value below -1 is raised to -1 by an unknown name.
	options.LastUnlockedSovMovie = -5;
	options.UnlockMovie("NOSUCH");
	Check("unlock: -1 counts", options.LastUnlockedSovMovie == -1);
}

// --- 0x5C0640 ---------------------------------------------------------------

void TestFind()
{
	char body[16] = {};
	MixHeaderData headers[4] = {
		{Id("INTRO.VQA"), 0, 1},
		{Id("BATTLE.BIK"), 1, 1},
		{Id("BOTH.BIK"), 2, 1},
		{Id("BOTH.VQA"), 3, 1},
	};
	std::sort(headers, headers + 4, [](MixHeaderData const & a, MixHeaderData const & b) { return a.ID < b.ID; });
	MixFileClass archive;
	archive.FileName = "MOVIES12M.MIX";
	archive.CountFiles = 4;
	archive.Headers = headers;
	archive.Buffer = body;
	MixFileClass::MIXes.AddTail(&archive);

	GameOptionsClass::Instance.LastUnlockedSovMovie = -1;
	char found[64];
	std::strcpy(found, "untouched");
	Check("find: only the VQA", Game::FindMovieFile("Intro.foo.bar", found, 1) && std::string(found) == "Intro.VQA");
	Check("find: the BIK", Game::FindMovieFile("BATTLE", found, 1) && std::string(found) == "BATTLE.BIK");
	Check("find: the BIK first", Game::FindMovieFile("Both.vqa", found, 1) && std::string(found) == "Both.BIK");
	std::strcpy(found, "untouched");
	Check("find: neither", !Game::FindMovieFile("missing.bik", found, 1) && std::string(found) == "untouched");
	Check("find: no buffer", Game::FindMovieFile("intro", nullptr, 0));
	// The movie counts as seen whether or not its file exists.
	Check("find: unlocked though missing", !Game::FindMovieFile("S03_F00e.BIK", found, 1)
		&& GameOptionsClass::Instance.LastUnlockedSovMovie == 2);

	archive.Unlink();
	// Not the archive's own: the destructor must not free them.
	archive.FileName = nullptr;
	archive.Headers = nullptr;
	archive.Buffer = nullptr;
}

// --- 0x5BF260 ---------------------------------------------------------------

void TestPlayByIndex()
{
	// The movie, the one member of an archive in memory: a movie of five
	// frames cut after its frame table (FINF); SECOND.VQA first.
	W16m::Movie made = W16m::Plain(5);
	W16m::ByteList movie = made.Build();
	movie.resize(made.Places[0]);
	int const size = static_cast<int>(movie.size());
	std::vector<char> body(movie.begin(), movie.end());
	MixHeaderData header{Id("SECOND.VQA"), 0, size};
	MixFileClass archive;
	archive.FileName = "MOVIES12P.MIX";
	archive.CountFiles = 1;
	archive.Headers = &header;
	archive.Buffer = body.data();
	MixFileClass::MIXes.AddTail(&archive);
	unsigned char savedOptions[3];
	std::memcpy(savedOptions, VQAClass::Options, sizeof(savedOptions));
	static InputManagerClass input;
	InputManagerClass * const savedInput = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;
	int const savedMode = SessionClass::Instance.GameMode;
	SessionClass::Instance.GameMode = 0;

	MovieInfo::Array.AddItem("FIRST");
	MovieInfo::Array.AddItem("SECOND");
	PlayersMade = 0;
	ActiveAtMade = true;
	// Index 1 is SECOND: a movie made (and refused), the colour table
	// freed by its destructor.
	Unsorted::TacticalActive = true;
	VQA::BuildColorTable(0);
	Game::PlayMovieByIndex(1, 7, 1, 0, 1);
	Check("play: the second movie's file", PlayersMade == 1 && VQA::ColorTable == nullptr);
	Check("play: the battlefield stopped during the movie, then back", !ActiveAtMade && Unsorted::TacticalActive);
	// Index 0 is FIRST, not in the archive yet: nothing made.
	VQA::BuildColorTable(0);
	Game::PlayMovieByIndex(0, -1, 1, 1, 1);
	Check("play: the first is not the second", PlayersMade == 1 && VQA::ColorTable != nullptr && Unsorted::TacticalActive);
	// FIRST in the archive in its place; a stopped battlefield stays
	// stopped.
	header.ID = Id("FIRST.VQA");
	Unsorted::TacticalActive = false;
	ActiveAtMade = true;
	Game::PlayMovieByIndex(0, -1, 0, 1, 0);
	Check("play: the first, still stopped after", PlayersMade == 2 && VQA::ColorTable == nullptr && !ActiveAtMade
		&& !Unsorted::TacticalActive);
	// Out of the list: nothing.
	Unsorted::TacticalActive = true;
	VQA::BuildColorTable(0);
	Game::PlayMovieByIndex(-1, -1, 1, 1, 1);
	Game::PlayMovieByIndex(2, -1, 1, 1, 1);
	Check("play: out of the list, nothing", PlayersMade == 2 && VQA::ColorTable != nullptr && Unsorted::TacticalActive);
	VQA::FreeColorTable();
	MovieInfo::Array.Clear();

	SessionClass::Instance.GameMode = savedMode;
	InputManagerClass::Instance = savedInput;
	std::memcpy(VQAClass::Options, savedOptions, sizeof(savedOptions));
	archive.Unlink();
	archive.FileName = nullptr;
	archive.Headers = nullptr;
	archive.Buffer = nullptr;
}

} // namespace

int main()
{
	TestUnlock();
	TestFind();
	TestPlayByIndex();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
