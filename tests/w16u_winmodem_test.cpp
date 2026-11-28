// The serial port of the null-modem and modem games (wave 16b, upper
// range): every method of WinModemClass over a stand-in serial device
// (platform/comm.h) that records the calls and models overlapped reads and
// writes. Expected values by hand from the disassembly.
// VERIFIES 0x774120
// VERIFIES 0x775610
// VERIFIES 0x774170
// VERIFIES 0x774410
// VERIFIES 0x7748A0
// VERIFIES 0x7748B0
// VERIFIES 0x774900
// VERIFIES 0x774CD0
// VERIFIES 0x774F50
// VERIFIES 0x775110
// VERIFIES 0x7754A0
// VERIFIES 0x7754B0
// VERIFIES 0x774950
// VERIFIES 0x774670
// VERIFIES 0x7747C0
// VERIFIES 0x774980
// VERIFIES 0x774B30
// VERIFIES 0x774BC0
// VERIFIES 0x774C70
// VERIFIES 0x7754D0
// VERIFIES 0x7754C0
#include "graphics/surface.h"
#include "platform/comm.h"
#include "platform/sleep.h"
#include "runtime/fixes.h"
#include "serial/winmodemclass.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace {

int failures = 0;

void Check(std::string const & what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what.c_str());
		++failures;
	}
}

std::vector<unsigned> sleeps;

// The stand-in device: one port (handle 7), events numbered from 20.
class Device : public Platform::CommDevice
{
public:
	WinModemClass * Modem = nullptr;
	std::vector<std::string> Calls;
	std::string Opened;
	int OpenAnswer = 7;
	int NextEvent = 20;
	bool GetStateAnswer = true;
	bool SetStateAnswer = true;
	unsigned StateFlags = 0x572A;
	std::vector<Platform::CommState> StatesSet;
	Platform::CommTimeouts Timeouts;
	unsigned ErrorsToReport = 0;
	unsigned ModemLines = 0;
	std::string Incoming;
	std::vector<unsigned> ReadCounts;
	void * PendingBuffer = nullptr;
	unsigned PendingCount = 0;
	std::vector<std::string> Written;
	bool WritesPend = false;
	int WriteIncomplete = 0;
	int WriteWaits = 0;
	std::vector<std::string> Responses; // one per command written (not a lone "\r")
	unsigned LastErrorValue = 0;

