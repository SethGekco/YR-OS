// The network game's leaving (wave 23b, upper range):
// NetQueue::Wait_To_Exit_Game called directly. The LAN manager is
// IPXManagerClass::Instance with one scripted connection, "bob" (id 2):
// each read takes the front of its script (an empty entry gives nothing;
// none left, nothing); what it is handed to send is queued (no socket, so
// it stays queued). The null modem gets a scripted connection the same
// way. The global channel is a plain one with nothing on it (the game's
// callback reads it in a LAN game). The game's callback is seen through tests/w19l_callbackprobe.h.
// The special dialog is held at 1 (the map is not set up), so the map's
// step is not run. The system clock is held still (TimeGetTimeHandler)
// with the tick stopwatch the connections time their queues on at 0: the
// countdowns (15 and 600 ticks) never run out, so the resend and the
// time-out are not pinned, and a queued packet is never sent (that waits
// for more than 2 ticks), so the packets handed over stay in the queue for
// the checks. (On the real clock a busy machine now and then let those
// ticks pass before the modem case, which sent the packet and took it off
// the queue.) Expected values by hand from the disassembly.
#include "w19l_callbackprobe.h"

#include "event/eventclass.h"
#include "event/exitwait.h"
#include "event/netqueue.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "platform/time.h"
#include "runtime/systemtimer.h"
#include "messagelist/messagelistclass.h"
#include "ui/inputmanagerclass.h"
#include "scenario/scenarioclass.h"
#include "session/sessionclass.h"
#include "serial/winmodemclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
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

using Bytes = std::vector<unsigned char>;

void Put32(unsigned char * at, std::uint32_t value)
{
	std::memcpy(at, &value, 4);
}

void Put16(unsigned char * at, std::uint16_t value)
{
	std::memcpy(at, &value, 2);
}

std::uint32_t Word32(unsigned char const * at)
{
	std::uint32_t value = 0;
	std::memcpy(&value, at, 4);
	return value;
}

std::uint16_t Word16(unsigned char const * at)
{
	std::uint16_t value = 0;
	std::memcpy(&value, at, 2);
	return value;
}

// A FrameSync of house 2 for `frame` with `key` and `sent` commands
// announced.
Bytes Sync(int frame, unsigned key, int sent = 0)
{
	Bytes packet(14, 0);
	packet[0] = static_cast<unsigned char>(EventType::FrameSync);
	packet[2] = 2;
	Put32(&packet[3], static_cast<std::uint32_t>(frame));
	Put32(&packet[7], key);
	Put16(&packet[0x0B], static_cast<std::uint16_t>(sent));
	return packet;
}

std::deque<Bytes> Script;
int Reads = 0;

int Scripted_Packet(void * buf, int * buflen)
{
	++Reads;
	if (Script.empty()) {
		return 0;
	}
	Bytes const packet = Script.front();
	Script.pop_front();
	if (packet.empty()) {
		return 0;
	}
	std::memcpy(buf, packet.data(), packet.size());
	*buflen = static_cast<int>(packet.size());
	return 1;
}

struct ScriptedPeer : IPXConnClass
{
	using IPXConnClass::IPXConnClass;
	int Get_Packet(void * buf, int * buflen) override { return Scripted_Packet(buf, buflen); }
};

struct ScriptedLink : ConnectionClass
{
	using ConnectionClass::ConnectionClass;
	int Get_Packet(void * buf, int * buflen) override { return Scripted_Packet(buf, buflen); }
};

ScriptedPeer * Peer = nullptr;
IPXGlobalConnClass * Global = nullptr; // nothing comes on it (the callback reads it)
int Idle = 0;

void Fresh()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 3;
	session.CommProtocol = 0;
	session.MPlayerCount = 2;
	session.PacketBufferLength = 0x22E;
	Game::SpecialDialog = 1;
	Game::Network::UseRouteServer = false;
	Game::Network::MaxAhead = 8;
	Game::Network::FrameSendRate = 0;
	Game::Network::FrameSyncCount = 0;
	Unsorted::CurrentFrame = 50;
	EventClass::OutList.Count = EventClass::OutList.Head = EventClass::OutList.Tail = 0;
	EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
	NetQueue::SyncKey = 0x5555;
	NetQueue::MySent = 7;
	for (NetQueue::PlayerTiming & record : NetQueue::Timings) {
		record = NetQueue::PlayerTiming{};
	}
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.Connection[0] = Peer;
	manager.NumConnections = 1;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	manager.GlobalChannel = Global;
	manager.MulticastConnection = nullptr;
	Peer->Queue->Init();
	Peer->NumSendAck = 0;
	Peer->NumSendNoAck = 0;
	Script.clear();
	Reads = 0;
	Idle = 0;
}

