// The serial port's connection (NullModemConnClass) and the serial
// manager's service (NullModemClass::Service), wave 17a network pass: the
// connection made and destroyed, its Init with the port and the plain one
// of slot 1, its frames written to the serial port object (WinModemClass
// over a stand-in Platform::Comm device that records the writes and hands
// out what a test queued), the frame checksum; then the frames found again
// in what the port reads: a short read, bytes without a start mark, a
// whole frame after junk, a wrong second mark, a length too large, a wrong
// checksum, a refused packet, a frame not complete yet, a start mark too
// near the end, one frame a call. Expected values by hand from the
// disassembly; the checksums of the Checksum checks from a small Python
// model of 0x5EF240 (sum = byte + (sum >> 31) + sum * 2, 32 bits).
// VERIFIES 0x5EF100 (NullModemConnClass::NullModemConnClass(int, int, int, unsigned short))
// VERIFIES 0x5EF150 (NullModemConnClass::~NullModemConnClass())
// VERIFIES 0x5EF290 (NullModemConnClass::~NullModemConnClass(), deleting)
// VERIFIES 0x5EF170 (NullModemConnClass::Init(int))
// VERIFIES 0x5EF280 (NullModemConnClass::Init(), the thunk of slot 1)
// VERIFIES 0x5EF190 (NullModemConnClass::Send(void *, int, void *, int, bool, unsigned short))
// VERIFIES 0x5EF240 (NullModemConnClass::Checksum(void const *, int))
// VERIFIES 0x5F1C60 (NullModemClass::Service())
#include "runtime/fixes.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/nullmodemclass.h"
#include "ipx/nullmodemconnclass.h"
#include "platform/comm.h"
#include "serial/winmodemclass.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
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

unsigned short const Magic = 0x1234;

// The stand-in device: reads hand out Incoming (none pending), writes are
// recorded.
class Device : public Platform::CommDevice
{
public:
	std::string Incoming;
	std::vector<std::string> Written;
	int Reads = 0;

	bool Reset_Event(int) override { return true; }
	bool Clear_Error(int, unsigned * errors, Platform::CommStatus * status) override
	{
		*errors = 0;
		status->Flags = 0;
		status->InQueue = static_cast<unsigned>(Incoming.size());
		status->OutQueue = 0;
		return true;
	}
	bool Read(int, void * buffer, unsigned count, unsigned * read, Platform::CommOverlapped *) override
	{
		++Reads;
		if (Incoming.empty()) {
			*read = 0;
			return false; // Last_Error 0: not pending
		}
		unsigned const n = std::min<unsigned>(count, static_cast<unsigned>(Incoming.size()));
		std::memcpy(buffer, Incoming.data(), n);
		Incoming.erase(0, n);
		*read = n;
		return true;
	}
	bool Write(int, void const * buffer, unsigned count, unsigned * written, Platform::CommOverlapped *) override
	{
		Written.emplace_back(static_cast<char const *>(buffer), count);
		*written = count;
		return true;
	}
	unsigned Last_Error() override { return 0; }
};

struct Port
{
	Device device;
	WinModemClass * modem = new WinModemClass;

	Port()
	{
		Platform::Comm = &device;
		WinModemClass::Instance = modem;
	}
	~Port()
	{
		WinModemClass::Instance = nullptr;
		delete modem;
		Platform::Comm = &Platform::Default_Comm();
	}
};

std::string Word(unsigned value)
{
	std::uint16_t const word = static_cast<std::uint16_t>(value);
	return std::string(reinterpret_cast<char const *>(&word), 2);
}

std::string Dword(unsigned value)
{
	return std::string(reinterpret_cast<char const *>(&value), 4);
}

// A private packet needing no acknowledgement: the header, then `data`.
std::string Packet(std::string const & data, unsigned short magic = Magic, unsigned id = 0)
{
	CommHeaderType header;
	header.MagicNumber = magic;
	header.Code = CommHeaderType::PACKET_DATA_NOACK;
	header.PacketID = id;
	return std::string(reinterpret_cast<char const *>(&header), sizeof(header)) + data;
}

// A frame as Send writes it.
std::string Frame(std::string const & packet)
{
	return Word(0xDABD) + Word(static_cast<unsigned>(packet.size())) + Word(0xDEAF) + packet
		+ Dword(NullModemConnClass::Checksum(packet.data(), static_cast<int>(packet.size()))) + "\r";
}

