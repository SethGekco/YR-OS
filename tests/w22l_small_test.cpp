// Small conversions of wave 22b (lower range): ColorListClass's complete
// destructor, the keyboard options' two binding checks, OutList's copy of
// EventQueue::Add, the DLL version query and the in-game "leave the game"
// dialog with its procedure (0x4F18B0, not in the ledger). Expected values
// by hand from the disassembly. The dialog is driven through the platform
// handlers as in tests/w22a_cddialog.h; the main loop is never run (a
// campaign, a skirmish, or a network game whose main loop is running).
// Also the second copy of ReadWholeFile, the options dialog's control
// update and the "Game Controls" dialog's run (its procedure, 0x4E1FE0, converted
// in wave 23a, is one the stand-in never calls; the run saves RA2MD.INI, so those
// cases run in this test's own directory).
// VERIFIES 0x4887F0
// VERIFIES 0x48BB40
// VERIFIES 0x48BB60
// VERIFIES 0x4F1AA0
// VERIFIES 0x4AECD0
// VERIFIES 0x4F1840
// VERIFIES 0x5BD9F0
// VERIFIES 0x4A3BB0
// VERIFIES 0x4F1720
// VERIFIES 0x4E1D00
#include "w24u_b_standins.h"
#include "bitfont/bitfont.h"
#include "command/commandclass.h"
#include "display/displayclass.h"
#include "event/eventclass.h"
#include "file/fileclass.h"
#include "file/wholefile.h"
#include "game/dllversion.h"
#include "game/gameoptionsclass.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/shpstruct.h"
#include "house/houseclass.h"
#include "pending/seams_lower.h"
#include "platform/crashprobe.h"
#include "platform/module.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "runtime/fixes.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/abortdialog.h"
#include "ui/colorlistclass.h"
#include "ui/gamecontrolsdialog.h"
#include "ui/gameoptionsdialog.h"
#include "ui/keymapchecks.h"
#include "ui/ui.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <new>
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

void * watched = nullptr;
bool watchedFreed = false;

// ColorListClass's complete destructor (0x4887F0): a list on the stack
// gives its colours' block back when it goes out of scope.
void TestColorList()
{
	static SHPStruct upShape{0, 8, 6, 1};
	static SHPStruct downShape{0, 10, 5, 1};
	// The list's line height comes from the font (Drawing::GetFont).
	static BitFont font;
	font.LineHeight = 4;
	BitFont * const savedFont = BitFont::Instance;
	BitFont::Instance = &font;
	watchedFreed = false;
	{
		ColorListClass list(9, 0, 0, 60, 31, 0, &upShape, &downShape);
		list.AddItem(u"A", 1);
		list.AddItem(u"B", 2);
		watched = list.Colors.Items;
		Check("colour list: a colours block", watched != nullptr && list.Colors.Count == 2);
	}
	Check("colour list: freed by the complete destructor", watchedFreed);
	watched = nullptr;
	BitFont::Instance = savedFont;
}

// A command whose PreventCombinationOverride answers Prevents and keeps
// the keys it was asked about.
class Command final : public CommandClass
{
public:
	bool PreventCombinationOverride(unsigned key) const override
	{
		Asked.push_back(key);
		return Prevents;
	}
	bool Prevents = false;
	mutable std::vector<unsigned> Asked;
};

