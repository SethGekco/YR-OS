// The phone book entry editor (wave 24d, dialogs): its run (the dialog
// 0xEF, its loop, OK and cancel, no entry, no dialog), the controls read
// and set, and its procedure (0x631760, not in the ledger: no VERIFIES
// line), on the stage of tests/w23d_stage.h; the loop idles through
// CallBackProbe::Probe in the lobby. The custom button runs the serial
// settings editor (0x6956D0, ui/serialsettingsdialog.h), cancelled. The
// string table gives TXT_NONAME a short text. Expected values by hand from
// the disassembly.
// VERIFIES 0x6316E0
// VERIFIES 0x6319C0
// VERIFIES 0x631B20
#include "w24u_b_standins.h" // the input manager the game always has (FIX UIFocusNoInputManager)
#include "w19l_callbackprobe.h"
#include "w20w_strings.h"
#include "w23d_stage.h"

#include "session/sessionclass.h"
#include "ui/phoneentrydialog.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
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

std::u16string Name_Of(PhoneEntryType const & entry)
{
	return std::u16string(reinterpret_cast<char16_t const *>(entry.Name));
}

// What the stage's controls answer: the name (0x4B3, at most wParam
// units), the number (0x4B5) and the custom button's check (BM_GETCHECK).
std::u16string NameText;
std::string NumberText;
std::intptr_t Checked = 0;
std::vector<std::u16string> WideSent;
std::vector<std::string> NarrowSent;

std::intptr_t Answer(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
{
	if (message == 0x4B3) {
		std::u16string const text = NameText.substr(0, wParam - 1);
		std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), (text.size() + 1) * sizeof(char16_t));
		return static_cast<std::intptr_t>(text.size());
	}
	if (message == 0x4B5) {
		std::string const text = NumberText.substr(0, wParam - 1);
		std::memcpy(reinterpret_cast<void *>(lParam), text.c_str(), text.size() + 1);
		return static_cast<std::intptr_t>(text.size());
	}
	if (message == 0x4B2) {
		WideSent.emplace_back(reinterpret_cast<char16_t const *>(lParam));
	}
	if (message == 0x4B4) {
		NarrowSent.emplace_back(reinterpret_cast<char const *>(lParam));
	}
	if (message == 0xF0 && window == W23dStage::Item(0x664)) {
		return Checked;
	}
	return 0;
}

bool Sent(W23dStage::Call const & call, int id, unsigned message, std::uintptr_t wParam)
{
	return call.Kind == 'S' && call.Window == W23dStage::Item(id) && call.Message == message && call.WParam == wParam;
}

SerialSettingsType Custom()
{
	SerialSettingsType settings;
	settings.Port = 0x2F8;
	settings.IRQ = 3;
	settings.Baud = 9600;
	settings.DialMethod = 1;
	settings.InitStringIndex = 2;
	settings.CallWaitStringIndex = 1;
	settings.Compression = 1;
	settings.ErrorCorrection = 1;
	std::strcpy(settings.CallWaitString, "*70,");
	std::strcpy(settings.ModemName, "Hayes");
	return settings;
}

void Fresh()
{
	W23dStage::Log.clear();
	WideSent.clear();
	NarrowSent.clear();
}

void TestSetControls()
{
	W23dStage::Install();
	W23dStage::Answer = Answer;
	SessionClass::Instance.SerialDefaults.Port = 0x3F8;
	SessionClass::Instance.SerialDefaults.Baud = 19200;
	PhoneEntryType entry;
	std::memcpy(entry.Name, u"ALICE", sizeof u"ALICE");
	std::strcpy(entry.Number, "5551234");
	entry.Settings.Port = 0;
	entry.Settings.IRQ = 4;
	entry.Settings.Baud = 2400;
	PhoneEntryDialog editor;
	editor.Window = &W23dStage::Windows[0];
	editor.Entry = &entry;
	editor.Set_Controls();
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	Check("set: four messages", sent.size() == 4);
	if (sent.size() == 4) {
		Check("set: the name", Sent(sent[0], 0x5E5, 0x4B2, 0) && sent[0].LParam == reinterpret_cast<std::intptr_t>(entry.Name));
		Check("set: the number", Sent(sent[1], 0x5DF, 0x4B4, 0) && sent[1].LParam == reinterpret_cast<std::intptr_t>(entry.Number));
		Check("set: Port 0, custom off", Sent(sent[2], 0x664, 0xF1, 0));
		Check("set: Port 0, the defaults on", Sent(sent[3], 0x663, 0xF1, 1));
	}
	Check("set: Port 0, the session's defaults edited", editor.Settings.Port == 0x3F8 && editor.Settings.Baud == 19200);

	Fresh();
	entry.Settings = Custom();
	entry.Settings.IRQ = -1;
	editor.Set_Controls();
	sent = W23dStage::Calls('S');
	Check("set: IRQ -1, the defaults", sent.size() == 4 && Sent(sent[2], 0x664, 0xF1, 0) && Sent(sent[3], 0x663, 0xF1, 1)
		&& editor.Settings.Port == 0x3F8);

	Fresh();
	entry.Settings = Custom();
	editor.Set_Controls();
	sent = W23dStage::Calls('S');
	Check("set: custom, custom on", sent.size() == 4 && Sent(sent[2], 0x664, 0xF1, 1) && Sent(sent[3], 0x663, 0xF1, 0));
	Check("set: custom, the entry's settings edited", editor.Settings.Port == 0x2F8 && editor.Settings.Baud == 9600
		&& std::strcmp(editor.Settings.ModemName, "Hayes") == 0);
	W23dStage::Remove();
}