void TestChecksum()
{
	Check("Checksum: abc", NullModemConnClass::Checksum("abc", 3) == 0x2AB);
	std::string const ones(40, '\xFF');
	Check("Checksum: forty 0xFF", NullModemConnClass::Checksum(ones.data(), 40) == 0xFD81);
	std::string turns;
	for (int i = 0; i < 9; ++i) {
		turns += std::string("\x80\0\0\0", 4);
	}
	Check("Checksum: the top bit turned round", NullModemConnClass::Checksum(turns.data(), 36) == 0x44444844u);
	Check("Checksum: nothing", NullModemConnClass::Checksum("x", 0) == 0 && NullModemConnClass::Checksum("x", -3) == 0);
}

void TestConnection()
{
	NullModemConnClass * connection = new NullModemConnClass(4, 3, 40, Magic);
	// The base's packet length takes the header (0x0E bytes) as well.
	Check("constructor: the base's", connection->MaxPacketLen == 54 && connection->MagicNum == Magic
		&& connection->RetryDelta == 60 && connection->MaxRetries == 0xFFFFFFFFu && connection->Timeout == 1200
		&& connection->Queue != nullptr && connection->Queue->MaxSend == 4 && connection->Queue->MaxReceive == 3);
	Check("constructor: no port, the frame buffer", connection->PortHandle == -1 && connection->FrameBuf != nullptr);

	connection->NumSendAck = 7;
	connection->Resends = 2;
	connection->Init(3);
	Check("Init: the base's, then the port", connection->NumSendAck == 0 && connection->Resends == 0
		&& connection->LastSeqID == 0xFFFFFFFFu && connection->PortHandle == 3);
	connection->NumSendAck = 7;
	ConnectionClass * const base = connection;
	base->Init(); // slot 1: the thunk into ConnectionClass::Init
	Check("slot 1: the base's only", connection->NumSendAck == 0 && connection->PortHandle == 3);

	{
		Port port;
		std::string const packet = "hello";
		connection->PortHandle = -1;
		Check("Send: no port", connection->Send(packet.data(), 5, nullptr, 0, false, 0) == 0
			&& port.device.Written.empty());
		connection->PortHandle = 0;
		Check("Send", connection->Send(packet.data(), 5, "extra", 5, true, 9) == 1);
		std::string const frame = Word(0xDABD) + Word(5) + Word(0xDEAF) + "hello" + Dword(NullModemConnClass::Checksum("hello", 5))
			+ "\r";
		Check("Send: the frame written", port.device.Written.size() == 1 && port.device.Written[0] == frame
			&& frame.size() == 16);
		Check("Send: the frame built in the buffer", std::memcmp(connection->FrameBuf, frame.data(), 16) == 0);
		std::string const longest(54, 'L');
		connection->Send(longest.data(), 54, nullptr, 0, false, 0);
		Check("Send: the longest", port.device.Written.size() == 2 && port.device.Written[1].size() == 65);
		// Longer than the frame buffer: the executable copies over its end;
		// FIX NullModemFrameBound writes nothing.
		if constexpr (Fixes::Enabled) {
			std::string const tooLong(55, 'T');
			Check("Send: too long, not written (fix)", connection->Send(tooLong.data(), 55, nullptr, 0, false, 0) == 1
				&& port.device.Written.size() == 2);
		}
	}
	// No serial port object: the executable writes through null; FIX
	// NullModemSendNoPort writes nothing.
	if constexpr (Fixes::Enabled) {
		Check("Send: no serial port object (fix)", connection->Send("x", 1, nullptr, 0, false, 0) == 1);
	}

	delete base; // slot 0
	Check("destructor", true);
	{
		NullModemConnClass local(2, 2, 20, Magic);
	}
	Check("destructor, not deleting", true);
}

struct Manager
{
	NullModemClass modem;
	NullModemConnClass * connection = new NullModemConnClass(4, 4, 40, Magic);

	Manager()
	{
		connection->Init(0);
		modem.Connection = connection;
		modem.Connected = 1;
		modem.MaxPacketLen = 40;
		modem.SerialBufferSize = 0x100;
		modem.SerialBuffer = static_cast<char *>(::operator new(0x100));
		std::memset(modem.SerialBuffer, 0, 0x100);
		modem.SerialBufferUsed = 0;
	}
	~Manager()
	{
		modem.Shutdown();
		// The manager's destructor deletes the serial port object; the
		// test's Port owns it.
		WinModemClass::Instance = nullptr;
	}

	std::string Held() const
	{
		return std::string(modem.SerialBuffer, modem.SerialBufferUsed);
	}

	// The packets the connection took (the queue drops each once read).
	int Received() const
	{
		return connection->NumRecNoAck;
	}
};