void TestKeyMap()
{
	Command command;
	// No modifiers (the release bit does not count): true, not asked.
	Check("map: a bare key", KeyMapChecks::Can_Map(&command, 0x41) && KeyMapChecks::Can_Map(&command, 0x841)
		&& command.Asked.empty());
	// With a modifier: asked of the key without the release bit.
	command.Prevents = false;
	Check("map: shift, not prevented", KeyMapChecks::Can_Map(&command, 0x941));
	command.Prevents = true;
	Check("map: control, prevented", !KeyMapChecks::Can_Map(&command, 0x241));
	Check("map: alt and 0x1000, prevented", !KeyMapChecks::Can_Map(&command, 0x1441));
	Check("map: the keys asked", command.Asked == (std::vector<unsigned>{0x141, 0x241, 0x1441}));

	// Remap: nothing bound to the bare key: true.
	CommandClass::Hotkeys.Clear();
	command.Asked.clear();
	Check("remap: nothing bound", KeyMapChecks::Can_Remap(0x341) && command.Asked.empty());
	Command other;
	CommandClass::Hotkeys.Add_Index(0x41, &command);
	CommandClass::Hotkeys.Add_Index(0x42, &other);
	CommandClass::Hotkeys.Add_Index(0x141, &other);
	command.Prevents = true;
	Check("remap: the bare key's command prevents", !KeyMapChecks::Can_Remap(0xB41));
	command.Prevents = false;
	Check("remap: it does not", KeyMapChecks::Can_Remap(0x1241));
	Check("remap: asked of the bare key's command, without the release bit",
		command.Asked == (std::vector<unsigned>{0x341, 0x1241}) && other.Asked.empty());
	Check("remap: another bare key", KeyMapChecks::Can_Remap(0x142) && other.Asked == (std::vector<unsigned>{0x142}));
	CommandClass::Hotkeys.Clear();
}

void TestEventQueue()
{
	EventQueue<128> & out = EventClass::OutList;
	out.Count = 0;
	out.Head = 0;
	out.Tail = 126;
	unsigned const before = Platform_TimeGetTime();
	for (int i = 0; i < 128; ++i) {
		EventClass const event(i & 7, EventType::PlanCommit);
		if (!out.Add(event)) {
			Check("queue: 128 fit", false);
		}
	}
	unsigned const after = Platform_TimeGetTime();
	Check("queue: 128 queued, the tail wrapped", out.Count == 128 && out.Tail == 126 && out.Head == 0);
	// The two-argument constructor writes the header only (the data stays
	// as the stack had it): the header fields compared.
	auto const isEvent = [&](int slot, int house) {
		EventClass const & queued = out[slot];
		return queued.Type == EventType::PlanCommit && queued.HouseIndex == house
			&& queued.Frame == static_cast<unsigned>(Unsorted::CurrentFrame);
	};
	Check("queue: copied at the tail", isEvent(126, 0) && isEvent(127, 1) && isEvent(0, 2) && isEvent(125, 7));
	Check("queue: timed", out.Timings[126] - before <= after - before && out.Timings[125] - before <= after - before);
	EventClass const late(3, EventType::PlanCommit);
	Check("queue: full", !out.Add(late) && out.Count == 128 && out.Tail == 126);
	out.Count = 0;
	out.Head = 0;
	out.Tail = 0;
}

// The DLL version query.
int module = 0;
bool loads = true;
bool exported = true;
long verdict = 0;
unsigned major = 6;
unsigned minor = 0x10;
int frees = 0;
std::string asked;
DllVersionInfo32 seen;

// __stdcall on 32-bit Windows, as the export (platform/systemcall.h).
long OPENYR_SYSTEM_CALL Get_Version(DllVersionInfo32 * info)
{
	seen = *info;
	info->Major = major;
	info->Minor = minor;
	info->Build = 77;
	return verdict;
}

void TestDllVersion()
{
	Platform::LoadLibraryHandler = [](char const * name) -> void * {
		asked = name;
		return loads ? &module : nullptr;
	};
	Platform::GetProcAddressHandler = [](void * from, char const * name) -> void * {
		return from == &module && exported && std::strcmp(name, "DllGetVersion") == 0
			? reinterpret_cast<void *>(&Get_Version)
			: nullptr;
	};
	Platform::FreeLibraryHandler = [](void * gone) -> int {
		frees += gone == &module ? 1 : 100;
		return 1;
	};

	seen = DllVersionInfo32{};
	seen.Major = 99;
	Check("version: 6.16", Get_Dll_Version("comctl32.dll") == 0x60010u && asked == "comctl32.dll" && frees == 1);
	Check("version: the info handed over", seen.Size == 0x14 && seen.Major == 0 && seen.Minor == 0
		&& seen.Build == 0 && seen.Platform == 0);
	major = 0x12345;
	minor = 0xABCDE;
	Check("version: both cut to 16 bits", Get_Dll_Version("x.dll") == 0x2345BCDEu && frees == 2);
	verdict = static_cast<long>(static_cast<int>(0x80004005u));
	Check("version: the call fails", Get_Dll_Version("x.dll") == 0 && frees == 3);
	verdict = 0;
	exported = false;
	Check("version: no export", Get_Dll_Version("x.dll") == 0 && frees == 4);
	loads = false;
	Check("version: no module, nothing freed", Get_Dll_Version("x.dll") == 0 && frees == 4);

	Platform::LoadLibraryHandler = nullptr;
	Platform::GetProcAddressHandler = nullptr;
	Platform::FreeLibraryHandler = nullptr;
}

