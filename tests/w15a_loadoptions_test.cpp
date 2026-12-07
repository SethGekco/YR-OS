// The load/save dialog's mission slots and the saved game's summary
// (wave 15a).
// VERIFIES 0x559D60 (LoadOptionsClass::LoadMission)
// VERIFIES 0x559E40 (LoadOptionsClass::SaveMission)
// VERIFIES 0x559E7B (LoadOptionsClass::SaveMission, its tail)
// VERIFIES 0x559ED0 (LoadOptionsClass::GetFileEntry)
// VERIFIES 0x680FF0 (SavegameInformation::SavegameInformation)
// VERIFIES 0x681060
// VERIFIES 0x681080
// VERIFIES 0x681090
// VERIFIES 0x6810A0
// VERIFIES 0x6810C0
// VERIFIES 0x6810D0
// VERIFIES 0x681100
// VERIFIES 0x681110
// VERIFIES 0x681120
// VERIFIES 0x681130
// VERIFIES 0x681140
// VERIFIES 0x6811C0
// VERIFIES 0x681200
// VERIFIES 0x681240
// VERIFIES 0x681280
// VERIFIES 0x6812C0
// VERIFIES 0x6812D0
//
// Expected values by hand from the disassembly. ScenarioClass::LoadGame
// (0x67E440) is converted since wave 16b: here its first step, the
// StgOpenStorage hook, notes what it was given and the state it was called
// in and fails, so LoadMission answers false (a whole load is
// tests/w16u_loadgame_test.cpp). SaveGame (0x67CEF0) is converted since
// wave 16a: here its first step, the StgCreateDocfile hook, notes the same
// and fails, so SaveMission answers false (a whole save is
// tests/w16a_savegame_test.cpp).
// SavegameInformation::ReadFromFile (0x67FD20) is converted since wave
// 15b: the file it opens is a storage in memory
// (tests/w15u_memstorage.h) holding a summary written by
// SavegameInformation::Write, made by the StgOpenStorage hook. The status
// dialog is made through the Win32 shims (UI::BeginStatusDialog, tested in
// tests/w15a_dialogs_test.cpp); the string table is loaded empty, so the
// dialog's text is the MISSING string of the label.
#include "w24u_b_standins.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "audio/volumestruct.h"
#include "platform/storage.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "scenario/savegameinformation.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/loadoptionsclass.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include "w15u_memstorage.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL: %s\n", what);
		++failures;
	}
}

bool SameText(WideChar const * text, char const * expected)
{
	if (text == nullptr) {
		return false;
	}
	std::size_t i = 0;
	for (; expected[i] != '\0'; ++i) {
		if (text[i] != static_cast<WideChar>(static_cast<unsigned char>(expected[i]))) {
			return false;
		}
	}
	return text[i] == 0;
}

bool SameWide(WideChar const * a, WideChar const * b)
{
	std::size_t i = 0;
	for (; a[i] != 0 || b[i] != 0; ++i) {
		if (a[i] != b[i]) {
			return false;
		}
	}
	return true;
}

// The hide count kept as the real mouse keeps it (slot 10 answers it);
// slots 3 and 4 noted in order (H, S).
struct Mouse : WWMouseClass
{
	void SetCursor(Point2D const *, SHPStruct *, int) override {}
	void HideCursor() override
	{
		Calls += 'H';
		--RefCount;
	}
	void ShowCursor() override
	{
		Calls += 'S';
		++RefCount;
	}
	std::string Calls;
};

Mouse mouse;

// The status dialog: made unless `noDialog`; its window, what it was
// sent, whether it was destroyed.
bool noDialog = false;
int dialogWindow = 0;
WideChar const * sentText = nullptr;
std::vector<void *> destroyed;
char dialogTemplate[4];

void InstallDialogs()
{
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return dialogTemplate; };
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * {
		return noDialog ? nullptr : &dialogWindow;
	};
	Platform::SendMessageHandler = [](void *, unsigned message, std::uintptr_t, std::intptr_t lParam) -> std::intptr_t {
		if (message == 0x4B2) {
			sentText = reinterpret_cast<WideChar const *>(lParam);
		}
		return 0;
	};
	Platform::DestroyWindowHandler = [](void * window) {
		destroyed.push_back(window);
		return 1;
	};
}

