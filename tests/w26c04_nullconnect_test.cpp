// Wave 26 (w26c04): the modem and null-modem connection dialog
// (NullModemDialogs::Connection_Dialog, 0x5EF4E0). The dialogs are staged
// by W23dStage; the pump plays the user: it gives the connection dialog
// the buttons of the scenario in turn (Cancel, 2, when they run out),
// answers the phone book (its Result), the settings editor (its Settings
// and Result) and presses each box's button (0x5AE). The lobbies'
// dialogs (0xF1 host, 0xF2 guest) are missing, so their setups answer
// false at once; the session's GameMode and link kind are noted when they
// are asked for. The serial port object is the game's WinModemClass over a
// stand-in Platform::Comm device (COM ports open as handle 7 unless the
// scenario refuses them; SetCommState fails, so the modem's failsafe mode
// and with it the modem search fail; each read of the port's errors is a
// tick of the stopwatch, which stands). The connection is a stand-in
// NullModemConnClass: it records the hellos sent and hands out the
// replies the scenario queued, counted from the moment DTR is lowered;
// an acknowledged send stays queued (Num_Send) until the scenario's tick.
// The system clock advances one tick (16 ms) per reading. Expected values
// by hand from the disassembly.
// VERIFIES 0x5EF4E0
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"
#include "w23d_stage.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/commbufferclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemconnclass.h"
#include "ipx/nullmodemdialogs.h"
#include "messagelist/messagelistclass.h"
#include "platform/comm.h"
#include "platform/commbreak.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "serial/winmodemclass.h"
#include "session/phonebookdialog.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/serialsettingsdialog.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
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

using V = std::vector<std::string>;

V Events;
void Note(std::string const & event)
{
	Events.push_back(event);
}

// Whether `wanted` appear in Events in this order (others between).
bool In_Order(V const & wanted)
{
	std::size_t at = 0;
	for (std::string const & event : Events) {
		if (at < wanted.size() && event == wanted[at]) {
			++at;
		}
	}
	return at == wanted.size();
}

bool Has(std::string const & event)
{
	return std::find(Events.begin(), Events.end(), event) != Events.end();
}