// The leave dialog's world: one dialog window, its controls 0x20000 + id.
namespace Leave {

char Template = 0;
char Dialog = 0;
char GameWindow = 0;
std::intptr_t Value = 0;
int Made = 0;
int Destroyed = 0;
bool Waiting = false;
std::vector<int> Presses; // the buttons pressed, one per pump round
std::vector<std::u16string> Texts[2];
std::vector<int> Hidden;
void * SavedWindow = nullptr;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x20000 + id));
}

void Install(std::vector<int> presses)
{
	Presses = std::move(presses);
	Made = 0;
	Destroyed = 0;
	Waiting = false;
	Value = 0;
	Texts[0].clear();
	Texts[1].clear();
	Hidden.clear();
	SavedWindow = Game::hWnd;
	Game::hWnd = &GameWindow;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		return reinterpret_cast<std::uintptr_t>(name) == 0xB6 ? &Template : nullptr;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		++Made;
		Waiting = proc == &AbortDialog::Procedure;
		return &Dialog;
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &Dialog && index == 8) {
			Value = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return window == &Dialog && index == 8 ? Value : 0;
	};
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		if (message == 0x4B2 && (window == Item(0x6C9) || window == Item(0x712))) {
			Texts[window == Item(0x712)].push_back(reinterpret_cast<char16_t const *>(lParam));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void * window, int command) {
		if (command == 0) {
			Hidden.push_back(static_cast<int>(reinterpret_cast<std::uintptr_t>(window) - 0x20000));
		}
		return 0;
	};
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		if (gone == &Dialog) {
			++Destroyed;
			Value = 0;
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		if (Waiting) {
			// The first round prepares the dialog (as UI::StandardWndProc's
			// WM_INITDIALOG path would post it); then one press per round.
			Waiting = false;
			AbortDialog::Procedure(&Dialog, 0x497, 0, 0);
		}
		if (!Presses.empty()) {
			int const id = Presses.front();
			Presses.erase(Presses.begin());
			AbortDialog::Procedure(&Dialog, 0x111, static_cast<std::uintptr_t>(id), 0); // WM_COMMAND
		}
		return 0;
	};
}

void Remove()
{
	Game::hWnd = SavedWindow;
	Platform::FindResourceHandler = nullptr;
	Platform::LoadResourceHandler = nullptr;
	Platform::LockResourceHandler = nullptr;
	Platform::CreateDialogIndirectHandler = nullptr;
	Platform::SetWindowLongHandler = nullptr;
	Platform::WindowLongHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::ShowWindowHandler = nullptr;
	Platform::ForegroundWindowHandler = nullptr;
	Platform::DestroyWindowHandler = nullptr;
	Platform::FocusHandler = nullptr;
	Platform::PeekWindowMessageHandler = nullptr;
}

} // namespace Leave

void ResetStack()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
}

int RunWith(std::vector<int> presses)
{
	ResetStack();
	Leave::Install(std::move(presses));
	int const answer = AbortDialog::Run();
	Check("dialog: made once and ended", Leave::Made == 1 && Leave::Destroyed == 1 && UI::DialogCount == 0);
	Leave::Remove();
	return answer;
}

std::u16string const LeaveText = u"Leave!";
std::u16string const RestartText = u"Restart!";
std::u16string const ObserveText = u"Observe!";

