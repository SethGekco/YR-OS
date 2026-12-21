// A network game's events (wave 19a, network pass): Game::
// Process_Network_Events 0x6475F0 and the queue's sends, NetQueue::
// Send_FrameSync 0x64A000 and NetQueue::Send_Packets 0x649CA0. Three
// houses: 0 a computer house, 1 the player at this computer (human, in its
// control: the master), 2 a computer house. The LAN manager is
// IPXManagerClass::Instance with one real connection (its queue keeps
// what is sent: no interface, so nothing leaves it); the modem one is
// NullModemClass::Instance with no port (it sends nothing). The packets'
// compressed events (0x64B660) are real: the events built are read back
// from DoList (w19n_buildpacket_test checks the packets). The statistics
// (0x6C6F50) are real since wave 19b: their send through the online
// object of tests/w19u_resultsworld.h logs. The debug pages' window shown
// (DebugPages::Show, 0x5BC3C0) is real since wave 20b: with the pages
// enabled it makes the window (no dialog resource here: none made), puts
// the pages up (DebugPages::Visible) and shows the window, which the
// ShowWindow shim logs as "show"; the page itself (0x5BC450, 0x5BCC40, 0x5BD1F0) is
// real since wave 20a: page 4 is this test's, read back. The player's CRC printer
// (0x64DEA0) is real since wave 19b: the out-of-sync dump is SYNC1.TXT,
// written in w19n_netevents_test.d and read back (tests/w19u_crcworld.h).
// Wave 19b: the wait for the players (0x648710) is real. The peer (and,
// in the modem case, the null modem's connection) is scripted: each read
// alternately gives one 14-byte packet and nothing, so every wait takes
// one packet the first time round: by default a FrameSync of house 0 for
// the current frame with the current key (the wait ends well: the player
// ready in the first wait, its frame heard between frames); a wrong key
// (2), or a FrameInfo packet that finds DoList full (3). The waits that
// end on their countdowns (7, 8, 9) get a mode's waits shortened in
// NetQueue::Waits, and the abort box's Abort pressed through the recorder
// that hands it AbortDialogResult's address. The wait's arguments are
// seen through their effects: the buffer read into, the timeout of the
// response, the records stamped.
// The message boxes get a dialog from recorders whose answer is set as the
// box is made; the string table is empty, so a text reads
// "MISSING:'label'". Expected values by hand from the disassembly.
// VERIFIES 0x6475F0
// VERIFIES 0x64A000
// VERIFIES 0x649CA0
#include "w24u_b_standins.h"
#include "w19u_crcworld.h"
#include "w19u_resultsworld.h"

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
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "ipx/nullmodemclass.h"
#include "library/delta6.h"
#include "library/library.h"
#include "platform/time.h"
#include "platform/window.h"
#include "platform/windowops.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "scenario/scenarioclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/ownerdraw.h"
#include "serial/winmodemclass.h"
#include "ui/ui.h"
#include "ui/wwmouseclass.h"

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

struct ScriptedPeer;

HouseClass * Houses[3] = {};
ScriptedPeer * Peer = nullptr;
ConnectionClass * Multicast = nullptr;

// What the scripted side of the wait gives (see the top).
enum class Script
{
	Silent,
	Sync,
	BadKey,
	Full,
};
Script PeerScript = Script::Sync;
bool Owed = false;          // the next read gives nothing
int Reads = 0;              // the reads asked
int Delivered = 0;          // the packets given
void * ReadInto = nullptr;  // the buffer of the last one
bool AbortPressed = false;  // the abort box answers Abort (2)

void Put32(unsigned char * at, std::uint32_t value)
{
	std::memcpy(at, &value, 4);
}

