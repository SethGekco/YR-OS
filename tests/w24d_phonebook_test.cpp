// The modem game's phone book dialog (wave 24d, dialogs): its run (the
// dialog 0xEE, its loop, the settings written only when the book changed),
// OK's number check (a known number, an empty one, a new entry named
// TXT_NONAME), the add and edit buttons around the entry editor (the
// dialog 0xEF, OK (1) and cancel (2)), and its procedure (0x630C10, with
// the selection and delete handlers 0x631300 and 0x631640 in it), on the stage of tests/w23d_stage.h; the loops
// idle through CallBackProbe::Probe in the lobby. The list's rows are
// counted by the test's answer (0x184 empties, 0x4CD adds, 0x18B counts).
// The run that changes the book writes RA2MD.INI, so the test works in
// w24d_phonebook.d. Expected values by hand from the disassembly.
// VERIFIES 0x630B90
// VERIFIES 0x630C10
// VERIFIES 0x630EA0
// VERIFIES 0x631380
// VERIFIES 0x631300
// VERIFIES 0x631500
// VERIFIES 0x631640
#include "w24u_b_standins.h" // the input manager the game always has (FIX UIFocusNoInputManager)
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"
#include "w23d_stage.h"

#include "session/phonebookdialog.h"
#include "session/sessionclass.h"
#include "ui/phoneentrydialog.h"

#include <sys/stat.h>
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <new>
#include <sstream>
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

std::u16string Name_Of(PhoneEntryType const * entry)
{
	return std::u16string(reinterpret_cast<char16_t const *>(entry->Name));
}

// What the stage's controls answer: the list (0x5E0: its rows and its
// selection), the texts read (0x4B5 narrow, 0x4B3 wide) and the entry
// editor's custom check (off).
int Rows = 0;
int Selection = -1;
std::string NumberText;
std::u16string NameText;
std::vector<int> Selected;           // LB_SETCURSEL to the list
std::vector<std::string> NumberSent; // 0x4B4 to the number edit (0x5E5)
std::vector<void *> Focused;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (window == W23dStage::Item(0x5E0)) {
		switch (message) {
		case 0x184:
			Rows = 0;
			return 0;
		case 0x4CD:
			return Rows++;
		case 0x18B:
			return Rows;
		case 0x188:
			return Selection;
		case 0x186:
			Selected.push_back(static_cast<int>(wParam));
			return 0;
		default:
			return 0;
		}
	}
	if (message == 0x4B5) {
		std::string const text = NumberText.substr(0, wParam - 1);
		std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), text.size() + 1);
		return static_cast<std::intptr_t>(text.size());
	}
	if (message == 0x4B3) {
		std::u16string const text = NameText.substr(0, wParam - 1);
		std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), (text.size() + 1) * sizeof(char16_t));
		return static_cast<std::intptr_t>(text.size());
	}
	if (message == 0x4B4 && window == W23dStage::Item(0x5E5)) {
		NumberSent.emplace_back(reinterpret_cast<char const *>(lParam));
	}
	return 0;
}

bool Sent(W23dStage::Call const & call, int id, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	return call.Kind == 'S' && call.Window == W23dStage::Item(id) && call.Message == message && call.WParam == wParam
		&& call.LParam == lParam;
}

PhoneEntryType * Entry(char16_t const * name, char const * number)
{
	PhoneEntryType * const entry = new (::operator new(sizeof(PhoneEntryType))) PhoneEntryType;
	std::size_t length = 0;
	while (name[length] != 0) {
		++length;
	}
	std::memcpy(entry->Name, name, (length + 1) * sizeof(char16_t));
	std::strcpy(entry->Number, number);
	entry->Settings.Port = 0x3F8;
	entry->Settings.Baud = 9600;
	return entry;
}

DynamicVectorClass<PhoneEntryType *> & Book()
{
	return SessionClass::Instance.PhoneBook;
}

void Clear_Book()
{
	for (int i = 0; i < Book().Count; ++i) {
		::operator delete(Book().Items[i]);
	}
	Book().Clear();
}

// The book ANN (111), BOB (222); the stage installed with `onPump`.
void Stage(std::function<void(int)> onPump = nullptr)
{
	Clear_Book();
	Book().AddItem(Entry(u"ANN", "111"));
	Book().AddItem(Entry(u"BOB", "222"));
	W23dStage::Install(std::move(onPump));
	W23dStage::Answer = Answer;
	Platform::FocusHandler = [](void * window) -> void * {
		Focused.push_back(window);
		return nullptr;
	};
	Rows = 2;
	Selection = -1;
	Selected.clear();
	NumberSent.clear();
	Focused.clear();
	SessionClass::Instance.PhoneIndex = -1;
}

