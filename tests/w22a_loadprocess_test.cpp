// The saved games dialog's run (wave 22a foundation):
// LoadOptionsClass::Process (0x558DD0) and its list's fill (FillList,
// 0x5596A0) with the list's sort (0x559D30, not in the ledger), for
// loading, saving and deleting; then the date and time shim
// (platform/datetime.h, not a conversion) on its own.
//
// The Win32 dialog calls go to recorders (platform/window.h, windowops.h):
// every dialog made is a window of the test, its controls 0x10000 times
// the dialog's number plus the id; the list keeps its rows as a list box
// does (LB_RESETCONTENT, the row message 0x4CD, LB_SETITEMDATA,
// LB_DELETESTRING) and answers LB_GETCOUNT and LB_GETITEMDATA, its
// selection (LB_GETCURSEL) is the test's. The dialogs wait through
// UI::Updated, whose idle work (Game::CallBack) is seen at its in-game
// movie question (tests/w19l_callbackprobe.h): there the test plays the
// user, pressing the dialog's buttons (Result) or answering the message
// box on top (WWMessageBox::Process, real; the dialog frame drawn on a
// stand-in hidden surface as in tests/w18a_messagebox_test.cpp). The
// mission slots (1 to 4) are the test's: GetFileEntry fills an entry from
// the found file's name. The files are the test's (Platform::Find_*
// handlers); the clock and the time zone too (5 hours west of UTC). The
// string table has no labels, so a text reads "MISSING:'label'". The save
// that asks before overwriting checks a real file (RawFileClass::Exists):
// the test makes /tmp/w22a_loadprocess.SAV and removes it.
//
// Expected values by hand from the disassembly; the FILETIMEs of the
// files and their local dates and times worked out with a small Python
// model (datetime, 1601 epoch, 100 ns steps).
// VERIFIES 0x558DD0
// VERIFIES 0x5596A0
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"

#include "drawing/drawing.h"
#include "game/game.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "pending/seams_media.h"
#include "platform/datetime.h"
#include "platform/disk.h"
#include "platform/findfile.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/crtrand.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/fileentryclass.h"
#include "ui/loadoptionsclass.h"
#include "ui/netshare.h"
#include "ui/ownerdraw.h"
#include "ui/titlepicture.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

#ifdef _WIN32
// GetDateFormatA and GetTimeFormatA themselves, declared here (no
// <windows.h> in a test of the game's headers); a SYSTEMTIME is
// Platform::SystemTime's 16 bytes.
extern "C" __declspec(dllimport) int __stdcall GetDateFormatA(unsigned long locale, unsigned long flags,
	Platform::SystemTime const * time, char const * format, char * out, int size);
extern "C" __declspec(dllimport) int __stdcall GetTimeFormatA(unsigned long locale, unsigned long flags,
	Platform::SystemTime const * time, char const * format, char * out, int size);
#endif

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

using V = std::vector<std::string>;
V Log;

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Hex(unsigned value)
{
	char text[16];
	std::snprintf(text, sizeof(text), "0x%X", value);
	return text;
}

// Whether `log` holds `wanted` in that order (other lines between).
bool HasInOrder(V const & log, V const & wanted)
{
	std::size_t at = 0;
	for (std::string const & line : log) {
		if (at < wanted.size() && line == wanted[at]) {
			++at;
		}
	}
	return at == wanted.size();
}

int CountOf(V const & log, std::string const & line)
{
	int count = 0;
	for (std::string const & seen : log) {
		count += seen == line ? 1 : 0;
	}
	return count;
}

// The hidden surface: the dialog frame's clear and copy do nothing.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

// The cursor's count as WWMouseClass keeps it: hidden below 0.
struct Mouse : WWMouseClass
{
	int GetRefCount() const override { return Count; }
	void ShowCursor() override
	{
		Log.push_back("show cursor");
		if (Count < 0) {
			++Count;
		}
	}
	void HideCursor() override
	{
		Log.push_back("hide cursor");
		--Count;
	}
	int Count = 0;
};

// The files the search finds, in its order.
struct File
{
	char const * Name;
	unsigned Attributes;
	unsigned Low;
	unsigned High;
};
std::vector<File> Files;
std::size_t NextFile = 0;
char SearchToken = 0;
std::string Pattern;

void Fill(Platform::FindData * data)
{
	File const & file = Files[NextFile++];
	*data = Platform::FindData{};
	data->Attributes = file.Attributes;
	data->LastWriteTime[0] = file.Low;
	data->LastWriteTime[1] = file.High;
	data->CreationTime[0] = 7;
	data->LastAccessTime[1] = 8;
	data->FileSizeHigh = 9;
	data->FileSizeLow = 0x1234;
	std::snprintf(data->FileName, sizeof data->FileName, "%s", file.Name);
	std::snprintf(data->AlternateFileName, sizeof data->AlternateFileName, "ALT");
}

