// The serial manager's port and modem handling (NullModemClass), wave 17a
// network pass, step 3: the port opened for a game (Init) with a new
// connection and buffers or the old ones, by port number and by a modem's
// name found among the registry's modems; a port tried (Detect_Port); the
// port closed (Close_Port); the modem hung up (Hangup_Modem) through each
// of its exits; the echo function set, the echo buffer's line ends marked
// and the buffer emptied; the modem's lines read (Get_Modem_Status); the
// two free functions Close_Modem and Sign_Off; the destructor (each local
// manager's deletes the serial port object). The serial port object is a
// WinModemClass whose virtual slots a test records and scripts (its
// non-virtual port close and write go through a stand-in Platform::Comm
// device that records them); the registry's modem (0x5BB6E0, converted
// in wave 22a by the lobby pass) is read for real from the lobby's key tree
// (lobby/registrykeys) set up with Windows 95's layout, each modem's
// FlowControl_Hard a tag telling the modems apart; the modem's destructor
// (0x5BBEE0, converted in wave 17b) frees them, and the test's own
// operator new and delete report the tags freed; the delay is the real Delay_Ticks (0x4A50A0, converted in
// wave 17b: its 53 ticks are timed on the system clock). Expected values
// by hand from the pseudocode and the disassembly.
// VERIFIES 0x5F16E0 (NullModemClass::Init(int, int, char *, int, char, int, int))
// VERIFIES 0x5F19E0 (NullModemClass::Detect_Port(SerialSettingsType *))
// VERIFIES 0x5F1B70 (NullModemClass::Close_Port())
// VERIFIES 0x5F3170 (NullModemClass::Hangup_Modem())
// VERIFIES 0x5F3320 (NullModemClass::Setup_Modem_Echo(void (*)(char)))
// VERIFIES 0x5F3350 (NullModemClass::Mark_Line_Ends())
// VERIFIES 0x5F33A0 (NullModemClass::Clear_Echo_Buffer())
// VERIFIES 0x5F3450 (NullModemClass::Get_Modem_Status())
// VERIFIES 0x5F0040 (NullModemClass::Close_Modem())
// VERIFIES 0x5F0070 (NullModemClass::Sign_Off())
// VERIFIES 0x5F1650 (NullModemClass::~NullModemClass())
// VERIFIES 0x5F3650 (NullModemClass::~NullModemClass(), deleting)
#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemconnclass.h"
#include "lobby/registrykeys.h"
#include "messagelist/messagelistclass.h"
#include "platform/comm.h"
#include "platform/osversion.h"
#include "runtime/systemtimer.h"
#include "serial/winmodemclass.h"
#include "session/sessionclass.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <string>
#include <vector>

// The test's own operator new and delete (plain malloc and free): every
// block made and freed is shown to the watchers a test installs.
void (*NewWatcher)(void *, std::size_t) = nullptr;
void (*FreeWatcher)(void *) = nullptr;

void * operator new(std::size_t size)
{
	void * const block = std::malloc(size != 0 ? size : 1);
	if (block == nullptr) {
		throw std::bad_alloc();
	}
	if (NewWatcher != nullptr) {
		NewWatcher(block, size);
	}
	return block;
}

void operator delete(void * pointer) noexcept
{
	if (pointer != nullptr && FreeWatcher != nullptr) {
		FreeWatcher(pointer);
	}
	std::free(pointer);
}

void operator delete(void * pointer, std::size_t) noexcept
{
	::operator delete(pointer);
}

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned short const Magic = 0x4444;

// What the port object and the device were asked, in order.
std::vector<std::string> Calls;

std::string Text(char const * text)
{
	return text != nullptr ? text : "(null)";
}

// The stand-in device: opens answer OpenHandle, closes and writes are
// recorded, reads find nothing.
class Device : public Platform::CommDevice
{
public:
	int OpenHandle = -1;
	std::vector<std::string> Written;