void TestLeaveDialog()
{
	// A string table of the three labels (sorted as _stricmp sorts them).
	static CSFLabel labels[3] = {};
	std::strcpy(labels[0].Name, "GUI:Leave");
	std::strcpy(labels[1].Name, "GUI:Observe");
	std::strcpy(labels[2].Name, "GUI:Restart");
	for (int i = 0; i < 3; ++i) {
		labels[i].NumValues = 1;
		labels[i].FirstValueIndex = i;
	}
	static WideChar leave[] = u"Leave!";
	static WideChar observe[] = u"Observe!";
	static WideChar restart[] = u"Restart!";
	static WideChar * values[3] = {leave, observe, restart};
	static char * extras[3] = {};
	StringTable::Labels = labels;
	StringTable::LabelCount = 3;
	StringTable::Values = values;
	StringTable::ExtraValues = extras;

	SessionClass & session = SessionClass::Instance;

	// A campaign: Leave answers 2, Restart 5, OK and 0x686 1.
	session.GameMode = 0;
	Check("campaign: leave", RunWith({0x6C9}) == 2);
	Check("campaign: the texts", Leave::Texts[0] == std::vector<std::u16string>{LeaveText}
		&& Leave::Texts[1] == std::vector<std::u16string>{RestartText} && Leave::Hidden.empty());
	Check("campaign: the answers", AbortDialog::LeaveAnswer == 2 && AbortDialog::OtherAnswer == 5);
	Check("campaign: restart", RunWith({0x712}) == 5);
	Check("campaign: OK", RunWith({1}) == 1);
	Check("campaign: 0x686", RunWith({0x686}) == 1);
	// A notification (a high word) and other buttons are passed over: the
	// wait goes on to the next press.
	Check("campaign: others passed over", RunWith({0x10006C9, 0x6C8, 0x713, 2, 0x712}) == 5);

	// A skirmish: the second button hidden and answering 0, so pressing it
	// does not end the wait.
	session.GameMode = 5;
	Check("skirmish: the second button first, then leave", RunWith({0x712, 0x6C9}) == 2);
	Check("skirmish: hidden, no text", Leave::Hidden == std::vector<int>{0x712} && Leave::Texts[1].empty()
		&& AbortDialog::OtherAnswer == 0 && AbortDialog::LeaveAnswer == 2);

	// A network game (its main loop running, so the wait is only the pump).
	bool const savedInLoop = Game::InMainLoop;
	Game::InMainLoop = true;
	HouseClass & a = *new HouseClass;
	HouseClass & b = *new HouseClass;
	HouseClass & c = *new HouseClass;
	HouseClass * items[3] = {&a, &b, &c};
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	HouseClass::ArrayItems = items;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = &a;
	a.IsHumanPlayer = true;
	b.IsHumanPlayer = false;
	c.IsHumanPlayer = true;
	a.Defeated = false;
	b.Defeated = false;
	c.Defeated = false;
	for (int mode : {3, 4}) {
		session.GameMode = mode;
		Check("network: leave answers 3", RunWith({0x6C9}) == 3);
		Check("network: observe offered", Leave::Texts[1] == std::vector<std::u16string>{ObserveText}
			&& Leave::Hidden.empty() && AbortDialog::LeaveAnswer == 3 && AbortDialog::OtherAnswer == 4);
		Check("network: observe", RunWith({0x712}) == 4);
	}
	session.GameMode = 3;
	// The other human defeated: one left, the second button hidden.
	c.Defeated = true;
	Check("network: one human left", RunWith({0x712, 0x6C9}) == 2 && Leave::Hidden == std::vector<int>{0x712});
	// Two others in, the player defeated: hidden as well.
	c.Defeated = false;
	b.IsHumanPlayer = true;
	a.Defeated = true;
	Check("network: the player defeated", RunWith({0x6C9}) == 2 && Leave::Hidden == std::vector<int>{0x712}
		&& Leave::Texts[1].empty());
	a.Defeated = false;
	// No houses at all: hidden.
	HouseClass::ArrayCount = 0;
	Check("network: no houses", RunWith({0x6C9}) == 2 && Leave::Hidden == std::vector<int>{0x712});

	// Another mode (1): the second button left as it is.
	session.GameMode = 1;
	Check("mode 1: leave", RunWith({0x6C9}) == 2 && Leave::Hidden.empty() && Leave::Texts[1].empty()
		&& AbortDialog::OtherAnswer == 0);

	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = savedPlayer;
	Game::InMainLoop = savedInLoop;
	session.GameMode = 0;

	// No dialog: 0.
	ResetStack();
	Leave::Install({0x6C9});
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return nullptr; };
	Check("no dialog: 0", AbortDialog::Run() == 0 && Leave::Made == 0);
	Leave::Remove();

	// The procedure alone: the standard handling's answer first
	// (WM_ERASEBKGND answers 1).
	Leave::Install({});
	Check("procedure: the standard procedure first", AbortDialog::Procedure(&Leave::Dialog, 0x14, 0, 0) == 1);
	if constexpr (Fixes::Enabled) {
		// FIX AbortDialogNoValue: no value, nothing stored (the executable
		// writes through null).
		Leave::Value = 0;
		Check("procedure: no value", AbortDialog::Procedure(&Leave::Dialog, 0x111, 0x6C9, 0) == 0);
	}
	Leave::Remove();

	StringTable::Labels = nullptr;
	StringTable::LabelCount = 0;
	StringTable::Values = nullptr;
	StringTable::ExtraValues = nullptr;
}