void TestReadControls()
{
	W23dStage::Install();
	W23dStage::Answer = Answer;
	PhoneEntryType entry;
	PhoneEntryDialog editor;
	editor.Window = &W23dStage::Windows[0];
	editor.Entry = &entry;
	editor.Settings = Custom();
	NameText = u"bob smith 2";
	NumberText = "555-0100";
	Checked = 1;
	editor.Read_Controls();
	Check("read: the name upper-cased", Name_Of(entry) == u"BOB SMITH 2");
	Check("read: the number", std::strcmp(entry.Number, "555-0100") == 0);
	Check("read: custom, the edited settings", entry.Settings.Port == 0x2F8 && entry.Settings.IRQ == 3
		&& entry.Settings.Compression == 1 && std::strcmp(entry.Settings.CallWaitString, "*70,") == 0);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	Check("read: name, number, check", sent.size() == 3 && Sent(sent[0], 0x5E5, 0x4B3, 0x15)
		&& sent[0].LParam == reinterpret_cast<std::intptr_t>(entry.Name) && Sent(sent[1], 0x5DF, 0x4B5, 0x15)
		&& sent[1].LParam == reinterpret_cast<std::intptr_t>(entry.Number) && Sent(sent[2], 0x664, 0xF0, 0));

	// No name: TXT_NONAME as it is (not upper-cased); custom off: the
	// settings reset but for Compression, ErrorCorrection and the modem.
	Fresh();
	NameText = u"";
	NumberText = "1";
	Checked = 0;
	entry.Settings = Custom();
	editor.Read_Controls();
	Check("read: no name, TXT_NONAME", Name_Of(entry) == u"No name");
	Check("read: custom off, reset", entry.Settings.Port == 0 && entry.Settings.IRQ == -1 && entry.Settings.Baud == -1
		&& entry.Settings.DialMethod == 0 && entry.Settings.InitStringIndex == -1 && entry.Settings.CallWaitStringIndex == 3
		&& entry.Settings.CallWaitString[0] == 0);
	Check("read: custom off, the rest kept", entry.Settings.Compression == 1 && entry.Settings.ErrorCorrection == 1
		&& entry.Settings.CallWaitString[1] == '7' && std::strcmp(entry.Settings.ModemName, "Hayes") == 0);
	Checked = 2;
	entry.Settings = Custom();
	editor.Settings.Port = 0x111;
	editor.Read_Controls();
	Check("read: a check of 2 is not 1, reset", entry.Settings.Port == 0);
	W23dStage::Remove();
}

std::vector<std::string> Steps;