	int Open(char const * name) override
	{
		Calls.push_back("device open " + Text(name));
		return OpenHandle;
	}
	bool Close(int handle) override
	{
		Calls.push_back("device close " + std::to_string(handle));
		return true;
	}
	bool Reset_Event(int) override { return true; }
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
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
	bool Write(int, void const * buffer, unsigned count, unsigned * written, Platform::CommOverlapped *) override
	{
		Written.emplace_back(static_cast<char const *>(buffer), count);
		*written = count;
		return true;
	}
	unsigned Last_Error() override { return 0; }
};

int ModemsDeleted = 0;

// The serial port object with its virtual slots recorded and scripted.
class FakeModem : public WinModemClass
{
public:
	int OpenResult = -1;
	unsigned Status = 0xF0;
	std::map<std::string, std::deque<int>> Answers; // by command; 0 when none is left
	std::deque<std::string> Results;               // Get_Modem_Result's answers in turn
	void (*Echo)(char) = nullptr;

	~FakeModem() override { ++ModemsDeleted; }

	int Serial_Port_Open(char const * port, int baud, int parity, int byteSize, int stopBits) override
	{
		Calls.push_back("open " + Text(port) + " " + std::to_string(baud) + " " + std::to_string(parity) + " "
			+ std::to_string(byteSize) + " " + std::to_string(stopBits));
		PortHandle = OpenResult;
		return OpenResult;
	}
	unsigned Get_Modem_Status() override
	{
		Calls.push_back("status");
		return Status;
	}
	void Set_Serial_DTR(bool on) override { Calls.push_back(on ? "dtr 1" : "dtr 0"); }
	int Get_Modem_Result(int delay, char * buffer, int length, int lineDelay) override
	{
		Calls.push_back("result " + std::to_string(delay) + " " + std::to_string(length) + " "
			+ std::to_string(lineDelay));
		std::memset(buffer, 0, static_cast<std::size_t>(length));
		if (!Results.empty()) {
			std::strncpy(buffer, Results.front().c_str(), static_cast<std::size_t>(length) - 1);
			Results.pop_front();
		}
		return std::max(delay - 25, 0);
	}
	int Send_Command_To_Modem(char const * command, char terminator, char * buffer, int length, int delay,
		int retries, int lineDelay) override
	{
		Calls.push_back("cmd " + Text(command) + " " + std::to_string(terminator) + " " + std::to_string(length) + " "
			+ std::to_string(delay) + " " + std::to_string(retries) + " " + std::to_string(lineDelay));
		std::memset(buffer, 0, static_cast<std::size_t>(length));
		std::deque<int> & answers = Answers[command];
		if (answers.empty()) {
			return 0;
		}
		int const answer = answers.front();
		answers.pop_front();
		return answer;
	}
	void Set_Echo_Function(void (*echo)(char)) override
	{
		Calls.push_back("echo");
		Echo = echo;
	}
};

// The device and a port object in place for one test.
struct Port
{
	Device device;
	FakeModem * modem = new FakeModem;

	Port()
	{
		Platform::Comm = &device;
		WinModemClass::Instance = modem;
		Calls.clear();
		ModemsDeleted = 0;
	}
	~Port()
	{
		if (WinModemClass::Instance != nullptr) {
			delete WinModemClass::Instance;
			WinModemClass::Instance = nullptr;
		}
		Platform::Comm = &Platform::Default_Comm();
		Calls.clear();
	}
};

// The registry's modems, read by the real 0x5BB6E0 from the lobby's key
// tree with Windows 95's layout (System\CurrentControlSet\Services\Class
// \Modem\NNNN): modem 0000 "Hayes" on COM3, no 0001, 0002 "Rockwell" on
// COM5, the rest "Other" on COM9. Each modem's Settings FlowControl_Hard is
// a tag "t<index>" (a block of 4 bytes: the value's 3 and the NUL added;
// the test's own tags 3) telling the modems apart; the destructor (0x5BBEE0)
// freeing a tag records the modem as unmade.
char * Copy(char const * text)
{
	char * const block = static_cast<char *>(::operator new(std::strlen(text) + 1));
	std::strcpy(block, text);
	return block;
}