// What the seams saw.
struct Seen
{
	std::string Name;
	std::u16string Description;
	bool Flag = true;
	bool Started = true;
	bool Tactical = true;
	bool Running = true;
	int Hides = 0;
	void * Top = nullptr;
	int Calls = 0;
};
Seen seen;
int refCountAfter = 0;

// LoadGame's first step: the file is not opened (STG_E_FILENOTFOUND).
long OpenNothing(WideChar const * name, unsigned long mode, Platform::Storage ** out)
{
	++seen.Calls;
	seen.Name.clear();
	for (WideChar const * at = name; *at != 0; ++at) {
		seen.Name += static_cast<char>(*at);
	}
	seen.Flag = mode == 0x12;
	seen.Started = Game::ScenarioStarted;
	seen.Tactical = Unsorted::TacticalActive;
	seen.Running = SessionClass::Instance.InGameFrameActive;
	seen.Hides = mouse.RefCount;
	seen.Top = UI::TopDialog;
	mouse.RefCount = refCountAfter; // the count left otherwise
	*out = nullptr;
	return static_cast<long>(static_cast<int>(0x80030002u));
}

void InstallMissions()
{
	// SaveGame's first step: the file is not made (STG_E_ACCESSDENIED).
	Platform::StgCreateDocfileHandler = [](WideChar const * name, unsigned long mode, Platform::Storage ** out) -> long {
		++seen.Calls;
		seen.Name.clear();
		for (WideChar const * at = name; *at != 0; ++at) {
			seen.Name += static_cast<char>(*at);
		}
		seen.Flag = mode == 0x1012;
		seen.Hides = mouse.RefCount;
		seen.Top = UI::TopDialog;
		*out = nullptr;
		return static_cast<long>(static_cast<int>(0x80030005u));
	};
}

void TestLoad(LoadOptionsClass & dialog)
{
	AudioLevelsTag levels{};
	SessionClass::PausedLevels = &levels;
	SessionClass & session = SessionClass::Instance;
	Platform::StgOpenStorageHandler = &OpenNothing;

	// A game running, the cursor shown (count 0); the load leaves it hidden
	// three times: shown back to 0. The file is not there: false.
	seen = Seen{};
	destroyed.clear();
	session.InGameFrameActive = true;
	Game::ScenarioStarted = true;
	Unsorted::TacticalActive = true;
	mouse.RefCount = 0;
	mouse.Calls.clear();
	refCountAfter = -3;
	Check("load: no file, false", !dialog.LoadMission("game01.sav"));
	Check("load: the name, read-write exclusive (0x12)", seen.Calls == 1 && seen.Name == "game01.sav" && seen.Flag);
	Check("load: not started, the battlefield off, paused", !seen.Started && !seen.Tactical && !seen.Running);
	Check("load: hidden by it and by the pause", seen.Hides == -2);
	Check("load: the status dialog on top meanwhile", seen.Top == &dialogWindow
		&& SameText(sentText, "MISSING:'TXT_LOADING'"));
	Check("load: the count shown back", mouse.RefCount == 0 && mouse.Calls == "HHSSS");
	Check("load: the dialog ended", destroyed.size() == 1 && destroyed[0] == &dialogWindow && UI::DialogCount == 0
		&& UI::TopDialog == nullptr);
	Check("load: the scenario stays unstarted", !Game::ScenarioStarted && !Unsorted::TacticalActive);

	// Not running (no pause), no dialog, the load fails leaving the count
	// above where it was: hidden back down.
	seen = Seen{};
	destroyed.clear();
	noDialog = true;
	mouse.RefCount = -1;
	mouse.Calls.clear();
	refCountAfter = 1;
	Check("load, failing: false", !dialog.LoadMission("bad.sav"));
	Check("load, failing: hidden once only", seen.Hides == -2 && seen.Top == nullptr);
	Check("load, failing: the count hidden back", mouse.RefCount == -1 && mouse.Calls == "HHH");
	Check("load, no dialog: nothing destroyed", destroyed.empty());
	noDialog = false;
	SessionClass::PausedLevels = nullptr;
	Platform::StgOpenStorageHandler = nullptr;
}

