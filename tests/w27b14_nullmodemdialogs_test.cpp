// Four null-modem dialog helpers (wave 27, batch b14). Expected values by
// hand from the disassembly:
// - 0x5EFF00 Connection_Dialog_Proc(dialog, message, wParam, lParam)
//   (ret 0x10): UI::StandardWndProc's answer (0x622B50, fastcall) when
//   not 0 (it runs first for every message: for 0x497 it sends the dialog
//   0x4A9 and answers 0); for WM_COMMAND (0x111) the answer slot from GetWindowLong
//   (dialog, 8) (0x7E1474), read whatever wParam is, and wParam (all 32
//   bits, unsigned) stored there when it is 2 or above 0x651 and at most
//   0x655; for 0x497 the port buttons (0x5EFF70: SerialDefaults.Port 0,
//   so the buttons 0x653..0x655 disabled); 0 otherwise.
// - 0x5F0010 Open_Port(settings) (ECX): NullModemClass::Init (0x5F16E0 on
//   0xA8EA70) with the settings' Port (+0x00), IRQ (+0x04), ModemName
//   (+0x30), Baud (+0x08), parity 0, word length 8, stop bits 1; its
//   answer != 0. Init opens Port_Name(port) (0x2F8 "COM2"), or for port 1
//   the registry's port of the modem with that name, the name itself when
//   none has it.
// - 0x5F1350 Echo(char) (CL): while the count (0xA8EA84) is below the
//   size (0xA8EA80) minus one (signed), the character at the count in the
//   buffer (0xA8EA7C), a 0 after it, the count up.
// - 0x5F33B0 Abort(): Game::CallBack (0x48D080), Message_Pump (0x5D4D50),
//   the input manager's Check (0x54F000; its 16 bits); a key is taken
//   (0x54F720, which empties the whole queue) and Escape (0x1B) sets Cancelled (0xAC1344) and answers
//   -1000 (0xFFFFFC18); otherwise -1000 while Cancelled, else 0.
// VERIFIES 0x5EFF00
// VERIFIES 0x5F0010
// VERIFIES 0x5F1350
// VERIFIES 0x5F33B0
#include "w19l_callbackprobe.h"

#include "game/globals.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "lobby/registrykeys.h"
#include "platform/osversion.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"
#include "ui/inputmanagerclass.h"

#include <cstdint>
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

using V = std::vector<std::string>;
V Log;

char dialogWindow = 0;
void * const Dialog = &dialogWindow;
int AnswerSlot = 0;

void Install()
{
	Platform::DialogItemHandler = [](void * dialog, int id) -> void * {
		return dialog == Dialog ? reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id)) : nullptr;
	};
	Platform::EnableWindowHandler = [](void * window, int enable) {
		Log.push_back("enable " + std::to_string(static_cast<int>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000)
			+ " " + std::to_string(enable));
		return 1;
	};
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam)
		-> std::intptr_t {
		Log.push_back(std::string("send ") + (window == Dialog ? "dialog " : "other ") + std::to_string(message) + " "
			+ (reinterpret_cast<void *>(wParam) == Dialog ? "dialog " : "other ") + std::to_string(lParam));
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		Log.push_back(std::string("long ") + (window == Dialog ? "dialog " : "other ") + std::to_string(index));
		return reinterpret_cast<std::intptr_t>(&AnswerSlot);
	};
}