// The second copy of ReadWholeFile (0x4A3BB0) over a stand-in file.
class ProbeFile : public FileClass
{
public:
	bool Present = true;
	int Size = 5;
	std::vector<std::string> Calls;

	char const * GetFileName() const override { return "probe"; }
	char const * SetFileName(char const *) override { return nullptr; }
	bool CreateFile() override { return false; }
	bool DeleteFile() override { return false; }
	bool Exists(bool writeShared) override
	{
		Calls.push_back(writeShared ? "exists shared" : "exists");
		return Present;
	}
	bool HasHandle() const override { return false; }
	bool Open(FileAccessMode) override
	{
		Calls.push_back("open");
		return false;
	}
	bool OpenEx(char const *, FileAccessMode) override { return false; }
	int ReadBytes(void * buffer, int count) override
	{
		Calls.push_back("read " + std::to_string(count));
		std::memset(buffer, 'x', static_cast<std::size_t>(count));
		return count;
	}
	int Seek(int, FileSeekMode) override { return 0; }
	int GetFileSize() override
	{
		Calls.push_back("size");
		return Size;
	}
	int WriteBytes(void const *, int) override { return 0; }
	void Close() override { Calls.push_back("close"); }
	void CDCheck(unsigned, bool, char const *) override {}
};

using Log = std::vector<std::string>;

void TestWholeFile()
{
	ProbeFile file;
	auto * const block = static_cast<char *>(WholeFile::Read(file));
	Check("whole file: read", block != nullptr && std::memcmp(block, "xxxxx", 5) == 0);
	Check("whole file: the calls", file.Calls == Log{"exists", "size", "read 5"});
	::operator delete(block);

	file.Calls.clear();
	file.Size = 0;
	void * const empty = WholeFile::Read(file);
	Check("whole file: empty", empty != nullptr && file.Calls == Log{"exists", "size", "read 0"});
	::operator delete(empty);

	file.Calls.clear();
	file.Present = false;
	Check("whole file: missing", WholeFile::Read(file) == nullptr && file.Calls == Log{"exists"});
}

// The options dialog's controls (0x4F1720).
std::vector<std::string> controlCalls;
int missingControl = 0;