void TestSave(LoadOptionsClass & dialog)
{
	seen = Seen{};
	destroyed.clear();
	mouse.RefCount = 0;
	mouse.Calls.clear();
	WideChar const description[] = u"My game";
	Check("save: the file not made, false", !dialog.SaveMission("save02.sav", description));
	Check("save: the file named, mode 0x1012", seen.Calls == 1 && seen.Name == "save02.sav" && seen.Flag);
	Check("save: hidden meanwhile, the dialog on top", seen.Hides == -1 && seen.Top == &dialogWindow
		&& SameText(sentText, "MISSING:'TXT_SAVING_GAME'"));
	Check("save: shown once after", mouse.Calls == "HS" && mouse.RefCount == 0);
	Check("save: the dialog ended", destroyed.size() == 1 && UI::DialogCount == 0);

	// A save leaving the count elsewhere is not corrected: shown once.
	seen = Seen{};
	noDialog = true;
	mouse.RefCount = -4;
	mouse.Calls.clear();
	Check("save, failing: false", !dialog.SaveMission("save03.sav", description));
	Check("save, failing: shown once only", mouse.Calls == "HS" && mouse.RefCount == -4);
	noDialog = false;
}

// The summary the file ReadFromFile opens holds, and what was opened.
std::string readName;
int readCalls = 0;
bool readAnswer = true;
unsigned readVersion = 0;

void Fill(SavegameInformation & info)
{
	info.SetInternalVersion(static_cast<int>(readVersion));
	info.SetVersion(1);
	info.SetScenarioDescription(u"Operation Tide");
	info.SetPlayerHouse(u"Soviets");
	info.SetCampaign(2);
	info.SetScenarioNumber(7);
	info.SetGameType(3);
}

// The StgOpenStorage hook: the name noted; a new storage holding Fill's
// summary, or no file when readAnswer is false.
std::unique_ptr<W15uStorage::MemoryStorage> readStorage;

long OpenSave(WideChar const * name, unsigned long, Platform::Storage ** out)
{
	++readCalls;
	readName.clear();
	for (; *name != 0; ++name) {
		readName += static_cast<char>(*name);
	}
	*out = nullptr;
	if (!readAnswer) {
		return Platform::StorageFileNotFound;
	}
	readStorage = std::make_unique<W15uStorage::MemoryStorage>();
	SavegameInformation summary;
	Fill(summary);
	summary.Write(readStorage.get());
	readStorage->AddRef();
	*out = readStorage.get();
	return Platform::StorageOk;
}

