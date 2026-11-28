// The player's options (wave 23a, dialog pass): GameOptionsClass's
// settings read (Load_Settings, from CCINIClass::INI_RA2MD filled here),
// the music flags' setters, the empty one-time call, the campaign movie
// list (through the stage of tests/w23d_stage.h) and the command-line
// password code. The volumes are read as doubles (INIClass::ReadDouble
// scans a float, so 0.6 arrives as 0.6f widened): 0.6f stored, 153 for the
// announcer and the music player. Expected values by hand from the
// disassembly; the codes of Command_Line_Code from a small Python model of
// its pseudocode (zlib's CRC-32 is the game's for whole words).
// VERIFIES 0x5FA620
// VERIFIES 0x5FA440
// VERIFIES 0x5FA470
// VERIFIES 0x5FA430
// VERIFIES 0x5FC000
// VERIFIES 0x5F9E80
// VERIFIES 0x5FC120
#include "w23d_stage.h"

#include "audio/voxclass.h"
#include "command/commandclass.h"
#include "game/gameoptionsclass.h"
#include "ini/cciniclass.h"
#include "movie/movie.h"
#include "runtime/fixes.h"
#include "techno/technoclass.h"
#include "text/stringtable.h"
#include "theme/themeclass.h"

#include <cmath>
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

void TestLoad()
{
	CCINIClass & ini = CCINIClass::INI_RA2MD;
	ini.Clear(nullptr, nullptr);
	ini.WriteInteger("Options", "GameSpeed", 5, 0);
	ini.WriteInteger("Options", "Difficulty", 7, 0);
	ini.WriteInteger("Options", "CampDifficulty", 5, 0);
	ini.WriteInteger("Options", "ScrollRate", 2, 0);
	ini.WriteInteger("Options", "DetailLevel", -1, 0);
	ini.WriteBool("Options", "ToolTips", false);
	ini.WriteBool("Options", "UnitActionLines", true);
	ini.WriteInteger("Video", "ScreenWidth", 1024, 0);
	ini.WriteBool("Video", "StretchMovies", true);
	ini.WriteBool("Video", "AllowModeToggle", true);
	ini.WriteString("Audio", "SoundVolume", "0.6");
	ini.WriteString("Audio", "VoiceVolume", "0.6");
	ini.WriteString("Audio", "ScoreVolume", "2.5");
	ini.WriteBool("Audio", "IsScoreRepeat", true);
	ini.WriteBool("Audio", "IsScoreShuffle", false);
	ini.WriteInteger("Audio", "SoundLatency", 70000, 0);
	ini.WriteInteger("Network", "Socket", 0x1234, 0);
	ini.WriteString("Network", "DestNet", "AB.CD");

	// The movies seen, as Save_Settings_To writes them: 4 and 9, so 3 and
	// 8, which is out of range.
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.LastUnlockedSovMovie = 3;
	options.LastUnlockedAllMovie = 8;
	{
		CCINIClass scratch;
		options.Save_Settings_To(scratch);
		WideChar text[64];
		scratch.ReadUnicodeString("Network", "NetID", u"", text, 64);
		ini.WriteUnicodeString("Network", "NetID", text);
	}

	options.ScrollMethod = 1;
	options.AutoScroll = true;
	options.SidebarMode = false;
	options.ShowHidden = true;
	options.SoundLatency = -1;
	options.unknown_78[0] = 0x55;
	options.LastUnlockedSovMovie = 6;
	options.LastUnlockedAllMovie = 6;
	Game::CanStretchBlit = false;
	Game::AllowModeToggle = false;
	VoxClass::VolumeLevel = 0;
	ThemeClass::Instance.Volume = 0;
	options.Load_Settings();

	Check("load: the speed", options.GameSpeed == 5);
	Check("load: difficulty above 3 becomes 4", options.Difficulty == 4);
	Check("load: campaign difficulty above 1 becomes 2", options.CampDifficulty == 2);
	Check("load: detail below 1 becomes 0", options.DetailLevel == 0);
	Check("load: the defaults kept for missing keys", options.ScrollMethod == 1 && options.AutoScroll
		&& options.ShowHidden && options.ScrollRate == 2);
	Check("load: the sidebar always on the right", options.SidebarMode);
	Check("load: tooltips off, action lines on", !options.Tooltips && options.UnitActionLines
		&& TechnoClass::Flag_843108);
	Check("load: the width", options.ScreenWidth == 1024);
	Check("load: no stretch without the display's", !options.StretchMovies);
	Check("load: the mode toggle", Game::AllowModeToggle);
	Check("load: the sound volume", options.SoundVolume == 0.6f);
	Check("load: the voice volume", options.VoiceVolume == 0.6f);
	Check("load: the announcer 153", VoxClass::VolumeLevel == 153);
	Check("load: the score volume capped at 1.0", options.MovieVolume == 1.0f && ThemeClass::Instance.Volume == 255);
	Check("load: repeat on, shuffle off, the music player's too", options.IsScoreRepeat && !options.IsScoreShuffle
		&& ThemeClass::Instance.IsScoreRepeat && !ThemeClass::Instance.IsScoreShuffle);
	Check("load: the Soviet movie 3", options.LastUnlockedSovMovie == 3);
	Check("load: the Allied movie 8 is out of range", options.LastUnlockedAllMovie == -1);
	Check("load: the latency's 16 bits", options.SoundLatency == static_cast<short>(70000 - 65536));
	Check("load: the socket", options.Socket == 0x1234);
	Check("load: DestNet into NetID, the 64 bytes padded", std::strcmp(options.NetID, "AB.CD") == 0
		&& options.unknown_78[0] == 0);

	// Stretching kept while the display can; a missing NetID leaves no
	// movies; a missing latency keeps -1 (its default unsigned).
	ini.Clear(nullptr, nullptr);
	ini.WriteBool("Video", "StretchMovies", true);
	ini.WriteString("Audio", "ScoreVolume", "0.6");
	Game::CanStretchBlit = true;
	options.SoundLatency = -1;
	options.LastUnlockedSovMovie = 2;
	options.Load_Settings();
	Check("load: stretched", options.StretchMovies);
	Check("load: no NetID, no movies", options.LastUnlockedSovMovie == -1 && options.LastUnlockedAllMovie == -1);
	Check("load: no latency key, -1 kept", options.SoundLatency == -1);
	Check("load: the music player 153 of a 0.6 score volume", ThemeClass::Instance.Volume == 153);
	Check("load: no DestNet, empty", options.NetID[0] == 0);
	Game::CanStretchBlit = false;

	// Negative difficulties become 0; a NetID with one number sets one.
	ini.Clear(nullptr, nullptr);
	ini.WriteInteger("Options", "Difficulty", -3, 0);
	ini.WriteInteger("Options", "CampDifficulty", 1, 0);
	WideChar one[] = u"8";
	for (WideChar & each : one) {
		if (each != 0) {
			each = static_cast<WideChar>(~each);
		}
	}
	ini.WriteUnicodeString("Network", "NetID", one);
	options.Load_Settings();
	Check("load: difficulty below 1 becomes 0", options.Difficulty == 0 && options.CampDifficulty == 1);
	Check("load: one number, the Soviet movie 7", options.LastUnlockedSovMovie == 7 && options.LastUnlockedAllMovie == -1);
	ini.Clear(nullptr, nullptr);
}