void TestOptionsControls()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return dialog == &Leave::Dialog && id != missingControl ? Leave::Item(id) : nullptr;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		controlCalls.push_back("enable " + std::to_string(reinterpret_cast<std::uintptr_t>(window) - 0x20000) + " "
			+ std::to_string(enable));
		return 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		controlCalls.push_back(std::to_string(reinterpret_cast<std::uintptr_t>(window) - 0x20000) + " "
			+ std::to_string(message) + " " + std::to_string(wParam) + " " + std::to_string(lParam));
		return 0;
	};
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	int const savedObserver = session.MultiplayerObserver;
	int const savedFudge = Game::Network::LatencyFudge;
	int const savedSpeed = GameOptionsClass::Instance.GameSpeed;

	// A campaign and a skirmish: no saved game here, both controls off.
	for (int mode : {0, 5}) {
		session.GameMode = mode;
		controlCalls.clear();
		GameOptionsDialog::Set_Controls(&Leave::Dialog);
		Check("options: no save, both off", controlCalls == Log{"enable 1310 0", "enable 1312 0"});
	}
	missingControl = 0x51E;
	controlCalls.clear();
	GameOptionsDialog::Set_Controls(&Leave::Dialog);
	Check("options: a control missing", controlCalls == Log{"enable 1312 0"});
	missingControl = 0;

	// Mode 4: the two sliders, ranges then positions, redrawn.
	session.GameMode = 4;
	session.MultiplayerObserver = 0;
	Game::Network::LatencyFudge = 1;
	GameOptionsClass::Instance.GameSpeed = 2;
	controlCalls.clear();
	GameOptionsDialog::Set_Controls(&Leave::Dialog);
	Check("options: the sliders", controlCalls == Log{"1007 1030 1 196608", "1007 1029 1 2", "1321 1030 1 393216",
		"1321 1029 1 4"});
	missingControl = 0x3EF;
	controlCalls.clear();
	GameOptionsDialog::Set_Controls(&Leave::Dialog);
	Check("options: the speed slider alone", controlCalls == Log{"1321 1030 1 393216", "1321 1029 1 4"});
	missingControl = 0;
	// An observer, and mode 3: nothing.
	session.MultiplayerObserver = 1;
	controlCalls.clear();
	GameOptionsDialog::Set_Controls(&Leave::Dialog);
	session.MultiplayerObserver = 0;
	session.GameMode = 3;
	GameOptionsDialog::Set_Controls(&Leave::Dialog);
	Check("options: an observer, mode 3: nothing", controlCalls.empty());

	session.GameMode = savedMode;
	session.MultiplayerObserver = savedObserver;
	Game::Network::LatencyFudge = savedFudge;
	GameOptionsClass::Instance.GameSpeed = savedSpeed;
	Platform::DialogItemHandler = nullptr;
	Platform::EnableWindowHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
}

// The "Game Controls" dialog's run (0x4E1D00).
namespace Controls {

unsigned Resource = 0;
Platform::DialogProc Proc = nullptr;
int Answer = 1; // what the stand-in procedure stores on the first round
int Rounds = 0;
bool Found = true;

} // namespace Controls

std::string ReadText(char const * name)
{
	std::FILE * const file = std::fopen(name, "rb");
	if (file == nullptr) {
		return "<none>";
	}
	std::string text;
	char buffer[512];
	std::size_t got;
	while ((got = std::fread(buffer, 1, sizeof(buffer), file)) > 0) {
		text.append(buffer, got);
	}
	std::fclose(file);
	return text;
}

void RunControls(GameControlsDialog & dialog, int answer, bool active)
{
	ResetStack();
	Leave::Install({});
	Controls::Answer = answer;
	Controls::Rounds = 0;
	Controls::Resource = 0;
	Controls::Proc = nullptr;
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		Controls::Resource = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name));
		return Controls::Found ? &Leave::Template : nullptr;
	};
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc proc,
												std::intptr_t) -> void * {
		++Leave::Made;
		Controls::Proc = proc;
		return &Leave::Dialog;
	};
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		// The procedure's part: the answer stored through the dialog's value,
		// on the wait's second round (after the two pumps of the input
		// manager lent by w24u_b_standins.h, as the executable always has
		// one: FIX UIFocusNoInputManager).
		if (++Controls::Rounds == 4 && Leave::Value != 0) {
			*reinterpret_cast<int *>(Leave::Value) = Controls::Answer;
		}
		return 0;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t) -> std::intptr_t {
		if (message == 0x400) { // TBM_GETPOS
			if (window == Leave::Item(0x529)) {
				return 2;
			}
			if (window == Leave::Item(0x52A)) {
				return 1;
			}
			if (window == Leave::Item(0x52B)) {
				return GameOptionsClass::Instance.DetailLevel;
			}
			if (window == Leave::Item(0x50F)) {
				return 2;
			}
		}
		if (message == 0xF0) { // BM_GETCHECK
			return window == Leave::Item(0x604) ? 1 : 0;
		}
		return 0;
	};
	Game::IsActive = active;
	dialog.Run();
	Game::IsActive = false;
	Leave::Remove();
}