	int Open(char const * name) override
	{
		Opened = name;
		Calls.push_back("open");
		return OpenAnswer;
	}
	bool Close(int handle) override
	{
		Calls.push_back("close " + std::to_string(handle));
		return true;
	}
	bool Setup(int handle, unsigned in, unsigned out) override
	{
		Calls.push_back("setup " + std::to_string(handle) + " " + std::to_string(in) + " " + std::to_string(out));
		return true;
	}
	bool Purge(int handle, unsigned flags) override
	{
		Calls.push_back("purge " + std::to_string(handle) + " " + std::to_string(flags));
		return true;
	}
	int Create_Event(bool manual, bool signalled) override
	{
		Calls.push_back(std::string("event") + (manual ? " manual" : "") + (signalled ? " set" : ""));
		return NextEvent++;
	}
	bool Reset_Event(int event) override
	{
		Calls.push_back("reset " + std::to_string(event));
		return true;
	}
	bool Get_State(int, Platform::CommState * state) override
	{
		Calls.push_back("get state");
		if (!GetStateAnswer) {
			return false;
		}
		*state = Platform::CommState();
		state->Flags = StateFlags;
		state->BaudRate = 1;
		state->XonChar = 17;
		return true;
	}
	bool Set_State(int, Platform::CommState const * state) override
	{
		Calls.push_back("set state");
		StatesSet.push_back(*state);
		return SetStateAnswer;
	}
	bool Set_Timeouts(int, Platform::CommTimeouts const * timeouts) override
	{
		Calls.push_back("timeouts");
		Timeouts = *timeouts;
		return true;
	}
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
		*errors = ErrorsToReport;
		ErrorsToReport = 0;
		status->Flags = 0;
		status->InQueue = static_cast<unsigned>(Incoming.size());
		status->OutQueue = 3;
		return true;
	}
	bool Get_Mask(int, unsigned * mask) override
	{
		Calls.push_back("mask");
		*mask = 0;
		return true;
	}
	bool Escape(int, unsigned function) override
	{
		Calls.push_back("escape " + std::to_string(function));
		return true;
	}
	bool Get_Modem_Status(int, unsigned * status) override
	{
		Calls.push_back("lines");
		*status = ModemLines;
		return true;
	}
	bool Get_Overlapped_Result(int, Platform::CommOverlapped * overlapped, unsigned * bytes, bool wait) override
	{
		Check("GetOverlappedResult: not waiting", !wait);
		if (overlapped == &Modem->ReadOverlapped) {
			if (Incoming.empty()) {
				LastErrorValue = 0x3E4;
				return false;
			}
			unsigned const n = std::min<unsigned>(PendingCount, static_cast<unsigned>(Incoming.size()));
			std::memcpy(PendingBuffer, Incoming.data(), n);
			Incoming.erase(0, n);
			*bytes = n;
			return true;
		}
		++WriteWaits;
		if (WriteIncomplete > 0) {
			--WriteIncomplete;
			LastErrorValue = 0x3E4;
			return false;
		}
		*bytes = 0;
		return true;
	}
	bool Read(int, void * buffer, unsigned count, unsigned * read, Platform::CommOverlapped * overlapped) override
	{
		Check("ReadFile: the read record", overlapped == &Modem->ReadOverlapped);
		ReadCounts.push_back(count);
		if (!Incoming.empty()) {
			unsigned const n = std::min<unsigned>(count, static_cast<unsigned>(Incoming.size()));
			std::memcpy(buffer, Incoming.data(), n);
			Incoming.erase(0, n);
			*read = n;
			return true;
		}
		*read = 0;
		PendingBuffer = buffer;
		PendingCount = count;
		LastErrorValue = 0x3E5;
		return false;
	}
	bool Write(int, void const * buffer, unsigned count, unsigned * written, Platform::CommOverlapped * overlapped)
		override
	{
		Check("WriteFile: the write record", overlapped == &Modem->WriteOverlapped);
		std::string const text(static_cast<char const *>(buffer), count);
		Written.push_back(text);
		if (text != "\r" && !Responses.empty()) {
			Incoming += Responses.front();
			Responses.erase(Responses.begin());
		}
		if (WritesPend) {
			LastErrorValue = 0x3E5;
			return false;
		}
		*written = count;
		return true;
	}
	unsigned Last_Error() override
	{
		return LastErrorValue;
	}
};

struct Fixture
{
	Device device;
	std::unique_ptr<WinModemClass> modem = std::make_unique<WinModemClass>();
	Fixture()
	{
		device.Modem = modem.get();
		Platform::Comm = &device;
	}
	~Fixture()
	{
		modem.reset();
		Platform::Comm = &Platform::Default_Comm();
	}
	void Open()
	{
		modem->Serial_Port_Open("COM2", 19200, 2, 7, 2);
		device.Calls.clear();
	}
};

std::string echoed;
int abortAnswer = 0;

void TestConstruction()
{
	Fixture f;
	Check("constructed: a ring, no port, nothing counted", f.modem->Buffer != nullptr && f.modem->PortHandle == -1
		&& f.modem->FramingErrors == 0 && f.modem->TransmitQueueFull == 0 && f.modem->ReadPosition == 0
		&& f.modem->WritePosition == 0 && !f.modem->ReadPending && !f.modem->WritePending
		&& f.modem->EchoFunction == nullptr && f.modem->AbortFunction == nullptr && f.modem->DialMethod == 0);
	Check("the port handle: -1", f.modem->Get_Port_Handle() == -1);
	f.modem->Serial_Port_Close();
	Check("closing no port: nothing", f.device.Calls.empty());
	f.modem->PortHandle = 9;
	f.modem.reset();
	Check("destroyed: the port closed", f.device.Calls == (std::vector<std::string>{"close 9"}));
	// No port: the default device.
	Platform::Comm = &Platform::Default_Comm();
	WinModemClass bare;
	Check("the host has no serial port: -1", bare.Serial_Port_Open("COM1", 9600, 0, 8, 1) == -1
		&& bare.PortHandle == -1);
}