struct Registry
{
	static inline Registry * Active = nullptr;
	std::vector<std::string> Unmade;
	std::map<void const *, std::size_t> Small;
	bool Inside = false;
	bool WasWin9x = false;

	Registry()
	{
		WasWin9x = OSVersionClass::Instance.IsWin9x;
		OSVersionClass::Instance.IsWin9x = true;
		RegistryKeys::Clear();
		std::string const base = "System\\CurrentControlSet\\Services\\Class\\Modem\\";
		for (int index = 0; index < 10; ++index) {
			if (index == 1) {
				continue;
			}
			char number[8];
			std::snprintf(number, sizeof number, "%04d", index);
			std::string const modem = base + number;
			char const * const name = index == 0 ? "Hayes" : index == 2 ? "Rockwell" : "Other";
			char const * const port = index == 0 ? "COM3" : index == 2 ? "COM5" : "COM9";
			RegistryKeys::Set_String(RegistryKeys::LocalMachine, modem.c_str(), "Model", name);
			RegistryKeys::Set_String(RegistryKeys::LocalMachine, modem.c_str(), "AttachedTo", port);
			std::string const tag = "t" + std::to_string(index);
			RegistryKeys::Set_String(RegistryKeys::LocalMachine, (modem + "\\Settings").c_str(), "FlowControl_Hard",
				tag.c_str());
		}
		Active = this;
		NewWatcher = [](void * block, std::size_t size) { Active->Made(block, size); };
		FreeWatcher = [](void * block) { Active->Freed(block); };
	}
	~Registry()
	{
		NewWatcher = nullptr;
		FreeWatcher = nullptr;
		Active = nullptr;
		RegistryKeys::Clear();
		OSVersionClass::Instance.IsWin9x = WasWin9x;
	}
	char * Tag(int index)
	{
		return Copy(("t" + std::to_string(index)).c_str());
	}
	void Made(void * block, std::size_t size)
	{
		if (Inside || size > 4) {
			return;
		}
		Inside = true;
		Small[block] = size;
		Inside = false;
	}
	void Freed(void * block)
	{
		if (Inside) {
			return;
		}
		Inside = true;
		auto const found = Small.find(block);
		if (found != Small.end()) {
			char const * const text = static_cast<char const *>(block);
			if (found->second >= 3 && text[0] == 't' && text[1] >= '0' && text[1] <= '9' && text[2] == 0) {
				Unmade.push_back(std::string(1, text[1]));
			}
			// Forgotten at once: the block may come back for another string.
			Small.erase(found);
		}
		Inside = false;
	}
};

