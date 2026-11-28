#pragma once

#include "platform/comm.h"

// The serial port (and the modem on it) the null-modem and modem games talk
// through (the RTTI name WinModemClass; vtable 0x7F7488, 10 slots; 0x2088
// bytes; the game's one is made with operator new by the null-modem code
// and kept at 0xB72D20). Not in YRpp: every name here is by behavior. The
// port is opened for overlapped transfers; what is read lands in a ring of
// 0x2000 bytes (Buffer) the reader takes from. Its calls to Windows go
// through the platform's serial device (platform/comm.h). The progress
// prints of every method are compiled out.
class WinModemClass
{
public:
	// The game's one (0xB72D20), null when there is none.
	static WinModemClass * Instance;

	// The ring (0x2000 bytes, operator new) made; no port (-1), the error
	// counts, the queue sizes, the read and write positions, the pending
	// flags, the dial method and both callbacks zero. The rest is not set
	// (zero here).
	WinModemClass();

	// Slot 0 (0x775610; with the flag the object is freed as well): the
	// port closed when open (CloseHandle), the ring freed. The two events
	// the opening made are not closed (the original's leak).
	virtual ~WinModemClass();

	// (?) Slot 1: the port `port` ("COM1"; opened as "\\.\COM1") opened
	// for overlapped reading and writing, an open one closed first;
	// answers the handle, -1 when it cannot be opened. Then: queues of
	// 0x2000 bytes each way (SetupComm), everything waiting purged, both
	// transfer records cleared with a new manual-reset event each (made
	// signalled); the settings read (GetCommState) and set to `baud`,
	// `parity`, `byteSize` and `stopBits` - 1 with the flags 0x2015 over
	// the mask 0xFFFFA8D5 (binary, CTS flow, DTR on, RTS handshake),
	// which are kept (SavedState) when SetCommState takes them; timeouts
	// of 1000 between bytes, 3000 per read, 500 per written byte and 1000
	// per write; DTR raised (slot 4); the errors cleared (ClearCommError:
	// the queue sizes kept, any error counted by Count_Errors). A failed
	// GetCommState, SetCommState or SetCommTimeouts is only printed.
	// The name is strcat'd unbounded into the 266 bytes after "\\\\.\\"
	// (quirk kept; see FIX WinModemStrcatBound). Named by behavior.
	virtual int Serial_Port_Open(char const * port, int baud, int parity, int byteSize, int stopBits);

	// (?) Slot 2: DialMethod (0 tone, else pulse). Named by behavior.
	virtual void Set_Modem_Dial_Type(int method);

	// (?) Slot 3: the modem's lines (GetCommModemStatus): CTS 0x10, DSR
	// 0x20, RING 0x40 and RLSD 0x80, the bits that are on. Named by
	// behavior.
	virtual unsigned Get_Modem_Status();

	// (?) Slot 4: DTR raised (EscapeCommFunction SETDTR, 5) or lowered
	// (CLRDTR, 6); a failure is only printed. Named by behavior.
	virtual void Set_Serial_DTR(bool on);

	// (?) Slot 5: the modem's answer read into `buffer` (`length` bytes,
	// cleared first) within `delay` ticks: reading goes on until the time
	// is up, the buffer is full, or a carriage return has come and then
	// `lineDelay` ticks (restarted by every character; -1: none) pass
	// without more. Answers the abort function's answer at once when it
	// answers anything but 0, and 0 when the game window loses the focus
	// (DSurface::IsFocused). The last byte is cleared; then an echo of the
	// command (a line starting with "AT", or "AT" anywhere) and leading
	// line ends are cut off the front (memmove) and reading starts again
	// with the time restarted - quirk kept: an "AT" with no carriage
	// return after it reads on until the abort function or the focus ends
	// it. Then the last carriage return is cleared. Answers the ticks left
	// of `delay` (0 when they are up). Named by behavior.
	virtual int Get_Modem_Result(int delay, char * buffer, int length, int lineDelay);

	// (?) Slot 6: "ATD", "T" (tone) or "P" (pulse), `number` and a carriage
	// return written to the port, the write waited for before and after.
	// The number is strcat'd unbounded into the 80-byte buffer (quirk
	// kept; see FIX WinModemStrcatBound). Named by behavior.
	virtual void Dial_Modem(char const * number);

