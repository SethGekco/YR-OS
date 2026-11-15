// A network game's events (wave 19a, network pass): Game::
// Process_Network_Events 0x6475F0 and the queue's sends, NetQueue::
// Send_FrameSync 0x64A000 and NetQueue::Send_Packets 0x649CA0. Three
// houses: 0 a computer house, 1 the player at this computer (human, in its
// control: the master), 2 a computer house. The LAN manager is
// IPXManagerClass::Instance with one real connection (its queue keeps
// what is sent: no interface, so nothing leaves it); the modem one is
// NullModemClass::Instance with no port (it sends nothing). The packets'
// compressed events (0x64B660) are real: the events built are read back
// from DoList (w19n_buildpacket_test checks the packets). Pending: the
// wait for the players (0x648710; its handler keeps the call and answers
// as asked),
// the statistics (0x6C6F50), the player's CRC printer (0x64DEA0) and the
// debug pages (0x5BC3C0, 0x5BC450, 0x5BCC40, 0x5BD1F0): handlers that log.
// The message boxes get a dialog from recorders whose answer is set as the
// box is made; the string table is empty, so a text reads
// "MISSING:'label'". Expected values by hand from the disassembly.
// VERIFIES 0x6475F0
// VERIFIES 0x64A000
// VERIFIES 0x649CA0
#include "drawing/drawing.h"
#include "event/eventclass.h"
#include "event/netqueue.h"
#include "game/debugpages.h"
#include "game/gameoptionsclass.h"
#include "game/gametime.h"
#include "game/globals.h"
#include "game/mainloop.h"
#include "graphics/surface.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "ui/ui.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

int failures = 0;

using V = std::vector<std::string>;
V Log;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		for (std::string const & line : Log) {
			std::printf("  log: %s\n", line.c_str());
		}
		++failures;
	}
}

HouseClass * Houses[3] = {};
IPXConnClass * Peer = nullptr;
ConnectionClass * Multicast = nullptr;

// The wait's calls.
struct WaitCall
{
	int First;
	void * Manager;
	int Interval;
	int Timeout;
	int Abort;
	char * Buffer;
	int Sent;
	NetQueue::PlayerTiming * Timings;
};
std::vector<WaitCall> Waits;
int WaitAnswer = 0;

// The events built into packets: DoList's, from its head.
std::vector<EventClass> Built()
{
	EventQueue<0x4000> const & done = EventClass::DoList;
	std::vector<EventClass> events;
	for (int i = 0; i < done.Count; ++i) {
		events.push_back(done[(done.Head + i) & 0x3FFF]);
	}
	return events;
}

std::string Narrow(WideChar const * text)
{
	std::string out;
	for (; text != nullptr && *text != 0; ++text) {
		out += static_cast<char>(*text);
	}
	return out;
}

// The hidden surface the dialog frame is drawn on.
struct Target : BSurface
{
	Target() : BSurface(32, 20) {}
	bool Fill(unsigned) override { return true; }
	bool CopyFromWhole(Surface *, bool, bool) override { return true; }
};

char dialogTemplate = 0;
char dialog = 0;
char page = 0;

void * Item(int id)
{
	return reinterpret_cast<void *>(static_cast<std::uintptr_t>(0x10000 + id));
}

// The message boxes' dialog: made from a template, its answer (0) set as
// the box hands it the answer's address; the message logged (with the
// session's suspension) and the button's text.
void Install_Dialogs()
{
	Platform::FindResourceHandler = [](void *, char const *, char const *) -> void * { return &dialogTemplate; };
	Platform::LoadResourceHandler = [](void *, void * resource) -> void * { return resource; };
	Platform::LockResourceHandler = [](void * loaded) -> void * { return loaded; };
	Platform::CreateDialogIndirectHandler = [](void *, void const *, void *, Platform::DialogProc,
												std::intptr_t) -> void * { return &dialog; };
	Platform::SetWindowLongHandler = [](void * window, int index, std::intptr_t value) -> std::intptr_t {
		if (window == &dialog && index == 8) {
			*reinterpret_cast<int *>(value) = 0;
		}
		return 0;
	};
	Platform::WindowLongHandler = [](void *, int) -> std::intptr_t { return 0; };
	Platform::DialogItemHandler = [](void *, int id) { return Item(id); };
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t, std::intptr_t lParam)
		-> std::intptr_t {
		unsigned const id = static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(window)) - 0x10000;
		if (message == 0x4B2 && id == 0x5B0) {
			Log.push_back("box " + Narrow(reinterpret_cast<WideChar const *>(lParam)) + " suspended "
				+ std::to_string(SessionClass::Instance.Suspended));
		} else if (message == 0x4B2 && id == 0x5AE) {
			Log.push_back("button " + Narrow(reinterpret_cast<WideChar const *>(lParam)));
		}
		return 0;
	};
	Platform::ShowWindowHandler = [](void *, int) { return 0; };
	Platform::ForegroundWindowHandler = [](void *) { return 1; };
	Platform::DestroyWindowHandler = [](void *) { return 1; };
	Platform::FocusHandler = [](void *) -> void * { return nullptr; };
	Platform::ClientRectHandler = [](void *, LTRBStruct *) { return 0; };
	Platform::SystemMetricsHandler = [](int index) { return index == 0x10 ? 640 : 480; };
}