void TestDialogProc()
{
	using NullModemDialogs::Connection_Dialog_Proc;
	// WM_ERASEBKGND: StandardWndProc's 1, nothing else.
	Log.clear();
	Check("proc: 0x14, StandardWndProc's 1", Connection_Dialog_Proc(Dialog, 0x14, 2, 0) == 1 && Log.empty());

	struct Case
	{
		std::uintptr_t WParam;
		bool Stored;
	};
	for (Case const c : {Case{2, true}, Case{0x652, true}, Case{0x653, true}, Case{0x655, true}, Case{0, false},
			 Case{1, false}, Case{3, false}, Case{0x651, false}, Case{0x656, false}, Case{0x10002, false},
			 Case{0x10652, false}, Case{0xFFFFFFFFu, false}}) {
		Log.clear();
		AnswerSlot = -7;
		std::string const what = "proc: command " + std::to_string(c.WParam);
		Check(what.c_str(), Connection_Dialog_Proc(Dialog, 0x111, c.WParam, 0x1234) == 0
			&& Log == V{"long dialog 8"} && AnswerSlot == (c.Stored ? static_cast<int>(c.WParam) : -7));
	}

	// 0x497: StandardWndProc's message 0x4A9 (its 0), then the port buttons
	// (no port: disabled).
	SerialSettingsType & settings = SessionClass::Instance.SerialDefaults;
	SerialSettingsType const saved = settings;
	settings.Port = 0;
	Log.clear();
	AnswerSlot = -7;
	Check("proc: 0x497, the port buttons", Connection_Dialog_Proc(Dialog, 0x497, 2, 0) == 0
		&& Log == V{"send dialog 1193 dialog 1", "enable 1619 0", "enable 1620 0", "enable 1621 0"}
		&& AnswerSlot == -7);
	settings = saved;

	// Anything else: 0, nothing.
	Log.clear();
	Check("proc: other messages, 0", Connection_Dialog_Proc(Dialog, 0x200, 2, 0) == 0
		&& Connection_Dialog_Proc(Dialog, 0x496, 2, 0) == 0 && Log.empty() && AnswerSlot == -7);
}

struct FakePort : WinModemClass
{
	int Answer = 0;
	int Serial_Port_Open(char const * port, int baud, int parity, int wordLength, int stopBits) override
	{
		Log.push_back(std::string("open ") + (port != nullptr ? port : "(null)") + " " + std::to_string(baud) + " "
			+ std::to_string(parity) + " " + std::to_string(wordLength) + " " + std::to_string(stopBits));
		return Answer;
	}
};

void TestOpenPort()
{
	NullModemClass & modem = NullModemClass::Instance;
	FakePort * const port = new FakePort;
	WinModemClass * const lent = WinModemClass::Instance;
	WinModemClass::Instance = port;
	SerialSettingsType settings;
	settings.Port = 0x2F8;
	settings.IRQ = 3;
	settings.Baud = 19200;
	std::strcpy(settings.ModemName, "Hayes");

	Log.clear();
	port->Answer = -1;
	Check("open: refused, false", !NullModemDialogs::Open_Port(&settings) && Log == V{"open COM2 19200 0 8 1"}
		&& modem.PortHandle == -1);
	Log.clear();
	port->Answer = 7;
	settings.Baud = 57600;
	Check("open: opened, true", NullModemDialogs::Open_Port(&settings) && Log == V{"open COM2 57600 0 8 1"}
		&& modem.PortHandle == 7 && modem.Connected == 1);
	// A handle of 0 is a handle.
	Log.clear();
	port->Answer = 0;
	Check("open: handle 0, true", NullModemDialogs::Open_Port(&settings) && modem.PortHandle == 0);

	// Port 1: the modem's port from the registry by the settings' name.
	bool const wasWin9x = OSVersionClass::Instance.IsWin9x;
	OSVersionClass::Instance.IsWin9x = true;
	RegistryKeys::Clear();
	char const * const key = "System\\CurrentControlSet\\Services\\Class\\Modem\\0000";
	RegistryKeys::Set_String(RegistryKeys::LocalMachine, key, "Model", "Hayes");
	RegistryKeys::Set_String(RegistryKeys::LocalMachine, key, "AttachedTo", "COM3");
	settings.Port = 1;
	settings.IRQ = -1;
	settings.Baud = 9600;
	Log.clear();
	port->Answer = 4;
	Check("open: port 1, the named modem's port", NullModemDialogs::Open_Port(&settings)
		&& Log == V{"open COM3 9600 0 8 1"});
	std::strcpy(settings.ModemName, "Nobody");
	Log.clear();
	Check("open: port 1, no such modem, the name", NullModemDialogs::Open_Port(&settings)
		&& Log == V{"open Nobody 9600 0 8 1"});
	RegistryKeys::Clear();
	OSVersionClass::Instance.IsWin9x = wasWin9x;
	delete modem.unknown_34;
	modem.unknown_34 = nullptr;

	modem.Connected = 0;
	modem.PortHandle = -1;
	delete modem.Connection;
	modem.Connection = nullptr;
	WinModemClass::Instance = lent;
	delete port;
}