void TestProcedure()
{
	W23dStage::Install();
	W23dStage::Answer = Answer;
	void * const dialog = &W23dStage::Windows[0];
	PhoneEntryType entry;
	PhoneEntryDialog editor;
	editor.Window = dialog;
	editor.Entry = &entry;
	editor.Result = -1;
	W23dStage::Values[0] = reinterpret_cast<std::intptr_t>(&editor);
	auto command = [dialog](int id, unsigned code) {
		return PhoneEntryDialog::Dialog_Proc(dialog, 0x111, static_cast<std::uintptr_t>(id) | (code << 16),
			reinterpret_cast<std::intptr_t>(W23dStage::Item(id)));
	};

	Check("proc: WM_ERASEBKGND, the standard 1", PhoneEntryDialog::Dialog_Proc(dialog, 0x14, 0, 0) == 1);
	Fresh();
	Check("proc: 0x497, 0", PhoneEntryDialog::Dialog_Proc(dialog, 0x497, 0, 0) == 0);
	std::vector<W23dStage::Call> sent = W23dStage::Calls('S');
	Check("proc: 0x497, the standard 0x4A9, then both edits limited to 20", sent.size() == 3
		&& sent[0].Window == dialog && sent[0].Message == 0x4A9 && Sent(sent[1], 0x5E5, 0xC5, 0x14)
		&& Sent(sent[2], 0x5DF, 0xC5, 0x14));

	Fresh();
	NumberText = " 123  ";
	Check("proc: the number trimmed, 0", command(0x5DF, 0x200) == 0);
	sent = W23dStage::Calls('S');
	Check("proc: the number read (0x40) and set", sent.size() == 2 && Sent(sent[0], 0x5DF, 0x4B5, 0x40)
		&& Sent(sent[1], 0x5DF, 0x4B4, 0) && NarrowSent == std::vector<std::string>{"123"});
	Fresh();
	NameText = u" al  ";
	command(0x5E5, 0x501);
	sent = W23dStage::Calls('S');
	Check("proc: the name read (0x40) and set trimmed", sent.size() == 2 && Sent(sent[0], 0x5E5, 0x4B3, 0x40)
		&& Sent(sent[1], 0x5E5, 0x4B2, 0) && WideSent == std::vector<std::u16string>{u"al"});
	Fresh();
	command(0x5E5, 0x300);
	command(0x5DF, 0);
	Check("proc: other codes, nothing", W23dStage::Log.empty());

	command(0x5E3, 1);
	Check("proc: cancel, code 1, nothing", editor.Result == -1);
	command(0x5E3, 0);
	Check("proc: cancel, Result 2", editor.Result == 2);
	editor.Result = -1;
	command(0x5E4, 1);
	Check("proc: OK, code 1, nothing", editor.Result == -1);
	NameText = u"cy";
	NumberText = "77";
	Checked = 0;
	command(0x5E4, 0);
	Check("proc: OK, read, Result 1", editor.Result == 1 && Name_Of(entry) == u"CY" && std::strcmp(entry.Number, "77") == 0);

	Fresh();
	command(0x663, 0);
	Check("proc: the defaults, code 0, nothing", W23dStage::Log.empty());
	command(0x663, 1);
	sent = W23dStage::Calls('S');
	Check("proc: the defaults on, custom off", sent.size() == 2 && Sent(sent[0], 0x663, 0xF1, 1) && Sent(sent[1], 0x664, 0xF1, 0));
	Fresh();
	command(0x664, 0);
	Check("proc: custom, code 0, nothing", W23dStage::Log.empty());

	// The serial settings editor (the dialog 0xED, cancelled on its first
	// round) on the editor's settings: its answer dropped, the dialog
	// hidden around it, the settings kept. Its controls read the session's
	// four wait texts; it adds "ATZ" to the empty init strings.
	SessionClass & session = SessionClass::Instance;
	session.LoadWaitTexts();
	session.InLobby = true;
	CallBackProbe::Probe callback([] {});
	W23dStage::OnPump = [](int) {
		if (!W23dStage::Opened.empty() && W23dStage::Opened.back().Template == 0xED) {
			W23dStage::Press(2);
		}
	};
	editor.Settings = Custom();
	Check("proc: custom, 0", command(0x664, 1) == 0);
	Check("proc: custom, the editor 0xED run", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xED
		&& W23dStage::Destroyed.size() == 1);
	Check("proc: custom, cancelled, the settings kept", editor.Settings.Port == 0x2F8 && editor.Settings.Baud == 9600
		&& std::strcmp(editor.Settings.ModemName, "Hayes") == 0);
	std::vector<W23dStage::Call> const & log = W23dStage::Log;
	bool ok = log.size() > 6;
	if (ok) {
		ok = Sent(log[0], 0x664, 0xF1, 1) && Sent(log[1], 0x663, 0xF1, 0);
		ok = ok && log[2].Kind == 'U' && log[2].Window == dialog;
		ok = ok && log[3].Kind == 'W' && log[3].Window == dialog && log[3].WParam == 0;
		ok = ok && log[4].Kind == 'U' && log[4].Window == Game::hWnd;
		ok = ok && log.back().Kind == 'W' && log.back().Window == dialog && log.back().WParam == 5;
	}
	Check("proc: custom on, the defaults off, hidden, edited, shown", ok);
	W23dStage::OnPump = nullptr;
	session.InLobby = false;
	for (int i = 0; i < session.InitStrings.Count; ++i) {
		::operator delete(session.InitStrings.Items[i]);
	}
	session.InitStrings.Clear();
	for (int i = 0; i < session.WaitTexts.Count; ++i) {
		std::free(session.WaitTexts.Items[i]);
	}
	session.WaitTexts.Clear();
	Fresh();
	Check("proc: another id, 0", command(0x5E0, 0) == 0 && W23dStage::Log.empty());
	Check("proc: another message, 0", PhoneEntryDialog::Dialog_Proc(dialog, 0x200, 0, 0) == 0);
	W23dStage::Remove();
}

