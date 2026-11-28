#include "serial/winmodemclass.h"

#include "graphics/surface.h"
#include "platform/sleep.h"
#include "runtime/fixes.h"
#include "runtime/systemtimer.h"

#include <algorithm>
#include <cstring>

WinModemClass * WinModemClass::Instance = nullptr; // 0xB72D20

namespace {

int const RingSize = 0x2000;
unsigned const IoIncomplete = 0x3E4; // ERROR_IO_INCOMPLETE
unsigned const IoPending = 0x3E5;    // ERROR_IO_PENDING

int Now()
{
	return static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
}

// What a countdown started at `start` with `left` ticks has left (the
// executable's timer objects, inline): `left` itself when it never started
// (-1), 0 once as many ticks have passed.
int Remaining(int start, int left)
{
	if (start == -1) {
		return left;
	}
	int const elapsed = Now() - start;
	return elapsed >= left ? 0 : left - elapsed;
}

// The executable's strcat (in line each time) onto a stack buffer of
// `size` bytes: unbounded, quirk kept (a longer text runs past it), and a
// null `text` is read through.
void Append(char * buffer, std::size_t size, char const * text)
{
	if constexpr (Fixes::Enabled) {
		// FIX WinModemStrcatBound (see Serial_Port_Open 0x774410): nothing
		// for a null text, the copy cut at the buffer's end.
		if (text == nullptr) {
			return;
		}
		std::size_t const used = std::strlen(buffer);
		if (used + 1 >= size) {
			return;
		}
		std::size_t const room = size - used - 1;
		std::size_t const length = std::min(std::strlen(text), room);
		std::memcpy(buffer + used, text, length);
		buffer[used + length] = '\0';
		return;
	}
	(void)size;
	std::strcat(buffer, text);
}

} // namespace

// gamemd 0x774120 WinModemClass::WinModemClass() (?)
WinModemClass::WinModemClass()
{
	Buffer = new unsigned char[RingSize]; // operator new 0x2000
	// ReadPosition, WritePosition, ReadPending, WritePending, AbortFunction,
	// EchoFunction, the six error counts and the dial method 0, PortHandle
	// -1: their initializers.
}

// gamemd 0x775610 WinModemClass::~WinModemClass() (deleting) (?)
// gamemd 0x774170 WinModemClass::~WinModemClass() (?)
WinModemClass::~WinModemClass()
{
	if (PortHandle != -1) {
		// "Closing serial port"
		Platform::Comm->Close(PortHandle); // CloseHandle
		PortHandle = -1;
	}
	if (Buffer != nullptr) {
		delete[] Buffer; // 0x7C8B3D
	}
}