int Scripted_Packet(void * buf, int * buflen)
{
	++Reads;
	if (Owed || PeerScript == Script::Silent) {
		Owed = false;
		return 0;
	}
	Owed = true;
	unsigned char packet[14] = {};
	packet[0] = PeerScript == Script::Full ? 0x1C : 0x19; // FrameInfo, FrameSync
	packet[2] = 0;                                         // house 0
	Put32(packet + 3, static_cast<std::uint32_t>(Unsorted::CurrentFrame));
	Put32(packet + 7, PeerScript == Script::BadKey ? NetQueue::SyncKey ^ 1u : NetQueue::SyncKey);
	if (PeerScript == Script::Full) {
		EventClass::DoList.Count = 0x4000;
		EventClass::DoList.Head = EventClass::DoList.Tail = 0;
	}
	std::memcpy(buf, packet, sizeof(packet));
	*buflen = sizeof(packet);
	ReadInto = buf;
	++Delivered;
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
// Debug page 4, as 0x5BC180 makes it (Fresh_Page).
DebugPage page;

void Fresh_Page()
{
	std::memset(page.Text, ' ', sizeof page.Text);
	std::memset(page.Colors, 0, sizeof page.Colors);
	page.Color = page.DrawnColor = 0;
	page.Index = 4;
	page.CursorX = page.CursorY = page.WindowX = page.WindowY = 0;
	page.Width = DebugPage::Columns;
	page.Height = DebugPage::Rows;
	page.Changed = false;
}

// Line `row` of the page, without its trailing spaces.
std::string Page_Line(int row)
{
	std::string line;
	for (int column = 0; column < DebugPage::Columns; ++column) {
		line += page.Text[column * DebugPage::Rows + row];
	}
	line.erase(line.find_last_not_of(' ') + 1);
	return line;
}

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
			// The message boxes' answer 0; the abort box (handed the
			// wait's AbortDialogResult) answers Abort when pressed.
			int * const answer = reinterpret_cast<int *>(value);
			if (answer != &NetQueue::AbortDialogResult) {
				*answer = 0;
			} else if (AbortPressed) {
				*answer = 2;
			}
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
	PeerScript = Script::Sync;
	Owed = false;
	Reads = 0;
	Delivered = 0;
	ReadInto = nullptr;
	AbortPressed = false;
	NetQueue::unknown_B04878 = false;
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

// LIBRARY Delta6 (Phobos 0.6): no 128-unit limit on an order. Before it
// the 129th order is dropped. With it, in a network game the events of a
// full OutList wait, in order, and go out before the frame's own send, all
// due the same frame; in a skirmish they go to DoList at once; while a
// recording plays back the drop stays.
void TestDelta6Orders()
{
	SessionClass & session = SessionClass::Instance;
	char buffer[600];
	auto order = [](int i) {
		EventClass event = Make(0, EventType::Idle, 3);
		event.DataBuffer[0] = static_cast<unsigned char>(i);
		event.DataBuffer[1] = static_cast<unsigned char>(i >> 8);
		return event;
	};
	auto give = [&](int count) {
		int kept = 0;
		for (int i = 0; i < count; ++i) {
			kept += EventClass::OutList.Add(order(i)) ? 1 : 0;
		}
		return kept;
	};
	EventQueue<0x4000> const & done = EventClass::DoList;
	auto in_order = [&](int count) {
		for (int i = 0; i < count; ++i) {
			EventClass const & event = done[(done.Head + i) & 0x3FFF];
			if (static_cast<unsigned char>(event.DataBuffer[0]) != static_cast<unsigned char>(i)
				|| static_cast<unsigned char>(event.DataBuffer[1]) != static_cast<unsigned char>(i >> 8)
				|| event.Frame != done[done.Head].Frame) {
				return false;
			}
		}
		return true;
	};

	Fresh();
	session.CommProtocol = 0;
	Check("orders: 128 kept before Delta 6", give(300) == 128 && EventClass::OutList.Count == 128);

	int const savedAhead = Game::Network::MaxAhead;
	Game::Network::MaxAhead = 8;
	Library::Clear();
	Library::Select(Library::Id::Delta6);
	Fresh();
	session.CommProtocol = 0;
	Check("delta6, network: all 300 taken", give(300) == 300);
	Check("delta6, network: 256 waiting, 44 in OutList", Library::Delta6::Waiting_Orders() == 256
		&& EventClass::OutList.Count == 44 && done.Count == 0);
	unsigned short const sentBefore = NetQueue::MySent;
	Library::Delta6::Send_Waiting_Orders(&IPXManagerClass::Instance, buffer, 600);
	Check("delta6, network: the waiting ones sent first, OutList's last 44 left", done.Count == 256
		&& EventClass::OutList.Count == 44 && Library::Delta6::Waiting_Orders() == 0 && in_order(256));
	Check("delta6, network: protocol 0 counts none (gamemd's quirk)", NetQueue::MySent == sentBefore);
	NetQueue::Send_Packets(&IPXManagerClass::Instance, buffer, 600, 8, NetQueue::MySent);
	Check("delta6, network: all 300 in order, due the same frame", done.Count == 300 && in_order(300));
	Library::Delta6::Send_Waiting_Orders(&IPXManagerClass::Instance, buffer, 600);
	Check("delta6, network: nothing waiting, nothing sent", done.Count == 300);

	Fresh();
	session.GameMode = 5;
	Check("delta6, skirmish: all 300 taken", give(300) == 300);
	Check("delta6, skirmish: 256 in DoList, 44 in OutList, none waiting", done.Count == 256
		&& EventClass::OutList.Count == 44 && Library::Delta6::Waiting_Orders() == 0 && in_order(256));

	Fresh();
	session.CommProtocol = 0;
	Unsorted::RecordingFlag |= 2;
	Check("delta6, playback: 128 kept", give(300) == 128 && Library::Delta6::Waiting_Orders() == 0);
	Unsorted::RecordingFlag &= ~2u;

	Fresh();
	session.CommProtocol = 0;
	give(200);
	Library::Delta6::Reset_Orders();
	Check("delta6: a new game's reset drops the waiting ones", Library::Delta6::Waiting_Orders() == 0);
	Library::Clear();
	Game::Network::MaxAhead = savedAhead;
}

void TestSkirmish()
{
	Fresh();
	SessionClass::Instance.GameMode = 5;
	EventClass::LatestFramesCRC[50] = 0x1111;
	Game::Process_Network_Events();
	Check("skirmish: nothing", EventClass::LatestFramesCRC[50] == 0x1111 && Reads == 0 && Sent_Count() == 0);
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
	unsigned const msBefore = Platform_TimeGetTime();
	Game::Process_Network_Events();
	unsigned const msAfter = Platform_TimeGetTime();
	unsigned const after = SystemTimer::GetTime();
	SessionClass & session = SessionClass::Instance;
	// The first wait: the peer's FrameSync read into the session's buffer
	// makes it ready (its record held -1), and the wait ends well.
	Check("start: the first wait, the peer ready", Reads == 2 && Delivered == 1 && ReadInto == session.PacketBuffer
		&& Game::IsActive);
	// The records started over, then the first words 0 after the wait. The
	// wait stamped the peer's (LastTime, the round trip of its FrameSync).
	bool records = true;
	for (int i = 0; i < 7; ++i) {
		NetQueue::PlayerTiming const & timing = NetQueue::Timings[i];
		records = records && timing.unknown_00 == 0 && timing.unknown_04 == 0 && timing.unknown_08 == 0
			&& timing.Response == 20;
		if (i == 0) {
			records = records && timing.LastTime - msBefore <= msAfter - msBefore
				&& static_cast<unsigned>(timing.RoundTrip) <= after - before;
		} else {
			records = records && timing.RoundTrip == 0 && timing.LastTime == 0;
		}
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
	// Two waits, a packet each: the first wait's made the peer ready; the
	// one between frames heard frame 300 (the first words were 0 after the
	// first wait).
	Check("load: two waits", Delivered == 2 && Reads == 4 && NetQueue::Timings[0].unknown_00 == 300 && Game::IsActive);

	// Saved in the session as well: the key 0.
	Fresh();
	Unsorted::CurrentFrame = 300;
	session.LoadGame = 1;
	session.SaveGame = 1;
	Game::Process_Network_Events();
	Check("load and save: the key 0", NetQueue::SyncKey == 0 && session.LoadGame == 0 && session.SaveGame == 0);

	// The wait between frames: three times the response time when longer.
	// With the mode's timeout 0, a response of 150 gives 450: no abort box
	// opens and the peer's packet ends the wait well. With a response of 0
	// the timeout is 0: the box opens at once and Abort ends the game (8,
	// no box in a LAN game).
	NetQueue::WaitTimes const saved = NetQueue::Waits[3];
	NetQueue::Waits[3].FrameTimeout = 0;
	Fresh();
	AbortPressed = true;
	Peer->Queue->AverageResponseTime = 150;
	Game::Process_Network_Events();
	Check("frame: the frame's check value kept", EventClass::LatestFramesCRC[50] == EventClass::CurrentFrameCRC);
	Check("frame: the timeout of the response", Delivered == 1 && Game::IsActive && Log.empty()
		&& NetQueue::Timings[0].unknown_00 == 50);
	Fresh();
	AbortPressed = true;
	Game::Process_Network_Events();
	Check("frame: the mode's timeout", Delivered == 0 && !Game::IsActive && Log.empty() && UI::FindDialog(0xEA) == nullptr);
	NetQueue::Waits[3] = saved;
}

void TestWaitFailed()
{
	SessionClass & session = SessionClass::Instance;
	// The Internet exits turn the global channel's route off and on again:
	// a channel with nothing queued.
	IPXManagerClass & manager = IPXManagerClass::Instance;
	auto * const global = new IPXGlobalConnClass(2, 2, 700, 0x1234, 0x4321);
	global->Init();
	manager.GlobalChannel = global;
	NetQueue::WaitTimes const saved = NetQueue::Waits[4];

	// An Internet game's first wait: a player does not answer (a silent
	// peer) before the abort countdown (0 here) is up.
	Fresh();
	session.GameMode = 4;
	Unsorted::CurrentFrame = 0;
	session.SaveGame = 1;
	Game::Network::DebugView = 1;
	PeerScript = Script::Silent;
	NetQueue::Waits[4].AbortDelay = 0;
	global->unknown_C8 = false;
	Game::Process_Network_Events();
	NetQueue::Waits[4] = saved;
	Check("7: the box", Log == V{"box MISSING:'TXT_SYSTEM_NOT_RESPONDING' suspended 1", "button MISSING:'TXT_OK'",
		"statistics"});
	Check("7: the results marked sent and kept", Game::StatisticsSent && Game::KeptResultsQueue.Count >= 1
		&& Game::KeptResultsQueue.Items[Game::KeptResultsQueue.Count - 1].Size > 0);
	Check("7: the game ended", session.Suspended == 0 && session.SaveGame == 0 && !Game::IsActive && !DebugPages::Shown
		&& Game::Network::AbnormalEnd && session.SawCompletion && session.OutOfSync && !Game::GameRunning);
	Check("7: nothing sent after", Peer->NumSendNoAck == 1 && Game::Network::FrameSyncCount == 1);
	// The countdown is looked at before the reads: the peer is not asked.
	Check("7: the peer not read, the route on again", Reads == 0 && global->unknown_C8);

	// Left the game: the abort box (the timeout 0 opens it at once) answers
	// Abort; no box after, not seen to completion.
	Fresh();
	session.GameMode = 4;
	Unsorted::CurrentFrame = 0;
	PeerScript = Script::Silent;
	AbortPressed = true;
	NetQueue::Waits[4].Timeout = 0;
	Game::Process_Network_Events();
	NetQueue::Waits[4] = saved;
	Check("8: no box", Log == V{"statistics"} && !session.SawCompletion && session.OutOfSync
		&& Game::Network::AbnormalEnd && !Game::IsActive);
	Check("8: the abort box closed", UI::FindDialog(0xEA) == nullptr && NetQueue::AbortDialogResult == 2);

	// The abort box between frames with unknown_B04878 set: not seen to
	// completion.
	Fresh();
	session.GameMode = 4;
	PeerScript = Script::Silent;
	AbortPressed = true;
	NetQueue::unknown_B04878 = true;
	NetQueue::Waits[4].FrameTimeout = 0;
	Game::Process_Network_Events();
	NetQueue::Waits[4] = saved;
	Check("9: the box", Log == V{"box MISSING:'TXT_DISCON_ABORT' suspended 1", "button MISSING:'TXT_OK'", "statistics"}
		&& !session.SawCompletion && session.OutOfSync);

	manager.GlobalChannel = nullptr;
	delete global;

	// A LAN game's wait between frames: the peer's FrameSync has another
	// key, the scenarios differ; no Internet marks.
	Fresh();
	PeerScript = Script::BadKey;
	Game::Process_Network_Events();
	Check("2: the box", Log == V{"box MISSING:'TXT_SCENARIOS_DO_NOT_MATCH' suspended 1", "button MISSING:'TXT_OK'"});
	Check("2: the LAN game ended", !Game::IsActive && !Game::Network::AbnormalEnd && !session.OutOfSync
		&& Game::GameRunning && Delivered == 1);

	// The peer's events find DoList full.
	Fresh();
	PeerScript = Script::Full;
	Game::Process_Network_Events();
	Check("3: the box", Log == V{"box MISSING:'TXT_QUEUE_FULL' suspended 1", "button MISSING:'TXT_OK'"} && Delivered == 1);

	// (Wave 19b: the wait answers 0, 2, 3, 7, 8 or 9 only; the case of any
	// other answer, no box, is not reachable.)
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
	Fresh_Page();
	Game::Process_Network_Events();
	IPXManagerClass const & manager = IPXManagerClass::Instance;
	Check("128: the timing", manager.RetryDelta == 28 && manager.MaxRetries == 0xFFFFFFFFu && manager.Timeout == 159);
	Check("128: the window shown, then the pages hidden (no window: still up)", Log == V{"show"} && !DebugPages::Shown
		&& DebugPages::Visible);
	Check("128: the debug page's line 23 (%03d of 4000 is 4000), the cursor on line 24",
		Page_Line(23) == "Processing Ticks:4000 Frames:128" && Page_Line(22).empty() && Page_Line(24).empty()
			&& page.CursorX == 0 && page.CursorY == 24);
	DebugPages::Visible = false;
	Check("128: the ProcessTime event", Built().size() == 1 && Built()[0].Type == EventType::ProcessTime
		&& Built()[0].HouseIndex == 1 && Built()[0].Frame == 392 && Built()[0].ProcessTime.Time == 31);
	Check("128: the counts start over", session.ProcessTicks == 0 && session.ProcessFrames == 0 && NetQueue::MySent == 1);
	Check("128: the wait between frames", Delivered == 1 && NetQueue::Timings[0].unknown_00 == 384 && Game::IsActive);

	// A response of 0: the timeout at least 120; no frames counted gives 0
	// under the fix (the executable divides by zero; one frame here).
	Fresh();
	Unsorted::CurrentFrame = 128;
	session.ProcessTicks = 50;
	session.ProcessFrames = Fixes::Enabled ? 0 : 1;
	Game::Process_Network_Events();
	Check("128: the least timeout", manager.RetryDelta == 10 && manager.Timeout == 120);
	if constexpr (Fixes::Enabled) {
		Check("128: no frames counted (fix)", Built().size() == 1 && Built()[0].ProcessTime.Time == 0);
	} else {
		Check("128: one frame counted", Built().size() == 1 && Built()[0].ProcessTime.Time == 50);
	}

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
	Check("protocol 2, between sends", Reads == 0 && Sent_Count() == 0 && Game::Network::FrameSyncCount == 0
		&& !DebugPages::Shown && EventClass::LatestFramesCRC[50] == EventClass::CurrentFrameCRC);

	// Frame 52 is: the packets and the wait.
	Fresh();
	SessionClass::Instance.CommProtocol = 2;
	Unsorted::CurrentFrame = 52;
	Game::Process_Network_Events();
	Check("protocol 2, a send frame", Delivered == 1 && Sent_Count() == 1);
}

void TestModem()
{
	// A modem game: the null-modem manager (connected through a scripted
	// connection), its buffer and its packet length less 14: 19 bytes hold
	// one Ally event (14 + 5), so two go in two packets. The wait reads the
	// connection's FrameSync into the same buffer (over the second packet's
	// first 14 bytes); Process_Serial passes it on (another house's).
	Fresh();
	SessionClass::Instance.GameMode = 1;
	char buffer[200] = {};
	auto * const link = new ScriptedLink(4, 4, 700, 0x1234, 2, 3, 60, 0);
	link->Init();
	NullModemClass & modem = NullModemClass::Instance;
	modem.unknown_04 = buffer;
	modem.MaxPacketLen = 33;
	modem.Connection = link;
	modem.Connected = 1;
	// The serial port object the game makes with the link
	// (NullModemClass::Init): the service reads it unchecked (FIX
	// NullModemServiceUnready). Over the default device it reads nothing.
	WinModemClass port;
	WinModemClass * const savedPort = WinModemClass::Instance;
	WinModemClass::Instance = &port;
	Fill_Out({Make(0, EventType::Ally, 3), Make(0, EventType::Ally, 3)});
	EventClass::OutList.List[1][7] = 0x22;
	Game::Process_Network_Events();
	Check("modem: the manager and the buffer", Delivered == 1 && ReadInto == buffer && Game::IsActive
		&& NetQueue::Timings[0].unknown_00 == 50 && static_cast<unsigned char>(buffer[0]) == 0x19);
	Check("modem: two packets", buffer[14] == 3 && buffer[15] == 0x22 && link->NumSendAck + link->NumSendNoAck == 2
		&& Game::Network::FrameSyncCount == 2 && Built().size() == 2 && NetQueue::MySent == 2 && Sent_Count() == 0);
	WinModemClass::Instance = savedPort;
	modem.Connected = 0;
	modem.Connection = nullptr;
	delete link;
	modem.unknown_04 = nullptr;
	modem.MaxPacketLen = 0;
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
	std::string const back = W19uCrcWorld::Enter("w19n_netevents_test");
	std::string sync;
	{
		// The dump's debug page takes the place of the test's own for the
		// scope.
		W19uCrcWorld::Scope world;
		Game::Process_Network_Events();
		sync = W19uCrcWorld::Take("SYNC1.TXT");
	}
	W19uCrcWorld::Leave(back);
	Check("out of sync: the steps", Log == V{"box MISSING:'TXT_OUT_OF_SYNC' suspended 1",
		"button MISSING:'TXT_STOP'", "statistics"});
	Check("out of sync: the dump", sync.rfind("RA2 Sync\r\n", 0) == 0
		&& W19uCrcWorld::Has(sync, "Offending event:\r\n") && W19uCrcWorld::Has(sync, "CRC:          9999\r\n")
		&& W19uCrcWorld::Has(sync, "Delay:        2\r\n"));
	Check("out of sync: the game ended", !Game::IsActive && session.SaveGame == 0 && Game::Network::AbnormalEnd
		&& session.SawCompletion && session.OutOfSync && !Game::GameRunning && done.Count == 1);
}

} // namespace

int main()
{
	// A mouse, as the game always has (the wait's abort box calls it
	// unchecked: FIX NetQueueAbortBoxNoMouse); made on the heap, since the
	// display mode's change deletes it (Game::ChangeVideoMode).
	if (WWMouseClass::Instance == nullptr) {
		WWMouseClass::Instance = new WWMouseClass;
	}
	// The display already at the shell's size, so a game ended does not
	// change the mode (ScenarioClass::ToggleDisplayMode): the default build
	// makes the screens again through a video device the test has not.
	GameOptionsClass::Instance.ShellWidth = DSurface::WindowBounds.Width;
	GameOptionsClass::Instance.ShellHeight = DSurface::WindowBounds.Height;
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
	Peer = new ScriptedPeer(4, 4, 700, 0x1234, nullptr, 5, u"bob", 0);
	Peer->Init();
	Multicast = new ConnectionClass(2, 2, 700, 0x1234, 2, 3, 60, 0);
	Multicast->Init();
	manager.Connection[0] = Peer;
	manager.NumConnections = 1;
	manager.IPXStatus = 1;
	manager.Listening = 1;

	W19uResults::Scope results([] { Log.push_back("statistics"); });
	// The pages enabled (0x5BC180 at start-up in the executable); the
	// pages' window shown (SW_SHOWNORMAL; none is made here, so it is
	// null) logged, its hiding when it is made and the boxes' windows not.
	bool const savedEnabled = DebugPages::Enabled;
	DebugPages::Enabled = true;
	Platform::ShowWindowHandler = [](void * window, int command) -> int {
		if (window == DebugPages::Window && command == 1) {
			Log.push_back("show");
		}
		return 0;
	};
	Fresh_Page();
	DebugPages::Pages[4] = &page;

	TestFrameSync();
	TestSendPackets();
	TestDelta6Orders();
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
	DebugPages::Pages[4] = nullptr;
	DebugPages::Visible = false;
	DebugPages::Enabled = savedEnabled;
	Platform::ShowWindowHandler = [](void *, int) { return 0; }; // as Install_Dialogs left it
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