void TestEntries(LoadOptionsClass & dialog)
{
	Platform::StgOpenStorageHandler = &OpenSave;
	FindFileData found;
	std::strcpy(found.FileName, "SAVE0001.SAV");
	std::strcpy(found.AlternateFileName, "SAVE~1.SAV");
	found.LastWriteTime[0] = 0x11223344;
	found.LastWriteTime[1] = 0x55667788;

	// The current version: valid, not wrong.
	FileEntryClass entry;
	entry.HouseIndex = 77;
	readVersion = Game::Savegame_Magic;
	Check("entry: read", dialog.GetFileEntry(entry, &found));
	Check("entry: the file's summary asked", readCalls == 1 && readName == "SAVE0001.SAV");
	Check("entry: the description and the house", SameWide(entry.Name, u"Operation Tide")
		&& SameWide(entry.HouseName, u"Soviets"));
	Check("entry: scenario, campaign, game type", entry.TechLevel == 7 && entry.CampaignIndex == 2
		&& entry.GameMode == 3);
	Check("entry: valid, of this version", entry.IsValid && !entry.IsWrongVersion);
	Check("entry: the file's name and time", std::strcmp(entry.Filename, "SAVE0001.SAV") == 0
		&& entry.LastWriteTime[0] == 0x11223344 && entry.LastWriteTime[1] == 0x55667788);
	Check("entry: HouseIndex left alone", entry.HouseIndex == 77);

	// Another version: marked wrong.
	readVersion = 0x2B897;
	FileEntryClass other;
	Check("entry, old version: read", dialog.GetFileEntry(other, &found) && other.IsWrongVersion && other.IsValid);

	// The network game's save, any case: not read.
	std::strcpy(found.FileName, "savegame.Net");
	readCalls = 0;
	FileEntryClass network;
	Check("entry, network save: false", !dialog.GetFileEntry(network, &found) && readCalls == 0);
	Check("entry, network save: untouched", network.Name[0] == 0 && network.IsValid && network.Filename[0] == 0);

	// A summary that cannot be read: false, the entry untouched.
	std::strcpy(found.FileName, "BROKEN.SAV");
	readAnswer = false;
	FileEntryClass broken;
	Check("entry, unreadable: false", !dialog.GetFileEntry(broken, &found) && readCalls == 1
		&& readName == "BROKEN.SAV");
	Check("entry, unreadable: untouched", broken.Name[0] == 0 && broken.Filename[0] == 0
		&& broken.CampaignIndex == -1);
	readAnswer = true;

	// No name: the short name.
	found.FileName[0] = 0;
	FileEntryClass shortName;
	Check("entry, no name: the short name", dialog.GetFileEntry(shortName, &found)
		&& std::strcmp(shortName.Filename, "SAVE~1.SAV") == 0);

	// A name longer than Filename holds: the executable runs over the
	// fields after it (TechLevel "4567", HouseIndex "89.S"; HouseName is
	// written again after the copy); cut at 31 characters with the fixes
	// (FIX LoadEntryFilenameBound).
	std::strcpy(found.FileName, "A_VERY_LONG_SAVED_GAME_NAME_0123456789.SAV");
	FileEntryClass longName;
	longName.HouseIndex = 5;
	bool const longRead = dialog.GetFileEntry(longName, &found);
	if constexpr (Fixes::Enabled) {
		Check("entry, long name: cut", longRead
			&& std::strcmp(longName.Filename, "A_VERY_LONG_SAVED_GAME_NAME_012") == 0 && longName.TechLevel == 7
			&& longName.HouseIndex == 5);
	} else {
		Check("entry, long name: over the fields behind", longRead
			&& std::memcmp(longName.Filename, "A_VERY_LONG_SAVED_GAME_NAME_0123", 32) == 0
			&& longName.TechLevel == 0x37363534 && longName.HouseIndex == 0x532E3938);
	}

	// No found file: false with the fixes (the executable reads it unless
	// the entry is null too: FIX LoadEntryNoFindData).
	if constexpr (Fixes::Enabled) {
		readCalls = 0;
		FileEntryClass none;
		Check("entry, no file: false", !dialog.GetFileEntry(none, nullptr) && readCalls == 0);
	}
	Platform::StgOpenStorageHandler = nullptr;
	readStorage.reset();
}