// gamemd 0x774410 WinModemClass::Serial_Port_Open(char *, int, int, int, int) (?)
int WinModemClass::Serial_Port_Open(char const * port, int baud, int parity, int byteSize, int stopBits)
{
	// FIX WinModemStrcatBound: the executable's strcat (in line here, in
	// 0x774F50 and in 0x775110) reads a null text (NullModemClass::Init
	// passes none for a port number it does not know: a fault) and copies
	// past its buffer (266 bytes for the port name, 80 for the dial string
	// and the command); this adds nothing for a null text and cuts the copy
	// at the buffer's end.
	char name[266] = "\\\\.\\"; // the string at 0x8498A8, then 0x105 zero bytes
	Append(name, sizeof(name), port);
	if (PortHandle != -1) {
		// "Closing serial port"
		Platform::Comm->Close(PortHandle);
		PortHandle = -1;
	}
	// "Opening serial port %s"
	int const handle = Platform::Comm->Open(name); // CreateFileA, overlapped
	if (handle == -1) {
		// "Failed to get valid port handle - error %d"
		return -1;
	}
	// "Port opened OK"
	PortHandle = handle;
	Platform::Comm->Setup(handle, 0x2000, 0x2000); // SetupComm
	Platform::Comm->Purge(PortHandle, 0xF);        // PurgeComm: every abort and clear
	ReadOverlapped = Platform::CommOverlapped();
	ReadOverlapped.Event = Platform::Comm->Create_Event(true, true); // CreateEventA
	WriteOverlapped = Platform::CommOverlapped();
	WriteOverlapped.Event = Platform::Comm->Create_Event(true, true);
	Platform::CommState state;
	if (!Platform::Comm->Get_State(handle, &state)) {
		// "GetCommState returned error code %d"
	} else {
		state.Parity = static_cast<unsigned char>(parity);
		state.BaudRate = static_cast<unsigned>(baud);
		state.ByteSize = static_cast<unsigned char>(byteSize);
		state.StopBits = static_cast<unsigned char>(stopBits - 1);
		state.Flags = (state.Flags & 0xFFFFA8D5u) | 0x2015u;
		if (Platform::Comm->Set_State(handle, &state)) {
			SavedState = state; // +0x206C
		} else {
			// "SetCommState returned error (%s)"
		}
	}
	Platform::CommTimeouts timeouts;
	timeouts.ReadInterval = 1000;
	timeouts.ReadTotalMultiplier = 0;
	timeouts.ReadTotalConstant = 3000;
	timeouts.WriteTotalMultiplier = 500;
	timeouts.WriteTotalConstant = 1000;
	if (!Platform::Comm->Set_Timeouts(handle, &timeouts)) {
		// "SetCommTimeouts returned error code %d"
	}
	Set_Serial_DTR(true); // slot 4
	unsigned errors = 0;
	Platform::CommStatus status;
	if (Platform::Comm->Clear_Error(PortHandle, &errors, &status)) {
		InQueue = static_cast<int>(status.InQueue);
		OutQueue = static_cast<int>(status.OutQueue);
		if (errors != 0) {
			Count_Errors(errors, status); // 0x7754D0
		}
	}
	return handle;
}

// gamemd 0x7748A0 WinModemClass::Set_Modem_Dial_Type(int) (?)
void WinModemClass::Set_Modem_Dial_Type(int method)
{
	DialMethod = method; // +0x60
}

// gamemd 0x7748B0 WinModemClass::Get_Modem_Status() (?)
unsigned WinModemClass::Get_Modem_Status()
{
	unsigned status = 0;
	Platform::Comm->Get_Modem_Status(PortHandle, &status); // GetCommModemStatus, its answer not read
	unsigned lines = 0;
	if ((status & 0x10) != 0) { // MS_CTS_ON
		lines = 0x10;
	}
	if ((status & 0x20) != 0) { // MS_DSR_ON
		lines |= 0x20;
	}
	if ((status & 0x40) != 0) { // MS_RING_ON
		lines |= 0x40;
	}
	if ((status & 0x80) != 0) { // MS_RLSD_ON
		lines |= 0x80;
	}
	return lines;
}

// gamemd 0x774900 WinModemClass::Set_Serial_DTR(bool) (?)
void WinModemClass::Set_Serial_DTR(bool on)
{
	if (!Platform::Comm->Escape(PortHandle, on ? 5u : 6u)) { // SETDTR, CLRDTR
		// "Set Serial DTR - EscapeCommFunction failed with error %d"
	}
}