// The dialog's own slots: the mission calls recorded; an entry made from
// the found file's name.
struct Options : LoadOptionsClass
{
	bool LoadMission(char const * name) override
	{
		Log.push_back(std::string("load ") + name);
		return LoadAnswer;
	}
	bool SaveMission(char const * name, WideChar const * description) override
	{
		Log.push_back(std::string("save ") + name + " " + Narrow(description));
		return SaveAnswer;
	}
	bool DeleteMission(char const * name) override
	{
		Log.push_back(std::string("delete ") + name);
		return true;
	}
	// BAD* refused, OLD* of another version, INVALID* not valid, M* a
	// multiplayer save; the name "<file> name" and the file's time.
	bool GetFileEntry(FileEntryClass & entry, void const * findData) override
	{
		auto const * data = static_cast<FindFileData const *>(findData);
		std::string const name = data->FileName;
		Asked.push_back(name);
		Entries.push_back(&entry);
		Adapted = Adapted && data->CreationTime[0] == 7 && data->LastAccessTime[1] == 8 && data->FileSizeHigh == 9
			&& data->FileSizeLow == 0x1234 && std::strcmp(data->AlternateFileName, "ALT") == 0
			&& (data->FileAttributes & 0x116) == 0;
		if (name.rfind("BAD", 0) == 0) {
			return false;
		}
		std::string const shown = name + " name";
		for (std::size_t i = 0; i <= shown.size(); ++i) {
			entry.Name[i] = static_cast<WideChar>(i < shown.size() ? shown[i] : 0);
		}
		std::snprintf(entry.Filename, sizeof entry.Filename, "%s", name.c_str());
		entry.LastWriteTime[0] = data->LastWriteTime[0];
		entry.LastWriteTime[1] = data->LastWriteTime[1];
		entry.IsValid = name.rfind("INVALID", 0) != 0;
		entry.IsWrongVersion = name.rfind("OLD", 0) == 0;
		entry.GameMode = name.rfind("M", 0) == 0 ? 1 : 0;
		entry.CampaignIndex = -1;
		return true;
	}

	bool LoadAnswer = true;
	bool SaveAnswer = true;
	std::vector<std::string> Asked;
	std::vector<FileEntryClass *> Entries;
	bool Adapted = true;
};

Options * Dialog = nullptr;

// The windows made, by number.
struct Made
{
	unsigned Template = 0;
	std::intptr_t User = 0;
	std::string BoxText;
	bool Gone = false;
};
char Windows[8];
std::vector<Made> Dialogs;
unsigned AskedTemplate = 0;
char gameWindow = 0;
char hiddenList = 0;

int NumberOf(void * window)
{
	for (int i = 0; i < 8; ++i) {
		if (window == &Windows[i]) {
			return i;
		}
	}
	return -1;
}

bool IsBox(int number)
{
	return number >= 0 && (Dialogs[number].Template == 0xCE || Dialogs[number].Template == 0x120
		|| Dialogs[number].Template == 0x121);
}

// A control: 0x10000 times (the dialog's number + 1) plus its id.
void * Item(void * dialog, int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 * (NumberOf(dialog) + 1) + id));
}

int ItemDialog(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window) >> 16) - 1;
}

unsigned ItemId(void * window)
{
	return static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window) & 0xFFFF);
}

std::string Who(void * window)
{
	int const number = NumberOf(window);
	if (number >= 0) {
		return IsBox(number) ? "box" : "dialog";
	}
	return "item " + Hex(ItemId(window));
}

// The list's rows (their item data) and the user's selection.
std::vector<FileEntryClass *> Rows;
std::intptr_t Selected = 0;
FileEntryClass * ItemData = nullptr; // when set, LB_GETITEMDATA's answer
WideChar const * Typed = u"";

// The user: what is pressed and answered, in turn.
std::deque<int> Clicks;
std::deque<int> Answers;
int Rounds = 0;
int Callbacks = 0;

void Idle()
{
	if (++Rounds > 400) {
		Check("the dialog ends", false);
		if (Dialog != nullptr) {
			Dialog->Result = 2;
		}
	}
	int const top = NumberOf(UI::TopDialog);
	if (top < 0) {
		return;
	}
	if (IsBox(top)) {
		int answer = 1;
		if (!Answers.empty()) {
			answer = Answers.front();
			Answers.pop_front();
		}
		Log.push_back("box " + Dialogs[top].BoxText + " -> " + std::to_string(answer));
		*reinterpret_cast<int *>(Dialogs[top].User) = answer;
	} else if (Dialog != nullptr && Dialog->Result == -1) {
		int click = 2;
		if (!Clicks.empty()) {
			click = Clicks.front();
			Clicks.pop_front();
		}
		Log.push_back("click " + Hex(static_cast<unsigned>(click)));
		Dialog->Result = click;
	}
}