void TestOpen()
{
	Fixture f;
	f.device.ErrorsToReport = 0x8 | 0x400;
	f.device.Incoming = "xy";
	Check("open: the handle", f.modem->Serial_Port_Open("COM2", 19200, 2, 7, 2) == 7 && f.modem->PortHandle == 7);
	Check("open: the device name", f.device.Opened == "\\\\.\\COM2");
	Check("open: the calls in order", f.device.Calls == (std::vector<std::string>{"open", "setup 7 8192 8192",
		"purge 7 15", "event manual set", "event manual set", "get state", "set state", "timeouts", "escape 5"}));
	Check("open: the events", f.modem->ReadOverlapped.Event == 20 && f.modem->WriteOverlapped.Event == 21
		&& f.modem->ReadOverlapped.Internal == 0 && f.modem->WriteOverlapped.Offset == 0);
	Platform::CommState const & set = f.device.StatesSet.back();
	Check("open: the settings", set.BaudRate == 19200 && set.Parity == 2 && set.ByteSize == 7 && set.StopBits == 1
		&& set.Flags == 0x2015 && set.XonChar == 17);
	Check("open: the settings kept", std::memcmp(&f.modem->SavedState, &set, sizeof(set)) == 0);
	Check("open: the timeouts", f.device.Timeouts.ReadInterval == 1000 && f.device.Timeouts.ReadTotalMultiplier == 0
		&& f.device.Timeouts.ReadTotalConstant == 3000 && f.device.Timeouts.WriteTotalMultiplier == 500
		&& f.device.Timeouts.WriteTotalConstant == 1000);
	Check("open: the queues and the errors counted", f.modem->InQueue == 2 && f.modem->OutQueue == 3
		&& f.modem->FramingErrors == 1 && f.modem->IOErrors == 1 && f.modem->ParityErrors == 0);

	// Again: the open port closed first; flags all set keep their bits.
	f.device.Calls.clear();
	f.device.StateFlags = 0xFFFFFFFF;
	f.device.OpenAnswer = 8;
	f.modem->Serial_Port_Open("COM3", 9600, 0, 8, 1);
	Check("reopen: the old port closed", f.device.Calls.front() == "close 7" && f.modem->PortHandle == 8);
	Check("reopen: the mask", f.device.StatesSet.back().Flags == 0xFFFFA8D5u && f.device.StatesSet.back().StopBits == 0);

	// Settings refused: not kept.
	Platform::CommState const before = f.modem->SavedState;
	f.device.SetStateAnswer = false;
	f.modem->Serial_Port_Open("COM3", 300, 0, 8, 1);
	Check("settings refused: not kept, the port open", std::memcmp(&f.modem->SavedState, &before, sizeof(before)) == 0
		&& f.modem->PortHandle == 8);
	f.device.SetStateAnswer = true;
	f.device.GetStateAnswer = false;
	f.device.Calls.clear();
	f.modem->Serial_Port_Open("COM3", 300, 0, 8, 1);
	Check("settings unreadable: none set, the rest done", std::find(f.device.Calls.begin(), f.device.Calls.end(),
		"set state") == f.device.Calls.end() && f.device.Calls.back() == "escape 5");
	f.device.GetStateAnswer = true;

	// Not opened: -1, nothing else.
	f.device.Calls.clear();
	f.device.OpenAnswer = -1;
	Check("not opened: -1", f.modem->Serial_Port_Open("COM4", 9600, 0, 8, 1) == -1);
	Check("not opened: only the old one closed", f.device.Calls == (std::vector<std::string>{"close 8", "open"})
		&& f.modem->PortHandle == -1);
	// A long name runs past the executable's 266 bytes; only the FIX
	// WinModemStrcatBound build cuts it.
	if constexpr (Fixes::Enabled) {
		std::string const longName(400, 'C');
		f.modem->Serial_Port_Open(longName.c_str(), 9600, 0, 8, 1);
		Check("a long name: cut to the buffer (FIX WinModemStrcatBound)", f.device.Opened.size() == 265);
	}
}

