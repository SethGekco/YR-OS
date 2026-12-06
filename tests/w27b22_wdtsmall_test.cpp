// Three small pieces of the World Domination Tour (wave 27, batch b22):
// the history file's loading (wol/wdtcampaign.cpp), the online music's
// update (wol/chatfilter.cpp) and the faction dialog control's plain
// destructor (wol/wdtfaction.cpp). Expected values by hand from the
// disassembly:
// - Load_History_File (0x765580): "WDTHist.ini" opened for reading; when
//   it does not exist it is created and closed and opened again; `ini`
//   loads it (no flag), the file is closed.
// - Update_Online_Theme (0x77D7A0): false queues -3; true with the theme
//   not playing stops it (no fade) and queues -2; while playing, the theme
//   that plays (LastTheme, or QueuedTheme when that is -1) stops and -2 is
//   queued only when it is the "INTRO" theme; else nothing.
// - ~FactionSelectDialogControl (0x7AF500): the pictures at +0x10, +0x14
//   and +0x18 deleted in that order (slot 0 with 1), each only when not
//   null; the control itself not freed (the deleting form is 0x7B0440).
// VERIFIES 0x765580
// VERIFIES 0x77D7A0
// VERIFIES 0x7AF500
#include "audio/audiocontroller.h"
#include "audio/audiostream.h"
#include "file/cdfileclass.h"
#include "graphics/surface.h"
#include "ini/iniclass.h"
#include "theme/themeclass.h"
#include "wol/chatfilter.h"
#include "wol/wdt.h"
#include "wol/wdtfaction.h"

#include <cstdio>
#include <cstring>
#include <new>
#include <sys/stat.h>
#include <unistd.h>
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

bool Exists(char const * name)
{
	return ::access(name, F_OK) == 0;
}

void TestHistoryFile()
{
	std::remove("WDTHist.ini");
	{
		INIClass ini;
		WorldDominationTour::Load_History_File(ini); // 0x765580
		Check("history: no file, made empty", Exists("WDTHist.ini"));
		Check("history: nothing loaded", ini.ReadInteger("Sec", "CampaignID", -7) == -7);
		struct stat info{};
		Check("history: the new file is empty", ::stat("WDTHist.ini", &info) == 0 && info.st_size == 0);
	}
	if (std::FILE * const file = std::fopen("WDTHist.ini", "wb")) {
		std::fputs("[Sec]\r\nCampaignID=12\r\nLastDayNA=3\r\n", file);
		std::fclose(file);
	}
	{
		INIClass ini;
		WorldDominationTour::Load_History_File(ini);
		Check("history: the file loaded", ini.ReadInteger("Sec", "CampaignID", -1) == 12
			&& ini.ReadInteger("Sec", "LastDayNA", -1) == 3);
		// The file is closed again: it can be removed and made anew.
		Check("history: closed", std::remove("WDTHist.ini") == 0);
	}
}

int Locks = 0;
void CountLock(AudioChannelTag *) { ++Locks; }
void Nothing(AudioChannelTag *) {}
AudioDriverTag Driver;