void CallbackSeen()
{
	++Callbacks;
}

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		AskedTemplate = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
		return &Windows[7]; // any template
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * {
		Made made;
		made.Template = AskedTemplate;
		Dialogs.push_back(made);
		Log.push_back("made " + Hex(AskedTemplate));
		return &Windows[Dialogs.size() - 1];
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		int const number = NumberOf(window);
		if (number >= 0 && index == 8) {
			Dialogs[number].User = value;
			if (!IsBox(number)) {
				Log.push_back(value == reinterpret_cast<std::intptr_t>(Dialog) ? "value this" : "value other");
			}
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		int const number = NumberOf(window);
		return number >= 0 && index == 8 ? Dialogs[number].User : 0;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) { return Item(dialog, id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		int const number = ItemDialog(window);
		if (IsBox(number)) {
			if (message == 0x4B2) {
				std::string & text = Dialogs[number].BoxText;
				text += (text.empty() ? "" : " | ") + Narrow(reinterpret_cast<WideChar const *>(lParam));
			}
			return 0;
		}
		unsigned const id = ItemId(window);
		switch (message) {
		case 0x4B2:
			Log.push_back("text " + Hex(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
			return 0;
		case 0x4B3: {
			Log.push_back("get text " + Hex(id) + " " + std::to_string(wParam));
			auto * const out = reinterpret_cast<WideChar *>(lParam);
			std::size_t i = 0;
			for (; Typed[i] != 0 && i + 1 < wParam; ++i) {
				out[i] = Typed[i];
			}
			out[i] = 0;
			return static_cast<std::intptr_t>(i);
		}
		case 0xB1:
			Log.push_back("select text " + Hex(id) + " " + std::to_string(static_cast<std::intptr_t>(wParam)) + " "
				+ std::to_string(lParam));
			return 0;
		case 0x4EF:
			return reinterpret_cast<std::intptr_t>(&hiddenList);
		case 0x184:
			Log.push_back("reset " + Hex(id));
			Rows.clear();
			return 0;
		case 0x4CD:
			Rows.push_back(reinterpret_cast<FileEntryClass *>(lParam));
			Log.push_back("row " + std::to_string(Rows.size() - 1) + " " + Rows.back()->Filename);
			return static_cast<std::intptr_t>(Rows.size() - 1);
		case 0x4A8: {
			auto const * cell = reinterpret_cast<NetShare::ListCell const *>(lParam);
			Log.push_back("cell " + std::to_string(wParam >> 16) + " " + Hex(static_cast<unsigned>(wParam & 0xFFFF)) + " "
				+ std::to_string(cell->Kind) + " " + Narrow(cell->Label.PeekBuffer()));
			return 0;
		}
		case 0x19A:
			Rows[wParam] = reinterpret_cast<FileEntryClass *>(lParam);
			Log.push_back("data " + std::to_string(wParam) + " " + Rows[wParam]->Filename);
			return 1;
		case 0x186:
			Log.push_back("cursel " + std::to_string(wParam));
			return 0;
		case 0x197:
			Log.push_back("top " + std::to_string(wParam));
			return 0;
		case 0x18B:
			return static_cast<std::intptr_t>(Rows.size());
		case 0x188:
			Log.push_back("get cursel");
			return Selected;
		case 0x199:
			return reinterpret_cast<std::intptr_t>(ItemData != nullptr ? ItemData : Rows[wParam]);
		case 0x182:
			Log.push_back("delete row " + std::to_string(wParam));
			Rows.erase(Rows.begin() + static_cast<std::ptrdiff_t>(wParam));
			return static_cast<std::intptr_t>(Rows.size());
		default:
			return 0;
		}
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		if (!IsBox(NumberOf(window))) {
			Log.push_back("show " + Who(window) + " " + std::to_string(command));
		}
		return 0;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back("enable " + Who(window) + " " + std::to_string(enable));
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		int const number = NumberOf(gone);
		if (number >= 0) {
			Dialogs[number].Gone = true;
			if (!IsBox(number)) {
				Log.push_back("destroy dialog");
			}
		}
		return 1;
	};
	Platform::FocusHandler = [](void * window) -> void * {
		if (window == &gameWindow) {
			Log.push_back("focus game");
		} else if (NumberOf(window) < 0) {
			Log.push_back("focus " + Who(window));
		}
		return nullptr;
	};
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };

	Platform::FindFirstHandler = [](char const * pattern, Platform::FindData * data) -> void * {
		Pattern = pattern;
		NextFile = 0;
		if (Files.empty()) {
			return Platform::Find_Invalid();
		}
		Fill(data);
		return &SearchToken;
	};
	Platform::FindNextHandler = [](void *, Platform::FindData * data) {
		if (NextFile >= Files.size()) {
			return 0;
		}
		Fill(data);
		return 1;
	};
	Platform::FindCloseHandler = [](void * handle) {
		Log.push_back(handle == &SearchToken ? "find close" : "find close?");
		return 1;
	};
	Platform::LocalOffsetHandler = [](unsigned const *) { return -300; };
	// The clock: 2006-01-01 00:00:00 UTC, a Sunday.
	Platform::SystemTimeHandler = [](Platform::SystemTime * time) {
		*time = Platform::SystemTime{2006, 1, 0, 1, 0, 0, 0, 0};
	};
	// The disk: free clusters * 8 sectors of 512 bytes, as Game::
	// Free_Disk_Space reads them without GetDiskFreeSpaceExA.
	Platform::DiskFreeSpaceExFound = false;
}

unsigned FreeClusters = 0x1000; // 16 MB: 0x4000 KB
Mouse * TheMouse = nullptr;

void Reset(Options & options)
{
	TheMouse->Count = 0;
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	Dialogs.clear();
	Log.clear();
	Rows.clear();
	Clicks.clear();
	Answers.clear();
	Rounds = 0;
	Callbacks = 0;
	Selected = 0;
	ItemData = nullptr;
	Typed = u"";
	Files.clear();
	options.Asked.clear();
	options.Entries.clear();
	options.Adapted = true;
	options.Result = 7;
	Dialog = &options;
}

// The load files: found in this order; sorted newest first they are OLD
// (2006-06-01 00:00:00 UTC), INVALID (2005-12-31 23:30:05), M
// (2004-06-01 04:05:06), A (2004-03-15 12:00:00), NOTIME (no low word).
void LoadFiles()
{
	Files = {
		{"A.SAV", 0x20, 0x0AB86000u, 0x01C40A85u},
		{"HIDDEN.SAV", 0x02, 0, 0x01C70000u},
		{"BAD.SAV", 0x80, 0, 0x01C70000u},
		{"OLD.SAV", 0x00, 0x53498000u, 0x01C6850Eu},
		{"M.SAV", 0x20, 0x9F318500u, 0x01C4478Du},
		{"NOTIME.SAV", 0x01, 0xFFFFFFFFu, 0x01000000u},
		{"INVALID.SAV", 0x20, 0x2101FC80u, 0x01C60E62u},
	};
}

// What FillList sends for the load files: the rows of every entry of this
// version, the multiplayer star, the local date and time (5 hours west),
// then the first valid entry of this version selected by its index among
// all the entries (2, M; its row is 1: quirk kept).
V const LoadFill{
	"reset 0x525",
	"row 0 INVALID.SAV",
	"cell 0 0xFF 1 12/31/2005",
	"cell 0 0x13B 1 6:30:05 PM",
	"data 0 INVALID.SAV",
	"row 1 M.SAV",
	"cell 1 0xC8 1 *",
	"cell 1 0xFF 1 5/31/2004",
	"cell 1 0x13B 1 11:05:06 PM",
	"data 1 M.SAV",
	"row 2 A.SAV",
	"cell 2 0xFF 1 3/15/2004",
	"cell 2 0x13B 1 7:00:00 AM",
	"data 2 A.SAV",
	"row 3 NOTIME.SAV",
	"data 3 NOTIME.SAV",
	"cursel 2",
	"top 2",
};

V Between(V const & log, std::string const & first, std::string const & last)
{
	V out;
	bool in = false;
	for (std::string const & line : log) {
		if (line == first) {
			in = true;
		}
		if (in) {
			out.push_back(line);
		}
		if (in && line == last) {
			break;
		}
	}
	return out;
}

void TestLoad(Options & options)
{
	Reset(options);
	LoadFiles();
	options.Callback = &CallbackSeen;
	options.LoadAnswer = true;
	Clicks = {0x40F};
	Selected = 1;
	Check("load: the answer (0x40F)", options.LoadDialog());
	Check("load: the template first", !Log.empty() && Log[0] == "made 0xB7");
	Check("load: the title and the version hidden", HasInOrder(Log, {"text 0x694 MISSING:'GUI:LoadMissionMenu'",
		"value this", "reset 0x525"}) && HasInOrder(Log, {"text 0x694 MISSING:'GUI:LoadMissionMenu'",
		"show item 0x40C 0", "value this"}));
	Check("load: the pattern", Pattern == "*.SAV");
	Check("load: GetFileEntry for each file not hidden, system, a directory or temporary",
		options.Asked == std::vector<std::string>{"A.SAV", "BAD.SAV", "OLD.SAV", "M.SAV", "NOTIME.SAV", "INVALID.SAV"});
	Check("load: the found data copied whole", options.Adapted);
	Check("load: a refused entry used for the next file", options.Entries.size() == 6
		&& options.Entries[1] == options.Entries[2] && options.Entries[0] != options.Entries[1]);
	V const fill = Between(Log, "reset 0x525", "top 2");
	Check("load: the list filled", fill == LoadFill);
	if (fill != LoadFill) {
		for (std::string const & line : fill) {
			std::printf("  %s\n", line.c_str());
		}
	}
	Check("load: the button enabled, the dialog shown and focused",
		HasInOrder(Log, {"find close", "reset 0x525", "top 2", "enable item 0x40F 1", "show dialog 1"}));
	Check("load: the selected row loaded behind the hidden dialog and cursor",
		HasInOrder(Log, {"click 0x40F", "get cursel", "show dialog 0", "hide cursor", "load M.SAV", "destroy dialog"}));
	Check("load: the dialog's callback each round", Callbacks == 1 && Rounds == 1);
	Check("load: the entries deleted", options.FileEntries.Count == 0 && Dialogs.size() == 1 && Dialogs[0].Gone);
	Check("load: the disc (no CD needed)", Game::RequiredCD == -2);

	// A failed load: the cursor and dialog shown, the error, the dialog
	// hidden again; then a click without a selection, then cancel.
	Reset(options);
	LoadFiles();
	options.Callback = nullptr;
	options.LoadAnswer = false;
	SessionClass::Instance.InGameFrameActive = true;
	Clicks = {0x40F, 1, 2};
	Selected = 2;
	bool const answer = options.LoadDialog();
	Check("load fails: the answer", !answer && options.Result == 2);
	Check("load fails: the version text left shown", CountOf(Log, "show item 0x40C 0") == 0);
	Check("load fails: the error shown over the dialog", HasInOrder(Log, {"click 0x40F", "show dialog 0", "hide cursor",
		"load A.SAV", "show cursor", "show dialog 5",
		"box MISSING:'TXT_ERROR_LOADING_GAME' | MISSING:'TXT_OK' -> 1", "show dialog 0", "click 0x1"}));
	Check("load fails: the second click asked the selection", CountOf(Log, "get cursel") == 2
		&& CountOf(Log, "load A.SAV") == 2 && HasInOrder(Log, {"click 0x1", "load A.SAV", "click 0x2", "destroy dialog"}));
	SessionClass::Instance.InGameFrameActive = false;

	// No selection: the click undone; another button ends the dialog.
	Reset(options);
	LoadFiles();
	Clicks = {0x40F, 0x123};
	Selected = -1;
	Check("no selection: the answer", !options.LoadDialog() && options.Result == 0x123);
	Check("no selection: nothing loaded", CountOf(Log, "get cursel") == 1
		&& HasInOrder(Log, {"click 0x40F", "get cursel", "click 0x123", "destroy dialog"})
		&& !HasInOrder(Log, {"show dialog 0"}));

	// An entry of another version (no row has one, the list's data here
	// answers it anyway): the dialog ends as it is (quirk kept).
	Reset(options);
	LoadFiles();
	Clicks = {0x40F};
	FileEntryClass other;
	other.IsWrongVersion = true;
	ItemData = &other;
	bool const answered = options.LoadDialog();
	Check("other version: the answer 0x40F, nothing loaded", answered && Log.size() >= 2
		&& Log[Log.size() - 2] == "destroy dialog" && Log.back() == "focus game"
		&& !HasInOrder(Log, {"show dialog 0"}) && CountOf(Log, "hide cursor") == 0);
	ItemData = nullptr;

	// No files: an empty list, the button disabled.
	Reset(options);
	Clicks = {2};
	Check("no files: the answer", !options.LoadDialog());
	Check("no files: the list neither reset nor selected", CountOf(Log, "reset 0x525") == 0
		&& HasInOrder(Log, {"enable item 0x40F 0", "show dialog 1", "click 0x2", "destroy dialog"})
		&& CountOf(Log, "find close") == 0);
}

void TestSave(Options & options)
{
	// The disk too full: the box, no dialog.
	Reset(options);
	options.SpaceRequirement = 0x4001; // KB; the disk has 0x4000
	Platform::DiskFreeSpaceHandler = [](char const *, unsigned * sectors, unsigned * bytes, unsigned * free,
										 unsigned * total) {
		*sectors = 8;
		*bytes = 512;
		*free = FreeClusters;
		*total = FreeClusters;
		return true;
	};
	Answers = {0};
	Check("disk full: the answer", !options.SaveDialog(u"Desc"));
	Check("disk full: only the box (the game window focused after it)", Log == V{"made 0xCE",
		"box MISSING:'TXT_DISKFULL' | MISSING:'TXT_OK' -> 0", "focus game"} && options.Result == 7);
	options.SpaceRequirement = 0x4000;

	// The save list: the new save's entry first (2006-01-01 00:00:00 UTC,
	// no player: the session's side and handle), then S1 (2003-07-04
	// 15:16:17 UTC) and the existing file.
	char const * const existing = "/tmp/w22a_loadprocess.SAV";
	std::FILE * made = std::fopen(existing, "wb");
	Check("save: the existing file made", made != nullptr);
	if (made != nullptr) {
		std::fclose(made);
	}
	auto files = [existing]() {
		Files = {
			{"S1.SAV", 0x20, 0x3705B680u, 0x01C3423Fu},
			{existing, 0x20, 0x9ADD0900u, 0x01C1AB8Du},
		};
	};
	Reset(options);
	files();
	SessionClass::Instance.idxSide = 4;
	std::snprintf(SessionClass::Instance.Handle, sizeof SessionClass::Instance.Handle, "Player");
	SessionClass::Instance.GameMode = 0;
	CRT_srand(1);
	// A blank description first, then "Mine" on the new entry (row 0).
	Clicks = {0x6C7, 0x6C7};
	Typed = u"   ";
	Answers = {0, 0};
	Selected = 0;
	options.SaveAnswer = true;
	struct TypeLater
	{
		static void Run()
		{
			// The second click (round 3: round 2 answered the box).
			if (Rounds >= 2) {
				Typed = u"Mine  ";
			}
		}
	};
	options.Callback = &TypeLater::Run;
	Check("save: the answer (0x6C7 is not 0x40F)", !options.SaveDialog(u"Desc") && options.Result == 0x6C7);
	Check("save: the template, the description, the title", HasInOrder(Log, {"made 0x2B4",
		"text 0x526 Desc", "text 0x694 MISSING:'GUI:SaveMissionMenu'", "show item 0x40C 0", "value this",
		"reset 0x527"}));
	Check("save: the pattern", Pattern == "*.SAV");
	V const fill = Between(Log, "reset 0x527", "top 0");
	V const wanted{
		"reset 0x527",
		"row 0 ",
		"cell 0 0xFF 1 12/31/2005",
		"cell 0 0x13B 1 7:00:00 PM",
		"data 0 ",
		"row 1 S1.SAV",
		"cell 1 0xFF 1 7/4/2003",
		"cell 1 0x13B 1 10:16:17 AM",
		"data 1 S1.SAV",
		"row 2 /tmp/w22a_loadprocess.SAV",
		"cell 2 0xFF 1 2/1/2002",
		"cell 2 0x13B 1 9:02:02 PM",
		"data 2 /tmp/w22a_loadprocess.SAV",
		"cursel 0",
		"top 0",
	};
	Check("save: the list filled", fill == wanted);
	if (fill != wanted) {
		for (std::string const & line : fill) {
			std::printf("  %s\n", line.c_str());
		}
	}
	Check("save: the blank description refused", HasInOrder(Log, {"click 0x6C7", "get cursel",
		"get text 0x526 80", "box MISSING:'TXT_MUSTENTER_DESCRIPTION' | MISSING:'TXT_OK' -> 0", "focus item 0x526",
		"select text 0x526 -1 -1", "click 0x6C7"}));
	Check("save: a new name, saved behind the hidden dialog, the box", HasInOrder(Log, {"click 0x6C7",
		"get text 0x526 80", "show dialog 0", "save SAVE0029.SAV Mine", "show dialog 5",
		"box MISSING:'TXT_GAME_WAS_SAVED' | MISSING:'TXT_OK' -> 0", "show dialog 0", "destroy dialog"}));
	Check("save: nothing asked before saving", CountOf(Log, "box MISSING:'TXT_CONFIRM_SAVE' | MISSING:'TXT_YES' | "
		"MISSING:'TXT_NO' -> 0") == 0);

	// The new entry as FillList made it: the empty slot's text, the
	// session's side and handle, now, not valid.
	Reset(options);
	files();
	struct Peek
	{
		static void Run()
		{
			if (Rounds == 1 && !Rows.empty()) {
				FileEntryClass const & entry = *Rows[0];
				Check("new entry: its fields", Narrow(entry.Name) == "MISSING:'TXT_EMPTY_SLOT'"
					&& entry.TechLevel == 0 && entry.HouseIndex == 4 && entry.CampaignIndex == -1
					&& Narrow(entry.HouseName) == "Player" && entry.LastWriteTime[0] == 0x4EE94000u
					&& entry.LastWriteTime[1] == 0x01C60E66u && !entry.IsValid && !entry.IsWrongVersion
					&& entry.GameMode == 0 && entry.Filename[0] == 0);
			}
		}
	};
	options.Callback = &Peek::Run;
	Clicks = {2};
	options.SaveDialog(u"Desc");

	// Over an existing file: asked first; no keeps the dialog, yes saves
	// over it; the save fails: the error, then cancel.
	Reset(options);
	files();
	options.Callback = nullptr;
	options.SaveAnswer = false;
	Clicks = {0x6C7, 0x6C7, 2};
	Typed = u"Over";
	Selected = 2;
	Answers = {1, 0, 0};
	Check("overwrite: the answer", !options.SaveDialog(u"Desc") && options.Result == 2);
	std::string const confirm = "box MISSING:'TXT_CONFIRM_SAVE' | MISSING:'TXT_YES' | MISSING:'TXT_NO'";
	Check("overwrite: no, then yes and the failed save", HasInOrder(Log, {"click 0x6C7", confirm + " -> 1",
		"click 0x6C7", confirm + " -> 0", "show dialog 0", std::string("save ") + existing + " Over", "show dialog 5",
		"box MISSING:'TXT_ERROR_SAVING_GAME' | MISSING:'TXT_OK' -> 0", "click 0x2", "destroy dialog"}));
	Check("overwrite: saved once", CountOf(Log, std::string("save ") + existing + " Over") == 1);
	std::remove(existing);
	options.SaveAnswer = true;
	Platform::DiskFreeSpaceHandler = nullptr;
}

void TestDelete(Options & options)
{
	// D1 (2002-02-02 02:02:02 UTC) above D2 (2001-01-01 01:01:01).
	Reset(options);
	Files = {
		{"D2.SAV", 0x20, 0x4EBE0480u, 0x01C0738Eu},
		{"D1.SAV", 0x20, 0x9ADD0900u, 0x01C1AB8Du},
	};
	// D2 asked: no; asked again: yes, deleted; then D1: yes, deleted, the
	// list empty: the dialog ends with the button's id.
	Clicks = {0x6C8, 0x6C8, 0x6C8};
	Answers = {1, 0, 0};
	struct Pick
	{
		static void Run() { Selected = Rows.size() > 1 ? 1 : 0; }
	};
	options.Callback = &Pick::Run;
	Check("delete: the answer (0x6C8 is not 0x40F)", !options.DeleteDialog() && options.Result == 0x6C8);
	Check("delete: the template and the title", HasInOrder(Log, {"made 0x2B5",
		"text 0x694 MISSING:'GUI:DeleteMissionMenu'", "value this", "reset 0x528", "row 0 D1.SAV", "row 1 D2.SAV",
		"cursel 0", "top 0", "enable item 0x6C8 1"}));
	std::string const ask = "box MISSING:'TXT_DELETE_FILE_QUERY'\n\nD2.SAV name | MISSING:'TXT_YES' | MISSING:'TXT_NO'";
	std::string const ask1 = "box MISSING:'TXT_DELETE_FILE_QUERY'\n\nD1.SAV name | MISSING:'TXT_YES' | MISSING:'TXT_NO'";
	Check("delete: no, yes, yes", HasInOrder(Log, {"click 0x6C8", "get cursel", ask + " -> 1", "click 0x6C8",
		"get cursel", ask + " -> 0", "delete D2.SAV", "delete row 1", "cursel 0", "click 0x6C8", ask1 + " -> 0",
		"delete D1.SAV", "delete row 0", "cursel 0", "destroy dialog"}));
	Check("delete: two deleted", CountOf(Log, "delete D2.SAV") == 1 && CountOf(Log, "delete D1.SAV") == 1
		&& options.FileEntries.Count == 0);
	options.Callback = nullptr;
}

void TestOtherMode(Options & options)
{
	Reset(options);
	options.Mode = 4;
	Check("mode 4: no dialog, false", !options.Process() && options.Result == -1 && Log.empty());
}

// The shim itself (not a conversion).
void TestDateTime()
{
	Platform::LocalOffsetHandler = nullptr;
	Platform::SystemTime time{2004, 2, 0, 29, 13, 5, 9, 250};
	unsigned file[2] = {};
	Check("datetime: to a FILETIME", Platform::System_Time_To_File_Time(&time, file) != 0);
	// 2004-02-29 13:05:09.250 UTC: 127,225,335,092,500,000 (Python).
	unsigned long long const value = (static_cast<unsigned long long>(file[1]) << 32) | file[0];
	Check("datetime: its value", value == 127225335092500000ull);
	Platform::SystemTime back{};
	Check("datetime: back, with the day of the week (Sunday)", Platform::File_Time_To_System_Time(file, &back) != 0
		&& back.Year == 2004 && back.Month == 2 && back.Day == 29 && back.DayOfWeek == 0 && back.Hour == 13
		&& back.Minute == 5 && back.Second == 9 && back.Milliseconds == 250);
	Platform::SystemTime bad{2004, 2, 0, 30, 0, 0, 0, 0};
	Check("datetime: February 30 refused", Platform::System_Time_To_File_Time(&bad, file) == 0);
	unsigned later[2] = {file[0] + 1, file[1]};
	Check("datetime: compared", Platform::Compare_File_Time(file, later) == -1
		&& Platform::Compare_File_Time(later, file) == 1 && Platform::Compare_File_Time(file, file) == 0);
	Platform::LocalOffsetHandler = [](unsigned const *) { return 60; };
	unsigned local[2] = {};
	Platform::File_Time_To_Local_File_Time(file, local);
	unsigned long long const shifted = (static_cast<unsigned long long>(local[1]) << 32) | local[0];
	Check("datetime: an hour east", shifted == value + 36000000000ull);
	char text[0x80];
	Platform::SystemTime midnight{2004, 2, 0, 29, 0, 0, 0, 0};
#ifdef _WIN32
	// Windows writes the user's own locale: what the calls answer
	// directly (the executable's locale 0x400, no format string).
	char shortDate[0x80] = {};
	char longDate[0x80] = {};
	char timeText[0x80] = {};
	char midnightText[0x80] = {};
	int const shortLength = GetDateFormatA(0x400, 1, &time, nullptr, shortDate, 0x80);
	int const longLength = GetDateFormatA(0x400, 0, &time, nullptr, longDate, 0x80);
	int const timeLength = GetTimeFormatA(0x400, 0, &time, nullptr, timeText, 0x80);
	int const midnightLength = GetTimeFormatA(0x400, 0, &midnight, nullptr, midnightText, 0x80);
#else
	// The host's stand-in: the en-US user locale.
	char const * const shortDate = "2/29/2004";
	char const * const longDate = "Sunday, February 29, 2004";
	char const * const timeText = "1:05:09 PM";
	char const * const midnightText = "12:00:00 AM";
	int const shortLength = 10;
	int const longLength = 26;
	int const timeLength = 11;
	int const midnightLength = 12;
#endif
	Check("datetime: short date", Platform::Get_Date_Format(0x400, 1, &time, text, 0x80) == shortLength
		&& shortLength != 0 && std::strcmp(text, shortDate) == 0);
	Check("datetime: long date", Platform::Get_Date_Format(0x400, 0, &time, text, 0x80) == longLength
		&& longLength != 0 && std::strcmp(text, longDate) == 0);
	Check("datetime: time", Platform::Get_Time_Format(0x400, 0, &time, text, 0x80) == timeLength
		&& timeLength != 0 && std::strcmp(text, timeText) == 0);
	Check("datetime: counted only", Platform::Get_Time_Format(0x400, 0, &time, text, 0) == timeLength);
	Check("datetime: too small", Platform::Get_Time_Format(0x400, 0, &time, text, 5) == 0);
	Check("datetime: midnight", Platform::Get_Time_Format(0x400, 0, &midnight, text, 0x80) == midnightLength
		&& midnightLength != 0 && std::strcmp(text, midnightText) == 0);
}

} // namespace

int main()
{
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	Game::hWnd = &gameWindow;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	Target hidden;
	DSurface::Hidden = &hidden;
	TheMouse = new Mouse;
	WWMouseClass::Instance = TheMouse;
	int labels = 0;
	StringTable::Labels = reinterpret_cast<CSFLabel *>(&labels); // none: every text MISSING
	StringTable::LabelCount = 0;
	StringTable::IsLoaded = true;
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.InLobby = false;
	SessionClass::Instance.Suspended = 0;
	SessionClass::Instance.InGameFrameActive = false;
	Game::IsActive = true;
	Seam::Media_NoCD = true;
	Install();
	CallBackProbe::Probe probe{&Idle};

	Options options;
	TestLoad(options);
	TestSave(options);
	TestDelete(options);
	TestOtherMode(options);
	TestDateTime();

	Dialog = nullptr;
	WWMouseClass::Instance = nullptr;
	DSurface::Hidden = nullptr;
	Game::hWnd = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w22a loadprocess: all passed\n");
	return 0;
}