void TestInit()
{
	Port port;
	port.modem->PortHandle = 5;
	port.modem->OpenResult = 9;
	NullModemClass m(4, 4, 0x80, Magic);
	m.RetryDelta = 30;
	m.MaxRetries = 5;
	m.Timeout = 900;
	m.SerialBufferUsed = 7;
	m.unknown_14 = 3;
	Check("Init: by number", m.Init(0x3E8, 4, "ignored", 9600, 2, 8, 1) == 1);
	Check("Init: the port opened", Calls == std::vector<std::string>{"open COM3 9600 2 8 1"});
	ConnectionClass * const connection = m.Connection;
	Check("Init: the connection made", connection != nullptr && connection->MaxPacketLen == 0x80 + 0x0E
		&& connection->MagicNum == Magic && connection->Queue->MaxSend == 4 && connection->Queue->MaxReceive == 4);
	Check("Init: its timing", connection->RetryDelta == 30 && connection->MaxRetries == 5 && connection->Timeout == 900);
	Check("Init: the buffers", m.SerialBufferSize == (0x8E + 11) * 4 && m.SerialBuffer != nullptr
		&& m.unknown_04 != nullptr && m.unknown_0C != nullptr);
	Check("Init: counts cleared", m.SerialBufferUsed == 0 && m.unknown_14 == 0);
	Check("Init: the handle, connected", m.PortHandle == 9 && m.Connected == 1
		&& static_cast<NullModemConnClass *>(connection)->PortHandle == 9);

	// The connection kept; an unknown port number opens no name; refused.
	Calls.clear();
	char * const serial = m.SerialBuffer;
	m.Connected = 0;
	m.SerialBufferUsed = 4;
	port.modem->OpenResult = -1;
	Check("Init: refused", m.Init(0x500, 0, nullptr, 2400, 0, 7, 2) == 0);
	Check("Init: no name", Calls == std::vector<std::string>{"open (null) 2400 0 7 2"});
	Check("Init: the old connection", m.Connection == connection && m.SerialBuffer == serial
		&& m.SerialBufferUsed == 0 && m.Connected == 0 && m.PortHandle == -1);

	// The other numbers.
	port.modem->OpenResult = 2;
	for (auto const & [number, name] : std::vector<std::pair<int, std::string>>{
			 {0x3F8, "COM1"}, {0x2F8, "COM2"}, {0x2E8, "COM4"}}) {
		Calls.clear();
		m.Init(number, 0, nullptr, 1, 0, 8, 1);
		Check("Init: the port names", Calls.size() == 1 && Calls[0] == "open " + name + " 1 0 8 1");
	}

	// A modem by name: the registry's modems looked at in turn.
	{
		Registry registry;
		Calls.clear();
		m.Init(1, 0, "Rockwell", 19200, 0, 8, 1);
		Check("Init: a modem by name", Calls == std::vector<std::string>{"open COM5 19200 0 8 1"});
		// Modem 0 unmade, 0001 (no key, every string null) unmade with no tag,
		// 0002 kept.
		Check("Init: the modems looked at", registry.Unmade == std::vector<std::string>{"0"}
			&& m.unknown_34 != nullptr && Text(m.unknown_34->Name) == "Rockwell"
			&& Text(m.unknown_34->FlowControlHard) == "t2");
		// Not found: the one kept first unmade, all ten looked at (0001 with
		// no tag), the name itself the port.
		registry.Unmade.clear();
		Calls.clear();
		m.Init(1, 0, "Nobody", 19200, 0, 8, 1);
		Check("Init: no such modem", Calls == std::vector<std::string>{"open Nobody 19200 0 8 1"});
		Check("Init: all ten unmade", registry.Unmade == std::vector<std::string>{"2", "0", "2", "3", "4", "5", "6",
			"7", "8", "9"} && m.unknown_34 == nullptr);
	}

	// Without a port object one is made (a real one: the device refuses).
	delete WinModemClass::Instance;
	WinModemClass::Instance = nullptr;
	Calls.clear();
	port.device.OpenHandle = -1;
	Check("Init: a new port object", m.Init(0x2F8, 0, nullptr, 9600, 0, 8, 1) == 0 && WinModemClass::Instance != nullptr
		&& Calls == std::vector<std::string>{"device open \\\\.\\COM2"});
	m.Shutdown();
}