void TestOnlineTheme()
{
	ThemeClass & theme = ThemeClass::Instance;
	int const savedCurrent = theme.CurrentTheme;
	int const savedLast = theme.LastTheme;
	int const savedQueued = theme.QueuedTheme;
	bool const savedFading = theme.IsFading;
	AudioStream * const savedStream = theme.Stream;
	ThemeControl ** const savedItems = theme.Themes_Items;
	int const savedCount = theme.Themes_Count;
	bool const scores = ThemeClass::ScoresPresent;
	bool const off = ThemeClass::MusicOff;
	AudioDeviceTag * const device = Audio::Device;
	static int deviceStorage = 0;
	ThemeClass::ScoresPresent = true;
	ThemeClass::MusicOff = false;
	Audio::Device = reinterpret_cast<AudioDeviceTag *>(&deviceStorage);

	static ThemeControl score{};
	static ThemeControl intro{};
	std::strcpy(score.ID, "SCORE");
	std::strcpy(intro.ID, "INTRO");
	ThemeControl * items[2] = {&score, &intro};
	theme.Themes_Items = items;
	theme.Themes_Count = 2;

	Driver.Lock = CountLock;
	Driver.Unlock = Nothing;
	Driver.Stop = Nothing;
	AudioChannelTag channel;
	channel.Driver = &Driver;
	AudioStream stream;
	stream.Channel = &channel;

	// false: -3 queued (no stream: nothing faded).
	theme.Stream = nullptr;
	theme.CurrentTheme = 0;
	theme.LastTheme = 0;
	theme.QueuedTheme = 0;
	WOL::Update_Online_Theme(false); // 0x77D7A0
	Check("off: -3 queued, the rest kept", theme.QueuedTheme == -3 && theme.CurrentTheme == 0 && theme.LastTheme == 0);

	// Not playing (no stream): stopped (all three -1), then -2 queued.
	theme.CurrentTheme = 0;
	theme.LastTheme = 0;
	theme.QueuedTheme = 0;
	WOL::Update_Online_Theme(true);
	Check("on, silent: stopped and -2 queued", theme.CurrentTheme == -1 && theme.LastTheme == -1
		&& theme.QueuedTheme == -2);

	// Playing the score: nothing.
	theme.Stream = &stream;
	theme.IsFading = false;
	stream.Flags = 1;
	theme.CurrentTheme = 0;
	theme.LastTheme = 0;
	theme.QueuedTheme = 1;
	Locks = 0;
	WOL::Update_Online_Theme(true);
	Check("on, the score plays: nothing", theme.CurrentTheme == 0 && theme.LastTheme == 0 && theme.QueuedTheme == 1
		&& Locks == 0);

	// Playing the intro: stopped (the stream halted, no fade) and -2.
	theme.CurrentTheme = 1;
	theme.LastTheme = 1;
	theme.QueuedTheme = 0;
	Locks = 0;
	WOL::Update_Online_Theme(true);
	Check("on, the intro plays: halted, stopped, -2", Locks == 1 && theme.CurrentTheme == -1 && theme.LastTheme == -1
		&& theme.QueuedTheme == -2);

	// LastTheme -1: the queued theme decides.
	theme.CurrentTheme = 1;
	theme.LastTheme = -1;
	theme.QueuedTheme = 1;
	WOL::Update_Online_Theme(true);
	Check("on, the intro queued: stopped, -2", theme.CurrentTheme == -1 && theme.QueuedTheme == -2);
	theme.CurrentTheme = 0;
	theme.LastTheme = -1;
	theme.QueuedTheme = 0;
	WOL::Update_Online_Theme(true);
	Check("on, the score queued: nothing", theme.CurrentTheme == 0 && theme.QueuedTheme == 0);

	theme.CurrentTheme = savedCurrent;
	theme.LastTheme = savedLast;
	theme.QueuedTheme = savedQueued;
	theme.IsFading = savedFading;
	theme.Stream = savedStream;
	theme.Themes_Items = savedItems;
	theme.Themes_Count = savedCount;
	ThemeClass::ScoresPresent = scores;
	ThemeClass::MusicOff = off;
	Audio::Device = device;
}

std::vector<int> gone;

struct Counted : Surface
{
	explicit Counted(int id) : Surface(1, 1), Id(id) {}
	void * Lock(int, int) override { return nullptr; }
	bool Unlock() override { return true; }
	~Counted() override { gone.push_back(Id); }
	int Id;
};

void TestFactionDestructor()
{
	using WorldDominationTour::FactionSelectDialogControl;
	alignas(FactionSelectDialogControl) unsigned char storage[sizeof(FactionSelectDialogControl)];
	{
		auto * const control = new (storage) FactionSelectDialogControl(FactionSelectDialogControl::NoPictures{});
		control->unknown_10 = new Counted(10);
		control->unknown_14 = new Counted(14);
		control->unknown_18 = new Counted(18);
		control->unknown_1C = control->unknown_14; // the shown one is not deleted on its own
		control->~FactionSelectDialogControl(); // 0x7AF500
		Check("faction: the three pictures, +0x10 first", gone == std::vector<int>{10, 14, 18});
	}
	gone.clear();
	{
		auto * const control = new (storage) FactionSelectDialogControl(FactionSelectDialogControl::NoPictures{});
		control->unknown_14 = new Counted(14);
		control->~FactionSelectDialogControl();
		Check("faction: the empty ones skipped", gone == std::vector<int>{14});
	}
}

} // namespace

int main()
{
	::mkdir("w27b22_wdtsmall.d", 0755);
	if (::chdir("w27b22_wdtsmall.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	TestHistoryFile();
	TestOnlineTheme();
	TestFactionDestructor();
	::chdir("..");
	::rmdir("w27b22_wdtsmall.d");
	if (failures == 0) {
		std::printf("w27b22_wdtsmall: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