void TestSetters()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	options.SetScoreShuffle(true);
	Check("shuffle: on, the player's too", options.IsScoreShuffle && ThemeClass::Instance.IsScoreShuffle);
	options.SetScoreShuffle(false);
	Check("shuffle: off", !options.IsScoreShuffle && !ThemeClass::Instance.IsScoreShuffle);
	options.SetScoreRepeat(true);
	Check("repeat: on, the player's too", options.IsScoreRepeat && ThemeClass::Instance.IsScoreRepeat);
	options.SetScoreRepeat(false);
	Check("repeat: off", !options.IsScoreRepeat && !ThemeClass::Instance.IsScoreRepeat);
	int const speed = options.GameSpeed;
	options.One_Time();
	Check("one time: nothing", options.GameSpeed == speed);
}

void TestMovies()
{
	GameOptionsClass & options = GameOptionsClass::Instance;
	W23dStage::Install();
	int added = 0;
	W23dStage::Answer = [&added](void *, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		if (message == 0x4CD) {
			// The second add fails (LB_ERR): no item data for it.
			int const index = added++;
			return index == 1 ? -1 : index;
		}
		return 0;
	};
	void * const list = W23dStage::Item(0x5C7);
	options.LastUnlockedSovMovie = 1;
	options.LastUnlockedAllMovie = -1;
	options.Fill_Movie_List(list);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	bool ok = sent.size() == 5;
	if (ok) {
		ok = sent[0].Message == 0x4CD && std::u16string(reinterpret_cast<char16_t const *>(sent[0].LParam))
			== u"MISSING:'Name:IntroMovie'";
		ok = ok && sent[1].Message == 0x19A && sent[1].WParam == 0
			&& sent[1].LParam == reinterpret_cast<std::intptr_t>(&MovieUnlockableInfo::Common[0]);
		ok = ok && sent[2].Message == 0x4CD && std::u16string(reinterpret_cast<char16_t const *>(sent[2].LParam))
			== u"MISSING:'Name:Sov01MD'";
		ok = ok && sent[3].Message == 0x4CD && std::u16string(reinterpret_cast<char16_t const *>(sent[3].LParam))
			== u"MISSING:'Name:Sov02MD'";
		ok = ok && sent[4].Message == 0x19A && sent[4].WParam == 2
			&& sent[4].LParam == reinterpret_cast<std::intptr_t>(&MovieUnlockableInfo::Soviet[1]);
		for (W23dStage::Call const & call : sent) {
			ok = ok && call.Window == list;
		}
	}
	Check("movies: the intro and two Soviet movies, the failed add without data", ok);

	// Eight Allied movies asked for, the list ends at its end mark.
	W23dStage::Log.clear();
	added = 10;
	options.LastUnlockedSovMovie = -1;
	options.LastUnlockedAllMovie = 9;
	options.Fill_Movie_List(list);
	int adds = 0;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		adds += call.Message == 0x4CD;
	}
	Check("movies: the intro and the eight Allied ones, then the end mark", adds == 9);
	W23dStage::Remove();
}