void TestDetectPort()
{
	Port port;
	Registry registry;
	NullModemClass m;
	SerialSettingsType settings;
	settings.Port = 0x3F8;
	settings.Baud = 38400;
	port.modem->PortHandle = 6;
	port.modem->OpenResult = 4;
	Check("Detect_Port: opens", m.Detect_Port(&settings) == 0);
	Check("Detect_Port: closed first and after", Calls == std::vector<std::string>{
		"device close 6", "open COM1 38400 0 8 1", "device close 4"});
	Calls.clear();
	port.modem->OpenResult = -1;
	settings.Port = 0x3E8;
	Check("Detect_Port: does not open", m.Detect_Port(&settings) == 1
		&& Calls == std::vector<std::string>{"open COM3 38400 0 8 1"});
	Calls.clear();
	settings.Port = 0x123;
	Check("Detect_Port: a number not known", m.Detect_Port(&settings) == 1 && Calls.empty());
	Calls.clear();
	settings.Port = 1;
	std::strcpy(settings.ModemName, "Hayes");
	port.modem->OpenResult = 3;
	Check("Detect_Port: a modem", m.Detect_Port(&settings) == 0
		&& Calls == std::vector<std::string>{"open COM3 38400 0 8 1", "device close 3"});
	Check("Detect_Port: the modem kept", registry.Unmade.empty() && m.unknown_34 != nullptr
		&& Text(m.unknown_34->Name) == "Hayes" && Text(m.unknown_34->FlowControlHard) == "t0");
	delete m.unknown_34;
	m.unknown_34 = nullptr;

	// Without a port object one is made, nothing closed.
	delete WinModemClass::Instance;
	WinModemClass::Instance = nullptr;
	Calls.clear();
	settings.Port = 0x2E8;
	port.device.OpenHandle = 8;
	Check("Detect_Port: a new port object", m.Detect_Port(&settings) == 0 && WinModemClass::Instance != nullptr
		&& Calls.front() == "device open \\\\.\\COM4" && Calls.back() == "device close 8");
}

void TestClosePort()
{
	Port port;
	NullModemClass m;
	m.PortHandle = -1;
	m.Close_Port();
	Check("Close_Port: not open", WinModemClass::Instance == port.modem && Calls.empty());
	m.PortHandle = 3;
	WinModemClass::Instance = nullptr;
	m.Close_Port();
	Check("Close_Port: no port object", m.PortHandle == 3 && Calls.empty());
	WinModemClass::Instance = port.modem;
	port.modem->PortHandle = 7;
	m.Connection = new NullModemConnClass(2, 2, 20, Magic);
	m.Connected = 1;
	m.Close_Port();
	Check("Close_Port: closed and deleted", Calls == std::vector<std::string>{"device close 7"} && ModemsDeleted == 1
		&& WinModemClass::Instance == nullptr);
	Check("Close_Port: then Shutdown", m.PortHandle == -1 && m.Connection == nullptr && m.Connected == 0);
}

void TestHangup()
{
	Port port;
	FakeModem & modem = *port.modem;
	modem.PortHandle = 2;
	unsigned & flags = SessionClass::Instance.ModemFlags;
	NullModemClass m;
	m.unknown_28 = 1200;
	m.unknown_2C = 60;
	m.unknown_30 = '+';

	m.PortHandle = -1;
	flags = 0x10;
	Check("Hangup_Modem: not open", !m.Hangup_Modem() && flags == 0x10 && Calls.empty());
	m.PortHandle = 2;

	std::string const at = "cmd AT 13 81 90 1 -1";
	modem.Answers["AT"] = {2};
	Check("Hangup_Modem: OK at once", m.Hangup_Modem() && flags == 0x11 && Calls == std::vector<std::string>{at});

	Calls.clear();
	flags = 0x10;
	modem.Answers["AT"] = {0, 2};
	unsigned const before = SystemTimer::GetTime();
	Check("Hangup_Modem: OK after DTR", m.Hangup_Modem() && flags == 0x11);
	unsigned const waited = SystemTimer::GetTime() - before;
	Check("Hangup_Modem: DTR dropped, a wait", Calls == std::vector<std::string>{at, "dtr 0", "dtr 1", at});
	Check("Hangup_Modem: the wait is 53 ticks", waited >= 0x35 && waited < 0x35 + 60);

	// No OK: the talk read off (60, 35, 10 ticks), the escape, the answers
	// until OK, ATH and ATZ.
	Calls.clear();
	flags = 0x10;
	modem.Answers["AT"] = {1, 3};
	modem.Answers["ATH"] = {2};
	modem.Answers["ATZ"] = {2};
	modem.Results = {"x", "y", "z", "NO", "OK", "unread"};
	Check("Hangup_Modem: ATZ", m.Hangup_Modem() && flags == 0x11);
	std::vector<std::string> const expected{at, "dtr 0", "dtr 1", at,
		"result 60 81 -1", "result 35 81 -1", "result 10 81 -1",
		"result 60 81 -1", "result 35 81 -1",
		"cmd ATH 13 81 1200 1 -1", "cmd ATZ 13 81 60 1 -1"};
	Check("Hangup_Modem: the steps", Calls == expected);
	Check("Hangup_Modem: the escape", port.device.Written == std::vector<std::string>{"+++"});

	// The escape's answers end when the time is up.
	Calls.clear();
	modem.Answers["AT"] = {1, 3};
	modem.Answers["ATH"] = {0};
	modem.Results.clear();
	flags = 0x10;
	Check("Hangup_Modem: ATH refused", !m.Hangup_Modem() && flags == 0x11
		&& Calls.back() == "cmd ATH 13 81 1200 1 -1" && Calls.size() == 11);

	Calls.clear();
	modem.Answers["AT"] = {1, 3};
	modem.Answers["ATH"] = {2};
	modem.Answers["ATZ"] = {1};
	flags = 0x10;
	Check("Hangup_Modem: ATZ refused", !m.Hangup_Modem() && flags == 0x11 && Calls.back() == "cmd ATZ 13 81 60 1 -1");
	flags = 0;
}