void Print_Events()
{
	for (std::string const & event : Events) {
		std::printf("  %s\n", event.c_str());
	}
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

std::string Text(char const * label, int line)
{
	return Narrow(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\NullDlg.CPP", line));
}

int Now()
{
	return TickStopwatch::Instance.Accumulated;
}

// ---- The system clock: one tick per reading.

unsigned Clock = 5000;

// ---- The serial device.

int OpenAnswer = 7;
int Lowered = -1; // the stopwatch when DTR was lowered (EscapeCommFunction 6)

class Device : public Platform::CommDevice
{
public:
	int Open(char const * name) override
	{
		// The port's device name without its \\.\ prefix.
		std::string port = name != nullptr ? name : "(none)";
		if (port.rfind("\\\\.\\", 0) == 0) {
			port.erase(0, 4);
		}
		Note("open " + port);
		return OpenAnswer;
	}
	bool Close(int) override { return true; }
	bool Get_State(int, Platform::CommState *) override { return true; }
	bool Set_State(int, Platform::CommState const *) override { return false; }
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
		++TickStopwatch::Instance.Accumulated;
		*errors = 0;
		status->Flags = 0;
		status->InQueue = 0;
		status->OutQueue = 0;
		return true;
	}
	bool Read(int, void *, unsigned, unsigned * read, Platform::CommOverlapped *) override
	{
		*read = 0;
		return false;
	}
	bool Write(int handle, void const * buffer, unsigned count, unsigned * written, Platform::CommOverlapped *) override
	{
		Note("write " + std::to_string(handle) + " " + std::string(static_cast<char const *>(buffer), count));
		*written = count;
		return true;
	}
	bool Escape(int handle, unsigned function) override
	{
		// Only the cable's own (right after its break): the port's close
		// may lower DTR too.
		if (function == 6 && !Events.empty() && Events.back().rfind("break off", 0) == 0) {
			Note("dtr off " + std::to_string(handle));
			Lowered = Now();
		}
		return true;
	}
	unsigned Last_Error() override { return 0; }
};

// ---- The connection.

struct Sent
{
	int Command;
	int Color;
	int Time;
	int Ack;
	int At;
	bool Zero; // the other bytes zero
};

struct Reply
{
	int At;          // ticks after DTR was lowered
	int Command;
	int TimeDelta;   // added to the last hello's time (or to 0 without one)
	int Byte;        // -1: the last hello's byte
};

struct Connection : NullModemConnClass
{
	Connection() : NullModemConnClass(4, 4, 0x100, 0x1234) {}

	int Send_Packet(void const * buf, int buflen, int ack_req, unsigned char) override
	{
		unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
		int command = 0;
		int time = 0;
		std::memcpy(&command, bytes, 4);
		std::memcpy(&time, bytes + 0x92, 4);
		bool zero = buflen == 0xFA;
		for (int i = 4; zero && i < buflen; ++i) {
			zero = i == 0x18 || (i >= 0x92 && i < 0x96) || bytes[i] == 0;
		}
		Sends.push_back(Sent{command, bytes[0x18], time, ack_req, Now(), zero});
		if (ack_req != 0) {
			Queue->SendQueued = 1;
		}
		return 1;
	}
	int Get_Packet(void * buf, int * buflen) override
	{
		if (Replies.empty() || Lowered < 0 || Now() < Lowered + Replies.front().At) {
			return 0;
		}
		Reply const reply = Replies.front();
		Replies.erase(Replies.begin());
		unsigned char * const bytes = static_cast<unsigned char *>(buf);
		std::memset(bytes, 0, 0xFA);
		std::memcpy(bytes, &reply.Command, 4);
		int const time = (Sends.empty() ? 0 : Sends.back().Time) + reply.TimeDelta;
		std::memcpy(bytes + 0x92, &time, 4);
		bytes[0x18] = static_cast<unsigned char>(reply.Byte < 0 ? (Sends.empty() ? 0 : Sends.back().Color) : reply.Byte);
		*buflen = 0xFA;
		++Handed;
		return 1;
	}
	int Service() override
	{
		if (AckAt >= 0 && Lowered >= 0 && Now() >= Lowered + AckAt) {
			Queue->SendQueued = 0;
		}
		return 0;
	}

	std::vector<Sent> Sends;
	std::vector<Reply> Replies;
	int AckAt = -1; // ticks after DTR was lowered; -1 never
	int Handed = 0;
};

Connection * connection = nullptr;

// ---- The user.

std::vector<int> Commands;      // the connection dialog's buttons in turn
int PhoneResult = 2;            // the phone book's answer
int EditorResult = 2;           // the settings editor's
SerialSettingsType EditorSettings;
std::function<void()> OnStatus; // each round of the cable's status dialog
std::size_t LastBox = 0;        // the box answered last (its place in Opened, plus 1)
V Texts;                        // the texts given to controls (0x4B2): "id text"

struct Found
{
	unsigned Template = 0;
	std::size_t Index = 0;
};

Found Template_Of(void * window)
{
	for (std::size_t i = W23dStage::Opened.size(); i-- > 0;) {
		if (&W23dStage::Windows[i % W23dStage::Count] == window) {
			return Found{W23dStage::Opened[i].Template, i};
		}
	}
	return Found{};
}

// The stage pumps while a dialog is focused (the input manager) and while
// it ends too: the connection dialog's first button is given before its
// settings are checked (lost to them when the settings come first), and one
// more (Cancel, unused) while it ends.
void Pump(int)
{
	void * const top = UI::GetTopDialog();
	Found const found = Template_Of(top);
	switch (found.Template) {
	case 0xCE:
		if (found.Index + 1 > LastBox) {
			LastBox = found.Index + 1;
			WWMessageBox::DialogProc(top, 0x111, 0x5AE, 0);
		}
		break;
	case 0xEC: {
		int * const word = reinterpret_cast<int *>(Platform::Get_Window_Long(top, 8));
		if (*word < 0) {
			int command = 2;
			if (!Commands.empty()) {
				command = Commands.front();
				Commands.erase(Commands.begin());
			}
			Note("button " + std::to_string(command));
			*word = command;
		}
		break;
	}
	case 0xEE:
		// Its OK as Choose_Number answers it: the entry chosen (the last
		// one added).
		if (PhoneResult == 1) {
			SessionClass::Instance.PhoneIndex = SessionClass::Instance.PhoneBook.Count - 1;
		}
		reinterpret_cast<PhoneBookDialogClass *>(Platform::Get_Window_Long(top, 8))->Result = PhoneResult;
		break;
	case 0xED: {
		auto * const editor = reinterpret_cast<SerialSettingsDialog *>(Platform::Get_Window_Long(top, 8));
		editor->Settings = EditorSettings;
		editor->Result = EditorResult;
		break;
	}
	case 0xF0:
		if (OnStatus) {
			OnStatus();
		}
		break;
	default:
		break;
	}
}

void * (*StageFind)(void *, char const *, char const *) = nullptr;
int MovedY = 0;

void Fresh()
{
	W23dStage::Install(&Pump);
	W23dStage::Missing = {0xF1, 0xF2};
	StageFind = Platform::FindResourceHandler;
	Platform::FindResourceHandler = [](void * module, char const * name, char const * type) -> void * {
		unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name));
		SessionClass const & session = SessionClass::Instance;
		if (id == 0xF1 || id == 0xF2) {
			Note((id == 0xF1 ? std::string("host") : std::string("guest")) + " mode " + std::to_string(session.GameMode)
				+ " kind " + std::to_string(session.unknown_28F8));
		} else {
			Note("dialog " + std::to_string(id));
		}
		return StageFind(module, name, type);
	};
	W23dStage::Answer = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam) -> std::intptr_t {
		if (message == 0x4B2 && lParam != 0) {
			std::uintptr_t const value = reinterpret_cast<std::uintptr_t>(window);
			Texts.push_back(std::to_string(value - 0x10000) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		}
		return 0;
	};
	Platform::WindowRectHandler = [](void *, LTRBStruct * rect) {
		*rect = LTRBStruct{10, 20, 110, 220};
		return 1;
	};
	Platform::MoveWindowHandler = [](void *, int, int y, int, int, int) {
		MovedY = y;
		return 1;
	};
	Events.clear();
	Texts.clear();
	Commands.clear();
	PhoneResult = 2;
	EditorResult = 2;
	OnStatus = nullptr;
	LastBox = 0;
	OpenAnswer = 7;
	Lowered = -1;
	MovedY = 0;
	connection->Sends.clear();
	connection->Replies.clear();
	connection->AckAt = -1;
	connection->Handed = 0;
	NullModemDialogs::Cancelled = false;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.unknown_28F8 = 9;
	session.SerialDefaults = SerialSettingsType();
	session.SerialDefaults.Port = 0x3F8;
	session.SerialDefaults.IRQ = 4;
	session.SerialDefaults.Baud = 9600;
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 1000;
}