// gamemd 0x774CD0 WinModemClass::Get_Modem_Result(int, char *, int, int) (?)
int WinModemClass::Get_Modem_Result(int delay, char * buffer, int length, int lineDelay)
{
	if constexpr (Fixes::Enabled) {
		if (length <= 0) {
			// FIX WinModemResultLength: the executable clears `length` bytes
			// (a negative length as a count past 2 GB: a fault) and clears
			// the byte before the buffer for 0; this answers 0 at once.
			return 0;
		}
	}
	int received = 0;
	std::memset(buffer, 0, static_cast<std::size_t>(length));
	int lineStart = Now();
	int lineLeft = lineDelay;
	int start;
	int left;
	for (;;) {
		start = Now();
		left = delay;
		for (;;) {
			if (AbortFunction != nullptr) { // +0x68
				int const aborted = AbortFunction();
				if (aborted != 0) {
					return aborted;
				}
			}
			if (!DSurface::IsFocused) { // 0xA8ED80
				return 0;
			}
			int const room = std::max(length - received, 0);
			int const got = Read_From_Serial_Port(buffer + received, room); // 0x774B30
			if (got != 0) {
				received += got;
				lineStart = Now();
				lineLeft = lineDelay;
			}
			if (Remaining(start, left) == 0 || received >= length) {
				break;
			}
			if (std::strchr(buffer, '\r') == nullptr) { // 0x7CAF30
				continue;
			}
			if (lineDelay == -1 || Remaining(lineStart, lineLeft) == 0) {
				break;
			}
		}
		buffer[length - 1] = '\0';
		char * line = std::strstr(buffer, "AT"); // 0x7CA4B0; the string at 0x832678
		if (line != nullptr && buffer[0] == 'A' && buffer[1] == 'T' && std::strchr(buffer, '\r') != nullptr) {
			line = std::strchr(buffer, '\r'); // the echo's own line
		}
		if (line == nullptr) {
			if (buffer[0] != '\r' && buffer[0] != '\n') {
				break;
			}
			line = std::strchr(buffer, '\r');
			char const * const newline = std::strchr(buffer, '\n');
			if (line == nullptr || (newline != nullptr && newline < line)) {
				line = std::strchr(buffer, '\n');
			}
			if (line == nullptr) {
				break;
			}
		}
		while (*line == '\r' || *line == '\n') {
			++line;
		}
		if (line != buffer) {
			int const cut = static_cast<int>(line - buffer);
			std::memmove(buffer, line, static_cast<std::size_t>(length - cut)); // 0x7CA090
			received -= cut;
		}
		// Read on, the time restarted (quirk kept: also when nothing was cut).
	}
	char * const last = std::strrchr(buffer, '\r'); // 0x7C8DF0
	if (last != nullptr) {
		*last = '\0';
	}
	return Remaining(start, left);
}

// gamemd 0x774F50 WinModemClass::Dial_Modem(char *) (?)
void WinModemClass::Dial_Modem(char const * number)
{
	// "Creating dial string"
	char dial[80] = "ATD"; // the string at 0x849B44
	Append(dial, sizeof(dial), DialMethod == 0 ? "T" : "P"); // 0x83ED5C / 0x83ED58; "Dial type is tone/pulse"
	Append(dial, sizeof(dial), number);
	Append(dial, sizeof(dial), "\r"); // 0x8327A0
	// "Send to modem: %s"
	Wait_For_Serial_Write();
	unsigned written = 0;
	if (!Platform::Comm->Write(PortHandle, dial, static_cast<unsigned>(std::strlen(dial)), &written, &WriteOverlapped)) {
		if (Platform::Comm->Last_Error() == IoPending) {
			WritePending = true;
			Wait_For_Serial_Write();
			return;
		}
		// "Writing to port handle failed with error %d"
	}
	Wait_For_Serial_Write();
}