void Echo(char) {}

void TestEcho()
{
	Port port;
	NullModemClass m;
	m.Setup_Modem_Echo(Echo);
	Check("Setup_Modem_Echo", port.modem->Echo == Echo && Calls == std::vector<std::string>{"echo"});

	char game[] = "AT\r\nOK\r\n";
	char own[] = "a\rb";
	NullModemClass::Instance.unknown_0C = game;
	m.unknown_0C = own;
	m.Mark_Line_Ends();
	Check("Mark_Line_Ends: the game's buffer", std::memcmp(game, "AT\x01\x02OK\x01\x02", 9) == 0
		&& std::strcmp(own, "a\rb") == 0);
	char empty[] = "";
	NullModemClass::Instance.unknown_0C = empty;
	m.Mark_Line_Ends();
	Check("Mark_Line_Ends: empty", empty[0] == 0);
	NullModemClass::Instance.unknown_0C = nullptr;

	char text[] = "abc";
	m.unknown_0C = text;
	m.unknown_14 = 3;
	m.Clear_Echo_Buffer();
	Check("Clear_Echo_Buffer", text[0] == 0 && text[1] == 'b' && m.unknown_14 == 0);
	m.unknown_0C = nullptr; // Shutdown frees it
}

void TestDestructor()
{
	{
		// The modem description unmade, the port closed, the object deleted,
		// the connection deleted.
		Port port;
		Registry registry;
		port.modem->PortHandle = 6;
		NullModemClass * m = new NullModemClass(2, 2, 20, Magic);
		m->unknown_34 = new ModemRegistryEntry;
		m->unknown_34->FlowControlHard = registry.Tag(4);
		m->Connection = new NullModemConnClass(2, 2, 20, Magic);
		m->PortHandle = 3;
		delete m;
		Check("~NullModemClass: open", registry.Unmade == std::vector<std::string>{"4"}
			&& Calls == std::vector<std::string>{"device close 6"} && ModemsDeleted == 1
			&& WinModemClass::Instance == nullptr);
	}
	{
		// Open but no port object: nothing more after Shutdown.
		Port port;
		FakeModem * const kept = port.modem;
		WinModemClass::Instance = nullptr;
		{
			NullModemClass m(2, 2, 20, Magic);
			m.PortHandle = 3;
			m.Connection = new NullModemConnClass(2, 2, 20, Magic);
			m.Connected = 1;
		}
		Check("~NullModemClass: no port object", Calls.empty() && ModemsDeleted == 0);
		WinModemClass::Instance = kept;
	}
	{
		// Closed: the port object deleted all the same.
		Port port;
		{
			NullModemClass m(2, 2, 20, Magic);
		}
		Check("~NullModemClass: closed", Calls.empty() && ModemsDeleted == 1 && WinModemClass::Instance == nullptr);
	}
}

