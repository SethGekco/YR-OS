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
// (0x5BED40) is a pending seam whose handler records what it was given.
#include "game/gameoptionsclass.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "runtime/crc.h"
#include "runtime/pending.h"

#include <algorithm>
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

struct Played
{
	std::string Name;
	int Theme = 0;
	char Flags[4] = {};
	bool ActiveDuring = true;
	int Count = 0;
};

void TestPlayByIndex()
{
	MovieInfo::Array.AddItem("FIRST");
	MovieInfo::Array.AddItem("SECOND");
	Played played;
	Pending::Handler play(0x5BED40, [&played](char const * name, int theme, char a, char b, char c, char d) {
		played.Name = name;
		played.Theme = theme;
		played.Flags[0] = a;
		played.Flags[1] = b;
		played.Flags[2] = c;
		played.Flags[3] = d;
		played.ActiveDuring = Unsorted::TacticalActive;
		++played.Count;
	});
	Unsorted::TacticalActive = true;
	Game::PlayMovieByIndex(1, 7, 1, 0, 1);
	Check("play: the second movie, no theme, the flags and 0", played.Count == 1 && played.Name == "SECOND"
		&& played.Theme == -1 && played.Flags[0] == 1 && played.Flags[1] == 0 && played.Flags[2] == 1 && played.Flags[3] == 0);
	Check("play: the battlefield stopped during the movie, then back", !played.ActiveDuring && Unsorted::TacticalActive);
	// A stopped battlefield stays stopped.
	Unsorted::TacticalActive = false;
	Game::PlayMovieByIndex(0, -1, 0, 1, 0);
	Check("play: the first, still stopped after", played.Count == 2 && played.Name == "FIRST" && !Unsorted::TacticalActive);
	// Out of the list: nothing.
	Unsorted::TacticalActive = true;
	Game::PlayMovieByIndex(-1, -1, 1, 1, 1);
	Game::PlayMovieByIndex(2, -1, 1, 1, 1);
	Check("play: out of the list, nothing", played.Count == 2 && Unsorted::TacticalActive);
	MovieInfo::Array.Clear();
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
