// Wave 21a (lobby pass): the modem's dialogs. NullModemClass's modem setup
// (Detect_Modem, 0x5F1FA0), dial (Modem_Dial, 0x5F2950) and answer
// (Modem_Answer, 0x5F2CE0), converted as NullModemDialogs functions, and
// the game's dial and answer around them (NullModemDialogs::Dial_Modem
// 0x5F0690, Answer_Modem 0x5F0D60). The echo (0x5F1350) and the abort
// function (0x5F33B0) are not in the ledger and are tested without a
// VERIFIES line.
//
// Expected values by hand from the disassembly. The serial port object is
// a WinModemClass whose slots this test scripts and records: commands
// (slot 7) answer from a list per command, OK (2) when the list is empty;
// the modem's answers (slot 5) come from a list of texts with the ticks
// left; the failsafe mode's calls reach a stand-in Platform::Comm device
// (its GetCommState marks the entry, its SetCommState without one the
// exit) that also records what is written to the port. The status
// dialogs and boxes are made through the window shims (templates 0xF0, the
// one-button box 0xCE and the two-button box 0x120) and their texts
// recorded (message 0x4B2: the control's id and the text); a box is
// answered from the game's callback (CallBackProbe) by pressing the button
// the test planned: 0x5AE (the first, answer 0) or 2 (the second,
// answer 1).
#include "w24m_g1_standins.h"
#include "w24u_b_standins.h"
#include "w19l_callbackprobe.h"

#include "drawing/drawing.h"
#include "game/globals.h"
#include "graphics/surface.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemdialogs.h"
#include "platform/comm.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/dialogshims.h"
#include "ui/inputmanagerclass.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"
#include "ui/wwmessagebox.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <functional>
#include <initializer_list>
#include <map>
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
V Texts; // "control text" sent with 0x4B2

void Show(char const * what, V const & got)
{
	std::printf("  %s:", what);
	for (std::string const & line : got) {
		std::printf(" [%s]", line.c_str());
	}
	std::printf("\n");
}

void Check_Log(char const * what, V const & expected)
{
	if (Log != expected) {
		Check(what, false);
		Show("got", Log);
		Show("expected", expected);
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

std::string Hex(void const * bytes, int length)
{
	std::string out;
	char part[4];
	for (int i = 0; i < length; ++i) {
		std::snprintf(part, sizeof part, i == 0 ? "%02x" : " %02x", static_cast<unsigned char const *>(bytes)[i]);
		out += part;
	}
	return out;
}

// The serial device: failsafe mode's entry and exit, and the writes.
class Device : public Platform::CommDevice
{
public:
	bool EnterOk = true;
	bool Entering = false;

	bool Get_State(int, Platform::CommState *) override
	{
		Log.push_back("failsafe on");
		Entering = true;
		return true;
	}
	bool Set_State(int, Platform::CommState const *) override
	{
		if (Entering) {
			Entering = false;
			return EnterOk;
		}
		Log.push_back("failsafe off");
		return true;
	}
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
		*errors = 0;
		status->Flags = 0;
		status->InQueue = 0;
		status->OutQueue = 0;
		return true;
	}
	bool Write(int, void const * buffer, unsigned count, unsigned * written, Platform::CommOverlapped *) override
	{
		Log.push_back("write " + Hex(buffer, static_cast<int>(count)));
		*written = count;
		return true;
	}
	unsigned Last_Error() override { return 0; }
};

struct Answer
{
	std::string Text;
	int Ticks;
};

class FakeModem : public WinModemClass
{
public:
	std::map<std::string, std::deque<int>> Commands;
	std::deque<Answer> Answers;
	std::deque<unsigned> Statuses; // then 0
	int (*AbortFunction)() = nullptr;

	int Serial_Port_Open(char const * port, int baud, int parity, int byteSize, int stopBits) override
	{
		Log.push_back("open " + std::string(port != nullptr ? port : "(null)") + " " + std::to_string(baud) + " "
			+ std::to_string(parity) + " " + std::to_string(byteSize) + " " + std::to_string(stopBits));
		return -1;
	}
	void Set_Modem_Dial_Type(int method) override { Log.push_back("dial type " + std::to_string(method)); }
	unsigned Get_Modem_Status() override
	{
		Log.push_back("status");
		if (Statuses.empty()) {
			return 0;
		}
		unsigned const status = Statuses.front();
		Statuses.pop_front();
		return status;
	}
	void Set_Serial_DTR(bool) override {}
	int Get_Modem_Result(int delay, char * buffer, int length, int lineDelay) override
	{
		Log.push_back("result " + std::to_string(delay) + " " + std::to_string(length) + " "
			+ std::to_string(lineDelay));
		std::memset(buffer, 0, static_cast<std::size_t>(length));
		if (Answers.empty()) {
			return 0;
		}
		Answer const answer = Answers.front();
		Answers.pop_front();
		std::strncpy(buffer, answer.Text.c_str(), static_cast<std::size_t>(length) - 1);
		return answer.Ticks;
	}
	void Dial_Modem(char const * number) override { Log.push_back(std::string("dial ") + number); }
	int Send_Command_To_Modem(char const * command, char terminator, char * buffer, int length, int delay, int retries,
		int lineDelay) override
	{
		std::string line = "cmd " + std::string(command) + " " + std::to_string(delay) + " " + std::to_string(retries);
		if (terminator != '\r' || length != 0x51 || lineDelay != -1) {
			line += " (unexpected)";
		}
		Log.push_back(line);
		std::memset(buffer, 0, static_cast<std::size_t>(length));
		std::deque<int> & answers = Commands[command];
		if (answers.empty()) {
			return 2;
		}
		int const answer = answers.front();
		answers.pop_front();
		return answer;
	}
	void Set_Echo_Function(void (*echo)(char)) override
	{
		Log.push_back(echo == &NullModemDialogs::Echo ? "echo" : "echo?");
	}
	void Set_Abort_Function(int (*abort)()) override
	{
		Log.push_back(abort == nullptr ? "abort cleared" : abort == &NullModemDialogs::Abort ? "abort set" : "abort?");
		AbortFunction = abort;
	}
};

// The connection the manager keeps (so Init makes none).
struct Connection : ConnectionClass
{
	int Send_Packet(void const *, int, int, unsigned char) override { return 1; }
	int Get_Packet(void *, int *) override { return 0; }
	int Service() override { return 0; }
};

// The hidden surface the frames are drawn on.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

char dialogTemplate = 0;
char statusWindow = 0;
char boxWindow = 0;
char gameWindow = 0;
unsigned lastTemplate = 0;
bool noDialog = false;
std::intptr_t statusValue = 0;
std::intptr_t boxValue = 0;
std::function<void()> OnCallback;
std::deque<unsigned> Presses; // the buttons the boxes get, in turn

void * Item(void * dialog, int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000u + static_cast<unsigned>(id)
		+ (dialog == &boxWindow ? 0x100000u : 0u)));
}