// The texts a box got: its message, then its button.
V Box(char const * label, int line)
{
	return V{"1456 " + Text(label, line), "1454 " + Text("TXT_OK", line)};
}

// The connection dialog's ShowWindow commands, in turn.
std::vector<std::uintptr_t> Shows()
{
	std::vector<std::uintptr_t> out;
	for (W23dStage::Call const & call : W23dStage::Calls('W')) {
		if (call.Window == &W23dStage::Windows[0]) {
			out.push_back(call.WParam);
		}
	}
	return out;
}

// The port buttons' EnableWindow values, in turn.
std::vector<std::uintptr_t> Port_Buttons()
{
	std::vector<std::uintptr_t> out;
	for (W23dStage::Call const & call : W23dStage::Calls('E')) {
		if (call.Window == W23dStage::Item(0x653) || call.Window == W23dStage::Item(0x654)
			|| call.Window == W23dStage::Item(0x655)) {
			out.push_back(call.WParam);
		}
	}
	return out;
}

bool Has_Texts(V const & wanted)
{
	return std::search(Texts.begin(), Texts.end(), wanted.begin(), wanted.end()) != Texts.end();
}

// ---- Scenarios.

void TestNoDialog()
{
	Fresh();
	W23dStage::Missing = {0xEC};
	Check("no dialog: 0", NullModemDialogs::Connection_Dialog() == 0);
	Check("no dialog: nothing else", Events == (V{"dialog 236"}) && W23dStage::Opened.empty());
}