// The last packet the peer was handed: its event bytes (after the
// connection's header).
unsigned char const * Last_Sent(ConnectionClass const & connection)
{
	CommBufferClass * const queue = connection.Queue;
	return queue->SendQueued != 0
		? reinterpret_cast<unsigned char const *>(queue->Get_Send(queue->SendQueued - 1)->Buffer) + 0x0E
		: nullptr;
}

// VERIFIES 0x648350
void TestLan()
{
	// Caught up at once: OutList's packet (a FrameInfo of no commands,
	// counted), one read (nothing), the callback, then the four
	// FrameSyncs (MySent the same, nothing was sent).
	Fresh();
	NetQueue::Timings[0].unknown_00 = 50;
	NetQueue::Wait_To_Exit_Game();
	unsigned char const * sent = Last_Sent(*Peer);
	Check("caught up: one read, one callback", Reads == 1 && Idle == 1);
	Check("caught up: a packet and four FrameSyncs", Game::Network::FrameSyncCount == 5 && Peer->NumSendNoAck == 5
		&& NetQueue::MySent == 7);
	Check("caught up: the last a FrameSync", sent != nullptr && sent[0] == 0x19 && Word16(sent + 0x0B) == 7
		&& Word32(sent + 0x03) == 58 && sent[0x0D] == 8);

	// One frame short of FrameSendRate's slack (44 + 5 < 50): round
	// again; bob's FrameSync for 45 is taken in (its frame, its count, the
	// round trip), 45 + 5 reaches the frame.
	Fresh();
	Game::Network::FrameSendRate = 5;
	NetQueue::Timings[0].unknown_00 = 44;
	Script = {{}, Sync(45, 0x5555, 3)};
	NetQueue::Wait_To_Exit_Game();
	Check("behind: two rounds", Reads == 3 && Idle == 2 && Script.empty());
	Check("behind: taken in", NetQueue::Timings[0].unknown_00 == 45 && NetQueue::Timings[0].unknown_04 == 3
		&& NetQueue::Timings[0].RoundTrip >= 0 && NetQueue::Timings[0].RoundTrip < 30
		&& Game::Network::PlayerFrames[0] == 0);
	Check("behind: then the four FrameSyncs", Game::Network::FrameSyncCount == 5);

	// A FrameSync with a wrong key (2) does not end the wait; its frame
	// is kept all the same and is enough.
	Fresh();
	NetQueue::Timings[0].unknown_00 = 10;
	Script = {Sync(60, 0x9999)};
	NetQueue::Wait_To_Exit_Game();
	Check("wrong key: read on, then done", Reads == 2 && Idle == 1 && NetQueue::Timings[0].unknown_00 == 60
		&& Game::Network::FrameSyncCount == 5);

	// No connections: the least frame is the frame plus 1000: done after
	// one round with nothing read.
	Fresh();
	IPXManagerClass::Instance.NumConnections = 0;
	NetQueue::Wait_To_Exit_Game();
	Check("no connections: done", Reads == 0 && Idle == 1 && Game::Network::FrameSyncCount == 5);

	// DoList full: bob's whole event (CommProtocol 0) cannot be added (3):
	// the wait ends there, no callback, no FrameSyncs (the frame read
	// from it is kept).
	Fresh();
	NetQueue::Timings[0].unknown_00 = 10;
	Bytes whole(0x6F, 0);
	whole[0] = static_cast<unsigned char>(EventType::Idle);
	whole[2] = 2;
	Put32(&whole[3], 20);
	Script = {whole, Sync(60, 0x5555)};
	EventClass::DoList.Count = 0x4000;
	NetQueue::Wait_To_Exit_Game();
	EventClass::DoList.Count = 0;
	Check("DoList full: ended", Reads == 1 && Idle == 0 && Game::Network::FrameSyncCount == 1
		&& NetQueue::Timings[0].unknown_00 == 20 && Script.size() == 1);

	// More than 64 packets: the reading stops at 64 for the round.
	Fresh();
	NetQueue::Timings[0].unknown_00 = 10;
	for (int i = 0; i < 64; ++i) {
		Script.push_back(Sync(11, 0x5555));
	}
	Script.push_back(Sync(60, 0x5555));
	NetQueue::Wait_To_Exit_Game();
	Check("64 a round", Reads == 66 && Idle == 2 && NetQueue::Timings[0].unknown_00 == 60);
}

