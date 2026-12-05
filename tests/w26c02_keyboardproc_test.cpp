// VERIFIES 0x5FB320 (GameOptionsClass::Keyboard_Dialog_Procedure)
//
// The keyboard options dialog's procedure, wave 26 batch w26c02: the paths
// tests/w24d_keyboard_test.cpp leaves out, on the stage of
// tests/w23d_stage.h with stand-in controls (the command list 0x4C8 keeps
// its items' data, the hot key control 0x4CD answers the word the test
// sets, texts are noted). Cancel and the default keys read KEYBOARDMD.INI
// from the test's own w26c02_keyboardproc.d; the hot keys' table is
// watched for its in-line sorting, archive, removal and growth. Expected
// values by hand from the disassembly.
#include "w23d_stage.h"

#include "command/commandclass.h"
#include "game/gameoptionsclass.h"
#include "platform/keyboard.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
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

class Command : public CommandClass
{
public:
	Command(char const * name, char16_t const * ui, char16_t const * description)
		: Name(name), UI(ui), Description(description)
	{
	}
	char const * GetName() const override { return Name; }
	WideChar const * GetUIName() const override { return UI; }
	WideChar const * GetUICategory() const override { return u"Control"; }
	WideChar const * GetUIDescription() const override { return Description; }
	bool PreventCombinationOverride(unsigned) const override { return false; }

	char const * Name;
	char16_t const * UI;
	char16_t const * Description;
};

Command & Stop = *new Command("Stop", u"Stop", u"Stops the units");
Command & Guard = *new Command("Guard", u"Guard", u"Guards");
Command & Team = *new Command("Team1", u"Team 1", u"Selects team 1");
Command & Nameless = *new Command("Nameless", nullptr, u"No name");

// The stand-in controls.
std::vector<std::intptr_t> ItemData;
std::intptr_t ListSelected = -1;
std::intptr_t HotkeyWord = 0;
std::vector<std::pair<int, std::u16string>> Texts; // 0x4B2: the control's id, the text

int Id_Of(void * window)
{
	return static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
}

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	int const id = Id_Of(window);
	if (message == 0x4B2) {
		Texts.emplace_back(id, reinterpret_cast<char16_t const *>(lParam));
		return 0;
	}
	if (id == 0x4C7 && message == 0x4BE) {
		return -1; // CB_FINDSTRINGEXACT: never there
	}
	if (id == 0x4C8 && message == 0x188) {
		return ListSelected;
	}
	if (id == 0x4C8 && message == 0x199) {
		return ItemData.at(wParam);
	}
	if (id == 0x4CD && message == 0x402) {
		return HotkeyWord;
	}
	return 0;
}

// The stand-in keyboard layout: the scan code is the virtual key; the
// letters by name, Ctrl by name.
unsigned Map_Key(unsigned code, unsigned) { return code; }

int Key_Name(long word, char * buffer, int size)
{
	unsigned const scan = static_cast<unsigned>(word >> 16) & 0xFF;
	char letter[2] = {static_cast<char>(scan), 0};
	char const * name = scan == 0x11 ? "Ctrl" : (scan >= 'A' && scan <= 'Z' ? letter : "");
	std::snprintf(buffer, static_cast<std::size_t>(size), "%s", name);
	return static_cast<int>(std::strlen(buffer));
}

void * const Dialog = &W23dStage::Windows[0];

std::intptr_t Send(unsigned message, std::uintptr_t wParam = 0, std::intptr_t lParam = 0)
{
	return GameOptionsClass::Keyboard_Dialog_Procedure(Dialog, message, wParam, lParam);
}

std::intptr_t Command_Of(int id, unsigned code)
{
	return Send(0x111, static_cast<std::uintptr_t>(id) | (code << 16), reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
}

void Fresh()
{
	W23dStage::Log.clear();
	Texts.clear();
}

using Steps = std::vector<std::pair<int, unsigned>>;

// The messages sent, as (the window's id or -1 for the dialog, the message).
Steps Sent()
{
	Steps sent;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		sent.emplace_back(call.Window == Dialog ? -1 : Id_Of(call.Window), call.Message);
	}
	return sent;
}

IndexClass<CommandClass *> & Keys()
{
	return CommandClass::Hotkeys;
}

