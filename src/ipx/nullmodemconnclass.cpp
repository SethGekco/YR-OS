#include "ipx/nullmodemconnclass.h"

#include "runtime/fixes.h"
#include "serial/winmodemclass.h"

#include <cstdint>
#include <cstring>

// gamemd 0x5EF100 NullModemConnClass::NullModemConnClass(int, int, int, unsigned short) (?)
NullModemConnClass::NullModemConnClass(int numsend, int numreceive, int maxlen, unsigned short magicnum)
	: ConnectionClass(numsend, numreceive, maxlen, magicnum, 60, 0xFFFFFFFFu, 1200, 0) // 0x48BE60
{
	PortHandle = -1; // +0x4C
	// operator new (0x7C8E17) of the packet length and 11 bytes: the
	// executable's starts with whatever it leaves; zeroed here.
	int const size = MaxPacketLen + 0x0B; // +0x1C
	FrameBuf = new char[size > 0 ? size : 0](); // +0x50
}

// gamemd 0x5EF150 NullModemConnClass::~NullModemConnClass()
// gamemd 0x5EF290 NullModemConnClass::~NullModemConnClass() (the deleting one, slot 0)
NullModemConnClass::~NullModemConnClass()
{
	delete[] FrameBuf; // 0x7C8B3D; then ConnectionClass's 0x48BEE0
}

// gamemd 0x5EF170 NullModemConnClass::Init(int) (?)
void NullModemConnClass::Init(int port)
{
	ConnectionClass::Init(); // 0x48BF10
	PortHandle = port;       // +0x4C
}

// gamemd 0x5EF190 NullModemConnClass::Send(void *, int, void *, int, bool, unsigned short) (?)
int NullModemConnClass::Send(void const * buf, int buflen, void const * extrabuf, int extralen, bool alternate,
	unsigned short port)
{
	(void)extrabuf;
	(void)extralen;
	(void)alternate;
	(void)port;
	if (PortHandle == -1) { // +0x4C
		return 0;
	}
	// The packet is copied into the frame buffer unbounded (connections
	// send MaxPacketLen bytes at most).
	if constexpr (Fixes::Enabled) {
		// FIX NullModemFrameBound: the executable copies a packet longer
		// than the frame buffer holds (or of a negative length) over the
		// buffer's end; this writes nothing and answers 1 as for one that
		// was written.
		if (buflen < 0 || buflen > MaxPacketLen) {
			return 1;
		}
	}
	unsigned char * const frame = reinterpret_cast<unsigned char *>(FrameBuf);
	std::uint16_t const start = 0xDABD;
	std::uint16_t const length = static_cast<std::uint16_t>(buflen);
	std::uint16_t const mark = 0xDEAF;
	std::memcpy(frame, &start, 2);
	std::memcpy(frame + 2, &length, 2);
	std::memcpy(frame + 4, &mark, 2);
	std::memcpy(frame + 6, buf, static_cast<std::size_t>(buflen));
	// The checksum of the packet (inline in the executable, over `buf`).
	unsigned const sum = Checksum(buf, buflen);
	std::memcpy(frame + 6 + buflen, &sum, 4);
	frame[buflen + 10] = 0x0D;
	if constexpr (Fixes::Enabled) {
		// FIX NullModemSendNoPort: the executable writes through the serial
		// port object unchecked (null when none is made); this writes
		// nothing then.
		if (WinModemClass::Instance == nullptr) { // 0xB72D20
			return 1;
		}
	}
	WinModemClass::Instance->Write_To_Serial_Port(frame, buflen + 11); // 0x774C70, unchecked
	return 1;
}

// gamemd 0x5EF240 NullModemConnClass::Checksum(void const *, int) (?)
unsigned NullModemConnClass::Checksum(void const * buf, int length)
{
	unsigned char const * const bytes = static_cast<unsigned char const *>(buf);
	unsigned sum = 0;
	for (int i = 0; i < length; ++i) {
		sum = bytes[i] + (sum >> 31) + sum * 2;
	}
	return sum;
}

// gamemd 0x5EF270 NullModemConnClass::Always_0x18() (?)
int NullModemConnClass::Always_0x18()
{
	return 0x18;
}