// gamemd 0x775110 WinModemClass::Send_Command_To_Modem(char *, char, char *, int, int, int, int) (?)
int WinModemClass::Send_Command_To_Modem(char const * command, char terminator, char * buffer, int length, int delay,
	int retries, int lineDelay)
{
	char line[80] = {};
	Append(line, sizeof(line), command);
	char const end[2] = {terminator, '\0'};
	Append(line, sizeof(line), end);
	char waiting[80];
	Read_From_Serial_Port(waiting, 0x50); // what is waiting, read off
	Platform::Sleep_For(100);             // Sleep, 0x7E11F0
	Read_From_Serial_Port(waiting, 0x50);
	for (int tries = 0; tries < retries; ++tries) {
		int const start = Now();
		int const left = delay;
		Wait_For_Serial_Write();
		unsigned written = 0;
		if (!Platform::Comm->Write(PortHandle, line, static_cast<unsigned>(std::strlen(line)), &written,
			&WriteOverlapped)) {
			if (Platform::Comm->Last_Error() == IoPending) {
				WritePending = true;
			} else {
				// "Writing to port handle failed with error %d"
			}
		}
		Wait_For_Serial_Write();
		if (Remaining(start, left) <= 0) {
			return 0;
		}
		// The ticks left, at least 1 (read twice more, as written).
		int wait = Remaining(start, left);
		wait = wait < 1 ? 1 : Remaining(start, left);
		char answer[80] = {};
		Get_Modem_Result(wait, answer, 0x50, lineDelay); // slot 5
		if (std::strcmp(answer, "0") == 0) { // the string at 0x82BFAC
			return 3;
		}
		if (std::strstr(answer, "OK") != nullptr) { // 0x81FD14
			return 2;
		}
		if (std::strstr(answer, "ERROR") != nullptr) { // 0x849B60
			return 1;
		}
		// strncpy of at most 0x50 bytes (signed compare: a negative length
		// is a count past 2 GB, a fault, quirk kept).
		std::size_t copy = static_cast<std::size_t>(std::min(length, 0x50));
		if constexpr (Fixes::Enabled) {
			// FIX WinModemAnswerLength: the executable's strncpy takes a
			// negative length as a count past 2 GB (it pads the buffer with
			// zeros until it faults); this copies nothing for it.
			copy = static_cast<std::size_t>(std::max(std::min(length, 0x50), 0));
		}
		bool const digits = std::strlen(answer) == 3 && answer[0] >= '0' && answer[0] <= '9' && answer[1] >= '0'
			&& answer[1] <= '9' && answer[2] >= '0' && answer[2] <= '9';
		if (copy != 0) {
			std::strncpy(buffer, answer, copy); // _strncpy 0x7C91D0
		}
		if (digits) {
			return 2;
		}
		Platform::Sleep_For(100);
		Wait_For_Serial_Write();
		if (!Platform::Comm->Write(PortHandle, "\r", 1, &written, &WriteOverlapped)) {
			if (Platform::Comm->Last_Error() == IoPending) {
				WritePending = true;
			} else {
				// "Writing to port handle failed with error %d"
			}
		}
		Wait_For_Serial_Write();
		Platform::Sleep_For(100);
	}
	return 0;
}

// gamemd 0x7754A0 WinModemClass::Set_Echo_Function(void (*)(char)) (?)
void WinModemClass::Set_Echo_Function(void (*echo)(char))
{
	EchoFunction = echo; // +0x64
}

// gamemd 0x7754B0 WinModemClass::Set_Abort_Function(int (*)()) (?)
void WinModemClass::Set_Abort_Function(int (*abort)())
{
	AbortFunction = abort; // +0x68
}

// gamemd 0x774950 WinModemClass::Serial_Port_Close() (?)
void WinModemClass::Serial_Port_Close()
{
	if (PortHandle != -1) {
		// "Closing serial port"
		Platform::Comm->Close(PortHandle);
		PortHandle = -1;
	}
}