	// (?) Slot 7: `command` with `terminator` after it sent up to
	// `retries` times (what is waiting is read off first, twice, 100 ms
	// apart). Each time the answer (slot 5, with the ticks left of `delay`,
	// at least 1, and `lineDelay`) decides: "0" answers 3, one with "OK"
	// in it 2, one with "ERROR" 1, a three-digit one is copied into
	// `buffer` (at most `length`, at most 80 bytes; strncpy) and answers
	// 2; any other is copied as well, then a carriage return is sent and
	// the next try made. 0 when `delay` runs out or the tries are used
	// up. The command is strcat'd unbounded into an 80-byte buffer (quirk
	// kept; see FIX WinModemStrcatBound). Named by behavior.
	virtual int Send_Command_To_Modem(char const * command, char terminator, char * buffer, int length, int delay,
		int retries, int lineDelay);

	// (?) Slot 8: EchoFunction. Named by behavior.
	virtual void Set_Echo_Function(void (*echo)(char));

	// (?) Slot 9: AbortFunction. Named by behavior.
	virtual void Set_Abort_Function(int (*abort)());

	// (?) The port closed (CloseHandle) when open; -1. Named by behavior.
	void Serial_Port_Close();

	// (?) The port (re)set to plain 9600 baud, 8 bits, no parity, one stop
	// bit for the modem's commands: everything purged, both events reset,
	// nothing pending; the settings read (false when SetCommState refuses
	// the new ones; a failed GetCommState goes on) with the flags 0x1011
	// over the mask 0xFFFF98D1; the event mask read (not used); DTR raised
	// (slot 4), the modem's lines read (slot 3, not used), RTS raised
	// (EscapeCommFunction SETRTS, 3); the errors cleared as Serial_Port_Open
	// does; true. Named by behavior.
	bool Enter_Failsafe_Mode();

	// (?) Enter_Failsafe_Mode undone: everything purged, both events reset,
	// nothing pending, SavedState set again, RTS raised, the errors
	// cleared, DTR raised (slot 4). Named by behavior.
	void Leave_Failsafe_Mode();

	// (?) What has come in moved into the ring: a read still pending is
	// finished first (GetOverlappedResult; false at once while it is not
	// done; a failure is printed); then as many bytes as are waiting (at
	// least 1, at most 0x2000) are read, and one at a time after that,
	// until ReadFile does not finish at once (pending: ReadPending set).
	// Whether any byte came in. Named by behavior.
	bool Read_Serial_Chars();

	// (?) Up to `length` bytes of the ring into `buffer` (each but a
	// carriage return shown through EchoFunction first); answers the count.
	// Quirk kept: 0 when nothing new came in (Read_Serial_Chars), whatever
	// the ring holds. Named by behavior.
	int Read_From_Serial_Port(char * buffer, int length);

	// (?) A pending write waited for (GetOverlappedResult) up to 300
	// ticks, then no longer pending; the write event reset. Named by
	// behavior.
	void Wait_For_Serial_Write();

	// (?) `length` bytes of `buffer` written after the last write is
	// waited for; pending when WriteFile does not finish at once (another
	// failure is printed). Named by behavior.
	void Write_To_Serial_Port(void const * buffer, int length);

	// (?) The errors ClearCommError reported counted (CE_FRAME, CE_IOE,
	// CE_OVERRUN, CE_RXOVER, CE_RXPARITY, CE_TXFULL; CE_BREAK and the
	// status bits are only printed). Named by behavior.
	void Count_Errors(unsigned errors, Platform::CommStatus status);

	// (?) PortHandle. Named by behavior.
	int Get_Port_Handle() const;

	int FramingErrors = 0;               // +0x04
	int IOErrors = 0;                    // +0x08
	int ReceiveOverruns = 0;             // +0x0C
	int ReceiveQueueOverflows = 0;       // +0x10
	int ParityErrors = 0;                // +0x14
	int TransmitQueueFull = 0;           // +0x18
	int InQueue = 0;                     // +0x1C  bytes waiting to be read, as last seen
	int OutQueue = 0;                    // +0x20  bytes waiting to be sent, as last seen
	unsigned char * Buffer = nullptr;    // +0x24  the ring, 0x2000 bytes
	Platform::CommOverlapped ReadOverlapped;  // +0x28
	Platform::CommOverlapped WriteOverlapped; // +0x3C
	bool ReadPending = false;            // +0x50
	bool WritePending = false;           // +0x51
	int ReadPosition = 0;                // +0x54  where the reader takes from
	int WritePosition = 0;               // +0x58  where what comes in goes
	int PortHandle = -1;                 // +0x5C
	int DialMethod = 0;                  // +0x60
	void (*EchoFunction)(char) = nullptr; // +0x64  called with the character in CL
	int (*AbortFunction)() = nullptr;    // +0x68
	unsigned char ReadBuffer[0x2000] = {}; // +0x6C  ReadFile's target
	Platform::CommState SavedState;      // +0x206C  the settings Serial_Port_Open set
};