void Fresh()
{
	W23dStage::Log.clear();
	Selected.clear();
	NumberSent.clear();
	Focused.clear();
}

bool Defaults(PhoneEntryType const * entry)
{
	SerialSettingsType const & s = entry->Settings;
	return s.Port == 0 && s.IRQ == -1 && s.Baud == -1 && s.DialMethod == 0 && s.InitStringIndex == -1
		&& s.CallWaitStringIndex == 3 && s.CallWaitString[0] == 0;
}

void TestChooseNumber()
{
	Stage();
	PhoneBookDialogClass dialog;
	dialog.Window = &W23dStage::Windows[0];
	SessionClass & session = SessionClass::Instance;

	// The selected entry's number: true, nothing added.
	Selection = 1;
	NumberText = "222";
	Check("ok: the selected number, true", dialog.Choose_Number());
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	Check("ok: the number read (0x15), then the selection", sent.size() == 2
		&& Sent(sent[0], 0x5E5, 0x4B5, 0x15, reinterpret_cast<std::intptr_t>(dialog.Number))
		&& Sent(sent[1], 0x5E0, 0x188, 0, 0));
	Check("ok: the number kept, PhoneIndex the selection", std::strcmp(dialog.Number, "222") == 0 && session.PhoneIndex == 1);
	Check("ok: nothing added, not changed", Book().Count == 2 && !dialog.Changed);

	// An empty number: false, whether or not a row is selected.
	NumberText = "";
	Check("ok: an empty number, a row selected, false", !dialog.Choose_Number() && Book().Count == 2);
	Selection = -1;
	Check("ok: an empty number, none selected, false", !dialog.Choose_Number() && Book().Count == 2);

	// A new number, none selected: an entry named TXT_NONAME with the
	// default settings; the list filled (nothing selected, PhoneIndex still
	// -1 then), and PhoneIndex its place after the sort.
	Fresh();
	NumberText = "999";
	Check("ok: a new number, true", dialog.Choose_Number());
	Check("ok: added, changed", Book().Count == 3 && dialog.Changed);
	PhoneEntryType const * const added = Book().Items[2];
	Check("ok: the new entry", Name_Of(added) == u"No name" && std::strcmp(added->Number, "999") == 0 && Defaults(added));
	Check("ok: PhoneIndex its place", session.PhoneIndex == 2);
	Check("ok: the list filled with none selected", Rows == 3 && Selected.empty() && NumberSent.empty());

	// A selected row whose number differs: another entry; the list
	// selected the row asked for, then PhoneIndex the new place (sorted
	// after the other "No name" by its number).
	Fresh();
	dialog.Changed = false;
	Selection = 0;
	NumberText = "555";
	Check("ok: another number, true", dialog.Choose_Number());
	Check("ok: another entry, sorted by number", Book().Count == 4 && std::strcmp(Book().Items[2]->Number, "555") == 0
		&& std::strcmp(Book().Items[3]->Number, "999") == 0 && dialog.Changed);
	Check("ok: the row asked for selected, then PhoneIndex the new place", Selected == std::vector<int>{0}
		&& NumberSent == std::vector<std::string>{"111"} && session.PhoneIndex == 2);
	W23dStage::Remove();
}