// S Stop, Ctrl+G Guard, T Team 1 (added in that order: unsorted).
void Reset_Keys()
{
	Keys().Clear();
	Keys().Add_Index(0x53, &Stop);
	Keys().Add_Index(0x247, &Guard);
	Keys().Add_Index(0x54, &Team);
}

// The pairs in table order.
std::vector<std::pair<int, CommandClass *>> Pairs()
{
	std::vector<std::pair<int, CommandClass *>> pairs;
	for (int i = 0; i < Keys().IndexCount; ++i) {
		pairs.emplace_back(Keys().IndexTable[i].ID, Keys().IndexTable[i].Data);
	}
	return pairs;
}

using PairList = std::vector<std::pair<int, CommandClass *>>;

void Write_File(char const * text)
{
	std::ofstream out("KEYBOARDMD.INI", std::ios::binary);
	out << text;
}

bool File_Exists(char const * name)
{
	struct stat info;
	return stat(name, &info) == 0;
}

void TestStandard()
{
	Fresh();
	Check("standard: its answer for WM_ERASEBKGND", Send(0x14) == 1);
	Check("other message: 0", Send(0x200) == 0);
	Check("command 0x5C0: 1", Command_Of(0x5C0, 0) == 1);
}

void TestCancel()
{
	int answer = -1;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	Reset_Keys();
	Write_File("[Hotkey]\nStop=84\n");
	Fresh();
	Check("cancel, code 1: 1", Command_Of(2, 1) == 1);
	Check("cancel, code 1: no answer, the keys kept", answer == -1 && Keys().IndexCount == 3);
	Check("cancel: 1", Command_Of(2, 0) == 1);
	Check("cancel: the answer 2", answer == 2);
	Check("cancel: the saved keys read again (T Stop)", Pairs() == PairList{{84, &Stop}});
	Check("cancel: nothing sent", W23dStage::Calls('S').empty());

	std::remove("KEYBOARDMD.INI");
	Reset_Keys();
	answer = -1;
	Check("cancel without a file: 1", Command_Of(2, 0) == 1);
	Check("cancel without a file: the answer 2, the keys kept", answer == 2 && Keys().IndexCount == 3);
	W23dStage::Values[0] = 0;
}

void TestDefaults()
{
	Reset_Keys();
	Write_File("[Hotkey]\nStop=84\n");
	Fresh();
	Check("defaults, code 1: 1", Command_Of(0x4D0, 1) == 1);
	Check("defaults, code 1: the file kept", File_Exists("KEYBOARDMD.INI") && W23dStage::Log.empty());
	Check("defaults: 1", Command_Of(0x4D0, 0) == 1);
	Check("defaults: the player's KEYBOARDMD.INI deleted", !File_Exists("KEYBOARDMD.INI"));
	// The keys are read after the file is gone: none to read, the table kept.
	Check("defaults: read after the delete, the keys kept", Keys().IndexCount == 3 && Keys().IndexTable[0].ID == 0x53);
	Check("defaults: then the categories (0x467)", Sent() == Steps{{-1, 0x467}});
}

void TestFocus()
{
	Fresh();
	static int focused = 0;
	focused = 0;
	Platform::FocusHandler = [](void *) -> void * {
		++focused;
		return nullptr;
	};
	Platform::DialogItemHandler = [](void *, int id) { return id == 0x4CD ? nullptr : W23dStage::Item(id); };
	Check("commands, no hot key control: 1", Command_Of(0x4C8, 1) == 1);
	Check("commands, no hot key control: 0x465, nothing focused", Sent() == Steps{{-1, 0x465}} && focused == 0);
	Platform::DialogItemHandler = [](void *, int id) { return W23dStage::Item(id); };
	Fresh();
	Check("commands, the hot key control: 1", Command_Of(0x4C8, 1) == 1 && focused == 1);
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
}

