#pragma once

#include <cstdint>

// Platform shim, not a conversion: the KERNEL32 calls the serial-port code
// (WinModemClass) makes. There are no serial ports on the host: the
// device below stands in, and a test installs one of its own (Comm) to
// steer and record them. The default device has no port: CreateFileA
// fails (-1); every other call answers failure (false), GetLastError 0.
//   CreateFileA (the import at 0x7E11BC; GENERIC_READ | GENERIC_WRITE, no
//   sharing, OPEN_EXISTING, FILE_FLAG_OVERLAPPED), CloseHandle (0x7E11E0),
//   SetupComm (0x7E1170), PurgeComm (0x7E116C), CreateEventA (0x7E1168),
//   ResetEvent (0x7E1178), GetCommState (0x7E1164), SetCommState
//   (0x7E1260), SetCommTimeouts (0x7E1258), ClearCommError (0x7E1158),
//   GetCommMask (0x7E1174), EscapeCommFunction (0x7E1110),
//   GetCommModemStatus (0x7E117C), GetOverlappedResult (0x7E1180),
//   ReadFile (0x7E111C), WriteFile (0x7E11A0) and GetLastError (0x7E1200).
// Wave 28d: on Windows (_WIN32) the default device's calls are the real
// ones with WinModemClass's arguments (the handles the system's, carried
// as numbers; CommState, CommTimeouts, CommStatus and CommOverlapped are
// the system's DCB, COMMTIMEOUTS, COMSTAT and OVERLAPPED), so a real port
// opens; what is said above of the default device is the host's. A
// device a test installs still answers first.
namespace Platform {

// A DCB (28 bytes): the port's settings.
struct CommState
{
	unsigned Length = 28;          // +0x00
	unsigned BaudRate = 0;         // +0x04
	unsigned Flags = 0;            // +0x08  the bit fields (fBinary 0x1 ... fAbortOnError 0x4000)
	unsigned short Reserved = 0;   // +0x0C
	unsigned short XonLimit = 0;   // +0x0E
	unsigned short XoffLimit = 0;  // +0x10
	unsigned char ByteSize = 0;    // +0x12
	unsigned char Parity = 0;      // +0x13
	unsigned char StopBits = 0;    // +0x14
	char XonChar = 0;              // +0x15
	char XoffChar = 0;             // +0x16
	char ErrorChar = 0;            // +0x17
	char EofChar = 0;              // +0x18
	char EventChar = 0;            // +0x19
	unsigned short Reserved1 = 0;  // +0x1A
};
static_assert(sizeof(CommState) == 28, "a DCB is 28 bytes");

// COMMTIMEOUTS (milliseconds).
struct CommTimeouts
{
	unsigned ReadInterval = 0;
	unsigned ReadTotalMultiplier = 0;
	unsigned ReadTotalConstant = 0;
	unsigned WriteTotalMultiplier = 0;
	unsigned WriteTotalConstant = 0;
};

// COMSTAT: the status bits (fCtsHold 0x1 ... fTxim 0x40), the bytes waiting
// to be read and to be sent.
struct CommStatus
{
	unsigned Flags = 0;
	unsigned InQueue = 0;
	unsigned OutQueue = 0;
};

// An OVERLAPPED (0x14 bytes in the original): the system's two words, the
// file offset and the event signalled when the transfer completes.
struct CommOverlapped
{
	unsigned Internal = 0;     // +0x00
	unsigned InternalHigh = 0; // +0x04
	unsigned Offset = 0;       // +0x08
	unsigned OffsetHigh = 0;   // +0x0C
	int Event = 0;             // +0x10
};

// The serial device the calls go to. Handles are plain numbers (-1 none).
class CommDevice
{
public:
	virtual ~CommDevice() = default;
	virtual int Open(char const * name);
	virtual bool Close(int handle);
	virtual bool Setup(int handle, unsigned inQueue, unsigned outQueue);
	virtual bool Purge(int handle, unsigned flags);
	virtual int Create_Event(bool manualReset, bool signalled);
	virtual bool Reset_Event(int event);
	virtual bool Get_State(int handle, CommState * state);
	virtual bool Set_State(int handle, CommState const * state);
	virtual bool Set_Timeouts(int handle, CommTimeouts const * timeouts);
	virtual bool Clear_Error(int handle, unsigned * errors, CommStatus * status);
	virtual bool Get_Mask(int handle, unsigned * mask);
	virtual bool Escape(int handle, unsigned function);
	virtual bool Get_Modem_Status(int handle, unsigned * status);
	virtual bool Get_Overlapped_Result(int handle, CommOverlapped * overlapped, unsigned * bytes, bool wait);
	virtual bool Read(int handle, void * buffer, unsigned count, unsigned * read, CommOverlapped * overlapped);
	virtual bool Write(int handle, void const * buffer, unsigned count, unsigned * written,
		CommOverlapped * overlapped);
	virtual unsigned Last_Error();
};

// The device in use: the default one (no ports) until a test sets its own.
extern CommDevice * Comm;

// The default device.
CommDevice & Default_Comm();

} // namespace Platform