void Clear_Queue(EventQueue<128> & queue)
{
	queue.Count = queue.Head = queue.Tail = 0;
}

void Clear_DoList()
{
	EventClass::DoList.Count = EventClass::DoList.Head = EventClass::DoList.Tail = 0;
}

EventClass Make(int house, EventType type, int frame)
{
	EventClass event(house, type);
	std::memset(event.DataBuffer, 0, sizeof(event.DataBuffer));
	event.Frame = static_cast<unsigned>(frame);
	return event;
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

// The last packet queued on `connection` (its data, after the 14-byte
// header) and its length.
unsigned char const * Last_Sent(ConnectionClass const & connection, int * length = nullptr)
{
	CommBufferClass * const queue = connection.Queue;
	if (queue->SendQueued == 0) {
		return nullptr;
	}
	CommBufferClass::SendEntry const * const entry = queue->Get_Send(queue->SendQueued - 1);
	if (length != nullptr) {
		*length = entry->BufLen - 0x0E;
	}
	return reinterpret_cast<unsigned char const *>(entry->Buffer) + 0x0E;
}

int Sent_Count()
{
	return Peer->NumSendAck + Peer->NumSendNoAck;
}

NodeNameType Nodes[2] = {};

void Fresh()
{
	SessionClass & session = SessionClass::Instance;
	for (HouseClass * house : Houses) {
		house->IsHumanPlayer = false;
		house->IsInPlayerControl = false;
		house->Defeated = false;
	}
	Houses[1]->IsHumanPlayer = true;
	Houses[1]->IsInPlayerControl = true;
	HouseClass::CurrentPlayer = Houses[1];
	session.GameMode = 3;
	session.CommProtocol = 1;
	session.LoadGame = 0;
	session.SaveGame = 0;
	session.MPlayerCount = 2;
	session.MPlayerMax = 3;
	session.PrecalcMaxAhead = 0;
	session.PrecalcDesiredFrameRate = 0;
	session.SawCompletion = false;
	session.OutOfSync = false;
	session.Suspended = 0;
	session.ProcessTicks = 0;
	session.ProcessFrames = 1;
	session.MasterPlayerID = 1;
	session.unknown_30A0 = 0;
	session.unknown_30A4 = 0;
	session.unknown_30A8 = -1;
	EventClass::TimingFrame = 0;
	EventClass::TimingDeferFrame = 0;
	Game::IsActive = true;
	Game::GameRunning = true;
	Game::StatisticsSent = false;
	Game::Network::AbnormalEnd = false;
	Game::Network::DebugView = 0;
	Game::Network::LatencyFudge = 0;
	Game::Network::UseRouteServer = false;
	Game::Network::MaxAhead = 8;
	Game::Network::FrameSendRate = 4;
	Game::Network::FrameSyncCount = 0;
	GameOptionsClass::Instance.GameSpeed = 0;
	ScenarioClass::Instance->SpecialFlags = 0;
	DebugPages::Shown = true;
	Unsorted::CurrentFrame = 50;
	Unsorted::RecordingFlag = 0;
	Clear_Queue(EventClass::OutList);
	Clear_DoList();
	NetQueue::MySent = 0;
	NetQueue::CrcWaitMade = true;
	NetQueue::CrcWait.StartTime = 0;
	NetQueue::CrcWait.TimeLeft = 0;
	for (NetQueue::PlayerTiming & timing : NetQueue::Timings) {
		timing = NetQueue::PlayerTiming{};
	}
	NodeNameType::Array.Clear();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.RetryDelta = 0;
	manager.MaxRetries = 0;
	manager.Timeout = 0;
	manager.MulticastConnection = nullptr;
	Peer->Queue->Init();
	Peer->NumSendAck = 0;
	Peer->NumSendNoAck = 0;
	Multicast->Queue->Init();
	Log.clear();
	Waits.clear();
	WaitAnswer = 0;
	std::memset(NetQueue::RunFrames, 0, sizeof(NetQueue::RunFrames));
	std::memset(NetQueue::RunCounts, 0, sizeof(NetQueue::RunCounts));
}

// OutList made of `events`.
void Fill_Out(std::vector<EventClass> const & events)
{
	Clear_Queue(EventClass::OutList);
	for (EventClass const & event : events) {
		EventClass::OutList.Add(event);
	}
}

void TestFrameSync()
{
	Fresh();
	NetQueue::SyncKey = 0x12345678;
	NetQueue::Send_FrameSync(&IPXManagerClass::Instance, 7);
	int length = 0;
	unsigned char const * sent = Last_Sent(*Peer, &length);
	Check("FrameSync: sent once, no acknowledgement", Peer->NumSendNoAck == 1 && Peer->NumSendAck == 0
		&& Game::Network::FrameSyncCount == 1);
	Check("FrameSync: 14 bytes", sent != nullptr && length == 14);
	Check("FrameSync: the event", sent != nullptr && sent[0] == 0x19 && sent[1] == 0 && sent[2] == 1
		&& Word32(sent + 3) == 58 && Word32(sent + 7) == 0x12345678u && Word16(sent + 0x0B) == 7 && sent[0x0D] == 8);

	// Over protocol 2 the frame rounds up to the send rate: (4 + 8 + 50 - 1)
	// / 4 * 4 = 60.
	Fresh();
	SessionClass::Instance.CommProtocol = 2;
	Game::Network::MaxAhead = 0x108; // a byte of it at +0x0D
	NetQueue::Send_FrameSync(&IPXManagerClass::Instance, 0x10007);
	sent = Last_Sent(*Peer);
	Check("FrameSync: protocol 2", sent != nullptr && Word32(sent + 3) == 316 && Word16(sent + 0x0B) == 7
		&& sent[0x0D] == 8);
}

void TestSendPackets()
{
	SessionClass & session = SessionClass::Instance;
	EventClass::CurrentFrameCRC = 0xABCDEF01u;
	unsigned char buffer[600];

	// Protocol 0: whole events after a whole event's room. 333 bytes hold
	// two; the third goes in a second packet. The commands are not counted
	// (quirk): the answer is 0.
	Fresh();
	session.CommProtocol = 0;
	std::memset(buffer, 0xEE, sizeof(buffer));
	EventClass a = Make(0, EventType::Ally, 3);
	EventClass b = Make(2, EventType::Idle, 4);
	EventClass c = Make(0, EventType::Sell, 5);
	a.DataBuffer[0] = 0x11;
	c.DataBuffer[0] = 0x33;
	Fill_Out({a, b, c});
	EventClass::OutList.List[0][1] = 0x03; // IsExecuted with another bit
	int const total = NetQueue::Send_Packets(&IPXManagerClass::Instance, reinterpret_cast<char *>(buffer), 333, 8, 7);
	Check("protocol 0: answers 0", total == 0);
	Check("protocol 0: two packets, acknowledged", Peer->NumSendAck == 2 && Peer->NumSendNoAck == 0
		&& Game::Network::FrameSyncCount == 2);
	int length = 0;
	unsigned char const * sent = Last_Sent(*Peer, &length);
	Check("protocol 0: the second packet", sent != nullptr && length == 222 && sent[0] == 0x1C && sent[2] == 1
		&& Word32(sent + 3) == 58 && Word32(sent + 7) == 0xABCDEF01u && Word16(sent + 0x0B) == 7 && sent[0x0D] == 8
		&& sent[0x0E] == 0xEE && sent[0x6E] == 0xEE && sent[0x6F] == static_cast<unsigned char>(EventType::Sell)
		&& sent[0x6F + 7] == 0x33);
	EventQueue<0x4000> const & done = EventClass::DoList;
	Check("protocol 0: OutList emptied", EventClass::OutList.Count == 0 && EventClass::OutList.Head == 3);
	Check("protocol 0: DoList has them, due MaxAhead on, the player's, bit 0 cleared", done.Count == 3
		&& done[0].Type == EventType::Ally && done[0].Frame == 58 && done[0].HouseIndex == 1 && done.List[0][1] == 0x02
		&& done[1].Type == EventType::Idle && done[1].HouseIndex == 1 && done[2].Frame == 58
		&& done[2].DataBuffer[0] == 0x33);
	Check("protocol 0: the buffer holds the last packet", buffer[0x6F] == static_cast<unsigned char>(EventType::Sell)
		&& buffer[0xDE] == static_cast<unsigned char>(EventType::Idle));

	// A budget of one (DoList holds 0x1FFF): one event a packet, the budget
	// never spent.
	Fresh();
	session.CommProtocol = 0;
	EventClass::DoList.Count = 0x1FFF;
	EventClass::DoList.Tail = 0x1FFF;
	Fill_Out({a, b, c});
	NetQueue::Send_Packets(&IPXManagerClass::Instance, reinterpret_cast<char *>(buffer), 500, 8, 7);
	Check("protocol 0, budget 1: three packets", Peer->NumSendAck == 3 && done.Count == 0x2002
		&& EventClass::OutList.Count == 0);

	// One player: no acknowledgement.
	Fresh();
	session.CommProtocol = 0;
	session.MPlayerCount = 1;
	Fill_Out({a});
	NetQueue::Send_Packets(&IPXManagerClass::Instance, reinterpret_cast<char *>(buffer), 500, 8, 7);
	Check("protocol 0, one player: not acknowledged", Peer->NumSendNoAck == 1 && Peer->NumSendAck == 0);

	// Protocol 1: the builder from 14 (Ally 1 + 4 bytes, Idle and Sell 1 + 5
	// each); its count spends the budget and is answered; the header's
	// frame not rounded.
	Fresh();
	Fill_Out({a, b, c});
	int const built = NetQueue::Send_Packets(&IPXManagerClass::Instance, reinterpret_cast<char *>(buffer), 500, 8, 9);
	sent = Last_Sent(*Peer, &length);
	Check("protocol 1: the commands counted", built == 3 && Built().size() == 3 && Built()[2].Type == EventType::Sell);
	Check("protocol 1: one packet", Peer->NumSendAck == 1 && sent != nullptr && length == 31 && Word32(sent + 3) == 58
		&& Word16(sent + 0x0B) == 9 && sent[14] == 3 && sent[15] == 0x11 && sent[19] == 6 && sent[25] == 0x16
		&& sent[26] == 0x33);

	// 25 bytes hold two: the third in a second packet; the budget spent.
	Fresh();
	Fill_Out({a, b, c});
	int const second = NetQueue::Send_Packets(&IPXManagerClass::Instance, reinterpret_cast<char *>(buffer), 25, 8, 9);
	sent = Last_Sent(*Peer, &length);
	Check("protocol 1, 25 bytes: two packets", second == 3 && Peer->NumSendAck == 2 && sent != nullptr && length == 20
		&& sent[14] == 0x16 && Built().size() == 3);

	// Protocol 2: the header's frame rounded to the send rate.
	Fresh();
	session.CommProtocol = 2;
	NetQueue::Send_Packets(&IPXManagerClass::Instance, reinterpret_cast<char *>(buffer), 500, 8, 9);
	sent = Last_Sent(*Peer, &length);
	Check("protocol 2: an empty packet, not acknowledged", Peer->NumSendNoAck == 1 && sent != nullptr && length == 14
		&& Word32(sent + 3) == 60);

	// Another protocol: a packet of no bytes.
	Fresh();
	session.CommProtocol = 7;
	NetQueue::Send_Packets(&IPXManagerClass::Instance, reinterpret_cast<char *>(buffer), 500, 8, 9);
	sent = Last_Sent(*Peer, &length);
	Check("protocol 7: no bytes", Peer->NumSendNoAck == 1 && sent != nullptr && length == 0);
}

void TestSkirmish()
{
	Fresh();
	SessionClass::Instance.GameMode = 5;
	EventClass::LatestFramesCRC[50] = 0x1111;
	Game::Process_Network_Events();
	Check("skirmish: nothing", EventClass::LatestFramesCRC[50] == 0x1111 && Waits.empty() && Sent_Count() == 0);
}

void TestStart()
{
	// Frame 0 of a LAN game: the queue starts over, a FrameSync goes out,
	// the first wait; frame 0 ends after the packets.
	Fresh();
	Unsorted::CurrentFrame = 0;
	NetQueue::CrcWaitMade = false;
	NetQueue::MySent = 33;
	NetQueue::SyncKey = 0x5555;
	for (NetQueue::PlayerTiming & timing : NetQueue::Timings) {
		timing.unknown_00 = 5;
		timing.unknown_04 = 6;
		timing.unknown_08 = 7;
		timing.RoundTrip = 8;
		timing.Response = 9;
		timing.LastTime = 10;
	}
	for (unsigned & crc : EventClass::LatestFramesCRC) {
		crc = 0x77;
	}
	for (int i = 0; i < 8; ++i) {
		NetQueue::RunFrames[i] = 9;
		NetQueue::RunCounts[i] = 9;
		EventClass::MegaMissionTargetNum[i * 9] = 9;
		Game::Network::PlayerFrames[i] = 99;
	}
	NetQueue::unknown_B04884 = 4;
	NetQueue::unknown_B04888 = 4;
	NetQueue::unknown_B0488C = true;
	NetQueue::unknown_B0488D = true;
	NetQueue::unknown_B04878 = true;
	Game::Network::FrameSyncCount = 12;
	Peer->Queue->AverageResponseTime = 33;
	unsigned const before = SystemTimer::GetTime();
	Game::Process_Network_Events();
	unsigned const after = SystemTimer::GetTime();
	SessionClass & session = SessionClass::Instance;
	Check("start: one wait, the first", Waits.size() == 1 && Waits[0].First == 1
		&& Waits[0].Manager == &IPXManagerClass::Instance && Waits[0].Interval == 60 && Waits[0].Timeout == 900
		&& Waits[0].Abort == 2400 && Waits[0].Buffer == session.PacketBuffer && Waits[0].Sent == 0
		&& Waits[0].Timings == NetQueue::Timings);
	bool records = true;
	for (NetQueue::PlayerTiming const & timing : NetQueue::Timings) {
		records = records && timing.unknown_00 == 0 && timing.unknown_04 == 0 && timing.unknown_08 == 0
			&& timing.RoundTrip == 0 && timing.Response == 20 && timing.LastTime == 0;
	}
	Check("start: the records", records);
	bool cleared = true;
	for (unsigned crc : EventClass::LatestFramesCRC) {
		cleared = cleared && crc == 0;
	}
	for (int i = 0; i < 8; ++i) {
		cleared = cleared && NetQueue::RunFrames[i] == 0 && NetQueue::RunCounts[i] == 0 && EventClass::MegaMissionTargetNum[i * 9] == 0;
	}
	Check("start: the check values (the frame's too) and the runs cleared", cleared);
	Check("start: the stalls cleared", NetQueue::unknown_B04884 == 0 && NetQueue::unknown_B04888 == 0
		&& !NetQueue::unknown_B0488C && !NetQueue::unknown_B0488D && !NetQueue::unknown_B04878);
	Check("start: CrcWait", NetQueue::CrcWaitMade && NetQueue::CrcWait.StartTime == 0 && NetQueue::CrcWait.TimeLeft == 256);
	Check("start: MySent 0, the key kept", NetQueue::MySent == 0 && NetQueue::SyncKey == 0x5555);
	Check("start: FrameSync and the packet counted from 0", Game::Network::FrameSyncCount == 2
		&& Peer->NumSendNoAck == 2 && Peer->NumSendAck == 0);
	Check("start: the count's clock", static_cast<unsigned>(Game::Network::FrameSyncStart) >= before
		&& static_cast<unsigned>(Game::Network::FrameSyncStart) <= after);
	Check("start: seven of the players' frames", Game::Network::PlayerFrames[0] == 0 && Game::Network::PlayerFrames[6] == 0
		&& Game::Network::PlayerFrames[7] == 99);
	Check("start: the response times started over", Peer->Queue->AverageResponseTime == 0);
	int length = 0;
	unsigned char const * sent = Last_Sent(*Peer, &length);
	Check("start: the packet built in the session's buffer", sent != nullptr && length == 14
		&& static_cast<unsigned char>(session.PacketBuffer[0]) == 0x1C && session.PacketBuffer[0x0D] == 8
		&& Built().empty());
	Check("start: no timing event (fewer than five sent)", EventClass::OutList.Count == 0);
	Game::Network::PlayerFrames[7] = 0;
}

void TestLoad()
{
	SessionClass & session = SessionClass::Instance;
	// A game being loaded on frame 300: the key is the frame's check
	// value, both requests cleared after the wait; then the wait between
	// frames (180, the mode's 420, 2400).
	Fresh();
	Unsorted::CurrentFrame = 300;
	session.LoadGame = 1;
	NetQueue::SyncKey = 0x5555;
	Game::Process_Network_Events();
	Check("load: the key", NetQueue::SyncKey == EventClass::CurrentFrameCRC
		&& EventClass::LatestFramesCRC[300 & 0xFF] == 0);
	Check("load: the requests cleared", session.LoadGame == 0 && session.SaveGame == 0);
	Check("load: CrcWait", NetQueue::CrcWait.StartTime == 300 && NetQueue::CrcWait.TimeLeft == 556);
	Check("load: two waits", Waits.size() == 2 && Waits[0].First == 1 && Waits[1].First == 0
		&& Waits[1].Interval == 180 && Waits[1].Timeout == 420 && Waits[1].Abort == 2400);

	// Saved in the session as well: the key 0.
	Fresh();
	Unsorted::CurrentFrame = 300;
	session.LoadGame = 1;
	session.SaveGame = 1;
	Game::Process_Network_Events();
	Check("load and save: the key 0", NetQueue::SyncKey == 0 && session.LoadGame == 0 && session.SaveGame == 0);

	// The wait between frames: three times the response time when longer.
	Fresh();
	Peer->Queue->AverageResponseTime = 150;
	Game::Process_Network_Events();
	Check("frame: the frame's check value kept", EventClass::LatestFramesCRC[50] == EventClass::CurrentFrameCRC);
	Check("frame: the timeout of the response", Waits.size() == 1 && Waits[0].First == 0 && Waits[0].Timeout == 450);
}

void TestWaitFailed()
{
	SessionClass & session = SessionClass::Instance;
	// An Internet game's first wait: a player does not answer.
	Fresh();
	session.GameMode = 4;
	Unsorted::CurrentFrame = 0;
	session.SaveGame = 1;
	Game::Network::DebugView = 1;
	WaitAnswer = 7;
	Game::Process_Network_Events();
	Check("7: the box", Log == V{"box MISSING:'TXT_SYSTEM_NOT_RESPONDING' suspended 1", "button MISSING:'TXT_OK'",
		"statistics"});
	Check("7: the game ended", session.Suspended == 0 && session.SaveGame == 0 && !Game::IsActive && !DebugPages::Shown
		&& Game::Network::AbnormalEnd && session.SawCompletion && session.OutOfSync && !Game::GameRunning);
	Check("7: nothing sent after", Peer->NumSendNoAck == 1 && Game::Network::FrameSyncCount == 1);

	// Left the game: no box, not seen to completion.
	Fresh();
	session.GameMode = 4;
	Unsorted::CurrentFrame = 0;
	WaitAnswer = 8;
	Game::Process_Network_Events();
	Check("8: no box", Log == V{"statistics"} && !session.SawCompletion && session.OutOfSync
		&& Game::Network::AbnormalEnd && !Game::IsActive);

	// The abort box: not seen to completion.
	Fresh();
	session.GameMode = 4;
	Unsorted::CurrentFrame = 0;
	WaitAnswer = 9;
	Game::Process_Network_Events();
	Check("9: the box", Log == V{"box MISSING:'TXT_DISCON_ABORT' suspended 1", "button MISSING:'TXT_OK'", "statistics"}
		&& !session.SawCompletion && session.OutOfSync);

	// A LAN game's wait between frames: the scenarios differ; no Internet
	// marks.
	Fresh();
	WaitAnswer = 2;
	Game::Process_Network_Events();
	Check("2: the box", Log == V{"box MISSING:'TXT_SCENARIOS_DO_NOT_MATCH' suspended 1", "button MISSING:'TXT_OK'"});
	Check("2: the LAN game ended", !Game::IsActive && !Game::Network::AbnormalEnd && !session.OutOfSync
		&& Game::GameRunning && Waits.size() == 1);

	Fresh();
	WaitAnswer = 3;
	Game::Process_Network_Events();
	Check("3: the box", Log == V{"box MISSING:'TXT_QUEUE_FULL' suspended 1", "button MISSING:'TXT_OK'"});

	// Any other reason: no box.
	Fresh();
	WaitAnswer = 5;
	Game::Process_Network_Events();
	Check("5: no box", Log.empty() && !Game::IsActive);
}

void TestEvery128()
{
	// Frame 384: the timing from the response time (half again: 18), the
	// debug page, the ProcessTime event (4000 / 128); not a timing frame.
	Fresh();
	SessionClass & session = SessionClass::Instance;
	Unsorted::CurrentFrame = 384;
	Game::Network::DebugView = 1;
	Game::Network::LatencyFudge = 1;
	Peer->Queue->AverageResponseTime = 12;
	session.ProcessTicks = 4000;
	session.ProcessFrames = 128;
	Game::Process_Network_Events();
	IPXManagerClass const & manager = IPXManagerClass::Instance;
	Check("128: the timing", manager.RetryDelta == 28 && manager.MaxRetries == 0xFFFFFFFFu && manager.Timeout == 159);
	Check("128: the debug page", Log == V{"show", "page 4", "cursor 0 23", "print Processing Ticks:%03d Frames:%03d\n 4000 128"}
		&& !DebugPages::Shown);
	Check("128: the ProcessTime event", Built().size() == 1 && Built()[0].Type == EventType::ProcessTime
		&& Built()[0].HouseIndex == 1 && Built()[0].Frame == 392 && Built()[0].ProcessTime.Time == 31);
	Check("128: the counts start over", session.ProcessTicks == 0 && session.ProcessFrames == 0 && NetQueue::MySent == 1);
	Check("128: the wait between frames", Waits.size() == 1 && Waits[0].Timeout == 420 && Waits[0].Sent == 1);

	// A response of 0: the timeout at least 120; no frames counted gives 0.
	Fresh();
	Unsorted::CurrentFrame = 128;
	session.ProcessTicks = 50;
	session.ProcessFrames = 0;
	Game::Process_Network_Events();
	Check("128: the least timeout", manager.RetryDelta == 10 && manager.Timeout == 120);
	Check("128: no frames counted", Built().size() == 1 && Built()[0].ProcessTime.Time == 0);

	// An Internet game every 2,048 frames: the response times start over,
	// not reset.
	Fresh();
	session.GameMode = 4;
	Unsorted::CurrentFrame = 2048 + 128;
	Peer->Queue->AverageResponseTime = 12;
	Peer->Queue->MaxResponseTime = 40;
	Game::Process_Network_Events();
	Check("2176: kept", Peer->Queue->MaxResponseTime == 40);
	Fresh();
	session.GameMode = 4;
	Unsorted::CurrentFrame = 4096;
	session.MasterPlayerID = 0; // not the master: no timing event
	Peer->Queue->AverageResponseTime = 12;
	Peer->Queue->MaxResponseTime = 40;
	Game::Process_Network_Events();
	Check("4096: the response times start over", Peer->Queue->MaxResponseTime == 12 && Peer->Queue->DelayCount == 1
		&& Peer->Queue->AverageResponseTime == 12);
}

void TestTiming()
{
	SessionClass & session = SessionClass::Instance;
	// A LAN game on frame 512, ten commands sent: 25 frames a second (the
	// slowest node 40 ms); the response 12 twice over with 20 more: 25
	// frames, over MaxAhead 8 no more than 12, a multiple of the send rate
	// 4, at least 12; ten more under fog of war.
	Fresh();
	Unsorted::CurrentFrame = 512;
	NetQueue::MySent = 10;
	Nodes[0].Time = 25;
	Nodes[1].Time = 40;
	NodeNameType::Array.AddItem(&Nodes[0]);
	NodeNameType::Array.AddItem(&Nodes[1]);
	Game::Network::LatencyFudge = 2;
	Peer->Queue->AverageResponseTime = 12;
	ScenarioClass::Instance->SpecialFlags = static_cast<unsigned>(ScenarioFlag::FogOfWar);
	Game::Process_Network_Events();
	std::vector<EventClass> const built = Built();
	Check("timing: both events", built.size() == 2 && built[0].Type == EventType::ProcessTime
		&& built[1].Type == EventType::Timing);
	if (built.size() == 2) {
		EventClass const & timing = built[1];
		Check("timing: the event", timing.Frame == 520 && timing.HouseIndex == 1 && timing.Timing.RequestedFPS == 25
			&& timing.Timing.MaxAhead == 22 && timing.Timing.FrameSendRate == 4);
	}
	IPXManagerClass const & manager = IPXManagerClass::Instance;
	Check("timing: the manager's timing", manager.RetryDelta == 34 && manager.Timeout == 207);
	Check("timing: MySent", NetQueue::MySent == 12);

	// Fewer than five sent: none.
	Fresh();
	Unsorted::CurrentFrame = 512;
	NetQueue::MySent = 4;
	Game::Process_Network_Events();
	Check("timing: four sent, none", Built().size() == 1 && Built()[0].Type == EventType::ProcessTime);

	// A node without a time: none.
	Fresh();
	Unsorted::CurrentFrame = 512;
	NetQueue::MySent = 10;
	Nodes[0].Time = -1;
	NodeNameType::Array.AddItem(&Nodes[0]);
	Game::Process_Network_Events();
	Check("timing: a node without a time, none", Built().size() == 1);

	// Not the master: none.
	Fresh();
	Unsorted::CurrentFrame = 512;
	NetQueue::MySent = 10;
	Houses[0]->IsHumanPlayer = true;
	Game::Process_Network_Events();
	Check("timing: not the master, none", Built().size() == 1);

	// No nodes, speed 4: 60 frames, capped at 15; the response 0: three
	// send rates.
	Fresh();
	Unsorted::CurrentFrame = 512;
	NetQueue::MySent = 10;
	GameOptionsClass::Instance.GameSpeed = 4;
	Game::Process_Network_Events();
	Check("timing: the least", Built().size() == 2 && Built()[1].Timing.RequestedFPS == 15 && Built()[1].Timing.MaxAhead == 12
		&& Built()[1].Timing.FrameSendRate == 4);

	// The Internet over the route server on frame 256: the multicast
	// connection's 30 plus the largest record (7); the manager's 30. Three
	// times over with 30 more: 111 x 25 / 120 + 30 = 53, no more than 25;
	// the send rate 5 (25 frames a second); speed 1 caps at 45.
	Fresh();
	session.GameMode = 4;
	Game::Network::UseRouteServer = true;
	Unsorted::CurrentFrame = 256;
	NetQueue::MySent = 10;
	Nodes[0].Time = 25;
	Nodes[1].Time = 40;
	NodeNameType::Array.AddItem(&Nodes[0]);
	NodeNameType::Array.AddItem(&Nodes[1]);
	GameOptionsClass::Instance.GameSpeed = 1;
	Game::Network::LatencyFudge = 3;
	Game::Network::MaxAhead = 20;
	Peer->Queue->AverageResponseTime = 12;
	IPXManagerClass::Instance.MulticastConnection = Multicast;
	Multicast->Queue->AverageResponseTime = 30;
	NetQueue::Timings[0].Response = 7;
	NetQueue::Timings[1].Response = 90; // past the connections' count
	Game::Process_Network_Events();
	Check("route server: the event", Built().size() == 2 && Built()[1].Timing.RequestedFPS == 25
		&& Built()[1].Timing.MaxAhead == 25 && Built()[1].Timing.FrameSendRate == 5);
	Check("route server: the manager's timing", manager.RetryDelta == 100 && manager.Timeout == 735);
	IPXManagerClass::Instance.MulticastConnection = nullptr;

	// Precalculated timings on any frame: as given, the send rate 10 above
	// 30 frames a second; cleared.
	Fresh();
	session.PrecalcMaxAhead = 33;
	session.PrecalcDesiredFrameRate = 31;
	Game::Process_Network_Events();
	Check("precalculated: the event", Built().size() == 1 && Built()[0].Type == EventType::Timing && Built()[0].Frame == 58
		&& Built()[0].Timing.RequestedFPS == 31 && Built()[0].Timing.MaxAhead == 33 && Built()[0].Timing.FrameSendRate == 10
		&& Built()[0].HouseIndex == 1);
	Check("precalculated: cleared", session.PrecalcMaxAhead == 0 && session.PrecalcDesiredFrameRate == 0);
	Fresh();
	session.PrecalcDesiredFrameRate = 30;
	Game::Process_Network_Events();
	Check("precalculated: 30 frames, rate 5", Built().size() == 1 && Built()[0].Timing.FrameSendRate == 5
		&& Built()[0].Timing.MaxAhead == 0);
}

void TestProtocol2()
{
	// Frame 50 is not a multiple of 4: the manager served, the pages
	// hidden, nothing sent.
	Fresh();
	SessionClass::Instance.CommProtocol = 2;
	Game::Network::DebugView = 1;
	Game::Process_Network_Events();
	Check("protocol 2, between sends", Waits.empty() && Sent_Count() == 0 && Game::Network::FrameSyncCount == 0
		&& !DebugPages::Shown && EventClass::LatestFramesCRC[50] == EventClass::CurrentFrameCRC);

	// Frame 52 is: the packets and the wait.
	Fresh();
	SessionClass::Instance.CommProtocol = 2;
	Unsorted::CurrentFrame = 52;
	Game::Process_Network_Events();
	Check("protocol 2, a send frame", Waits.size() == 1 && Sent_Count() == 1);
}

void TestModem()
{
	// A modem game: the null-modem manager, its buffer and its packet
	// length less 14: 19 bytes hold one Ally event (14 + 5), so two go in
	// two packets.
	Fresh();
	SessionClass::Instance.GameMode = 1;
	char buffer[200] = {};
	NullModemClass::Instance.unknown_04 = buffer;
	NullModemClass::Instance.MaxPacketLen = 33;
	Fill_Out({Make(0, EventType::Ally, 3), Make(0, EventType::Ally, 3)});
	EventClass::OutList.List[1][7] = 0x22;
	Game::Process_Network_Events();
	Check("modem: the manager and the buffer", Waits.size() == 1 && Waits[0].Manager == &NullModemClass::Instance
		&& Waits[0].Buffer == buffer && Waits[0].Interval == 180 && Waits[0].Timeout == 420
		&& Waits[0].Abort == 3600);
	Check("modem: two packets", static_cast<unsigned char>(buffer[0]) == 0x1C && buffer[14] == 3 && buffer[15] == 0x22
		&& Game::Network::FrameSyncCount == 2 && Built().size() == 2 && NetQueue::MySent == 2 && Sent_Count() == 0);
	NullModemClass::Instance.unknown_04 = nullptr;
	NullModemClass::Instance.MaxPacketLen = 0;
}

void TestDoList()
{
	// DoList executed (house 2's events are not: a computer house's); the
	// executed and the late ones at its head dropped.
	Fresh();
	EventClass first = Make(2, EventType::Idle, 40);
	EventClass second = Make(2, EventType::Idle, 49);
	EventClass third = Make(2, EventType::Idle, 60);
	EventClass fourth = Make(2, EventType::Idle, 10);
	EventQueue<0x4000> & done = EventClass::DoList;
	done.Add(first);
	done.Add(second);
	done.Add(third);
	done.Add(fourth);
	done.List[0][1] = 0x01;
	done.List[1][1] = 0x02; // another bit only
	Game::Process_Network_Events();
	Check("DoList: the head dropped up to the first due later", done.Count == 2 && done.Head == 2 && Game::IsActive);

	// Out of sync in an Internet game: the dump and Execute_DoList's box,
	// then the game ends with completion.
	Fresh();
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.LoadGame = 0;
	session.SaveGame = 1;
	EventClass::LatestFramesCRC[48] = 0x1234;
	EventClass bad = Make(1, EventType::FrameInfo, 50);
	bad.FrameInfo.CRC = 0x9999;
	bad.FrameInfo.Delay = 2;
	done.Add(bad);
	Game::Process_Network_Events();
	Check("out of sync: the steps", Log == V{"dump 0x9999", "box MISSING:'TXT_OUT_OF_SYNC' suspended 1",
		"button MISSING:'TXT_STOP'", "statistics"});
	Check("out of sync: the game ended", !Game::IsActive && session.SaveGame == 0 && Game::Network::AbnormalEnd
		&& session.SawCompletion && session.OutOfSync && !Game::GameRunning && done.Count == 1);
}

} // namespace