void TestCode()
{
	Check("code: null", Command_Line_Code(nullptr) == 0);
	Check("code: empty", Command_Line_Code("") == 1238934821);
	Check("code: HELLO", Command_Line_Code("HELLO") == 428070095);
	Check("code: lower case and a blank", Command_Line_Code("secret password x") == -188372189);
	Check("code: twenty letters, no pad", Command_Line_Code("ABCDEFGHIJKLMNOPQRST") == 1382758138);
	if constexpr (Fixes::Enabled) {
		// The executable writes the pad end mark over its return address.
		char longest[200];
		std::memset(longest, 'a', sizeof longest);
		longest[199] = 0;
		Check("code: cut at 127, padded to 128 (fix)", Command_Line_Code(longest) == -2014207218);
	}
}

} // namespace

// The keyboard dialog's binary search (0x5FC120), reached through the
// index's operator[] and Is_Present on a table filled here and marked
// sorted (so no qsort runs): five keys, each found, the ones between and
// beyond them not; with equal keys the first one it lands on (the middle)
// is found. By hand.
CommandClass * Command(int n)
{
	return reinterpret_cast<CommandClass *>(static_cast<std::uintptr_t>(0x1000 + n));
}

void TestSearch()
{
	IndexClass<CommandClass *> index;
	int const keys[5] = {-7, 3, 0x41, 0x241, 0x1000};
	for (int i = 0; i < 5; ++i) {
		index.Add_Index(keys[i], Command(i));
	}
	index.IsSorted = true; // added in order: already sorted
	index.Archive = nullptr;
	bool all = true;
	for (int i = 0; i < 5; ++i) {
		all = all && index.Is_Present(keys[i]) && index[keys[i]] == Command(i);
	}
	Check("search: every key", all);
	Check("search: missing keys", !index.Is_Present(-8) && !index.Is_Present(4) && !index.Is_Present(0x2000)
		&& index[4] == nullptr);
	// Keys 2 2 2: the first probe (index 1) is equal.
	for (int i = 0; i < 3; ++i) {
		index.IndexTable[i].ID = 2;
	}
	index.IndexCount = 3;
	index.Archive = nullptr;
	Check("search: equal keys", index[2] == Command(1));
	index.Clear();
	Check("search: empty", !index.Is_Present(2));
}

int main()
{
	StringTable::Labels = new CSFLabel[1]; // a loaded table without labels, kept to the end
	StringTable::LabelCount = 0;
	StringTable::ValueCount = 0;
	StringTable::IsLoaded = true;
	TestLoad();
	TestSetters();
	TestMovies();
	TestCode();
	TestSearch();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23d_gameoptions: all passed\n");
	return 0;
}