void TestShow()
{
	ItemData = {reinterpret_cast<std::intptr_t>(&Stop), reinterpret_cast<std::intptr_t>(&Guard)};
	ListSelected = 0;
	// Stop has two keys, S then A (unsorted), the archive on S: the walk
	// sorts first (the archive forgotten) and finds A.
	Keys().Clear();
	Keys().Add_Index(0x53, &Stop);
	Keys().Add_Index(0x41, &Stop);
	Keys().Archive = &Keys().IndexTable[0];
	Fresh();
	Check("show: 1", Send(0x465) == 1);
	Check("show: the description, the key, the hot key cleared, the command text",
		Sent() == Steps{{0x4C8, 0x188}, {0x4C8, 0x199}, {0x4CB, 0x4B2}, {0x63C, 0x4B2}, {0x4CD, 0x401}, {0x63B, 0x4B2}});
	Check("show: sorted in the walk, the lower key A", Texts.size() == 3 && Texts[1].second == u"A"
		&& Keys().IsSorted && Keys().Archive == nullptr && Keys().IndexTable[0].ID == 0x41);
	// Sorted already: the archive stays.
	Keys().Archive = &Keys().IndexTable[1];
	Fresh();
	Send(0x465);
	Check("show: a sorted table, the archive kept", Keys().Archive == &Keys().IndexTable[1] && Texts[1].second == u"A");
	// Guard's Ctrl+G found past the pairs before it.
	Keys().Add_Index(0x247, &Guard);
	ListSelected = 1;
	Fresh();
	Send(0x465);
	Check("show: Ctrl+G", Texts.size() == 3 && Texts[0].second == u"Guards" && Texts[1].second == u"Ctrl+G");
	// An empty table: no key, an empty name.
	Keys().Clear();
	Fresh();
	Send(0x465);
	Check("show: no keys at all", Texts.size() == 3 && Texts[1].second.empty() && !Keys().IsSorted);
}

std::u16string Hotkey_Text(std::intptr_t word)
{
	HotkeyWord = word;
	Fresh();
	Command_Of(0x4CD, 0x300);
	return Texts.size() == 2 ? Texts[1].second : u"?";
}

void TestHotkey()
{
	Reset_Keys();
	Keys().Add_Index(0x4E, &Nameless);
	// Unsorted: the lookup sorts and keeps the pair found.
	Check("hot key: T, Team 1, sorted", Hotkey_Text(0x54) == u"Team 1" && Keys().IsSorted && Keys().Archive != nullptr
		&& Keys().Archive->ID == 0x54);
	Check("hot key: the error emptied, the key asked, the text",
		Sent() == Steps{{0x63D, 0x4B2}, {0x4CD, 0x402}, {0x63B, 0x4B2}} && Texts[0].first == 0x63D && Texts[0].second.empty());
	// The archive's pair answers without a search.
	auto * const archived = Keys().Archive;
	Check("hot key: the archive's key", Hotkey_Text(0x54) == u"Team 1" && Keys().Archive == archived);
	Check("hot key: another key moves the archive", Hotkey_Text(0x247) == u"Guard" && Keys().Archive->ID == 0x247);
	Check("hot key: a command without a name, empty", Hotkey_Text(0x4E).empty() && Keys().Archive->ID == 0x4E);
	Check("hot key: no command, empty, the archive kept", Hotkey_Text(0x41).empty() && Keys().Archive->ID == 0x4E);
	// Alt and Shift become the game's bits; HOTKEYF_EXT drops the key.
	Keys().Add_Index(0x553, &Guard); // Alt+Shift+S
	Check("hot key: Alt+Shift+S", Hotkey_Text(0x553) == u"Guard");
	Check("hot key: the bits above the three modifiers dropped", Hotkey_Text(0x1053) == u"Stop");
	Check("hot key: extended, no key", Hotkey_Text(0x853).empty());
	Keys().Clear();
	Check("hot key: an empty table", Hotkey_Text(0x54).empty() && !Keys().IsSorted);
}

void Assign(int item, std::intptr_t word)
{
	ListSelected = item;
	HotkeyWord = word;
	Fresh();
	Send(0x466);
}