void TestRun()
{
	SessionClass::Instance.InLobby = true;
	int idles = 0;
	CallBackProbe::Probe callback([&idles] { ++idles; });
	PhoneEntryType entry;
	std::memcpy(entry.Name, u"OLD", sizeof u"OLD");
	std::strcpy(entry.Number, "1");
	entry.Settings = Custom();

	// OK on the loop's first pump round. The lent input manager
	// (w24u_b_standins.h) pumps twice when the dialog comes to the front
	// (UI::FocusOnWindow: rounds 0 and 1) and twice as it ends.
	W23dStage::Install([](int round) {
		if (round == 2) {
			W23dStage::Press(0x5E4);
		}
	});
	W23dStage::Answer = Answer;
	NameText = u"new";
	NumberText = "2";
	Checked = 1;
	PhoneEntryDialog editor;
	Check("run: OK, true", editor.Run(&entry));
	Check("run: the dialog 0xEF made", W23dStage::Opened.size() == 1 && W23dStage::Opened[0].Template == 0xEF
		&& W23dStage::Opened[0].Proc == &PhoneEntryDialog::Dialog_Proc);
	Check("run: the dialog ended", W23dStage::Destroyed.size() == 1 && W23dStage::Destroyed[0] == editor.Window);
	Check("run: Result 1, the entry", editor.Result == 1 && editor.Entry == &entry);
	Check("run: the entry read", Name_Of(entry) == u"NEW" && std::strcmp(entry.Number, "2") == 0
		&& entry.Settings.Port == 0x2F8);
	std::vector<W23dStage::Call> const sent = W23dStage::Calls('S');
	Check("run: the controls set first", sent.size() >= 4 && Sent(sent[0], 0x5E5, 0x4B2, 0)
		&& Sent(sent[2], 0x664, 0xF1, 1) && Sent(sent[3], 0x663, 0xF1, 0));
	std::vector<W23dStage::Call> const shown = W23dStage::Calls('W');
	Check("run: shown", !shown.empty() && shown[0].Window == editor.Window && shown[0].WParam == 1);
	Check("run: one round (and the two at each end)", W23dStage::Rounds == 5);
	Check("run: the dialog stack empty again", UI::DialogCount == 0);
	W23dStage::Remove();

	// Cancel on the loop's third round (after the two at the front).
	W23dStage::Install([](int round) {
		if (round == 4) {
			W23dStage::Press(0x5E3);
		}
	});
	W23dStage::Answer = Answer;
	NameText = u"other";
	Check("run: cancel, false", !editor.Run(&entry));
	Check("run: cancel, Result 2, three rounds", editor.Result == 2 && W23dStage::Rounds == 7);
	Check("run: cancel, the entry kept", Name_Of(entry) == u"NEW");
	W23dStage::Remove();

	// No entry: false, no dialog.
	W23dStage::Install();
	Check("run: no entry, false", !editor.Run(nullptr) && W23dStage::Opened.empty());
	// No dialog: Result not set, the last one answers (1 here).
	editor.Result = 1;
	W23dStage::Missing.push_back(0xEF);
	PhoneEntryType other;
	Check("run: no dialog, the old Result's answer", editor.Run(&other) && W23dStage::Opened.empty()
		&& editor.Window == nullptr && editor.Entry == &entry);
	editor.Result = 2;
	Check("run: no dialog, Result 2, false", !editor.Run(&other));
	W23dStage::Remove();
	Check("run: the loop idled", idles >= 4);
	SessionClass::Instance.InLobby = false;
}

} // namespace

int main()
{
	W20wStrings::Scope strings({{"TXT_NONAME", u"No name"}});
	TestSetControls();
	TestReadControls();
	TestProcedure();
	TestRun();
	if (failures != 0) {
		std::printf("%d failures\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