void TestCancel()
{
	// Complete settings with a port that opens: no settings first; Cancel.
	Fresh();
	int const result = NullModemDialogs::Connection_Dialog();
	Check("cancel: 0", result == 0);
	Check("cancel: the button, the port tried", Events == (V{"dialog 236", "button 2", "open COM1", "button 2"}));
	Check("cancel: moved down by the hidden surface's height", MovedY == (20 - 400) / 2 + 0x93);
	Check("cancel: ended", W23dStage::Destroyed.size() == 1 && W23dStage::Destroyed[0] == &W23dStage::Windows[0]);
	std::vector<std::uintptr_t> const shows = Shows();
	Check("cancel: never hidden", std::count(shows.begin(), shows.end(), 0u) == 0);
	// Another button (the procedure keeps only these; 0x656 is not one of
	// the table's): 0 too.
	Fresh();
	Commands = {0x656};
	Check("another button: 0", NullModemDialogs::Connection_Dialog() == 0
		&& Events == (V{"dialog 236", "button 1622", "open COM1", "button 2"}));
}

void TestSettingsFirst()
{
	// No port: the settings first (the editor missing: not written); the
	// port buttons disabled; then Cancel.
	Fresh();
	SessionClass & session = SessionClass::Instance;
	session.SerialDefaults.Port = 0;
	W23dStage::Missing = {0xED, 0xF1, 0xF2};
	Check("settings first: 0", NullModemDialogs::Connection_Dialog() == 0);
	Check("settings first: the button lost, the editor, then the button",
		Events == (V{"dialog 236", "button 2", "dialog 237", "button 2", "button 2"}));
	Check("settings first: hidden, shown again", Shows() == (std::vector<std::uintptr_t>{1, 0, 5}));
	std::vector<W23dStage::Call> const updates = W23dStage::Calls('U');
	Check("settings first: the game's window updated", updates.size() == 1 && updates[0].Window == Game::hWnd);
	Check("settings first: the port buttons disabled", Port_Buttons() == (std::vector<std::uintptr_t>{0, 0, 0}));

	// IRQ -1, Baud -1, a port that does not open: the settings first too.
	for (int which = 0; which < 3; ++which) {
		Fresh();
		W23dStage::Missing = {0xED, 0xF1, 0xF2};
		if (which == 0) {
			session.SerialDefaults.IRQ = -1;
		} else if (which == 1) {
			session.SerialDefaults.Baud = -1;
		} else {
			OpenAnswer = -1;
		}
		NullModemDialogs::Connection_Dialog();
		Check("settings first: incomplete or not opening", Has("dialog 237"));
	}

	// The editor's OK: the settings taken and written (RA2MD.INI), the
	// buttons enabled with them.
	Fresh();
	session.SerialDefaults.Port = 0;
	EditorSettings = SerialSettingsType();
	EditorSettings.Port = 0x2F8;
	EditorSettings.IRQ = 3;
	EditorSettings.Baud = 19200;
	EditorResult = 1;
	std::remove("RA2MD.INI");
	Check("settings OK: 0", NullModemDialogs::Connection_Dialog() == 0);
	struct stat status;
	Check("settings OK: taken and written", session.SerialDefaults.Port == 0x2F8 && session.SerialDefaults.Baud == 19200
		&& stat("RA2MD.INI", &status) == 0);
	Check("settings OK: the port buttons enabled", Port_Buttons() == (std::vector<std::uintptr_t>{1, 1, 1})
		&& Has("open COM2"));
	std::remove("RA2MD.INI");
}