void TestAssign()
{
	ItemData = {reinterpret_cast<std::intptr_t>(&Stop), reinterpret_cast<std::intptr_t>(&Guard),
		reinterpret_cast<std::intptr_t>(&Team)};
	// Stop with S and A: the walk meets A first (the table sorted), A goes;
	// T, Team 1's, is taken; the pair added last, the table unsorted.
	Keys().Clear();
	Keys().Add_Index(0x53, &Stop);
	Keys().Add_Index(0x41, &Stop);
	Keys().Add_Index(0x54, &Team);
	Assign(0, 0x54);
	Check("assign: Stop's A and Team 1's T let go, T added last", Pairs() == PairList{{0x53, &Stop}, {0x54, &Stop}}
		&& !Keys().IsSorted && Keys().Archive == nullptr);
	Check("assign: only the selection, the item and the hot key asked",
		Sent() == Steps{{0x4C8, 0x188}, {0x4C8, 0x199}, {0x4CD, 0x402}});
	// Its own key again: let go, then added back at the end.
	Assign(0, 0x53);
	Check("assign: S to Stop again", Pairs() == PairList{{0x54, &Stop}, {0x53, &Stop}} && !Keys().IsSorted);
	// HOTKEYF_EXT: Stop's first key (S, after the sort) let go, nothing added.
	Assign(0, 0x853);
	Check("assign: no key, the first let go", Pairs() == PairList{{0x54, &Stop}} && Keys().IsSorted);

	// An empty table without storage grows to 10.
	Keys().Clear();
	Assign(2, 0x54);
	Check("assign: the first pair, the table grown to 10", Pairs() == PairList{{0x54, &Team}} && Keys().IndexSize == 10);
	// A full table grows by its own size.
	for (int key = 0x60; key < 0x69; ++key) {
		Keys().Add_Index(key, &Guard);
	}
	Check("assign: ten pairs, full", Keys().IndexCount == 10 && Keys().IndexSize == 10);
	Assign(0, 0x47);
	Check("assign: the eleventh, the table grown to 20", Keys().IndexCount == 11 && Keys().IndexSize == 20
		&& Keys().IndexTable[10].ID == 0x47 && Keys().IndexTable[10].Data == &Stop && !Keys().IsSorted);
	bool kept = Keys().IndexTable[0].ID == 0x54;
	for (int i = 1; i < 10; ++i) {
		kept = kept && Keys().IndexTable[i].ID == 0x5F + i && Keys().IndexTable[i].Data == &Guard;
	}
	Check("assign: the pairs before it kept (sorted by the checks)", kept);
	ListSelected = -1;
	Fresh();
	Check("assign: nothing selected, 1", Send(0x466) == 1);
	Check("assign: nothing selected, the keys kept", Keys().IndexCount == 11 && Sent() == Steps{{0x4C8, 0x188}});
}

void TestStart()
{
	Fresh();
	GameOptionsClass::LastKeyboardCategory = 3;
	Check("start: 0", Send(0x497) == 0);
	Check("start: the standard 0x4A9, then 0x467", Sent() == Steps{{-1, 0x4A9}, {-1, 0x467}});
	Fresh();
	Check("categories: 1", Send(0x467) == 1);
	Check("categories: the combo reset, each command's category looked for, the first chosen, 0x464",
		Sent() == Steps{{0x4C7, 0x14B}, {0x4C7, 0x4BE}, {0x4C7, 0x4C2}, {0x4C7, 0x4BE}, {0x4C7, 0x4C2}, {0x4C7, 0x4BE},
					  {0x4C7, 0x4C2}, {0x4C7, 0x14E}, {-1, 0x464}}
		&& GameOptionsClass::LastKeyboardCategory == -1);
}

} // namespace

int main()
{
	mkdir("w26c02_keyboardproc.d", 0755);
	if (chdir("w26c02_keyboardproc.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	std::remove("KEYBOARDMD.INI");
	CommandClass::Array.AddItem(&Stop);
	CommandClass::Array.AddItem(&Guard);
	CommandClass::Array.AddItem(&Team);
	Platform::Keyboard_MapVirtualKeyHandler = Map_Key;
	Platform::Keyboard_GetKeyNameTextHandler = Key_Name;
	W23dStage::Install();
	W23dStage::Answer = Answer;
	TestStandard();
	TestCancel();
	TestDefaults();
	TestFocus();
	TestShow();
	TestHotkey();
	TestAssign();
	TestStart();
	W23dStage::Remove();
	Platform::Keyboard_MapVirtualKeyHandler = nullptr;
	Platform::Keyboard_GetKeyNameTextHandler = nullptr;
	CommandClass::Hotkeys.Clear();
	CommandClass::Array.Clear();
	std::remove("KEYBOARDMD.INI");
	if (chdir("..") != 0) {
		std::printf("FAIL chdir back\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