void TestAddEntry()
{
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	SessionClass & session = SessionClass::Instance;
	void * const window = &W23dStage::Windows[5];

	// OK in the editor on the first round.
	Stage([](int round) {
		if (round == 0) {
			W23dStage::Press(1);
		}
	});
	PhoneBookDialogClass dialog;
	dialog.Window = window;
	session.PhoneIndex = 0;
	NameText = u"carl";
	NumberText = "333";
	dialog.Add_Entry();
	Check("add: the editor's dialog", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xEF);
	Check("add: added, changed", Book().Count == 3 && dialog.Changed);
	PhoneEntryType const * const added = Book().Items[2];
	Check("add: the entry as edited", Name_Of(added) == u"CARL" && std::strcmp(added->Number, "333") == 0 && Defaults(added));
	Check("add: PhoneIndex its place", session.PhoneIndex == 2);
	Check("add: the old row selected by the fill, then the new one", Selected == std::vector<int>{0, 2}
		&& NumberSent == std::vector<std::string>{"111", "333"});
	std::vector<W23dStage::Call> const & log = W23dStage::Log;
	Check("add: hidden first, the game's window updated", log.size() >= 2 && log[0].Kind == 'W' && log[0].Window == window
		&& log[0].WParam == 0 && log[1].Kind == 'U' && log[1].Window == Game::hWnd);
	std::vector<W23dStage::Call> const shown = W23dStage::Calls('W');
	Check("add: shown again last", !shown.empty() && shown.back().Window == window && shown.back().WParam == 5);
	W23dStage::Remove();

	// Cancel in the editor: nothing added (the entry freed), shown again.
	Stage([](int round) {
		if (round == 0) {
			W23dStage::Press(2);
		}
	});
	PhoneBookDialogClass other;
	other.Window = window;
	other.Add_Entry();
	Check("add: cancel, nothing added, not changed", Book().Count == 2 && !other.Changed && W23dStage::Opened.size() == 1);
	Check("add: cancel, the list untouched", Selected.empty() && NumberSent.empty());
	std::vector<W23dStage::Call> const hidden = W23dStage::Calls('W');
	Check("add: cancel, hidden and shown again", hidden.size() >= 2 && hidden.front().Window == window
		&& hidden.front().WParam == 0 && hidden.back().Window == window && hidden.back().WParam == 5);
	W23dStage::Remove();
	SessionClass::Instance.InLobby = false;
}

void TestEditEntry()
{
	SessionClass::Instance.InLobby = true;
	CallBackProbe::Probe callback([] {});
	SessionClass & session = SessionClass::Instance;
	void * const window = &W23dStage::Windows[5];

	// OK: the copy put back over the selected entry.
	Stage([](int round) {
		if (round == 0) {
			W23dStage::Press(1);
		}
	});
	PhoneEntryType * const bob = Book().Items[1];
	PhoneBookDialogClass dialog;
	dialog.Window = window;
	Selection = 1;
	NameText = u"bobby";
	NumberText = "2222";
	dialog.Edit_Entry();
	Check("edit: the editor's dialog", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xEF);
	Check("edit: the same entry, edited", Book().Count == 2 && Book().Items[1] == bob && Name_Of(bob) == u"BOBBY"
		&& std::strcmp(bob->Number, "2222") == 0 && Defaults(bob));
	Check("edit: changed, PhoneIndex its place", dialog.Changed && session.PhoneIndex == 1);
	Check("edit: its row selected by the fill and again", Selected == std::vector<int>{1, 1}
		&& NumberSent == std::vector<std::string>{"2222", "2222"});
	std::vector<W23dStage::Call> const shown = W23dStage::Calls('W');
	Check("edit: hidden first, shown again last", shown.size() >= 2 && shown.front().Window == window
		&& shown.front().WParam == 0 && shown.back().Window == window && shown.back().WParam == 5);
	W23dStage::Remove();

	// Cancel: the entry as it was.
	Stage([](int round) {
		if (round == 0) {
			W23dStage::Press(2);
		}
	});
	PhoneEntryType * const ann = Book().Items[0];
	PhoneBookDialogClass other;
	other.Window = window;
	Selection = 0;
	other.Edit_Entry();
	Check("edit: cancel, the entry kept", Name_Of(ann) == u"ANN" && std::strcmp(ann->Number, "111") == 0
		&& ann->Settings.Port == 0x3F8 && !other.Changed);
	Check("edit: cancel, the list untouched", Selected.empty() && NumberSent.empty() && W23dStage::Opened.size() == 1);

	// None selected: the selection asked for, nothing more.
	Fresh();
	Selection = -1;
	other.Edit_Entry();
	std::vector<W23dStage::Call> const & log = W23dStage::Log;
	Check("edit: none selected, nothing", log.size() == 1 && Sent(log[0], 0x5E0, 0x188, 0, 0)
		&& W23dStage::Opened.size() == 1 && session.PhoneIndex == -1);
	W23dStage::Remove();
	SessionClass::Instance.InLobby = false;
}