void TestServiceStates()
{
	Port port;
	Manager m;
	m.modem.Connected = 0;
	port.device.Incoming = "abc";
	Check("Service: not connected", m.modem.Service() == 0 && port.device.Reads == 0);
	m.modem.Connected = 1;
	// The executable calls through a missing connection or serial port
	// object (a fault); FIX NullModemServiceUnready serves nothing.
	if constexpr (Fixes::Enabled) {
		NullModemConnClass * const connection = m.connection;
		m.modem.Connection = nullptr;
		Check("Service: no connection (fix)", m.modem.Service() == 0 && port.device.Reads == 0);
		m.modem.Connection = connection;
		WinModemClass::Instance = nullptr;
		Check("Service: no serial port object (fix)", m.modem.Service() == 0 && port.device.Reads == 0);
		WinModemClass::Instance = port.modem;
	}

	// Fewer than 11 bytes: kept.
	Check("Service: a short read", m.modem.Service() == 1 && m.Held() == "abc");
	// No start mark: the last byte kept.
	port.device.Incoming = "defghijklmnoz";
	Check("Service: no start mark", m.modem.Service() == 1 && m.Held() == "z");
}

void TestServiceFrames()
{
	Port port;
	Manager m;
	std::string const first = Packet("one");
	std::string const second = Packet("two", Magic, 1);

	// A whole frame after a byte of junk: received, the carriage return
	// after it kept.
	port.device.Incoming = "j" + Frame(first);
	Check("Service: a frame", m.modem.Service() == 1 && m.Received() == 1);
	Check("Service: the frame gone", m.Held() == "\r");
	char data[64];
	int length = 0;
	Check("Service: the packet", m.connection->Get_Packet(data, &length) == 1 && length == 3
		&& std::memcmp(data, "one", 3) == 0);

	// Two frames: one a call; the second call reads nothing new (the port
	// answers 0) and takes the second.
	port.device.Incoming = Frame(first) + Frame(second);
	m.modem.Service();
	Check("Service: one frame a call", m.Received() == 2 && m.modem.SerialBufferUsed == 1 + Frame(second).size());
	m.modem.Service();
	Check("Service: the second", m.Received() == 3 && m.Held() == "\r");

	// A wrong checksum: counted, the frame skipped by its start mark.
	std::string bad = Frame(first);
	bad[6 + first.size()] ^= 1;
	port.device.Incoming = bad;
	m.modem.Service();
	Check("Service: a wrong checksum", m.modem.unknown_70 == 1 && m.Received() == 3
		&& m.Held() == bad.substr(2));

	// A wrong second mark: skipped by the start mark.
	m.modem.SerialBufferUsed = 0;
	std::string marked = Frame(first);
	marked[4] = 0;
	port.device.Incoming = marked;
	m.modem.Service();
	Check("Service: a wrong second mark", m.Held() == marked.substr(2) && m.modem.unknown_70 == 1);

	// A length past MaxPacketLen: skipped the same way.
	m.modem.SerialBufferUsed = 0;
	std::string const longFrame = Word(0xDABD) + Word(41) + Word(0xDEAF) + std::string(8, 'q');
	port.device.Incoming = longFrame;
	m.modem.Service();
	Check("Service: too long", m.Held() == longFrame.substr(2));

	// A packet the connection refuses (another magic number): counted, the
	// frame gone all the same.
	m.modem.SerialBufferUsed = 0;
	port.device.Incoming = Frame(Packet("bad", 0x9999));
	m.modem.Service();
	Check("Service: refused", m.modem.unknown_6C == 1 && m.Received() == 3 && m.Held() == "\r");

	// A frame not complete yet: moved to the buffer's start, then finished.
	m.modem.SerialBufferUsed = 0;
	std::string const whole = Frame(Packet("late", Magic, 2));
	port.device.Incoming = "xy" + whole.substr(0, 12);
	m.modem.Service();
	Check("Service: not complete", m.Held() == whole.substr(0, 12) && m.Received() == 3);
	port.device.Incoming = whole.substr(12);
	m.modem.Service();
	Check("Service: completed", m.Received() == 4 && m.Held() == "\r");

	// Not complete and at the start already: left as it is.
	m.modem.SerialBufferUsed = 0;
	port.device.Incoming = whole.substr(0, 12);
	m.modem.Service();
	Check("Service: not complete at the start", m.Held() == whole.substr(0, 12));

	// A start mark fewer than 6 bytes from the end: moved to the start.
	m.modem.SerialBufferUsed = 0;
	port.device.Incoming = std::string("abcdefg") + Word(0xDABD) + "hi";
	m.modem.Service();
	Check("Service: a start mark near the end", m.Held() == Word(0xDABD) + "hi");
}

} // namespace

int main()
{
	TestChecksum();
	TestConnection();
	TestServiceStates();
	TestServiceFrames();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