PhoneEntryType * Add_Entry(int port, int waitIndex, char const * waitString, char const * number)
{
	auto * const entry = new PhoneEntryType;
	entry->Settings.Port = port;
	entry->Settings.IRQ = 5;
	entry->Settings.Baud = 9600;
	entry->Settings.CallWaitStringIndex = waitIndex;
	std::strcpy(entry->Settings.CallWaitString, waitString);
	std::strcpy(entry->Number, number);
	SessionClass::Instance.PhoneBook.AddItem(entry);
	return entry;
}

void Drop_Entries()
{
	DynamicVectorClass<PhoneEntryType *> & book = SessionClass::Instance.PhoneBook;
	while (book.Count != 0) {
		delete book.Items[0];
		book.RemoveItem(0);
	}
}

void TestDial()
{
	SessionClass & session = SessionClass::Instance;
	// The phone book cancelled: shown again, the next round.
	Fresh();
	Commands = {0x653};
	PhoneResult = 2;
	Check("dial, book cancelled: 0", NullModemDialogs::Connection_Dialog() == 0);
	Check("dial, book cancelled: the book, shown again", In_Order({"button 1619", "dialog 238", "button 2"})
		&& Shows() == (std::vector<std::uintptr_t>{1, 0, 5}));

	// An entry without its own port: the defaults' settings (COM1) and
	// with them their call waiting (the session's second text, not the
	// entry's own string), then the entry's number; dialled: the modem not
	// found (its failsafe mode fails), the box, the next round.
	Fresh();
	Commands = {0x653};
	PhoneResult = 1;
	session.SerialDefaults.CallWaitStringIndex = 1;
	Add_Entry(0, 3, "#99,", "5551234");
	std::strcpy(NullModemDialogs::DialNumber, "junk");
	Check("dial: 0", NullModemDialogs::Connection_Dialog() == 0);
	Check("dial: the defaults' port opened", In_Order({"button 1619", "dialog 238", "open COM1", "button 2"}));
	Check("dial: the number", std::strcmp(NullModemDialogs::DialNumber, "*70,5551234") == 0);
	Check("dial: not found", Has_Texts(Box("TXT_UNABLE_FIND_MODEM", 0x1A24)) && session.GameMode == 0
		&& session.unknown_28F8 == 9 && !Has("host mode 1 kind 2"));
	Check("dial: hidden, shown again", Shows() == (std::vector<std::uintptr_t>{1, 0, 5}));
	Drop_Entries();

	// An entry with its own port (COM2) and a session's call waiting text.
	Fresh();
	Commands = {0x653};
	PhoneResult = 1;
	Add_Entry(0x2F8, 0, "", "5550000"); // the session's first text, "*82,"
	NullModemDialogs::Connection_Dialog();
	Check("dial, own port: COM2", In_Order({"button 1619", "open COM2"}));
	Check("dial, own port: the session's text", std::strcmp(NullModemDialogs::DialNumber, "*82,5550000") == 0);
	Drop_Entries();

	// The port not opening: TXT_SELECT_SETTINGS, the next round.
	Fresh();
	Commands = {2, 0x653}; // the first lost to the settings
	PhoneResult = 1;
	Add_Entry(0, 3, "", "1");
	std::strcpy(NullModemDialogs::DialNumber, "kept");
	OpenAnswer = -1;
	// The defaults' port does not open either, so the settings come first
	// (the editor missing).
	W23dStage::Missing = {0xED, 0xF1, 0xF2};
	NullModemDialogs::Connection_Dialog();
	Check("dial, no port: the box", Has_Texts(Box("TXT_SELECT_SETTINGS", 0x16A6))
		&& std::strcmp(NullModemDialogs::DialNumber, "kept") == 0);
	Drop_Entries();
}