void Install()
{
	Platform::FindResourceHandler = [](void *, char const * name, char const *) -> void * {
		lastTemplate = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(name) & 0xFFFF);
		return &dialogTemplate;
	};
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
		std::intptr_t) -> void * {
		if (noDialog) {
			return nullptr;
		}
		Log.push_back("dialog " + std::to_string(lastTemplate));
		return lastTemplate == 0xF0 ? static_cast<void *>(&statusWindow) : static_cast<void *>(&boxWindow);
	};
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (index == 8) {
			(window == &boxWindow ? boxValue : statusValue) = value;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void * window, int index) -> std::intptr_t {
		return index != 8 ? 0 : window == &boxWindow ? boxValue : statusValue;
	};
	Platform::DialogItemHandler = [](void * dialog, int id) { return Item(dialog, id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		if (message == 0x4B2) {
			unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window)) & 0xFFFF;
			Texts.push_back(std::to_string(id) + " " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void * gone) {
		Log.push_back(gone == &statusWindow ? "end status" : gone == &boxWindow ? "end box" : "end?");
		if (gone == &boxWindow) {
			boxValue = 0;
		}
		return 1;
	};
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::EnableWindowHandler = [](void *, int) { return 0; };
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

Device * device = nullptr;
FakeModem * modem = nullptr;
char echo[64] = {};

void Fresh()
{
	for (UI::DialogStackEntry & entry : UI::DialogStack) {
		entry = UI::DialogStackEntry{};
	}
	UI::DialogCount = 0;
	UI::TopDialog = nullptr;
	UI::TopDialogValue = 0;
	UI::ModelessDialogs.Clear();
	Log.clear();
	Texts.clear();
	Presses.clear();
	noDialog = false;
	statusValue = 0;
	boxValue = 0;
	OnCallback = nullptr;
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 0;
	session.InLobby = false;
	session.Suspended = 0;
	session.ModemFlags = 0;
	device->EnterOk = true;
	device->Entering = false;
	modem->Commands.clear();
	modem->Answers.clear();
	modem->Statuses.clear();
	NullModemClass & manager = NullModemClass::Instance;
	manager.unknown_1C = 0;
	manager.unknown_20 = 0;
	manager.unknown_24 = 3000;
	manager.unknown_34 = nullptr;
	manager.PortHandle = 3;
	std::memcpy(echo, "AT\r\nOK\r\n", 9);
	manager.unknown_0C = echo;
	manager.unknown_10 = sizeof echo;
	manager.unknown_14 = 8;
	NullModemDialogs::Cancelled = false;
	std::memset(NullModemDialogs::ConnectText, 0, sizeof NullModemDialogs::ConnectText);
}

std::string Manager(char const * label, int line)
{
	return Narrow(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\NullMgr.CPP", line));
}

std::string Dialogs(char const * label, int line)
{
	return Narrow(StringTable::LoadString(label, nullptr, "D:\\ra2mdpost\\NullDlg.CPP", line));
}

// The texts a two-button box (Ignore, Cancel) shows.
V Ignore_Box(char const * label, int line)
{
	return V{"1456 " + Manager(label, line), "1454 " + Manager("TXT_IGNORE", line), "2 " + Manager("TXT_CANCEL", line)};
}

// The texts a one-button box shows.
V Ok_Box(std::string const & text, std::string const & ok)
{
	return V{"1456 " + text, "1454 " + ok};
}

V Join(std::initializer_list<V> parts)
{
	V out;
	for (V const & part : parts) {
		out.insert(out.end(), part.begin(), part.end());
	}
	return out;
}

// Presses the planned buttons as the boxes come up.
void Press_Planned()
{
	OnCallback = [] {
		if (boxValue != 0 && !Presses.empty()) {
			unsigned const button = Presses.front();
			Presses.pop_front();
			WWMessageBox::DialogProc(&boxWindow, 0x111, button, 0);
		}
	};
}

// --- 0x5F1350, 0x5F33B0 ------------------------------------------------------

void TestEcho()
{
	Fresh();
	NullModemClass & manager = NullModemClass::Instance;
	char buffer[4] = {'x', 'x', 'x', 'x'};
	manager.unknown_0C = buffer;
	manager.unknown_10 = 4;
	manager.unknown_14 = 0;
	for (char c : {'a', 'b', 'c', 'd'}) {
		NullModemDialogs::Echo(c);
	}
	Check("echo: three characters and the terminator, the fourth left out", std::memcmp(buffer, "abc", 4) == 0
		&& manager.unknown_14 == 3);
	manager.unknown_0C = echo;
}

void TestAbort()
{
	Fresh();
	InputManagerClass input;
	InputManagerClass * const saved = InputManagerClass::Instance;
	InputManagerClass::Instance = &input;
	int calls = 0;
	OnCallback = [&calls] { ++calls; };
	Check("abort: nothing", NullModemDialogs::Abort() == 0 && calls == 1 && !NullModemDialogs::Cancelled);
	NullModemDialogs::Cancelled = true;
	Check("abort: cancelled", NullModemDialogs::Abort() == -1000 && NullModemDialogs::Cancelled);
	NullModemDialogs::Cancelled = false;
	input.Put_Element('A');
	Check("abort: another key taken", NullModemDialogs::Abort() == 0 && !NullModemDialogs::Cancelled
		&& input.Check() == 0);
	input.Put_Element(0x1B);
	Check("abort: Escape", NullModemDialogs::Abort() == -1000 && NullModemDialogs::Cancelled && input.Check() == 0);
	NullModemDialogs::Cancelled = false;
	InputManagerClass::Instance = saved;
}

// --- 0x5F1FA0 ------------------------------------------------------------------

SerialSettingsType Settings()
{
	SerialSettingsType settings;
	settings.Port = 0x2F8;
	settings.Baud = 9600;
	settings.DialMethod = 1;
	settings.InitStringIndex = -1;
	return settings;
}

V const DetectStart{"failsafe on", "status", "dialog 240", "cmd ATE1 90 2", "cmd ATQ0 90 2", "cmd ATV1 90 2",
	"cmd AT 180 2"};
V const DetectEnd{"cmd ATS0=0 90 2", "end status", "failsafe off", "cmd AT 90 2"};

bool Detect(SerialSettingsType & settings)
{
	return NullModemDialogs::Detect_Modem(NullModemClass::Instance, &settings, false);
}

char flow[] = "&K3";
char compressionOn[] = "%C1";
char compressionOff[] = "%C0";
char correctionOn[] = "\\N3";
char correctionOff[] = "\\N0";

void TestDetect()
{
	SerialSettingsType settings = Settings();
	NullModemClass & manager = NullModemClass::Instance;

	Fresh();
	device->EnterOk = false;
	Check("detect: no failsafe mode", !Detect(settings));
	Check_Log("detect: no failsafe mode, nothing more", V{"failsafe on"});

	Fresh();
	noDialog = true;
	Check("detect: no dialog", !Detect(settings));
	Check_Log("detect: no dialog, failsafe left", V{"failsafe on", "status", "failsafe off"});

	Fresh();
	modem->Commands["AT"] = {1};
	Check("detect: no OK", !Detect(settings));
	Check_Log("detect: no OK, the dialog ended", Join({DetectStart, {"end status", "failsafe off"}}));
	Check("detect: unknown_1C and unknown_20 set", manager.unknown_1C == 1 && manager.unknown_20 == 1);
	Check("detect: the status text", Texts == V{"1456 " + Manager("TXT_INITIALIZING_MODEM", 0x46E)});

	// No init string: an empty command, 300 ticks, one try.
	Fresh();
	Check("detect: found", Detect(settings));
	Check_Log("detect: found, the commands", Join({DetectStart, {"cmd  300 1"}, DetectEnd}));
	Fresh();
	modem->Commands["AT"] = {2, 1};
	Check("detect: the last AT decides", !Detect(settings));

	// The session's init string 1, split at '|'.
	DynamicVectorClass<char *> & strings = SessionClass::Instance.InitStrings;
	char zero[] = "ATX0";
	char one[] = "ATZ|AT&F1";
	strings.Clear();
	strings.AddItem(zero);
	strings.AddItem(one);
	settings.InitStringIndex = 1;
	Fresh();
	Check("detect: init string", Detect(settings));
	Check_Log("detect: init string, its tokens", Join({DetectStart, {"cmd ATZ 90 1", "cmd AT&F1 90 1"}, DetectEnd}));
	Check("detect: the init string itself untouched", std::strcmp(one, "ATZ|AT&F1") == 0);

	// A token not answered: the question; Cancel.
	Fresh();
	modem->Commands["ATZ"] = {1};
	Press_Planned();
	Presses = {2};
	Check("detect: init string refused, Cancel", !Detect(settings));
	Check_Log("detect: init string refused, Cancel: ended",
		Join({DetectStart, {"cmd ATZ 90 1", "dialog 288", "end box", "end status", "failsafe off"}}));
	Check("detect: init string refused, the box", Texts == Join({{"1456 " + Manager("TXT_INITIALIZING_MODEM", 0x46E)},
		Ignore_Box("TXT_ERROR_NO_INIT", 0x4BF)}));
	// Ignore: the rest of the string left out; auto answer not turned off,
	// Ignore again (two ignored: on).
	Fresh();
	modem->Commands["ATZ"] = {0};
	modem->Commands["ATS0=0"] = {3};
	Press_Planned();
	Presses = {0x5AE, 0x5AE};
	Check("detect: init string refused, Ignore", Detect(settings));
	Check_Log("detect: init string refused, Ignore: the rest left out",
		Join({DetectStart, {"cmd ATZ 90 1", "dialog 288", "end box", "cmd ATS0=0 90 2", "dialog 288", "end box",
			"end status", "failsafe off", "cmd AT 90 2"}}));
	Check("detect: auto answer's box", Texts.size() == 7 && V(Texts.begin() + 4, Texts.end())
		== Ignore_Box("TXT_ERROR_NO_DISABLE", 0x536));
	// Auto answer refused, Cancel.
	Fresh();
	modem->Commands["ATS0=0"] = {1};
	Press_Planned();
	Presses = {2};
	Check("detect: auto answer refused, Cancel", !Detect(settings));
	Check_Log("detect: auto answer refused, Cancel: ended", Join({DetectStart,
		{"cmd ATZ 90 1", "cmd AT&F1 90 1", "cmd ATS0=0 90 2", "dialog 288", "end box", "end status", "failsafe off"}}));
	settings.InitStringIndex = -1;
	strings.Clear();

	// A modem by name with a registry description: flow control,
	// compression on, error control off.
	ModemRegistryEntry entry;
	entry.FlowControlHard = flow;
	entry.CompressionOn = compressionOn;
	entry.CompressionOff = compressionOff;
	entry.ErrorControlOn = correctionOn;
	entry.ErrorControlOff = correctionOff;
	settings.Port = 1;
	settings.Compression = 1;
	settings.ErrorCorrection = 0;
	Fresh();
	manager.unknown_34 = &entry;
	Check("detect: registry strings", Detect(settings));
	Check_Log("detect: registry strings sent", Join({DetectStart,
		{"cmd  300 1", "cmd AT&K3 60 1", "cmd AT%C1 60 1", "cmd AT\\N0 60 1"}, DetectEnd}));
	// The other two, and "0" (3) accepted.
	settings.Compression = 0;
	settings.ErrorCorrection = 1;
	Fresh();
	manager.unknown_34 = &entry;
	modem->Commands["AT&K3"] = {3};
	Check("detect: registry strings, off and on", Detect(settings));
	Check_Log("detect: registry strings, off and on, sent", Join({DetectStart,
		{"cmd  300 1", "cmd AT&K3 60 1", "cmd AT%C0 60 1", "cmd AT\\N3 60 1"}, DetectEnd}));
	// Quirk: the flow control refused (Ignore); compression and error
	// control answered OK, but their checks see the flow control's answer:
	// both asked too, the last one cancelled.
	settings.Compression = 1;
	settings.ErrorCorrection = 0;
	Fresh();
	manager.unknown_34 = &entry;
	modem->Commands["AT&K3"] = {1};
	Press_Planned();
	Presses = {0x5AE, 0x5AE, 2};
	Check("detect: quirk, false", !Detect(settings));
	Check_Log("detect: quirk, three questions", Join({DetectStart, {"cmd  300 1", "cmd AT&K3 60 1", "dialog 288",
		"end box", "cmd AT%C1 60 1", "dialog 288", "end box", "cmd AT\\N0 60 1", "dialog 288", "end box", "end status",
		"failsafe off"}}));
	Check("detect: quirk, the questions", V(Texts.begin() + 1, Texts.end()) == Join({
		Ignore_Box("TXT_NO_FLOW_CONTROL_RESPONSE", 0x4DF), Ignore_Box("TXT_NO_COMP_ENABLE_RESPONSE", 0x4F2),
		Ignore_Box("TXT_NO_EC_DISABLE_RESPONSE", 0x524)}));
	// Without flow control the init string's answer is checked: the empty
	// command answered 1.
	entry.FlowControlHard = nullptr;
	settings.Compression = 0;
	settings.ErrorCorrection = 1;
	Fresh();
	manager.unknown_34 = &entry;
	modem->Commands[""] = {1};
	Press_Planned();
	Presses = {0x5AE, 2};
	Check("detect: no flow control, the init string's answer", !Detect(settings));
	Check("detect: no flow control, its questions", V(Texts.begin() + 1, Texts.end()) == Join({
		Ignore_Box("TXT_NO_COMP_DISABLE_RESPONSE", 0x501), Ignore_Box("TXT_NO_EC_ENABLE_RESPONSE", 0x515)}));
	// Not a modem by name: the description is not looked at.
	settings.Port = 0x2F8;
	Fresh();
	manager.unknown_34 = &entry;
	Check("detect: port by number", Detect(settings));
	Check_Log("detect: port by number, no registry strings", Join({DetectStart, {"cmd  300 1"}, DetectEnd}));
	entry.FlowControlHard = nullptr;
	entry.CompressionOn = entry.CompressionOff = entry.ErrorControlOn = entry.ErrorControlOff = nullptr;
	manager.unknown_34 = nullptr;
}

// --- 0x5F2950 ------------------------------------------------------------------

int Dial(bool reconnect = false)
{
	return NullModemDialogs::Modem_Dial(NullModemClass::Instance, "5551234", 1, reconnect);
}

V const DialStart{"dialog 240", "dial type 1", "result 60 81 -1", "dial 5551234", "abort set"};
V const DialEnd{"abort cleared", "end status"};

void TestModemDial()
{
	Fresh();
	noDialog = true;
	NullModemDialogs::Cancelled = true;
	Check("dial: no dialog", Dial() == 3 && !NullModemDialogs::Cancelled && Log.empty());

	Fresh();
	modem->Answers = {{"OK", 0}, {"", 2000}, {"connect 28800", 1500}};
	NullModemDialogs::Cancelled = true;
	Check("dial: connected", Dial() == 0);
	Check_Log("dial: connected, the calls", Join({DialStart, {"result 3000 81 15", "result 2000 81 15"}, DialEnd}));
	Check("dial: the connect text", std::strcmp(NullModemDialogs::ConnectText, "CONNECT 28800") == 0
		&& !NullModemDialogs::Cancelled && modem->AbortFunction == nullptr);
	Check("dial: the status texts", Texts == V{"1456 " + Manager("TXT_DIALING", 0x583),
		"1472 " + Manager("TXT_CANCEL", 0x587)});
	Fresh();
	modem->Answers = {{"", 0}, {"Connected", 5}};
	Check("dial: redialing", Dial(true) == 0 && Texts.size() == 2
		&& Texts[0] == "1456 " + Manager("TXT_MODEM_CONNERR_REDIALING", 0x581));

	struct Case
	{
		char const * Text;
		int Result;
	};
	for (Case const & one : {Case{"BUSY", 2}, Case{"NO CARRIER", 1}, Case{"no dialtone", 4}, Case{"ERROR", 3}}) {
		Fresh();
		modem->Answers = {{"", 0}, {one.Text, 10}};
		std::string const what = std::string("dial: ") + one.Text;
		Check(what.c_str(), Dial() == one.Result);
		Check_Log(what.c_str(), Join({DialStart, {"result 3000 81 15"}, DialEnd}));
	}
	// Time up: 5 and a carriage return; also with an answer that decided.
	Fresh();
	modem->Answers = {{"", 0}, {"RINGING", 100}, {"", 0}};
	Check("dial: time up", Dial() == 5);
	Check_Log("dial: time up, a return written", Join({DialStart, {"result 3000 81 15", "result 100 81 15",
		"write 0d 00"}, DialEnd}));
	Fresh();
	modem->Answers = {{"", 0}, {"BUSY", 0}};
	Check("dial: quirk, time up overrides BUSY", Dial() == 5 && Log.size() == 9 && Log[6] == "write 0d 00");
	// Aborted (-1000) and cancelled: 6 and a carriage return.
	Fresh();
	modem->Answers = {{"", 0}, {"", -1000}};
	Check("dial: aborted", Dial() == 6);
	Check_Log("dial: aborted, a return", Join({DialStart, {"result 3000 81 15", "write 0d 00"}, DialEnd}));
	Fresh();
	modem->Answers = {{"", 0}, {"", 500}, {"BUSY", 400}};
	OnCallback = [] {
		if (Log.back() == "result 3000 81 15") {
			NullModemDialogs::Cancelled = true;
		}
	};
	Check("dial: cancelled", Dial() == 6 && !NullModemDialogs::Cancelled);
	Check_Log("dial: cancelled, a return", Join({DialStart, {"result 3000 81 15", "write 0d 00"}, DialEnd}));
}

// --- 0x5F2CE0 ------------------------------------------------------------------

int Answer_Call(bool reconnect = false)
{
	return NullModemDialogs::Modem_Answer(NullModemClass::Instance, reconnect);
}

V const AnswerStart{"dialog 240", "abort set"};

void TestModemAnswer()
{
	Fresh();
	noDialog = true;
	Check("answer: no dialog", Answer_Call() == 3 && Log.empty());

	Fresh();
	modem->Answers = {{"ring", 500}, {"CONNECT 9600/ARQ", 400}};
	Check("answer: rang and connected", Answer_Call() == 0);
	Check_Log("answer: rang and connected, the calls", Join({AnswerStart, {"result 3600 81 -1", "write 41 54 41 0d",
		"result 3000 81 15"}, DialEnd}));
	Check("answer: the texts", Texts == V{"1456 " + Manager("TXT_WAITING_FOR_CALL", 0x62E),
		"1472 " + Manager("TXT_CANCEL", 0x635), "1456 " + Manager("TXT_ANSWERING", 0x66F)});
	Check("answer: the connect text", std::strcmp(NullModemDialogs::ConnectText, "CONNECT 9600/ARQ") == 0);
	Fresh();
	modem->Answers = {{"CONNECT", 1}};
	Check("answer: reconnecting", Answer_Call(true) == 0
		&& Texts[0] == "1456 " + Manager("TXT_MODEM_CONNERR_WAITING", 0x62C));

	// No call yet: the time starts again.
	Fresh();
	modem->Answers = {{"", 0}, {"BUSY", 10}};
	Check("answer: waited, busy", Answer_Call() == 2);
	Check_Log("answer: waited again", Join({AnswerStart, {"result 3600 81 -1", "result 3600 81 -1"}, DialEnd}));
	Fresh();
	modem->Answers = {{"NO CARRIER", 10}};
	Check("answer: no carrier", Answer_Call() == 1);
	Fresh();
	modem->Answers = {{"ERROR", 10}};
	Press_Planned();
	Presses = {0x5AE};
	Check("answer: error", Answer_Call() == 3);
	Check_Log("answer: error, the box", Join({AnswerStart, {"result 3600 81 -1", "dialog 206", "end box"}, DialEnd}));
	Check("answer: error's box", V(Texts.begin() + 2, Texts.end()) == Ok_Box(Manager("TXT_ERROR_ERROR", 0x687),
		Manager("TXT_OK", 0x687)));
	// Time up after the ring: the carrier decides.
	Fresh();
	modem->Answers = {{"RING", 5}, {"", 0}};
	modem->Statuses = {0x80};
	Check("answer: rang, time up, carrier", Answer_Call() == 0
		&& std::strcmp(NullModemDialogs::ConnectText, "Connected") == 0);
	Check_Log("answer: rang, time up, carrier: the calls", Join({AnswerStart, {"result 3600 81 -1",
		"write 41 54 41 0d", "result 3000 81 15", "status"}, DialEnd}));
	Fresh();
	modem->Answers = {{"RING", 5}, {"BUSY", 0}};
	modem->Statuses = {0x80};
	Check("answer: quirk, the carrier overrides BUSY", Answer_Call() == 0);
	Fresh();
	modem->Answers = {{"RING", 5}, {"", 0}};
	modem->Statuses = {0x30};
	Press_Planned();
	Presses = {0x5AE};
	Check("answer: rang, time up, no carrier", Answer_Call() == 5);
	Check("answer: the timeout's box", V(Texts.begin() + 3, Texts.end()) == Ok_Box(Manager("TXT_ERROR_TIMEOUT", 0x697),
		Manager("TXT_OK", 0x697)));
	// Aborted.
	Fresh();
	modem->Answers = {{"", -1000}};
	Check("answer: aborted", Answer_Call() == 6);
	Check_Log("answer: aborted, a return", Join({AnswerStart, {"result 3600 81 -1", "write 0d 00"}, DialEnd}));
}

// --- 0x5F0690, 0x5F0D60 ----------------------------------------------------------

void TestDialModem()
{
	SerialSettingsType settings = Settings();
	std::strcpy(NullModemDialogs::DialNumber, "5551234");
	V const detect = Join({{"echo"}, DetectStart, {"cmd  300 1"}, DetectEnd});
	V const dial = Join({DialStart, {"result 3000 81 15"}, DialEnd});

	// A reconnection with the carrier up: true at once.
	Fresh();
	modem->Statuses = {0x80};
	modem->Commands["AT"] = {0};
	NullModemDialogs::Settings = nullptr;
	Check("dial modem: reconnection, carrier", NullModemDialogs::Dial_Modem(&settings, true));
	Check_Log("dial modem: reconnection, the line read", V{"status", "cmd AT 90 1"});
	Check("dial modem: reconnection, settings and flag", NullModemDialogs::Settings == &settings
		&& SessionClass::Instance.ModemFlags == 1);

	// The carrier up without reconnecting: hung up (OK at once), then the
	// modem found and dialled.
	Fresh();
	modem->Statuses = {0x80};
	modem->Commands["AT"] = {0};
	modem->Answers = {{"", 0}, {"CONNECT", 10}};
	Check("dial modem: connected", NullModemDialogs::Dial_Modem(&settings, false));
	Check_Log("dial modem: connected, the calls", Join({{"status", "cmd AT 90 1", "cmd AT 90 1"}, detect, dial}));
	Check("dial modem: the echo marked and emptied, the flag set", echo[0] == 0
		&& NullModemClass::Instance.unknown_14 == 0 && SessionClass::Instance.ModemFlags == 1);

	struct Case
	{
		char const * Text;
		char const * Label;
		int Line;
	};
	for (Case const & one : {Case{"NO CARRIER", "TXT_NO_CARRIER", 0x1A66}, Case{"BUSY", "TXT_LINE_BUSY", 0x1A6C},
			 Case{"ERROR", "TXT_NUMBER_INVALID", 0x1A72}, Case{"NO DIAL", "TXT_NO_DIAL_TONE", 0x1A7E},
			 Case{"", "TXT_ERROR_TIMEOUT", 0x1A78}}) {
		Fresh();
		modem->Answers = {{"", 0}, {one.Text, one.Text[0] != 0 ? 10 : 0}};
		Press_Planned();
		Presses = {0x5AE};
		std::string const what = std::string("dial modem: ") + one.Label;
		Check(what.c_str(), !NullModemDialogs::Dial_Modem(&settings, false) && SessionClass::Instance.ModemFlags == 1);
		Check((what + ", the box").c_str(), V(Texts.end() - 2, Texts.end())
			== Ok_Box(Dialogs(one.Label, one.Line), Dialogs("TXT_OK", one.Line)));
	}
	// Cancelled: hung up, then the box.
	Fresh();
	modem->Answers = {{"", 0}, {"", -1000}};
	modem->Commands["AT"] = {1, 2};
	Press_Planned();
	Presses = {0x5AE};
	Check("dial modem: cancelled", !NullModemDialogs::Dial_Modem(&settings, false));
	Check("dial modem: cancelled, hung up before the box", Log.size() >= 4
		&& V(Log.end() - 4, Log.end()) == V{"end status", "cmd AT 90 1", "dialog 206", "end box"});
	Check("dial modem: cancelled, the box", V(Texts.end() - 2, Texts.end())
		== Ok_Box(Dialogs("TXT_DIALING_CANCELED", 0x1A86), Dialogs("TXT_OK", 0x1A86)));

	// The modem not found at 9600: the box, no second try.
	Fresh();
	modem->Commands["AT"] = {0, 1};
	Press_Planned();
	Presses = {0x5AE};
	Check("dial modem: not found", !NullModemDialogs::Dial_Modem(&settings, false));
	Check("dial modem: not found, the box", V(Texts.end() - 2, Texts.end())
		== Ok_Box(Dialogs("TXT_UNABLE_FIND_MODEM", 0x1A24), Dialogs("TXT_OK", 0x1A24)));
	Check("dial modem: not found, the flag", SessionClass::Instance.ModemFlags == 1 && settings.Baud == 9600);
	// At 14,400 and 28,800 the port is opened again one speed up (the
	// port's close needs no work: PortHandle -1).
	for (int baud : {14400, 28800}) {
		Fresh();
		NullModemClass::Instance.PortHandle = -1;
		Connection connection;
		NullModemClass::Instance.Connection = &connection;
		settings.Baud = baud;
		modem->Commands["AT"] = {0, 1, 1};
		Press_Planned();
		Presses = {0x5AE};
		int const faster = baud == 14400 ? 19200 : 38400;
		int const line = baud == 14400 ? 0x1A08 : 0x1A1D;
		std::string const what = "dial modem: up from " + std::to_string(baud);
		Check(what.c_str(), !NullModemDialogs::Dial_Modem(&settings, false) && settings.Baud == faster);
		Check((what + ", the port opened again").c_str(), std::find(Log.begin(), Log.end(),
			"open COM2 " + std::to_string(faster) + " 0 8 1") != Log.end());
		Check((what + ", the box").c_str(), V(Texts.end() - 2, Texts.end())
			== Ok_Box(Dialogs("TXT_UNABLE_FIND_MODEM", line), Dialogs("TXT_OK", line)));
		// Found the second time: dialled.
		Fresh();
		NullModemClass::Instance.PortHandle = -1;
		settings.Baud = baud;
		modem->Commands["AT"] = {0, 1};
		modem->Answers = {{"", 0}, {"CONNECT", 10}};
		Check((what + ", found").c_str(), NullModemDialogs::Dial_Modem(&settings, false) && settings.Baud == faster);
		NullModemClass::Instance.Connection = nullptr;
		settings.Baud = 9600;
	}
}

void TestAnswerModem()
{
	SerialSettingsType settings = Settings();
	Fresh();
	modem->Statuses = {0x80};
	modem->Commands["AT"] = {0};
	Check("answer modem: reconnection, carrier", NullModemDialogs::Answer_Modem(&settings, true)
		&& NullModemDialogs::Settings == &settings && SessionClass::Instance.ModemFlags == 1);

	Fresh();
	modem->Answers = {{"CONNECT", 10}};
	Check("answer modem: connected", NullModemDialogs::Answer_Modem(&settings, false));
	Check("answer modem: no hang up without the carrier", Log.size() > 2 && Log[0] == "status"
		&& Log[1] == "cmd AT 90 1" && Log[2] == "echo");

	struct Case
	{
		char const * Text;
		char const * Label;
		int Line;
	};
	for (Case const & one : {Case{"NO CARRIER", "TXT_NO_CARRIER", 0x1B1D}, Case{"BUSY", nullptr, 0},
			 Case{"", nullptr, 0}}) {
		Fresh();
		if (one.Text[0] != 0) {
			modem->Answers = {{one.Text, 10}};
		} else {
			modem->Answers = {{"", -1000}};
		}
		Press_Planned();
		Presses = {0x5AE};
		std::string const what = std::string("answer modem: ") + (one.Text[0] != 0 ? one.Text : "cancelled");
		Check(what.c_str(), !NullModemDialogs::Answer_Modem(&settings, false) && SessionClass::Instance.ModemFlags == 1);
		if (one.Label != nullptr) {
			Check((what + ", the box").c_str(), V(Texts.end() - 2, Texts.end())
				== Ok_Box(Dialogs(one.Label, one.Line), Dialogs("TXT_OK", one.Line)));
		} else if (one.Text[0] != 0) {
			Check((what + ", no box").c_str(), std::find(Log.begin(), Log.end(), "dialog 206") == Log.end());
		} else {
			Check((what + ", the box, no hang up").c_str(), V(Texts.end() - 2, Texts.end())
				== Ok_Box(Dialogs("TXT_ANSWERING_CANCELED", 0x1B2F), Dialogs("TXT_OK", 0x1B2F))
				&& V(Log.end() - 3, Log.end()) == V{"end status", "dialog 206", "end box"});
		}
	}
	Fresh();
	modem->Answers = {{"RING", 1}, {"", 0}};
	Press_Planned();
	Presses = {0x5AE, 0x5AE};
	Check("answer modem: time up", !NullModemDialogs::Answer_Modem(&settings, false));
	Check("answer modem: time up, the dialogs' box", V(Texts.end() - 2, Texts.end())
		== Ok_Box(Dialogs("TXT_ERROR_TIMEOUT", 0x1B29), Dialogs("TXT_OK", 0x1B29)));
	Fresh();
	modem->Answers = {{"ERROR", 1}};
	Press_Planned();
	Presses = {0x5AE, 0x5AE};
	Check("answer modem: error", !NullModemDialogs::Answer_Modem(&settings, false));
	Check("answer modem: error, the dialogs' box", V(Texts.end() - 2, Texts.end())
		== Ok_Box(Dialogs("TXT_NUMBER_INVALID", 0x1B23), Dialogs("TXT_OK", 0x1B23)));
	// Not found at 28,800 and 38,400: the box's line.
	Fresh();
	modem->Commands["AT"] = {0, 1};
	Press_Planned();
	Presses = {0x5AE};
	Check("answer modem: not found", !NullModemDialogs::Answer_Modem(&settings, false));
	Check("answer modem: not found, the box", V(Texts.end() - 2, Texts.end())
		== Ok_Box(Dialogs("TXT_UNABLE_FIND_MODEM", 0x1B03), Dialogs("TXT_OK", 0x1B03)));
	for (int baud : {14400, 28800}) {
		Fresh();
		NullModemClass::Instance.PortHandle = -1;
		Connection connection;
		NullModemClass::Instance.Connection = &connection;
		settings.Baud = baud;
		modem->Commands["AT"] = {0, 1, 1};
		Press_Planned();
		Presses = {0x5AE};
		int const line = baud == 14400 ? 0x1AE7 : 0x1AFC;
		std::string const what = "answer modem: up from " + std::to_string(baud);
		Check(what.c_str(), !NullModemDialogs::Answer_Modem(&settings, false)
			&& settings.Baud == (baud == 14400 ? 19200 : 38400));
		Check((what + ", the box").c_str(), V(Texts.end() - 2, Texts.end())
			== Ok_Box(Dialogs("TXT_UNABLE_FIND_MODEM", line), Dialogs("TXT_OK", line)));
		NullModemClass::Instance.Connection = nullptr;
		settings.Baud = 9600;
	}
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
	Surface * const savedHidden = DSurface::Hidden;
	DSurface::Hidden = &hidden;
	Game::IsActive = true;
	Install();
	CallBackProbe::Probe callback{[]() {
		if (OnCallback) {
			OnCallback();
		}
	}};
	Device theDevice;
	device = &theDevice;
	Platform::CommDevice * const savedComm = Platform::Comm;
	Platform::Comm = &theDevice;
	modem = new FakeModem;
	modem->PortHandle = 3;
	WinModemClass::Instance = modem;

	TestEcho();
	TestAbort();
	// VERIFIES 0x5F1FA0
	TestDetect();
	// VERIFIES 0x5F2950
	TestModemDial();
	// VERIFIES 0x5F2CE0
	TestModemAnswer();
	// VERIFIES 0x5F0690
	TestDialModem();
	// VERIFIES 0x5F0D60
	TestAnswerModem();

	NullModemClass & manager = NullModemClass::Instance;
	manager.unknown_0C = nullptr;
	manager.unknown_10 = 0;
	manager.unknown_14 = 0;
	manager.unknown_34 = nullptr;
	manager.PortHandle = -1;
	WinModemClass::Instance = nullptr;
	delete modem;
	Platform::Comm = savedComm;
	DSurface::Hidden = savedHidden;
	SessionClass::Instance.ModemFlags = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