void TestProcedure()
{
	Stage();
	void * const window = &W23dStage::Windows[0];
	PhoneBookDialogClass dialog;
	dialog.Window = window;
	dialog.Result = -1;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&dialog);
	SessionClass & session = SessionClass::Instance;
	auto command = [window](int id, unsigned code) {
		return PhoneBookDialogClass::Dialog_Proc(window, 0x111, static_cast<std::uintptr_t>(id) | (code << 16),
			reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
	};

	Check("proc: WM_ERASEBKGND, the standard 1", PhoneBookDialogClass::Dialog_Proc(window, 0x14, 0, 0) == 1);
	Fresh();
	Check("proc: 0x497, 0", PhoneBookDialogClass::Dialog_Proc(window, 0x497, 0, 0) == 0);
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	Check("proc: 0x497, the standard 0x4A9, the edit limited, three columns", sent.size() == 5
		&& sent[0].Window == window && sent[0].Message == 0x4A9 && Sent(sent[1], 0x5E5, 0xC5, 0x14, 0)
		&& Sent(sent[2], 0x5E0, 0x4A6, 0x90, 2) && Sent(sent[3], 0x5E0, 0x4A6, 0x79, 0x96)
		&& Sent(sent[4], 0x5E0, 0x4A6, 0, 0x113));

	// OK and cancel.
	Selection = 0;
	NumberText = "111";
	command(1, 1);
	Check("proc: OK, code 1, nothing", dialog.Result == -1);
	Check("proc: OK, a known number, 0", command(1, 0) == 0);
	Check("proc: OK, Result 1", dialog.Result == 1);
	dialog.Result = -1;
	Selection = -1;
	NumberText = "";
	command(1, 0);
	Check("proc: OK, no number, Result kept", dialog.Result == -1);
	command(2, 1);
	Check("proc: cancel, code 1, nothing", dialog.Result == -1);
	command(2, 0);
	Check("proc: cancel, Result 2", dialog.Result == 2);

	// Delete: the selected entry out of the book, not freed (freed here).
	Fresh();
	command(0x53B, 1);
	Check("proc: delete, code 1, nothing", W23dStage::Log.empty());
	Selection = -1;
	command(0x53B, 0);
	Check("proc: delete, none selected, the book kept", Book().Count == 2 && session.PhoneIndex == -1 && !dialog.Changed);
	PhoneEntryType * const ann = Book().Items[0];
	PhoneEntryType * const bob = Book().Items[1];
	Fresh();
	Selection = 0;
	Check("proc: delete, 0", command(0x53B, 0) == 0);
	Check("proc: delete, the rest moved down, changed", Book().Count == 1 && Book().Items[0] == bob && dialog.Changed);
	Check("proc: delete, the list filled, its row selected", Rows == 1 && Selected == std::vector<int>{0}
		&& NumberSent == std::vector<std::string>{"222"});
	::operator delete(ann);
	Fresh();
	command(0x53B, 0);
	Check("proc: delete the last, the book empty", Book().Count == 0 && session.PhoneIndex == -1);
	Check("proc: delete the last, the number emptied", Selected.empty() && NumberSent == std::vector<std::string>{""});
	::operator delete(bob);

	// The list's selection: its number shown and focused.
	Book().AddItem(Entry(u"CY", "333"));
	Book().AddItem(Entry(u"DEE", "444"));
	Rows = 2;
	Fresh();
	command(0x5E0, 0);
	Check("proc: the list, code 0, nothing", W23dStage::Log.empty());
	Selection = 1;
	Check("proc: the list changed, 0", command(0x5E0, 1) == 0);
	Check("proc: the list changed, the number shown and focused", session.PhoneIndex == 1
		&& NumberSent == std::vector<std::string>{"444"} && Focused == std::vector<void *>{W23dStage::Item(0x5E5)});
	Fresh();
	Rows = 0;
	session.PhoneIndex = 7;
	command(0x5E0, 1);
	Check("proc: the list changed, no rows, nothing", session.PhoneIndex == 7 && NumberSent.empty() && Focused.empty()
		&& W23dStage::Log.size() == 1);
	Rows = 2;
	Selection = -1;
	command(0x5E0, 1);
	Check("proc: the list changed, none selected", session.PhoneIndex == -1 && NumberSent.empty() && Focused.empty());

	// Edit and add, none selected for the edit: the selection asked for.
	Fresh();
	command(0x5E4, 1);
	Check("proc: edit, code 1, nothing", W23dStage::Log.empty());
	command(0x5E4, 0);
	Check("proc: edit, the selection asked for", W23dStage::Log.size() == 1 && Sent(W23dStage::Log[0], 0x5E0, 0x188, 0, 0));
	Fresh();
	command(0x661, 1);
	Check("proc: add, code 1, nothing", W23dStage::Log.empty() && W23dStage::Opened.empty());
	Fresh();
	Check("proc: another id, 0", command(0x5E5, 0) == 0 && W23dStage::Log.empty());
	Check("proc: another message, 0", PhoneBookDialogClass::Dialog_Proc(window, 0x200, 0, 0) == 0);
	W23dStage::Remove();
}