void TestAnswer()
{
	SessionClass & session = SessionClass::Instance;
	Fresh();
	Commands = {0x654};
	Check("answer: 0", NullModemDialogs::Connection_Dialog() == 0);
	Check("answer: the port made again and opened", In_Order({"button 1620", "open COM1", "button 2"}));
	Check("answer: not found", Has_Texts(Box("TXT_UNABLE_FIND_MODEM", 0x1B03)) && session.GameMode == 0
		&& !Has("guest mode 1 kind 3"));
	Fresh();
	Commands = {2, 0x654}; // the first lost to the settings
	W23dStage::Missing = {0xED, 0xF1, 0xF2};
	OpenAnswer = -1;
	NullModemDialogs::Connection_Dialog();
	Check("answer, no port: the box", Has_Texts(Box("TXT_SELECT_SETTINGS", 0x16C9)));
}

// The cable scenario run: the cable's button, then Cancel.
void Cable()
{
	Commands = {0x655};
	Check("cable: 0", NullModemDialogs::Connection_Dialog() == 0);
}

std::vector<std::string> Breaks;
unsigned BreakClock[2] = {0, 0};

void TestCable()
{
	SessionClass & session = SessionClass::Instance;
	Platform::CommBreakHandler = [](int handle, bool on) {
		Note(std::string(on ? "break on " : "break off ") + std::to_string(handle));
		BreakClock[on ? 0 : 1] = Clock;
		return true;
	};

	// The other side's hello heard at once: 30 ticks served, the guest.
	Fresh();
	connection->Replies = {Reply{10, 100, 0, 0}};
	Cable();
	bool const opening = In_Order({"button 1621", "open COM1", "break on 7", "write 7 ATH\r", "break off 7"})
		&& Has("dtr off 7") && Events[std::find(Events.begin(), Events.end(), "dtr off 7") - Events.begin() - 1] == "break off 7";
	Check("cable: the break, ATH, DTR lowered", opening);
	if (!opening) {
		Print_Events();
	}
	Check("cable: 122 clock readings under the break", BreakClock[1] - BreakClock[0] == 0x7A);
	Check("cable, heard: the guest", Has("guest mode 2 kind 1") && session.GameMode == 0 && connection->Sends.empty());
	Check("cable, heard: 30 ticks served after", Now() >= Lowered + 10 + 30);
	Check("cable, heard: hidden, shown again", Shows() == (std::vector<std::uintptr_t>{1, 0, 5}));

	// Nothing for 80 ticks: this side's hello, acknowledged; a later
	// answer: the guest.
	Fresh();
	connection->Replies = {Reply{85, 100, 1, 0}};
	Cable();
	bool const hello = connection->Sends.size() == 1 && connection->Sends[0].Command == 100
		&& connection->Sends[0].Ack == 1 && connection->Sends[0].Time == Lowered + 80
		&& connection->Sends[0].At == Lowered + 80 && connection->Sends[0].Zero;
	Check("cable: the hello after 80 ticks", hello);
	if (!hello && !connection->Sends.empty()) {
		std::printf("  sent at %d time %d (lowered %d)\n", connection->Sends[0].At, connection->Sends[0].Time, Lowered);
	}
	Check("cable, later answer: the guest", Has("guest mode 2 kind 1") && !Has("dialog 240"));

	// The same time and byte: a loopback.
	Fresh();
	connection->Replies = {Reply{90, 100, 0, -1}};
	Cable();
	Check("cable, loopback: the box", Has_Texts(Box("TXT_MODEM_OR_LOOPBACK", 0x16EC)) && !Has("guest mode 2 kind 1")
		&& !Has("host mode 2 kind 0") && session.GameMode == 0);

	// The same time, byte 255: greater (the guest) unless this side's is
	// 255 (a loopback).
	Fresh();
	connection->Replies = {Reply{90, 100, 0, 255}};
	Cable();
	bool const top = !connection->Sends.empty() && connection->Sends[0].Color == 255;
	Check("cable, byte 255", top ? Has_Texts(Box("TXT_MODEM_OR_LOOPBACK", 0x16EC)) : Has("guest mode 2 kind 1"));

	// The same time, byte 0: smaller (on to the wait; acknowledged,
	// nothing more heard: the host) unless this side's is 0.
	Fresh();
	connection->Replies = {Reply{90, 100, 0, 0}};
	connection->AckAt = 120;
	Cable();
	bool const bottom = !connection->Sends.empty() && connection->Sends[0].Color == 0;
	Check("cable, byte 0", bottom ? Has_Texts(Box("TXT_MODEM_OR_LOOPBACK", 0x16EC))
								   : (Has("dialog 240") && Has("host mode 2 kind 0")));

	// An earlier answer: on to the wait (TXT_WAITING_CONNECT, Cancel);
	// acknowledged at 150 with nothing more: the host.
	Fresh();
	connection->Replies = {Reply{90, 100, -1, 0}};
	connection->AckAt = 150;
	Cable();
	Check("cable, earlier: the wait's texts", Has_Texts(V{"1456 " + Text("TXT_WAITING_CONNECT", 0x1895),
		"1472 " + Text("TXT_CANCEL", 0x1895)}));
	Check("cable, earlier: the host after the acknowledgement", Has("host mode 2 kind 0") && Now() >= Lowered + 150
		&& session.GameMode == 0 && W23dStage::Destroyed.size() == 2);

	// No answer in 80 ticks: the wait; acknowledged, then not a hello:
	// nobody.
	Fresh();
	connection->Replies = {Reply{200, 7, 0, 0}};
	connection->AckAt = 200;
	Cable();
	Check("cable, not a hello: nobody", Has("dialog 240") && !Has("host mode 2 kind 0") && !Has("guest mode 2 kind 1")
		&& connection->Handed == 1);

	// In the wait: a later hello after the acknowledgement: the guest.
	Fresh();
	connection->Replies = {Reply{300, 100, 5, 0}};
	connection->AckAt = 300;
	Cable();
	Check("cable, wait, later hello: the guest", Has("dialog 240") && Has("guest mode 2 kind 1"));

	// In the wait: an earlier hello keeps waiting (30 ticks served), then
	// nothing more: the host.
	Fresh();
	connection->Replies = {Reply{300, 100, -5, 0}};
	connection->AckAt = 300;
	Cable();
	Check("cable, wait, earlier hello: then the host", Has("host mode 2 kind 0") && connection->Handed == 1
		&& Now() >= Lowered + 330);

	// In the wait: the same time and byte: a loopback.
	Fresh();
	connection->Replies = {Reply{300, 100, 0, -1}};
	connection->AckAt = 300;
	Cable();
	Check("cable, wait, loopback", Has("dialog 240") && Has_Texts(Box("TXT_MODEM_OR_LOOPBACK", 0x16EC)));

	// Cancelled in the wait: nobody.
	Fresh();
	OnStatus = []() {
		if (Now() >= Lowered + 400) {
			NullModemDialogs::Cancelled = true;
		}
	};
	Cable();
	Check("cable, cancelled: nobody", Has("dialog 240") && !Has("host mode 2 kind 0") && Now() < Lowered + 500);

	// Never acknowledged: 3,600 ticks of waiting, then nobody.
	Fresh();
	Cable();
	Check("cable, not acknowledged: nobody after 3,600 ticks", !Has("host mode 2 kind 0")
		&& Now() >= Lowered + 160 + 0xE10);

	// The wait's dialog not made: nobody at once.
	Fresh();
	W23dStage::Missing = {0xF0, 0xF1, 0xF2};
	Cable();
	Check("cable, no wait dialog: nobody", !Has("host mode 2 kind 0") && Now() < Lowered + 200
		&& connection->Sends.size() == 1);

	// The port not opening: TXT_SELECT_SETTINGS (the settings first, the
	// editor missing), no break.
	Fresh();
	W23dStage::Missing = {0xED, 0xF1, 0xF2};
	OpenAnswer = -1;
	Commands = {2, 0x655}; // the first lost to the settings
	NullModemDialogs::Connection_Dialog();
	Check("cable, no port: the box", Has_Texts(Box("TXT_SELECT_SETTINGS", 0x16F5)) && !Has("break on 7"));
	Platform::CommBreakHandler = nullptr;
}

} // namespace