void TestEcho()
{
	NullModemClass & modem = NullModemClass::Instance;
	char * const savedBuffer = modem.unknown_0C;
	int const savedSize = modem.unknown_10;
	int const savedCount = modem.unknown_14;
	char buffer[8];

	// Size 4: three characters and the terminator; the fourth left out.
	std::memset(buffer, 'x', sizeof buffer);
	modem.unknown_0C = buffer;
	modem.unknown_10 = 4;
	modem.unknown_14 = 0;
	for (char c : {'a', 'b', 'c', 'd'}) {
		NullModemDialogs::Echo(c);
	}
	Check("echo: three and the terminator", std::memcmp(buffer, "abc\0xxxx", 8) == 0 && modem.unknown_14 == 3);

	// Size 1 (and 0): nothing.
	std::memset(buffer, 'x', sizeof buffer);
	modem.unknown_10 = 1;
	modem.unknown_14 = 0;
	NullModemDialogs::Echo('a');
	modem.unknown_10 = 0;
	NullModemDialogs::Echo('a');
	Check("echo: sizes 1 and 0, nothing", buffer[0] == 'x' && buffer[1] == 'x' && modem.unknown_14 == 0);

	// Signed: a count of -2 writes before the buffer's start.
	std::memset(buffer, 'x', sizeof buffer);
	modem.unknown_0C = buffer + 4;
	modem.unknown_10 = 2;
	modem.unknown_14 = -2;
	NullModemDialogs::Echo('p');
	NullModemDialogs::Echo('q');
	NullModemDialogs::Echo('r');
	Check("echo: signed counts", std::memcmp(buffer, "xxpqr\0xx", 8) == 0 && modem.unknown_14 == 1);

	modem.unknown_0C = savedBuffer;
	modem.unknown_10 = savedSize;
	modem.unknown_14 = savedCount;
}

int idles = 0;

void TestAbort()
{
	InputManagerClass input;
	InputManagerClass * const saved = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;
	char window = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &window;
	NullModemDialogs::Cancelled = false;

	idles = 0;
	int const pumps = MessagePumpCount;
	Check("abort: nothing, 0", NullModemDialogs::Abort() == 0 && !NullModemDialogs::Cancelled);
	// The pump: Abort's own and the one in Check (0x54F000, the queue not full).
	Check("abort: the idle work once, the pump twice", idles == 1 && MessagePumpCount == pumps + 2);

	NullModemDialogs::Cancelled = true;
	Check("abort: cancelled before, -1000", NullModemDialogs::Abort() == -1000 && NullModemDialogs::Cancelled);
	input.Put_Element('A');
	Check("abort: cancelled before, another key taken, -1000", NullModemDialogs::Abort() == -1000
		&& NullModemDialogs::Cancelled && input.Check() == 0);
	NullModemDialogs::Cancelled = false;

	input.Put_Element('A');
	Check("abort: another key taken, 0", NullModemDialogs::Abort() == 0 && !NullModemDialogs::Cancelled
		&& input.Check() == 0);
	input.Put_Element(0x1B);
	input.Put_Element('B');
	Check("abort: Escape, -1000, cancelled", NullModemDialogs::Abort() == -1000 && NullModemDialogs::Cancelled);
	Check("abort: Escape, the whole queue taken (0x54F720 empties it)", input.Check() == 0);
	NullModemDialogs::Cancelled = false;
	Check("abort: nothing left, 0", NullModemDialogs::Abort() == 0 && input.Check() == 0);
	Check("abort: the idle work every time", idles == 6);

	Game::hWnd = savedWindow;
	InputManagerClass::Instance = saved;
}

} // namespace

int main()
{
	Install();
	CallBackProbe::Probe callback{[]() { ++idles; }};
	TestDialogProc();
	TestOpenPort();
	TestEcho();
	TestAbort();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