void TestGameControls()
{
	mkdir("w22l_small.d", 0755);
	if (chdir("w22l_small.d") != 0) {
		Check("controls: own directory", false);
		return;
	}
	SessionClass & session = SessionClass::Instance;
	int const savedMode = session.GameMode;
	session.GameMode = 0;
	GameOptionsClass & options = GameOptionsClass::Instance;
	GameOptionsClass const saved = options;
	int const savedDifficulty = Campaign::Difficulty;
	bool const savedActive = Game::IsActive;

	// OK outside a game: dialog 0xF5, the controls applied and saved.
	std::remove("RA2MD.INI");
	options.GameSpeed = 3;
	options.ScrollRate = 3;
	options.ShowHidden = false;
	GameControlsDialog dialog;
	RunControls(dialog, 1, false);
	// The procedure 0x4E1FE0 is converted (wave 23a): Run passes it, or the
	// forwarder that calls it.
	Check("controls: dialog 0xF5 with the procedure", Controls::Resource == 0xF5
		&& (Controls::Proc == &Seam::GameControls_Procedure || Controls::Proc == &GameControlsDialog::Procedure)
		&& dialog.Window == &Leave::Dialog);
	// Two rounds between the manager's two pumps at the start and its two
	// at EndDialog.
	Check("controls: the answer waited for", Controls::Rounds == 6 && Leave::Destroyed == 1 && UI::DialogCount == 0);
	Check("controls: applied", options.GameSpeed == 4 && options.ScrollRate == 5 && options.ShowHidden
		&& Campaign::Difficulty == 2);
	std::string const ini = ReadText("RA2MD.INI");
	Check("controls: saved", ini.find("GameSpeed=4") != std::string::npos
		&& ini.find("ScrollRate=5") != std::string::npos);

	// Cancelled in a game: dialog 0xBBB, nothing applied or saved.
	std::remove("RA2MD.INI");
	options.GameSpeed = 3;
	Campaign::Difficulty = 0;
	RunControls(dialog, 0, true);
	Check("controls: dialog 0xBBB", Controls::Resource == 0xBBB && Leave::Destroyed == 1);
	Check("controls: cancelled", options.GameSpeed == 3 && Campaign::Difficulty == 0
		&& ReadText("RA2MD.INI") == "<none>");

	// No dialog: Window null, nothing waited for.
	Controls::Found = false;
	RunControls(dialog, 1, false);
	Check("controls: no dialog", dialog.Window == nullptr && Leave::Made == 0 && Controls::Rounds == 0
		&& options.GameSpeed == 3);
	Controls::Found = true;

	options = saved;
	Campaign::Difficulty = savedDifficulty;
	Game::IsActive = savedActive;
	session.GameMode = savedMode;
	Check("controls: back", chdir("..") == 0);
}

void TestInOwnDirectory()
{
	mkdir("w22l_small.d", 0755);
	if (chdir("w22l_small.d") != 0) {
		Check("options: own directory", false);
		return;
	}
	TestOptionsControls();
	Check("options: back", chdir("..") == 0);
}

} // namespace

// The allocator, watching one block.
void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	return block;
}

void operator delete(void * block) noexcept
{
	if (block != nullptr && block == watched) {
		watchedFreed = true;
	}
	std::free(block);
}

void operator delete(void * block, std::size_t) noexcept
{
	::operator delete(block);
}

int main()
{
	// The cursor timer's initializer (0x5BD9F0): started on the system
	// clock, nothing left.
	Check("cursor timer: started, nothing left", DisplayClass::CursorTimer.StartTime != -1
		&& DisplayClass::CursorTimer.TimeLeft == 0 && DisplayClass::CursorTimer.Clock == 0);
	TestColorList();
	TestKeyMap();
	TestEventQueue();
	TestDllVersion();
	TestLeaveDialog();
	TestWholeFile();
	TestInOwnDirectory();
	TestGameControls();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