// VERIFIES 0x648350
void TestModem()
{
	SessionClass & session = SessionClass::Instance;
	char buffer[0x100] = {};
	auto * const link = new ScriptedLink(8, 4, 700, 0x1234, 2, 3, 60, 0);
	link->Init();
	NullModemClass & modem = NullModemClass::Instance;
	modem.Connection = link;
	modem.Connected = 1;
	// NullModemClass::Service reads through the serial port object
	// unchecked (FIX NullModemServiceUnready guards it): one with no port.
	WinModemClass * const serialPort = WinModemClass::Instance == nullptr ? new WinModemClass : nullptr;
	if (serialPort != nullptr) {
		WinModemClass::Instance = serialPort;
	}
	modem.unknown_04 = buffer;
	modem.MaxPacketLen = 0x100;

	// A modem game: the packets are looked at (Process_Serial), not taken
	// in. A link packet (command 100: 4) restarts the countdowns and reads
	// on; another house's (0) reads on; one of this computer's house (6)
	// ends the wait at once.
	Fresh();
	session.GameMode = 1;
	NetQueue::Timings[0].unknown_00 = 10;
	Bytes link100(0x20, 0);
	Put32(&link100[0], 100);
	Bytes other(0x20, 0);
	other[0] = 5;
	other[2] = 2;
	Bytes mine = other;
	mine[2] = 1;
	Script = {link100, other, mine, Sync(60, 0x5555)};
	NetQueue::Wait_To_Exit_Game();
	Check("modem: ended by its own house", Reads == 3 && Idle == 0 && Script.size() == 1
		&& NetQueue::Timings[0].unknown_00 == 10);
	Check("modem: the commands' packet over the link", Game::Network::FrameSyncCount == 1 && link->NumSendNoAck == 1
		&& Last_Sent(*link) != nullptr && Last_Sent(*link)[0] == 0x1C);

	// A cable game whose record is caught up: the link packet read, then
	// nothing; done with the FrameSyncs over the link.
	Fresh();
	session.GameMode = 2;
	link->Queue->Init();
	link->NumSendNoAck = 0;
	NetQueue::Timings[0].unknown_00 = 50;
	Script = {link100};
	NetQueue::Wait_To_Exit_Game();
	Check("cable: done", Reads == 2 && Idle == 1 && Game::Network::FrameSyncCount == 5 && link->NumSendNoAck == 5
		&& Peer->NumSendNoAck == 0);

	if (serialPort != nullptr) {
		WinModemClass::Instance = nullptr;
		delete serialPort;
	}
	modem.Connected = 0;
	modem.Connection = nullptr;
	modem.unknown_04 = nullptr;
	modem.MaxPacketLen = 0;
	delete link;
}

} // namespace

// The clock, held where the test started.
unsigned heldTime = 0;
static unsigned Still_Clock()
{
	return heldTime;
}

int main()
{
	heldTime = Platform_TimeGetTime();
	TimeGetTimeHandler = Still_Clock;
	TickStopwatch::Instance.Started = static_cast<int>(SystemTimer::GetTime()); // its value 0 from here on
	TickStopwatch::Instance.Accumulated = 0;
	// A cable game's callback asks the scenario whether its loading
	// screen is up (no).
	// The waits call the input manager unchecked (0x87F770: FIX
	// NetQueueNoInputManager, ExitWaitNoInputManager), so the test lends one.
	static InputManagerClass input;
	InputManagerClass::Instance = &input;
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	auto * const me = new HouseClass; // left alive (see w19u_netwait_test)
	me->ArrayIndex = 1;
	HouseClass::CurrentPlayer = me;
	Peer = new ScriptedPeer(8, 4, 700, 0x1234, nullptr, 2, u"bob", 0);
	Peer->Init();
	Global = new IPXGlobalConnClass(2, 2, 700, 0x1234, 0x4321);
	Global->Init();
	{
		CallBackProbe::Probe probe{[] { ++Idle; }};
		TestLan();
		TestModem();
	}

	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.Connection[0] = nullptr;
	manager.NumConnections = 0;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	manager.GlobalChannel = nullptr;
	delete Peer;
	delete Global;
	HouseClass::CurrentPlayer = nullptr;
	ScenarioClass::Instance = savedScenario;
	SessionClass::Instance.GameMode = 0;
	Unsorted::CurrentFrame = 0;
	Game::SpecialDialog = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("w23u_exitwait: all passed\n");
	return 0;
}