void TestSmallSlots()
{
	Fixture f;
	f.Open();
	f.modem->Set_Modem_Dial_Type(1);
	Check("dial type", f.modem->DialMethod == 1);
	f.device.ModemLines = 0x10 | 0x80 | 0x100 | 0x1;
	Check("modem lines: CTS and RLSD", f.modem->Get_Modem_Status() == (0x10u | 0x80u));
	f.device.ModemLines = 0x20 | 0x40;
	Check("modem lines: DSR and RING", f.modem->Get_Modem_Status() == (0x20u | 0x40u));
	f.device.Calls.clear();
	f.modem->Set_Serial_DTR(true);
	f.modem->Set_Serial_DTR(false);
	Check("DTR: SETDTR, CLRDTR", f.device.Calls == (std::vector<std::string>{"escape 5", "escape 6"}));
	auto echo = [](char c) { echoed += c; };
	auto abort = []() { return abortAnswer; };
	f.modem->Set_Echo_Function(echo);
	f.modem->Set_Abort_Function(abort);
	Check("callbacks kept", f.modem->EchoFunction == static_cast<void (*)(char)>(echo)
		&& f.modem->AbortFunction == static_cast<int (*)()>(abort));
	Check("the port handle", f.modem->Get_Port_Handle() == 7);
	f.device.Calls.clear();
	f.modem->Serial_Port_Close();
	Check("closed", f.device.Calls == (std::vector<std::string>{"close 7"}) && f.modem->PortHandle == -1);

	// Errors counted.
	f.modem->Count_Errors(0x1 | 0x2 | 0x4 | 0x8 | 0x10 | 0x100 | 0x400, Platform::CommStatus());
	Check("errors: each counted", f.modem->ReceiveQueueOverflows == 1 && f.modem->ReceiveOverruns == 1
		&& f.modem->ParityErrors == 1 && f.modem->FramingErrors == 1 && f.modem->TransmitQueueFull == 1
		&& f.modem->IOErrors == 1);
	f.modem->Count_Errors(0, Platform::CommStatus());
	Check("no errors: nothing", f.modem->IOErrors == 1);
}

void TestFailsafe()
{
	Fixture f;
	f.Open();
	f.modem->ReadPending = true;
	f.modem->WritePending = true;
	Check("failsafe: true", f.modem->Enter_Failsafe_Mode());
	Check("failsafe: the calls", f.device.Calls == (std::vector<std::string>{"purge 7 15", "reset 20", "reset 21",
		"get state", "set state", "mask", "escape 5", "lines", "escape 3"}));
	Platform::CommState const & set = f.device.StatesSet.back();
	Check("failsafe: 9600 8N1", set.BaudRate == 9600 && set.ByteSize == 8 && set.Parity == 0 && set.StopBits == 0
		&& set.Flags == 0x1011);
	Check("failsafe: nothing pending", !f.modem->ReadPending && !f.modem->WritePending);
	f.device.StateFlags = 0xFFFFFFFF;
	f.modem->Enter_Failsafe_Mode();
	Check("failsafe: the mask", f.device.StatesSet.back().Flags == 0xFFFF98D1u);
	f.device.SetStateAnswer = false;
	f.device.Calls.clear();
	Check("failsafe refused: false, stopped", !f.modem->Enter_Failsafe_Mode() && f.device.Calls.back() == "set state");
	f.device.SetStateAnswer = true;
	f.device.GetStateAnswer = false;
	Check("failsafe, settings unreadable: true", f.modem->Enter_Failsafe_Mode());
	f.device.GetStateAnswer = true;

	f.device.Calls.clear();
	f.device.StatesSet.clear();
	f.modem->Leave_Failsafe_Mode();
	Check("leave failsafe: the calls", f.device.Calls == (std::vector<std::string>{"purge 7 15", "reset 20", "reset 21",
		"set state", "escape 3", "escape 5"}));
	Check("leave failsafe: the kept settings", f.device.StatesSet.size() == 1
		&& std::memcmp(&f.device.StatesSet[0], &f.modem->SavedState, sizeof(Platform::CommState)) == 0
		&& f.device.StatesSet[0].BaudRate == 19200);
}