void TestSummary()
{
	// The constructor: the versions 0, no campaign, empty texts, times 0.
	SavegameInformation info;
	Check("summary: versions 0", info.GetInternalVersion() == 0 && info.GetVersion() == 0);
	Check("summary: campaign -1, scenario 0, type 0", info.GetCampaign() == -1 && info.GetScenarioNumber() == 0
		&& info.GetGameType() == 0);
	Check("summary: texts empty", info.GetScenarioDescription()[0] == 0 && info.GetPlayerHouse()[0] == 0
		&& info.GetUnknown190()[0] == 0 && info.GetPlayerName()[0] == 0 && info.GetExecutableName()[0] == 0);
	unsigned time[2] = {9, 9};
	info.GetStartTime(time);
	bool zero = time[0] == 0 && time[1] == 0;
	time[0] = time[1] = 9;
	info.GetPlayTime(time);
	zero = zero && time[0] == 0 && time[1] == 0;
	time[0] = time[1] = 9;
	info.GetLastSaveTime(time);
	zero = zero && time[0] == 0 && time[1] == 0;
	Check("summary: times 0", zero);

	// The fields at their offsets.
	auto const * const base = reinterpret_cast<unsigned char const *>(&info);
	info.SetInternalVersion(0x2B898);
	info.SetVersion(1);
	info.SetCampaign(4);
	info.SetScenarioNumber(12);
	info.SetGameType(5);
	auto const word = [base](std::size_t offset) {
		int value;
		std::memcpy(&value, base + offset, sizeof(value));
		return value;
	};
	Check("summary: +0x00 internal, +0x04 version", word(0x0) == 0x2B898 && word(0x4) == 1);
	Check("summary: +0x188 campaign, +0x18C scenario, +0x3F0 type", word(0x188) == 4 && word(0x18C) == 12
		&& word(0x3F0) == 5);

	// The wide texts: at most 127 and 63 characters, always ended; the
	// rest of a short copy cleared (wcsncpy).
	std::u16string longText(200, u'x');
	info.SetScenarioDescription(longText.c_str());
	Check("summary: description cut at 127", std::u16string(info.GetScenarioDescription()).size() == 127
		&& info.ScenarioDescription[127] == 0);
	info.SetScenarioDescription(u"ab");
	Check("summary: a short description, the rest cleared", SameWide(info.GetScenarioDescription(), u"ab")
		&& info.ScenarioDescription[2] == 0 && info.ScenarioDescription[126] == 0);
	info.SetPlayerHouse(longText.c_str());
	Check("summary: house cut at 63", std::u16string(info.GetPlayerHouse()).size() == 63 && info.PlayerHouse[63] == 0
		&& info.GetPlayerHouse() == info.PlayerHouse
		&& reinterpret_cast<unsigned char const *>(info.PlayerHouse) == base + 0x108);
	Check("summary: description at +0x08",
		reinterpret_cast<unsigned char const *>(info.GetScenarioDescription()) == base + 0x8);

	// The narrow texts: 259 and 63 characters.
	std::string longName(300, 'y');
	info.SetExecutableName(longName.c_str());
	Check("summary: executable cut at 259", std::strlen(info.GetExecutableName()) == 259
		&& reinterpret_cast<unsigned char const *>(info.GetExecutableName()) == base + 0x2D4);
	info.SetExecutableName("GAMEMD.EXE");
	Check("summary: executable", std::strcmp(info.GetExecutableName(), "GAMEMD.EXE") == 0);
	info.SetPlayerName(longName.c_str());
	info.SetUnknown190(longName.c_str());
	Check("summary: player 63, unknown 259", std::strlen(info.GetPlayerName()) == 63
		&& std::strlen(info.GetUnknown190()) == 259);

	// The times, whole.
	unsigned const start[2] = {1, 2};
	unsigned const play[2] = {3, 4};
	unsigned const last[2] = {5, 6};
	info.SetStartTime(start);
	info.SetPlayTime(play);
	info.SetLastSaveTime(last);
	Check("summary: times at +0x3D8, +0x3E0, +0x3E8", word(0x3D8) == 1 && word(0x3DC) == 2 && word(0x3E0) == 3
		&& word(0x3E4) == 4 && word(0x3E8) == 5 && word(0x3EC) == 6);
	unsigned out[2] = {};
	info.GetPlayTime(out);
	Check("summary: a time read back", out[0] == 3 && out[1] == 4);
}

} // namespace

int main()
{
	// The input manager is lent (w24u_b_standins.h: the executable calls it
	// unchecked, see FIX UIFocusNoInputManager).
	WWMouseClass * const savedMouse = WWMouseClass::Instance;
	WWMouseClass::Instance = &mouse;
	StringTable::IsLoaded = true;
	StringTable::Labels = new CSFLabel[1]{};
	StringTable::LabelCount = 0;
	InstallDialogs();
	InstallMissions();

	LoadOptionsClass dialog;
	TestLoad(dialog);
	TestSave(dialog);
	TestEntries(dialog);
	TestSummary();

	StringTable::Unload();
	Platform::StgCreateDocfileHandler = nullptr;
	WWMouseClass::Instance = savedMouse;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
