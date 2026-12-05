#pragma once

#include "ipx/connectionclass.h"

// The serial port's connection (vtable 0x7EEF90, 10 slots; 0x54 bytes;
// derived from ConnectionClass): NullModemClass's one connection. Not in
// YRpp: the name follows the original C&C code's NullModemConnClass, the
// method names are by behavior. Its packets go out over the serial port
// object (WinModemClass::Instance) framed for NullModemClass::Service to
// find again: the start mark 0xDABD, the length (a word), the mark 0xDEAF,
// the packet, its checksum (Checksum, a dword) and a carriage return.
class NullModemConnClass : public ConnectionClass
{
public:
	// Not in the executable: an empty connection, for tests.
	NullModemConnClass() = default;

	// ConnectionClass's with the queue sizes, the packet length and the
	// magic number given, a RetryDelta of 60, no retry limit, a Timeout of
	// 1200 and no extra data; no port (PortHandle -1); the frame buffer
	// (MaxPacketLen + 11 bytes) made.
	NullModemConnClass(int numsend, int numreceive, int maxlen, unsigned short magicnum);

	// Slot 0: the frame buffer freed, then ConnectionClass's.
	~NullModemConnClass() override;

	NullModemConnClass(NullModemConnClass const &) = delete;
	NullModemConnClass & operator=(NullModemConnClass const &) = delete;

	// (?) ConnectionClass::Init, then the port kept in PortHandle. Named by
	// behavior.
	void Init(int port);

	// ConnectionClass::Init stays slot 1 (the executable's slot is a thunk
	// into it).
	using ConnectionClass::Init;

	// Slot 9: `buflen` bytes of `buf` framed (see the class) and written to
	// the serial port (WinModemClass::Write_To_Serial_Port, `buflen` + 11
	// bytes); 1. 0 without a port (PortHandle -1). The extra data, the
	// alternate socket and the port are not looked at.
	int Send(void const * buf, int buflen, void const * extrabuf, int extralen, bool alternate,
		unsigned short port) override;

	// (?) The frames' checksum of `length` bytes at `buf`: each byte added
	// to the sum turned left by one bit (from 0; nothing for a length of 0
	// or less). A __fastcall free function in the executable. Named by
	// behavior.
	static unsigned Checksum(void const * buf, int length);

	// (?) `mov eax, 0x18` and `ret` (0x5EF270, after Checksum; no caller,
	// pointer or vtable reaches it): 0x18. Named by behavior.
	static int Always_0x18();

	int PortHandle = -1;     // +0x4C  (?) the serial port, -1 for none
	char * FrameBuf = nullptr; // +0x50  (?) MaxPacketLen + 11 bytes the frames are built in
};