void TestStatus()
{
	Port port;
	NullModemClass m;
	port.modem->Status = 0xF0;
	port.modem->Answers["AT"] = {2, 3};
	Check("Get_Modem_Status: commands, no carrier", m.Get_Modem_Status() == 0x70);
	Check("Get_Modem_Status: the calls", Calls == std::vector<std::string>{"status", "cmd AT 13 81 90 1 -1"});
	Check("Get_Modem_Status: no OK", m.Get_Modem_Status() == 0xF0);
}

void TestCloseModem()
{
	NullModemClass & game = NullModemClass::Instance;
	SessionClass & session = SessionClass::Instance;
	struct Case
	{
		int mode;
		unsigned recording;
		bool hangup;
	};
	for (Case const c : {Case{1, 0, true}, Case{2, 0, false}, Case{1, 2, false}}) {
		Port port;
		port.modem->PortHandle = 4;
		port.modem->Answers["AT"] = {2};
		game.PortHandle = 4;
		session.GameMode = c.mode;
		Unsorted::RecordingFlag = c.recording;
		NullModemClass::Close_Modem();
		bool const hung = !Calls.empty() && Calls[0] == "cmd AT 13 81 90 1 -1";
		Check("Close_Modem: hung up in a modem game only", hung == c.hangup);
		Check("Close_Modem: closed", Calls.back() == "device close 4" && ModemsDeleted == 1
			&& WinModemClass::Instance == nullptr && game.PortHandle == -1);
	}
	session.GameMode = 0;
	Unsorted::RecordingFlag = 0;
	session.ModemFlags = 0;
}

void TestSignOff()
{
	Port port;
	NullModemClass & game = NullModemClass::Instance;
	port.modem->PortHandle = 1;
	NullModemConnClass * const connection = new NullModemConnClass(4, 4, 0x80, Magic);
	connection->Init(0);
	game.Connection = connection;
	game.Connected = 1;
	game.SerialBufferSize = 0x100;
	game.SerialBuffer = static_cast<char *>(::operator new(0x100));
	game.SerialBufferUsed = 0;

	Unsorted::RecordingFlag = 2;
	NullModemClass::Sign_Off();
	Check("Sign_Off: not while playing back", connection->Queue->SendQueued == 0 && port.device.Written.empty());
	Unsorted::RecordingFlag = 0;

	// The queue sends an entry once the stopwatch passes its RetryDelta (60
	// ticks) from 0: as in a game that has run a while.
	TickStopwatch::Instance.Accumulated += 1000;
	int const before = TickStopwatch::Instance.Value();
	NullModemClass::Sign_Off();
	int const after = TickStopwatch::Instance.Value();
	Check("Sign_Off: 30 ticks served", after - before >= 30);
	// Each packet framed once: the marks, the length (0x0E + 0x6F), the
	// header, the data (kind 0x13, the rest zero), the checksum and a
	// carriage return.
	bool framed = port.device.Written.size() == 2;
	for (std::string const & frame : port.device.Written) {
		framed = framed && frame.size() == 6 + 0x7D + 5 && static_cast<unsigned char>(frame[2]) == 0x7D
			&& frame[6 + 0x0E] == 0x13
			&& std::all_of(frame.begin() + 6 + 0x0F, frame.begin() + 6 + 0x7D, [](char c) { return c == 0; });
	}
	Check("Sign_Off: two packets", framed && game.SendOverflows == 0);

	game.Shutdown();
	game.SendOverflows = 0;
	TickStopwatch::Instance.Accumulated -= 1000;
}

} // namespace

int main()
{
	TestInit();
	TestDetectPort();
	TestClosePort();
	TestHangup();
	TestEcho();
	TestStatus();
	TestCloseModem();
	TestSignOff();
	TestDestructor();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