// gamemd 0x774670 WinModemClass::Enter_Failsafe_Mode() (?)
bool WinModemClass::Enter_Failsafe_Mode()
{
	// "WinModemClass - Entering failsafe mode"
	Platform::Comm->Purge(PortHandle, 0xF);
	Platform::Comm->Reset_Event(ReadOverlapped.Event);
	Platform::Comm->Reset_Event(WriteOverlapped.Event);
	ReadPending = false;
	WritePending = false;
	Platform::CommState state;
	if (!Platform::Comm->Get_State(PortHandle, &state)) {
		// "GetCommState returned error (%s)"
	} else {
		state.Flags = (state.Flags & 0xFFFF98D1u) | 0x1011u;
		state.BaudRate = 9600;
		state.Parity = 0;
		state.ByteSize = 8;
		state.StopBits = 0;
		if (!Platform::Comm->Set_State(PortHandle, &state)) {
			// "SetCommState returned error (%s)"
			return false;
		}
	}
	unsigned mask = 0;
	Platform::Comm->Get_Mask(PortHandle, &mask); // GetCommMask, not used
	Set_Serial_DTR(true); // slot 4
	Get_Modem_Status();   // slot 3, not used
	if (!Platform::Comm->Escape(PortHandle, 3)) { // SETRTS
		// "Enter Failsafe Mode - EscapeCommFunction failed with error %d"
	}
	unsigned errors = 0;
	Platform::CommStatus status;
	if (Platform::Comm->Clear_Error(PortHandle, &errors, &status)) {
		InQueue = static_cast<int>(status.InQueue);
		OutQueue = static_cast<int>(status.OutQueue);
		if (errors != 0) {
			Count_Errors(errors, status);
		}
	}
	return true;
}

// gamemd 0x7747C0 WinModemClass::Leave_Failsafe_Mode() (?)
void WinModemClass::Leave_Failsafe_Mode()
{
	// "WinModemClass - Leaving failsafe mode"
	Platform::Comm->Purge(PortHandle, 0xF);
	Platform::Comm->Reset_Event(ReadOverlapped.Event);
	Platform::Comm->Reset_Event(WriteOverlapped.Event);
	ReadPending = false;
	WritePending = false;
	if (!Platform::Comm->Set_State(PortHandle, &SavedState)) {
		// "SetCommState returned error (%s)"
	}
	if (!Platform::Comm->Escape(PortHandle, 3)) {
		// "Leave Failsafe Mode - EscapeCommFunction failed with error %d"
	}
	unsigned errors = 0;
	Platform::CommStatus status;
	if (Platform::Comm->Clear_Error(PortHandle, &errors, &status)) {
		InQueue = static_cast<int>(status.InQueue);
		OutQueue = static_cast<int>(status.OutQueue);
		if (errors != 0) {
			Count_Errors(errors, status);
		}
	}
	Set_Serial_DTR(true);
}

// gamemd 0x774980 WinModemClass::Read_Serial_Chars() (?)
bool WinModemClass::Read_Serial_Chars()
{
	unsigned total = 0;
	if (ReadPending) { // +0x50
		unsigned got = 0;
		if (!Platform::Comm->Get_Overlapped_Result(PortHandle, &ReadOverlapped, &got, false)) {
			if (Platform::Comm->Last_Error() == IoIncomplete) {
				return false;
			}
			// "GetOverlappedResult in WinModemClass::Read_Serial_Chars failed with error %d"
		} else {
			ReadPending = false;
			for (unsigned i = 0; i < got; ++i) {
				Buffer[WritePosition] = ReadBuffer[i];
				WritePosition = (WritePosition + 1) & (RingSize - 1);
			}
			total = got;
		}
	}
	Platform::Comm->Reset_Event(ReadOverlapped.Event);
	unsigned count = 1;
	unsigned errors = 0;
	Platform::CommStatus status;
	if (Platform::Comm->Clear_Error(PortHandle, &errors, &status)) {
		InQueue = static_cast<int>(status.InQueue);
		OutQueue = static_cast<int>(status.OutQueue);
		if (errors != 0) {
			Count_Errors(errors, status);
		}
		count = status.InQueue;
		// A signed test (quirk kept: a count past 0x7FFFFFFF is read in
		// whole into the 0x2000 bytes of ReadBuffer).
		if (static_cast<int>(count) >= RingSize) {
			count = RingSize;
		} else if (count == 0) {
			count = 1;
		}
		if constexpr (Fixes::Enabled) {
			// FIX WinModemReadCount: the executable's signed test lets a
			// count past 0x7FFFFFFF through to ReadFile into its 0x2000-byte
			// buffer; this takes it as 0x2000.
			if (static_cast<int>(count) < 0) {
				count = RingSize;
			}
		}
	}
	for (;;) {
		unsigned got = 0;
		if (!Platform::Comm->Read(PortHandle, ReadBuffer, count, &got, &ReadOverlapped)) { // ReadFile
			break;
		}
		for (unsigned i = 0; i < got; ++i) {
			Buffer[WritePosition] = ReadBuffer[i];
			WritePosition = (WritePosition + 1) & (RingSize - 1);
		}
		total += got;
		count = 1;
	}
	if (Platform::Comm->Last_Error() == IoPending) {
		ReadPending = true;
		return total != 0;
	}
	// "Reading from port handle failed with error %d"
	return total != 0;
}