void TestReading()
{
	Fixture f;
	f.Open();
	echoed.clear();
	f.modem->Set_Echo_Function([](char c) { echoed += c; });
	f.device.Incoming = "AB\rC";
	f.device.ErrorsToReport = 0x2;
	Check("read: something came", f.modem->Read_Serial_Chars());
	Check("read: as many as waiting, then one at a time", f.device.ReadCounts == (std::vector<unsigned>{4, 1}));
	Check("read: into the ring, the read pending", f.modem->WritePosition == 4 && f.modem->ReadPending
		&& std::memcmp(f.modem->Buffer, "AB\rC", 4) == 0 && f.modem->ReceiveOverruns == 1);
	Check("read: the read event reset", f.device.Calls == (std::vector<std::string>{"reset 20"}));
	char out[8] = {};
	// Nothing new: 0 although the ring holds four (quirk).
	Check("read off, nothing new: 0 (quirk)", f.modem->Read_From_Serial_Port(out, 8) == 0 && f.modem->ReadPosition == 0);
	// The pending read finishes with two more.
	f.device.Incoming = "DE";
	f.device.ReadCounts.clear();
	int const got = f.modem->Read_From_Serial_Port(out, 5);
	Check("read off: five of six", got == 5 && std::memcmp(out, "AB\rCD", 5) == 0 && f.modem->ReadPosition == 5);
	Check("read off: echoed but the carriage return", echoed == "ABCD");
	Check("read off: the pending read finished with one byte, then one read", f.modem->WritePosition == 6
		&& f.device.ReadCounts == (std::vector<unsigned>{1, 1}));
	// Plenty waiting: at most 0x2000 a read.
	f.modem->ReadPending = false;
	f.device.Incoming = std::string(0x2100, 'z');
	f.device.ReadCounts.clear();
	f.modem->Read_Serial_Chars();
	Check("read: at most 0x2000 at once", f.device.ReadCounts.size() >= 2 && f.device.ReadCounts[0] == 0x2000
		&& f.device.ReadCounts[1] == 1);
	Check("read: the ring wraps", f.modem->WritePosition == ((6 + 0x2100) & 0x1FFF));
	// A pending read not done: false, nothing else.
	f.device.Calls.clear();
	f.device.ReadCounts.clear();
	Check("read pending, not done: false", !f.modem->Read_Serial_Chars() && f.device.Calls.empty()
		&& f.device.ReadCounts.empty());
	// The wrap of the ring when reading off.
	f.modem->ReadPosition = 0x1FFE;
	f.modem->WritePosition = 2;
	f.modem->ReadPending = false;
	f.device.Incoming = "q";
	f.modem->Buffer[0x1FFE] = 'w';
	f.modem->Buffer[0x1FFF] = 'x';
	f.modem->Buffer[0] = 'y';
	f.modem->Buffer[1] = 'z';
	f.modem->EchoFunction = nullptr;
	char wrap[8] = {};
	Check("read off across the wrap", f.modem->Read_From_Serial_Port(wrap, 8) == 5 && std::memcmp(wrap, "wxyzq", 5) == 0
		&& f.modem->ReadPosition == 3);
}