bool File_Exists(char const * name)
{
	struct stat info;
	return stat(name, &info) == 0;
}

std::string Read_File(char const * name)
{
	std::ifstream in(name);
	std::stringstream text;
	text << in.rdbuf();
	return text.str();
}

void TestRun()
{
	SessionClass::Instance.InLobby = true;
	int idles = 0;
	CallBackProbe::Probe callback([&idles] { ++idles; });
	std::remove("RA2MD.INI");

	// Cancel on the loop's first round: the book not changed, nothing
	// written. The lent input manager (w24u_b_standins.h) pumps twice when
	// a dialog comes to the front (UI::FocusOnWindow: rounds 0 and 1) and
	// twice as it ends.
	static PhoneBookDialogClass * running = nullptr;
	static std::intptr_t value = 0;
	Stage([](int round) {
		if (round == 2) {
			value = W23dStage::Values[0];
			W23dStage::Press(2);
		}
	});
	PhoneBookDialogClass dialog;
	running = &dialog;
	dialog.Result = 7;
	dialog.Changed = true;
	Check("run: cancel, false", !dialog.Run());
	Check("run: the dialog 0xEE made", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xEE
		&& W23dStage::Opened[0].Proc == &PhoneBookDialogClass::Dialog_Proc);
	Check("run: the object the dialog's value", value == reinterpret_cast<std::intptr_t>(running));
	Check("run: the dialog ended", W23dStage::Destroyed.size() == 1 && W23dStage::Destroyed[0] == dialog.Window);
	Check("run: Result 2, Changed cleared", dialog.Result == 2 && !dialog.Changed);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	Check("run: the list filled first", !sent.empty() && Sent(sent[0], 0x5E0, 0x184, 0, 0));
	Check("run: one round (and the two at each end)", W23dStage::Rounds == 5);
	Check("run: not changed, nothing written", !File_Exists("RA2MD.INI"));
	Check("run: the dialog stack empty again", UI::DialogCount == 0);
	W23dStage::Remove();

	// Add (the editor's OK on its loop's first round, after its two at the
	// front), then cancel once the editor is gone: the settings written,
	// the name's wide bytes as narrow text ("D").
	static bool cancelled = false;
	cancelled = false;
	Stage([](int round) {
		if (round == 2) {
			W23dStage::Press(0x661);
		} else if (round == 5) {
			W23dStage::Press(1);
		} else if (W23dStage::Destroyed.size() == 1 && !cancelled) {
			// The first pump once the editor is gone.
			cancelled = true;
			PhoneBookDialogClass::Dialog_Proc(&W23dStage::Windows[0], 0x111, 2, 0);
		}
	});
	NameText = u"dan";
	NumberText = "444";
	Check("run: add then cancel, false", !dialog.Run());
	Check("run: add, two dialogs, three rounds", W23dStage::Opened.size() == 2 && W23dStage::Opened[1].Template == 0xEF
		&& W23dStage::Rounds == 11); // three loop rounds and two at each dialog's front and end
	Check("run: add, the entry", Book().Count == 3 && Name_Of(Book().Items[2]) == u"DAN" && dialog.Changed);
	std::string const ini = Read_File("RA2MD.INI");
	Check("run: changed, the phone book written", ini.find("[PhoneBook]") != std::string::npos
		&& ini.find("=D|444|0|-1|-1|") != std::string::npos);
	W23dStage::Remove();

	// No dialog: Result not set, the one before answers.
	Stage();
	W23dStage::Missing.push_back(0xEE);
	dialog.Result = 1;
	Check("run: no dialog, the old Result's answer", dialog.Run() && W23dStage::Opened.empty() && dialog.Window == nullptr);
	dialog.Result = 2;
	Check("run: no dialog, Result 2, false", !dialog.Run());
	W23dStage::Remove();
	Check("run: the loop idled", idles >= 4);
	SessionClass::Instance.InLobby = false;
}

} // namespace

int main()
{
	mkdir("w24d_phonebook.d", 0755);
	if (chdir("w24d_phonebook.d") != 0) {
		std::printf("FAIL chdir\n");
		return 1;
	}
	{
		W20wStrings::Scope strings({{"TXT_NONAME", u"No name"}, {"TXT_DEFAULT", u"Default"}});
		TestChooseNumber();
		TestAddEntry();
		TestEditEntry();
		TestProcedure();
		TestRun();
		Clear_Book();
	}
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
