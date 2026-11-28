// The keyboard options dialog's procedure (wave 24d, dialogs;
// GameOptionsClass::Keyboard_Dialog_Procedure, 0x5FB320, not in the
// ledger: no VERIFIES line), on the stage of tests/w23d_stage.h with
// stand-in controls: the category combo (0x4C7) keeps the categories it
// was given and finds them without regard to case, the command list
// (0x4C8) keeps its items' data, the hot key control (0x4CD) answers the
// word the test sets. Four stand-in commands (two in Control, two in
// Teams, one of them blocking combinations) fill CommandClass::Array and
// Hotkeys. The key names come from a stand-in keyboard layout (the scan
// code is the virtual key; Alt, Ctrl, Shift and the letters by name). OK
// writes KeyboardMD.ini in the test's own w24d_keyboard.d. Expected
// values by hand from the disassembly.
#include "w20w_strings.h"
#include "w23d_stage.h"

#include "command/commandclass.h"
#include "game/gameoptionsclass.h"
#include "platform/keyboard.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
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
	Command(char const * name, char16_t const * ui, char16_t const * category, char16_t const * description, bool blocks)
		: Name(name), UI(ui), Category(category), Description(description), Blocks(blocks)
	{
	}
	char const * GetName() const override { return Name; }
	WideChar const * GetUIName() const override { return UI; }
	WideChar const * GetUICategory() const override { return Category; }
	WideChar const * GetUIDescription() const override { return Description; }
	bool PreventCombinationOverride(unsigned) const override { return Blocks; }

	char const * Name;
	char16_t const * UI;
	char16_t const * Category;
	char16_t const * Description;
	bool Blocks;
};

Command & Stop = *new Command("Stop", u"Stop", u"Control", u"Stops the units", false);
Command & Guard = *new Command("Guard", u"Guard", u"Control", u"Guards", false);
Command & Team = *new Command("Team1", u"Team 1", u"Teams", u"Selects team 1", false);
Command & Block = *new Command("Block", u"Block", u"teams", u"Blocks", true);

// The stand-in controls.
int CategorySelected = 0;
std::u16string CategoryText;
std::vector<std::u16string> Categories;
std::vector<std::u16string> Items;
std::vector<std::intptr_t> ItemData;
std::intptr_t ListSelected = -1;
std::intptr_t HotkeyWord = 0;
int FailAddAt = -1;
std::vector<std::pair<int, std::u16string>> Texts; // 0x4B2: the control's id, the text

std::u16string Lower(std::u16string text)
{
	for (char16_t & c : text) {
		if (c >= u'A' && c <= u'Z') {
			c = static_cast<char16_t>(c + 0x20);
		}
	}
	return text;
}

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
	if (id == 0x4C7) {
		switch (message) {
		case 0x147:
			return CategorySelected;
		case 0x4B3: {
			std::u16string const text = CategoryText.substr(0, wParam - 1);
			std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), (text.size() + 1) * sizeof(char16_t));
			return static_cast<std::intptr_t>(text.size());
		}
		case 0x14B:
			Categories.clear();
			return 0;
		case 0x4BE: {
			std::u16string const wanted = Lower(reinterpret_cast<char16_t const *>(lParam));
			for (std::size_t i = 0; i < Categories.size(); ++i) {
				if (Lower(Categories[i]) == wanted) {
					return static_cast<std::intptr_t>(i);
				}
			}
			return -1;
		}
		case 0x4C2:
			Categories.emplace_back(reinterpret_cast<char16_t const *>(lParam));
			return static_cast<std::intptr_t>(Categories.size() - 1);
		default:
			return 0;
		}
	}
	if (id == 0x4C8) {
		switch (message) {
		case 0x184:
			Items.clear();
			ItemData.clear();
			return 0;
		case 0x4CD:
			if (static_cast<int>(Items.size()) == FailAddAt) {
				FailAddAt = -1;
				return -1;
			}
			Items.emplace_back(reinterpret_cast<char16_t const *>(lParam));
			ItemData.push_back(0);
			return static_cast<std::intptr_t>(Items.size() - 1);
		case 0x19A:
			ItemData.at(wParam) = lParam;
			return 0;
		case 0x188:
			return ListSelected;
		case 0x199:
			return ItemData.at(wParam);
		default:
			return 0;
		}
	}
	if (id == 0x4CD && message == 0x402) {
		return HotkeyWord;
	}
	return 0;
}

// The stand-in keyboard layout.
unsigned Map_Key(unsigned code, unsigned) { return code; }