int main()
{
	static ScenarioClass scenario;
	ScenarioClass * const savedScenario = ScenarioClass::Instance;
	ScenarioClass::Instance = &scenario;
	static RulesClass rules;
	rules.MaxIQLevels = 5;
	RulesClass::Instance = &rules;
	auto * const country = new HouseTypeClass; // left alive (see w17n_mainloop_test)
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // left alive
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = country;
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;

	// The message boxes' frame on a stand-in hidden surface.
	Drawing::RenderWidth = 640;
	Drawing::RenderHeight = 480;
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
	Install_Dialogs();
	static int labels = 0;
	CSFLabel * const savedLabels = StringTable::Labels;
	int const savedLabelCount = StringTable::LabelCount;
	StringTable::Labels = reinterpret_cast<CSFLabel *>(&labels); // none: every text MISSING
	StringTable::LabelCount = 0;

	// The LAN manager's connection and the multicast connection.
	IPXManagerClass & manager = IPXManagerClass::Instance;
	Peer = new IPXConnClass(4, 4, 700, 0x1234, nullptr, 5, u"bob", 0);
	Peer->Init();
	Multicast = new ConnectionClass(2, 2, 700, 0x1234, 2, 3, 60, 0);
	Multicast->Init();
	manager.Connection[0] = Peer;
	manager.NumConnections = 1;
	manager.IPXStatus = 1;
	manager.Listening = 1;

	Pending::Handler wait{0x648710, [](int first, void * manager, int interval, int timeout, int abort, char * buffer,
										int sent, NetQueue::PlayerTiming * timings) {
		Waits.push_back(WaitCall{first, manager, interval, timeout, abort, buffer, sent, timings});
		return WaitAnswer;
	}};
	Pending::Handler statistics{0x6C6F50, [](bool) { Log.push_back("statistics"); }};
	Pending::Handler dump{0x64DEA0, [](EventClass * event) {
		char text[32];
		std::snprintf(text, sizeof text, "dump 0x%X", event != nullptr ? event->FrameInfo.CRC : 0u);
		Log.push_back(text);
	}};
	Pending::Handler show{0x5BC3C0, []() { Log.push_back("show"); }};
	Pending::Handler pages{0x5BC450, [](int index) -> void * {
		Log.push_back("page " + std::to_string(index));
		return &page;
	}};
	Pending::Handler cursor{0x5BCC40, [](void * at, int x, int y) {
		Log.push_back(at == &page ? "cursor " + std::to_string(x) + " " + std::to_string(y) : "cursor?");
	}};
	Pending::Handler print{0x5BD1F0, [](void * at, char const * format, int first, int second) {
		Log.push_back(at == &page ? "print " + std::string(format) + " " + std::to_string(first) + " "
				+ std::to_string(second)
								  : "print?");
	}};

	TestFrameSync();
	TestSendPackets();
	TestSkirmish();
	TestStart();
	TestLoad();
	TestWaitFailed();
	TestEvery128();
	TestTiming();
	TestProtocol2();
	TestModem();
	TestDoList();

	Fresh();
	manager.Connection[0] = nullptr;
	manager.NumConnections = 0;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete Peer;
	delete Multicast;
	NodeNameType::Array.Clear();
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	DSurface::Hidden = savedHidden;
	StringTable::Labels = savedLabels;
	StringTable::LabelCount = savedLabelCount;
	ScenarioClass::Instance = savedScenario;
	RulesClass::Instance = nullptr;
	SessionClass::Instance.GameMode = 0;
	Unsorted::CurrentFrame = 0;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
