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
// sound handler (0x411820, the lower range's: a stand-in here that records
// the movie's name) there is no sound, then fails to load the first
// frames and refuses them; nothing plays.
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "mix/mixfileclass.h"
#include "movie/movie.h"
#include "movie/vqaclass.h"
#include "movie/vqalibrary.h"
#include "runtime/crc.h"
#include "runtime/pending.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"

#include "w16m_vqafixture.h"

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
	bool ActiveDuring = true;
	int Count = 0;
};

void TestPlayByIndex()
{
	// The movies, members of an archive in memory: a movie of five frames
	// cut after its frame table (FINF), each.
	W16m::Movie made = W16m::Plain(5);
	W16m::ByteList movie = made.Build();
	movie.resize(made.Places[0]);
	int const size = static_cast<int>(movie.size());
	std::vector<char> body(movie.begin(), movie.end());
	body.insert(body.end(), movie.begin(), movie.end());
	MixHeaderData headers[2] = {{Id("FIRST.VQA"), 0, size}, {Id("SECOND.VQA"), size, size}};
	std::sort(headers, headers + 2, [](MixHeaderData const & a, MixHeaderData const & b) { return a.ID < b.ID; });
	MixFileClass archive;
	archive.FileName = "MOVIES12P.MIX";
	archive.CountFiles = 2;
	archive.Headers = headers;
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
	static Played played;
	played = Played{};
	// The movie's sound handler, told at the open: the name the movie was
	// opened with (the handle keeps its last 31 characters). The clock
	// (0x4116A0) is not read before the refusal.
	Pending::Handler sound(0x411820, [](VQAHandle * handle, int, void *, int) -> int {
		played.Name = handle->NameTail;
		played.ActiveDuring = Unsorted::TacticalActive;
		++played.Count;
		return 0;
	});
	Unsorted::TacticalActive = true;
	Game::PlayMovieByIndex(1, 7, 1, 0, 1);
	Check("play: the second movie's file", played.Count == 1 && played.Name == "SECOND.VQA");
	Check("play: the battlefield stopped during the movie, then back", !played.ActiveDuring && Unsorted::TacticalActive);
	// A stopped battlefield stays stopped.
	Unsorted::TacticalActive = false;
	Game::PlayMovieByIndex(0, -1, 0, 1, 0);
	Check("play: the first, still stopped after", played.Count == 2 && played.Name == "FIRST.VQA" && !Unsorted::TacticalActive);
	// Out of the list: nothing.
	Unsorted::TacticalActive = true;
	Game::PlayMovieByIndex(-1, -1, 1, 1, 1);
	Game::PlayMovieByIndex(2, -1, 1, 1, 1);
	Check("play: out of the list, nothing", played.Count == 2 && Unsorted::TacticalActive);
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