void TestWriting()
{
	Fixture f;
	f.Open();
	f.modem->Write_To_Serial_Port("hello", 5);
	Check("write: sent, not pending", f.device.Written == (std::vector<std::string>{"hello"}) && !f.modem->WritePending
		&& f.device.Calls == (std::vector<std::string>{"reset 21"}));
	f.device.WritesPend = true;
	f.modem->Write_To_Serial_Port("again", 5);
	Check("write: pending", f.modem->WritePending && f.device.WriteWaits == 0);
	f.device.WriteIncomplete = 2;
	f.device.WritesPend = false;
	f.modem->Wait_For_Serial_Write();
	Check("wait: until done, then not pending", f.device.WriteWaits == 3 && !f.modem->WritePending
		&& f.device.Calls.back() == "reset 21");
	f.device.WriteWaits = 0;
	f.modem->Wait_For_Serial_Write();
	Check("wait, nothing pending: no wait", f.device.WriteWaits == 0);

	// Dialing.
	f.device.Written.clear();
	f.modem->Dial_Modem("5551234");
	f.modem->Set_Modem_Dial_Type(1);
	f.modem->Dial_Modem("9");
	Check("dial: tone, then pulse", f.device.Written == (std::vector<std::string>{"ATDT5551234\r", "ATDP9\r"}));
	f.device.Written.clear();
	if constexpr (Fixes::Enabled) { // the executable runs past its 80 bytes
		std::string const longNumber(100, '1');
		f.modem->Dial_Modem(longNumber.c_str());
		Check("dial: a long number cut (FIX WinModemStrcatBound)", f.device.Written.size() == 1
			&& f.device.Written[0].size() == 79);
	}
	f.device.WritesPend = true;
	f.device.WriteWaits = 0;
	f.modem->Dial_Modem("1");
	Check("dial, pending: waited for", !f.modem->WritePending && f.device.WriteWaits == 1);
	f.device.WritesPend = false;
}

void TestResult()
{
	Fixture f;
	f.Open();
	DSurface::IsFocused = true;
	char answer[32];
	f.device.Incoming = "ATZ\r\r\nOK\r\n";
	int const left = f.modem->Get_Modem_Result(1000, answer, 32, 0);
	Check("result: the echo cut, the answer", std::strcmp(answer, "OK") == 0);
	Check("result: the ticks left", left > 900 && left <= 1000);
	// An answer after an empty line.
	f.device.Incoming = "\r\n0\r";
	f.modem->Get_Modem_Result(1000, answer, 32, 0);
	Check("result: leading line ends cut", std::strcmp(answer, "0") == 0);
	// An echo inside: cut before it.
	f.device.Incoming = "junkAT&F\rERROR\r";
	f.modem->Get_Modem_Result(1000, answer, 32, 0);
	Check("result: everything to the echo's end cut", std::strcmp(answer, "ERROR") == 0);
	// No time: what came at once, 0 left.
	f.device.Incoming = "NO CARRIER";
	Check("result, no time: 0", f.modem->Get_Modem_Result(0, answer, 32, 0) == 0);
	Check("result, no time: what came", std::strcmp(answer, "NO CARRIER") == 0);
	// Full buffer: the last byte cleared.
	f.device.Incoming = "123456789";
	f.modem->Get_Modem_Result(1000, answer, 5, -1);
	Check("result, full: four kept", std::strcmp(answer, "1234") == 0);
	f.device.Incoming.clear();
	// The abort function and the focus.
	abortAnswer = 7;
	f.modem->Set_Abort_Function([]() { return abortAnswer; });
	Check("result: aborted", f.modem->Get_Modem_Result(1000, answer, 32, 0) == 7);
	abortAnswer = 0;
	DSurface::IsFocused = false;
	Check("result: the focus lost", f.modem->Get_Modem_Result(1000, answer, 32, 0) == 0);
	DSurface::IsFocused = true;
	if constexpr (Fixes::Enabled) {
		// The executable writes the byte before the buffer then (FIX
		// WinModemResultLength).
		Check("result: a guard for no room", f.modem->Get_Modem_Result(1000, answer, 0, 0) == 0);
	}
}