int Key_Name(long word, char * buffer, int size)
{
	unsigned const scan = static_cast<unsigned>(word >> 16) & 0xFF;
	char const * name = "";
	char letter[2] = {static_cast<char>(scan), 0};
	if (scan == 0x12) {
		name = "Alt";
	} else if (scan == 0x11) {
		name = "Ctrl";
	} else if (scan == 0x10) {
		name = "Shift";
	} else if (scan >= 'A' && scan <= 'Z') {
		name = letter;
	}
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

// The messages logged, as (the window's id or -1 for the dialog, the message).
std::vector<std::pair<int, unsigned>> Sent()
{
	std::vector<std::pair<int, unsigned>> sent;
	for (W23dStage::Call const & call : W23dStage::Calls('S')) {
		sent.emplace_back(call.Window == Dialog ? -1 : Id_Of(call.Window), call.Message);
	}
	return sent;
}

using Steps = std::vector<std::pair<int, unsigned>>;

void Reset_Keys()
{
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys;
	keys.Clear();
	keys.Add_Index(0x53, &Stop);   // S
	keys.Add_Index(0x247, &Guard); // Ctrl+G
	keys.Add_Index(0x42, &Block);  // B
}

// The key of `command`, 0 without one.
int Key_Of(CommandClass const * command)
{
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys;
	for (int i = 0; i < keys.IndexCount; ++i) {
		if (keys.IndexTable[i].Data == command) {
			return keys.IndexTable[i].ID;
		}
	}
	return 0;
}

void TestStart()
{
	Fresh();
	Check("start: 0", Send(0x497) == 0);
	Check("start: the standard 0x4A9, then 0x467", Sent() == Steps{{-1, 0x4A9}, {-1, 0x467}});
	Check("erase: the standard 1", Send(0x14) == 1);
	Check("another message: 0", Send(0x200) == 0);
}

void TestCategories()
{
	Fresh();
	GameOptionsClass::LastKeyboardCategory = 5;
	Check("categories: 1", Send(0x467) == 1);
	Check("categories: reset, each looked for, the new ones added, the first chosen, then 0x464",
		Sent() == Steps{{0x4C7, 0x14B}, {0x4C7, 0x4BE}, {0x4C7, 0x4C2}, {0x4C7, 0x4BE}, {0x4C7, 0x4BE}, {0x4C7, 0x4C2},
					  {0x4C7, 0x4BE}, {0x4C7, 0x14E}, {-1, 0x464}});
	Check("categories: Control and Teams (teams found without case)",
		Categories == std::vector<std::u16string>{u"Control", u"Teams"});
	Check("categories: the last one forgotten", GameOptionsClass::LastKeyboardCategory == -1);
}

void TestCommands()
{
	Fresh();
	GameOptionsClass::LastKeyboardCategory = -1;
	CategorySelected = 0;
	CategoryText = u"Control";
	Check("commands: 1", Send(0x464) == 1);
	Check("commands: the category's commands listed, the texts emptied, 0x465",
		Sent() == Steps{{0x4C7, 0x147}, {0x4C7, 0x147}, {0x4C7, 0x4B3}, {0x4C8, 0x184}, {0x4C8, 0x4CD}, {0x4C8, 0x19A},
					  {0x4C8, 0x4CD}, {0x4C8, 0x19A}, {0x4CB, 0x4B2}, {0x63C, 0x4B2}, {0x63B, 0x4B2}, {0x63B, 0x186},
					  {-1, 0x465}});
	Check("commands: Stop and Guard with their commands", Items == std::vector<std::u16string>{u"Stop", u"Guard"}
		&& ItemData == std::vector<std::intptr_t>{reinterpret_cast<std::intptr_t>(&Stop), reinterpret_cast<std::intptr_t>(&Guard)});
	Check("commands: the category kept", GameOptionsClass::LastKeyboardCategory == 0);
	Check("commands: the texts empty", Texts.size() == 3 && Texts[0].second.empty() && Texts[1].second.empty()
		&& Texts[2].second.empty());
	Fresh();
	Check("commands: the same category, 1", Send(0x464) == 1);
	Check("commands: the same category, nothing more", Sent() == Steps{{0x4C7, 0x147}});

	// Another category, given in capitals; the first add fails (no data).
	Fresh();
	CategorySelected = 1;
	CategoryText = u"TEAMS";
	FailAddAt = 0;
	Send(0x464);
	Check("commands: Teams, both (without case), the failed add without data",
		Items == std::vector<std::u16string>{u"Block"} && ItemData == std::vector<std::intptr_t>{reinterpret_cast<std::intptr_t>(&Block)});
	int adds = 0;
	int datas = 0;
	for (auto const & step : Sent()) {
		adds += step == std::pair<int, unsigned>{0x4C8, 0x4CD};
		datas += step == std::pair<int, unsigned>{0x4C8, 0x19A};
	}
	Check("commands: two adds, one item data", adds == 2 && datas == 1);
	Check("commands: the new category kept", GameOptionsClass::LastKeyboardCategory == 1);
}

void TestShow()
{
	Reset_Keys();
	Items = {u"Stop", u"Guard", u"Team 1"};
	ItemData = {reinterpret_cast<std::intptr_t>(&Stop), reinterpret_cast<std::intptr_t>(&Guard),
		reinterpret_cast<std::intptr_t>(&Team)};
	Fresh();
	ListSelected = -1;
	Check("show: nothing selected, 1", Send(0x465) == 1);
	Check("show: nothing selected, only the selection asked", Sent() == Steps{{0x4C8, 0x188}});
	Fresh();
	ListSelected = 0;
	Send(0x465);
	Check("show: Stop's description, its key S, the hot key cleared", Sent() == Steps{{0x4C8, 0x188}, {0x4C8, 0x199},
		{0x4CB, 0x4B2}, {0x63C, 0x4B2}, {0x4CD, 0x401}, {0x63B, 0x4B2}});
	Check("show: Stop's texts", Texts.size() == 3 && Texts[0] == std::pair<int, std::u16string>{0x4CB, u"Stops the units"}
		&& Texts[1] == std::pair<int, std::u16string>{0x63C, u"S"} && Texts[2] == std::pair<int, std::u16string>{0x63B, u""});
	Fresh();
	ListSelected = 1;
	Send(0x465);
	Check("show: Guard's key Ctrl+G", Texts.size() == 3 && Texts[1].second == u"Ctrl+G");
	Fresh();
	ListSelected = 2;
	Send(0x465);
	Check("show: Team 1, no key, no name", Texts.size() == 3 && Texts[0].second == u"Selects team 1" && Texts[1].second.empty());
}

void TestHotkey()
{
	Reset_Keys();
	Fresh();
	HotkeyWord = 0x53;
	Check("hot key: 1", Command_Of(0x4CD, 0x300) == 1);
	Check("hot key: the error emptied, the key asked, its command", Sent() == Steps{{0x63D, 0x4B2}, {0x4CD, 0x402}, {0x63B, 0x4B2}}
		&& Texts.size() == 2 && Texts[0].second.empty() && Texts[1] == std::pair<int, std::u16string>{0x63B, u"Stop"});
	Fresh();
	HotkeyWord = 0x247; // HOTKEYF_CONTROL, G
	Command_Of(0x4CD, 0x300);
	Check("hot key: Ctrl+G, Guard", Texts.size() == 2 && Texts[1].second == u"Guard");
	Fresh();
	HotkeyWord = 0x41;
	Command_Of(0x4CD, 0x300);
	Check("hot key: A, no command", Texts.size() == 2 && Texts[1].second.empty());
	Fresh();
	HotkeyWord = 0x853; // HOTKEYF_EXT: no key
	Command_Of(0x4CD, 0x300);
	Check("hot key: extended, no key", Texts.size() == 2 && Texts[1].second.empty());
	Fresh();
	Check("hot key: another code, 1", Command_Of(0x4CD, 0x200) == 1 && W23dStage::Log.empty());
}

void TestAssign()
{
	Reset_Keys();
	Items = {u"Stop", u"Guard", u"Team 1", u"Block"};
	ItemData = {reinterpret_cast<std::intptr_t>(&Stop), reinterpret_cast<std::intptr_t>(&Guard),
		reinterpret_cast<std::intptr_t>(&Team), reinterpret_cast<std::intptr_t>(&Block)};
	IndexClass<CommandClass *> & keys = CommandClass::Hotkeys;

	Fresh();
	ListSelected = -1;
	Check("assign: nothing selected, 1", Send(0x466) == 1 && Sent() == Steps{{0x4C8, 0x188}});

	Fresh();
	ListSelected = 2;
	HotkeyWord = 0x54; // T
	Send(0x466);
	Check("assign: T to Team 1", Key_Of(&Team) == 0x54 && keys.IndexCount == 4 && Texts.empty());
	HotkeyWord = 0x53; // S, Stop's
	Send(0x466);
	Check("assign: S to Team 1, its T let go", Key_Of(&Team) == 0x53 && !keys.Is_Present(0x54));
	Check("assign: Stop's S taken", Key_Of(&Stop) == 0 && keys.IndexCount == 3);
	HotkeyWord = 0x853; // no key: Team 1's let go
	Send(0x466);
	Check("assign: no key, Team 1 without one", Key_Of(&Team) == 0 && keys.IndexCount == 2);

	// Block blocks combinations: Ctrl+A cannot be its key.
	Fresh();
	ListSelected = 3;
	HotkeyWord = 0x241;
	Send(0x466);
	Check("assign: Ctrl+A to Block, Error:CannotMap", Texts.size() == 1
		&& Texts[0] == std::pair<int, std::u16string>{0x63D, u"cannot map"} && Key_Of(&Block) == 0x42);
	// Ctrl+B cannot be bound while Block (which blocks) has B.
	Fresh();
	ListSelected = 1;
	HotkeyWord = 0x242;
	Send(0x466);
	Check("assign: Ctrl+B to Guard, Error:CannotRemap", Texts.size() == 1
		&& Texts[0] == std::pair<int, std::u16string>{0x63D, u"cannot remap"} && Key_Of(&Guard) == 0x247);
	// A plain key no command has: Guard takes it, its Ctrl+G let go.
	Fresh();
	HotkeyWord = 0x44; // D
	Send(0x466);
	Check("assign: D to Guard, Ctrl+G let go", Key_Of(&Guard) == 0x44 && !keys.Is_Present(0x247));
}

void TestCommandsSent()
{
	Fresh();
	Check("command: categories, code 0, 1", Command_Of(0x4C7, 0) == 1 && W23dStage::Log.empty());
	Check("command: categories, code 1, 0x464", Command_Of(0x4C7, 1) == 1 && Sent() == Steps{{-1, 0x464}});
	Fresh();
	Check("command: commands, code 0, 1", Command_Of(0x4C8, 0) == 1 && W23dStage::Log.empty());
	std::vector<void *> focused;
	static std::vector<void *> * focus = nullptr;
	focus = &focused;
	Platform::FocusHandler = [](void * window) -> void * {
		focus->push_back(window);
		return nullptr;
	};
	Check("command: commands, code 1, 0x465", Command_Of(0x4C8, 1) == 1 && Sent() == Steps{{-1, 0x465}});
	Check("command: commands, the hot key focused", focused == std::vector<void *>{W23dStage::Item(0x4CD)});
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Fresh();
	Check("command: assign, 0x466 and 0x465", Command_Of(0x4CF, 0) == 1 && Sent() == Steps{{-1, 0x466}, {-1, 0x465}});
	Fresh();
	Check("command: cancel, code 1, 1", Command_Of(2, 1) == 1 && W23dStage::Log.empty());
	Check("command: defaults, code 1, 1", Command_Of(0x4D0, 1) == 1 && W23dStage::Log.empty());
	Check("command: OK, code 1, 1", Command_Of(0x686, 1) == 1);
	Check("command: another id, 1", Command_Of(0x5C0, 0) == 1 && W23dStage::Log.empty());
}

void TestWrite()
{
	Reset_Keys();
	int answer = -1;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&answer);
	std::remove("KeyboardMD.ini");
	Check("OK: 1", Command_Of(0x686, 0) == 1);
	Check("OK: the answer 1", answer == 1);
	std::ifstream in("KeyboardMD.ini", std::ios::binary);
	std::stringstream text;
	text << in.rdbuf();
	std::string const written = text.str();
	std::size_t const section = written.find("[Hotkey]");
	std::size_t const block = written.find("Block=66");
	std::size_t const stop = written.find("Stop=83");
	std::size_t const guard = written.find("Guard=583");
	Check("OK: the pairs written by key", section != std::string::npos && block != std::string::npos
		&& stop != std::string::npos && guard != std::string::npos && section < block && block < stop && stop < guard);
	W23dStage::Values[0] = 0;
}

} // namespace

int main()
{
	mkdir("w24d_keyboard.d", 0755);
	if (chdir("w24d_keyboard.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	W20wStrings::Scope strings({{"Error:CannotMap", u"cannot map"}, {"Error:CannotRemap", u"cannot remap"}});
	CommandClass::Array.AddItem(&Stop);
	CommandClass::Array.AddItem(&Guard);
	CommandClass::Array.AddItem(&Team);
	CommandClass::Array.AddItem(&Block);
	Platform::Keyboard_MapVirtualKeyHandler = Map_Key;
	Platform::Keyboard_GetKeyNameTextHandler = Key_Name;
	W23dStage::Install();
	W23dStage::Answer = Answer;
	TestStart();
	TestCategories();
	TestCommands();
	TestShow();
	TestHotkey();
	TestAssign();
	TestCommandsSent();
	TestWrite();
	W23dStage::Remove();
	Platform::Keyboard_MapVirtualKeyHandler = nullptr;
	Platform::Keyboard_GetKeyNameTextHandler = nullptr;
	CommandClass::Hotkeys.Clear();
	CommandClass::Array.Clear();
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