// gamemd 0x774B30 WinModemClass::Read_From_Serial_Port(unsigned char *, int) (?)
int WinModemClass::Read_From_Serial_Port(char * buffer, int length)
{
	if (!Read_Serial_Chars()) {
		return 0;
	}
	int count = WritePosition - ReadPosition;
	if (count < 0) {
		count += RingSize;
	}
	if (count > length) {
		count = length;
	}
	for (int i = 0; i < count; ++i) {
		char const c = static_cast<char>(Buffer[ReadPosition]);
		if (EchoFunction != nullptr && c != '\r') { // +0x64
			EchoFunction(c);
		}
		buffer[i] = static_cast<char>(Buffer[ReadPosition]);
		ReadPosition = (ReadPosition + 1) & (RingSize - 1);
	}
	return count;
}

// gamemd 0x774BC0 WinModemClass::Wait_For_Serial_Write() (?)
void WinModemClass::Wait_For_Serial_Write()
{
	// The original starts a countdown it never reads first (a clock read).
	if (WritePending) { // +0x51
		int const start = Now();
		int const left = 300;
		do {
			unsigned bytes = 0;
			if (Platform::Comm->Get_Overlapped_Result(PortHandle, &WriteOverlapped, &bytes, false)) {
				break;
			}
			if (Platform::Comm->Last_Error() != IoIncomplete) {
				break;
			}
		} while (Remaining(start, left) != 0);
		WritePending = false;
	}
	Platform::Comm->Reset_Event(WriteOverlapped.Event);
}

// gamemd 0x774C70 WinModemClass::Write_To_Serial_Port(unsigned char *, int) (?)
void WinModemClass::Write_To_Serial_Port(void const * buffer, int length)
{
	Wait_For_Serial_Write();
	unsigned written = 0;
	if (!Platform::Comm->Write(PortHandle, buffer, static_cast<unsigned>(length), &written, &WriteOverlapped)) {
		if (Platform::Comm->Last_Error() == IoPending) {
			WritePending = true;
			return;
		}
		// "Writing to port handle failed with error %d"
	}
}

// gamemd 0x7754D0 WinModemClass::Count_Errors(unsigned, COMSTAT) (?)
void WinModemClass::Count_Errors(unsigned errors, Platform::CommStatus status)
{
	if (errors != 0) {
		if ((errors & 0x8) != 0) { // CE_FRAME
			++FramingErrors;
		}
		// CE_BREAK (0x10): printed only.
		if ((errors & 0x400) != 0) { // CE_IOE
			++IOErrors;
		}
		if ((errors & 0x2) != 0) { // CE_OVERRUN
			++ReceiveOverruns;
		}
		if ((errors & 0x1) != 0) { // CE_RXOVER
			++ReceiveQueueOverflows;
		}
		if ((errors & 0x4) != 0) { // CE_RXPARITY
			++ParityErrors;
		}
		if ((errors & 0x100) != 0) { // CE_TXFULL
			++TransmitQueueFull;
		}
	}
	// The status bits (waiting for CTS, DSR, RLSD, XOFF; EOF sent; a
	// character waiting) are printed only.
	static_cast<void>(status);
}

// gamemd 0x7754C0 WinModemClass::Get_Port_Handle() const (?)
int WinModemClass::Get_Port_Handle() const
{
	return PortHandle; // +0x5C
}