void TestCommand()
{
	Fixture f;
	f.Open();
	DSurface::IsFocused = true;
	sleeps.clear();
	char buffer[16] = {};
	f.device.Responses = {"AT\r\r\nOK\r\n"};
	Check("command: OK", f.modem->Send_Command_To_Modem("AT", '\r', buffer, 16, 600, 3, 0) == 2);
	Check("command: written once, with its terminator", f.device.Written == (std::vector<std::string>{"AT\r"}));
	Check("command: the flush's pause", sleeps == (std::vector<unsigned>{100}));
	f.device.Written.clear();
	f.device.Responses = {"0\r"};
	Check("command: numeric OK", f.modem->Send_Command_To_Modem("ATV0", '\r', buffer, 16, 600, 3, 0) == 3);
	f.device.Responses = {"ERROR\r"};
	Check("command: ERROR", f.modem->Send_Command_To_Modem("ATX9", '\r', buffer, 16, 600, 3, 0) == 1);
	f.device.Responses = {"042\r"};
	std::memset(buffer, 0, sizeof(buffer));
	Check("command: three digits", f.modem->Send_Command_To_Modem("ATI0", '\r', buffer, 16, 600, 3, 0) == 2
		&& std::strcmp(buffer, "042") == 0);
	// Anything else: copied, a carriage return sent, tried again.
	f.device.Written.clear();
	sleeps.clear();
	f.device.Responses = {"RING\r", "BUSY\r"};
	std::memset(buffer, 0, sizeof(buffer));
	Check("command: tries used up: 0", f.modem->Send_Command_To_Modem("ATA", '\r', buffer, 3, 600, 2, 0) == 0);
	Check("command: each try written, a carriage return after each answer", f.device.Written
		== (std::vector<std::string>{"ATA\r", "\r", "ATA\r", "\r"}));
	Check("command: the last answer copied, at most the length", std::strncmp(buffer, "BUS", 3) == 0
		&& buffer[3] == '\0');
	Check("command: the pauses", sleeps == (std::vector<unsigned>{100, 100, 100, 100, 100}));
	// No tries; no time.
	f.device.Written.clear();
	Check("command: no tries: 0", f.modem->Send_Command_To_Modem("AT", '\r', buffer, 16, 600, 0, 0) == 0
		&& f.device.Written.empty());
	f.device.Responses = {"OK\r"};
	Check("command: no time: 0", f.modem->Send_Command_To_Modem("AT", '\r', buffer, 16, 0, 3, 0) == 0
		&& f.device.Written.size() == 1);
	// A long command runs past the executable's 80 bytes; only the FIX
	// WinModemStrcatBound build cuts it.
	if constexpr (Fixes::Enabled) {
		f.device.Written.clear();
		f.device.Incoming.clear();
		f.device.Responses = {"OK\r"};
		std::string const longCommand(120, 'A');
		f.modem->Send_Command_To_Modem(longCommand.c_str(), '\r', buffer, 16, 600, 1, 0);
		Check("command: a long one cut (FIX WinModemStrcatBound)", f.device.Written.size() == 1
			&& f.device.Written[0].size() == 79);
	}
}

} // namespace

int main()
{
	Platform::SleepHandler = [](unsigned milliseconds) { sleeps.push_back(milliseconds); };
	bool const focused = DSurface::IsFocused;
	TestConstruction();
	TestOpen();
	TestSmallSlots();
	TestFailsafe();
	TestReading();
	TestWriting();
	TestResult();
	TestCommand();
	DSurface::IsFocused = focused;
	Platform::SleepHandler = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	return 0;
}