int main()
{
	mkdir("w26c04_nullconnect.d", 0755);
	if (chdir("w26c04_nullconnect.d") != 0) {
		std::printf("FAIL no directory\n");
		return 1;
	}
	RulesClass::Instance = new RulesClass;
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
	static RectangleStruct none{0, 0, 0, 0};
	OwnerDraw::MainScreenRect = &none;
	OwnerDraw::SideTopRect = &none;
	OwnerDraw::ButtonBackgroundRect = &none;
	OwnerDraw::SmallButtonAnimRect = &none;
	OwnerDraw::SideBottomRect = &none;
	OwnerDraw::LowerScreenRect = &none;
	OwnerDraw::ButtonBackgroundCount = 0;
	OwnerDraw::FrameLoaded = true;
	struct Target : BSurface
	{
		Target() : BSurface(32, 20) {}
		bool Fill(unsigned) override { return true; }
		bool CopyFromWhole(Surface *, bool, bool) override { return true; }
	} hidden;
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;
	CallBackProbe::Probe callback{[]() {}};
	TimeGetTimeHandler = []() { return (Clock++) * 16u; };

	Device device;
	Platform::CommDevice * const savedComm = Platform::Comm;
	Platform::Comm = &device;
	WinModemClass::Instance = new WinModemClass; // made again by the dial and the answer
	NullModemClass & modem = NullModemClass::Instance;
	connection = new Connection;
	modem.Connection = connection;
	modem.SerialBufferSize = 0x100;
	modem.SerialBuffer = static_cast<char *>(::operator new(0x100));
	std::memset(modem.SerialBuffer, 0, 0x100);
	modem.SerialBufferUsed = 0;
	// The four call waiting texts the game always has (malloc'd: the
	// session frees them).
	for (char16_t const * text : {u"*82,", u"*70,", u"70#,", u""}) {
		std::size_t const length = std::char_traits<char16_t>::length(text) + 1;
		auto * const copy = static_cast<WideChar *>(std::malloc(length * sizeof(WideChar)));
		std::memcpy(copy, text, length * sizeof(WideChar));
		SessionClass::Instance.WaitTexts.AddItem(copy);
	}
	char echo[500] = {};
	modem.unknown_0C = echo;
	modem.unknown_10 = sizeof echo;

	TestNoDialog();
	TestCancel();
	TestSettingsFirst();
	TestDial();
	TestAnswer();
	TestCable();

	modem.Connection = nullptr;
	modem.Connected = 0;
	modem.unknown_0C = nullptr;
	::operator delete(modem.SerialBuffer);
	modem.SerialBuffer = nullptr;
	modem.SerialBufferSize = 0;
	delete connection;
	delete WinModemClass::Instance;
	WinModemClass::Instance = nullptr;
	Platform::Comm = savedComm;
	TimeGetTimeHandler = nullptr;
	W23dStage::Remove();
	Platform::WindowRectHandler = nullptr;
	Platform::MoveWindowHandler = nullptr;
	DSurface::Hidden = savedHidden;
	TickStopwatch::Instance.Accumulated = 0;
	if (chdir("..") != 0) {
		std::printf("FAIL no way back\n");
		return 1;
	}
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w26c04_nullconnect: ok\n");
	return 0;
}
