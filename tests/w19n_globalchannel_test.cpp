// The global channel of a LAN or internet game (wave 19a, network pass):
// Game::Service_Global_Channel with its helpers NetQueue::Route_Off_Online,
// Mark_Heard and Keep_Packet, and Game::FreeNetworkAndPlaceholders. The IPX
// manager is up (protocol 2, the internet's) with a stand-in global channel
// that records what is sent (with the route flag at that moment) and hands
// out scripted packets with their senders; the game's window is set so the
// message pump counts its rounds (MessagePumpCount), and in the wait case
// the peek handler takes one off a send count the channel's queue reports
// (each send sets it). The tick
// stopwatch stands at 5,000. Three lobby nodes, "me" (this computer),
// "ann" and "bob". Cases: the port probes (not due, due, the probe flag,
// the lobby, a LAN game, sends waiting, no nodes; the 40-second resend to
// the mangled port; the wait while sends are queued), the probes that come
// in (the time, a new port, port 0), a chat (the CRC check, the route
// server's channels), a progress report, the beacons (placed, given a
// text, deleted; the house and slot bytes signed), the still-here mark,
// the connections of a computer that left (the next one passed over), an
// unreachable port, a kept packet, another product's packet and the query
// answer (NetShare::Answer_Query 0x5DFE00, real since wave 20b: commands
// 0x11, 9 and 0x30 are no queries and answer nothing; a game query,
// command 0, from ann is answered to her with command 1, this computer's
// name and no lobby flag, 0x1C7 bytes acknowledged). Not covered: a taunt's
// playing (no taunt stream: VoxClass::PlayTaunt answers before it looks at
// the packet), the chat's sound and the sidebar redraw (no audio, no
// sidebar), the 120-tick wait's end by time (the system clock is not the
// test's). Expected values by hand from the disassembly.
// VERIFIES 0x48D1E0
// VERIFIES 0x646D70
// VERIFIES 0x646DF0
// VERIFIES 0x64AC90
// VERIFIES 0x5DB6F0
#include "w15a_ownedfont.h"

#include "beacon/beaconclass.h"
#include "beacon/beaconmanagerclass.h"
#include "bitfont/bitfont.h"
#include "event/netqueue.h"
#include "game/game.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "housetype/housetypeclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "platform/time.h"
#include "platform/window.h"
#include "rules/rulesclass.h"
#include "runtime/fixes.h"
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "session/framecrc.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "text/stringtable.h"
#include "ui/inputmanagerclass.h"
#include "ui/netshare.h"
#include "ui/progressscreenclass.h"
#include "ui/textlabelclass.h"
#include "winsock/udpinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <functional>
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

void Copy(WideChar * out, char16_t const * text)
{
	for (int i = 0;; ++i) {
		out[i] = text[i];
		if (text[i] == 0) {
			break;
		}
	}
}

bool Same(WideChar const * text, char16_t const * expected)
{
	for (int i = 0;; ++i) {
		if (text[i] != expected[i]) {
			return false;
		}
		if (expected[i] == 0) {
			return true;
		}
	}
}

// An address of protocol 2: the port in the first two bytes (low first),
// the internet address 10.0.0.`host` in the first four node bytes.
IPXAddressClass Address(int host, unsigned short port)
{
	IPXAddressClass address;
	std::memset(address.NetworkNumber, 0, sizeof address.NetworkNumber);
	std::memset(address.NodeAddress, 0, sizeof address.NodeAddress);
	address.NetworkNumber[0] = static_cast<unsigned char>(port & 0xFF);
	address.NetworkNumber[1] = static_cast<unsigned char>(port >> 8);
	address.NodeAddress[0] = 10;
	address.NodeAddress[3] = static_cast<unsigned char>(host);
	return address;
}

// What the channel was asked to send.
struct Sent
{
	int Command;
	int Length;
	std::string Name;
	int Host;            // the address's last internet byte
	unsigned short Port;
	bool Routed;         // the channel's route flag then
	int Ack;
	std::vector<unsigned char> Bytes;
};

// One packet the channel hands out, with its sender and product.
struct Step
{
	std::vector<unsigned char> Bytes;
	IPXAddressClass From;
	unsigned short Product = 0xAA04;
};

struct Channel : IPXGlobalConnClass
{
	Channel() : IPXGlobalConnClass(4, 4, 0x200, 0xAA04, 0x2222) {}

	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short port,
		int) override
	{
		Sent sent{};
		std::memcpy(&sent.Command, buf, 4);
		sent.Length = buflen;
		char const * const name = static_cast<char const *>(buf) + 4;
		sent.Name.assign(name, strnlen(name, 43));
		sent.Host = address != nullptr ? address->NodeAddress[3] : -1;
		sent.Port = port;
		sent.Routed = unknown_C8;
		sent.Ack = ack_req;
		sent.Bytes.assign(static_cast<unsigned char const *>(buf), static_cast<unsigned char const *>(buf) + buflen);
		Sends.push_back(sent);
		if (QueueOnSend != 0) {
			Queue->SendQueued = QueueOnSend; // the sends "waiting"
		}
		return 1;
	}
	int Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid) override
	{
		++Asks;
		if (Script.empty()) {
			return 0;
		}
		Step const step = Script.front();
		Script.erase(Script.begin());
		std::memcpy(buf, step.Bytes.data(), step.Bytes.size());
		*buflen = static_cast<int>(step.Bytes.size());
		*address = step.From;
		*productid = step.Product;
		return 1;
	}
	std::vector<Sent> Sends;
	std::vector<Step> Script;
	int Asks = 0;
	int QueueOnSend = 0;
};

Channel * channel = nullptr;

std::vector<unsigned char> Packet(int command, char const * name)
{
	GlobalPacketType packet{};
	packet.Command = command;
	std::strcpy(packet.Name, name);
	unsigned char const * const bytes = reinterpret_cast<unsigned char const *>(&packet);
	return std::vector<unsigned char>(bytes, bytes + sizeof packet);
}

void Put(std::vector<unsigned char> & bytes, int offset, void const * value, std::size_t size)
{
	std::memcpy(bytes.data() + offset, value, size);
}

void Put_Int(std::vector<unsigned char> & bytes, int offset, int value)
{
	Put(bytes, offset, &value, sizeof value);
}

NodeNameType Nodes[3] = {};
// An empty player row's node (the game fills empty rows with placeholder
// nodes; the executable compares a row's name through a null row).
NodeNameType OpenRow = {};
HouseClass * Houses[3] = {};

// A font with a glyph for a .. z, the colon and the space (as
// tests/w19n_destroyconnection_test.cpp), so the message list takes lines.
std::vector<unsigned short> symbols(0x10000, 0);
unsigned char bitmaps[2 * 4] = {4, 0, 0, 0, 3, 0, 0, 0};
BitFont::InternalData fontData{};

void Make_Font(BitFont & font)
{
	fontData.SymbolDataSize = 4;
	fontData.FontHeight = 3;
	fontData.SymbolTable = symbols.data();
	fontData.Bitmaps = bitmaps;
	for (int i = 0; i < 26; ++i) {
		symbols[static_cast<std::size_t>(u'a' + i)] = 1;
	}
	symbols[u' '] = 2;
	symbols[u':'] = 2;
	W15aFont::Own(font, fontData, sizeof bitmaps);
	font.DefaultGlyph = nullptr;
	font.GlyphRowBytes = 1;
	font.LineHeight = 4;
	font.TabWidth = 8;
	font.CharSpacing = 1;
}

std::vector<TextLabelClass *> Lines()
{
	std::vector<TextLabelClass *> lines;
	for (LinkClass * label = MessageListClass::Instance.MessageList; label != nullptr; label = label->GetNext()) {
		lines.push_back(static_cast<TextLabelClass *>(label));
	}
	return lines;
}

int Pumps()
{
	static int last = 0;
	int const pumps = MessagePumpCount - last;
	last = MessagePumpCount;
	return pumps;
}

// The world as the file comment says: an internet game out of the lobby,
// the probes not due (not started, 5 ticks left), no flag; "me" in row 0,
// "ann" in row 1, "bob" in row 3 (rows 2, 4 .. 7 empty); ports 0, 0x1001,
// 0x1003; ann's mangled port 0x0500, bob's his own; every row's last probe
// at 0; the channel's route on, nothing scripted or sent; no interface;
// the message list empty.
void Fresh()
{
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.InLobby = false;
	session.unknown_306C = false;
	session.unknown_23D5 = true;
	session.LANTaunts = false;
	session.WOLTaunts = false;
	session.MPlayerCount = 3;
	char16_t const * const names[3] = {u"me", u"ann", u"bob"};
	NodeNameType::Array.Clear();
	for (int i = 0; i < 3; ++i) {
		std::memset(&Nodes[i], 0, sizeof Nodes[i]);
		Copy(Nodes[i].Name, names[i]);
		IPXAddressClass const address = Address(i + 1, static_cast<unsigned short>(i == 0 ? 0x1000 : 0x1000 + i));
		std::memcpy(Nodes[i].Address, &address, sizeof address);
		Nodes[i].HouseIndex = i;
		NodeNameType::Array.AddItem(&Nodes[i]);
	}
	Nodes[1].unknown_byte_83 = 0x00; // 0x0500
	Nodes[1].unknown_byte_84 = 0x05;
	Nodes[2].unknown_byte_83 = 0x03; // 0x1003
	Nodes[2].unknown_byte_84 = 0x10;
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = &OpenRow;
	}
	session.PlayerRowNodes[0] = &Nodes[0];
	session.PlayerRowNodes[1] = &Nodes[1];
	session.PlayerRowNodes[3] = &Nodes[2];
	for (int & time : session.PortProbeTimes) {
		time = 0;
	}
	for (unsigned short & port : session.Ports) {
		port = 0;
	}
	session.Ports[1] = 0x1001;
	session.Ports[2] = 0x1003;
	Copy(Game::NetworkText, u"me");
	Game::Network::UseRouteServer = false;
	Game::PortProbeTimerMade = true;
	Game::PortProbeTimer.StartTime = -1;
	Game::PortProbeTimer.TimeLeft = 5;
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 5000;
	channel->Sends.clear();
	channel->Script.clear();
	channel->Asks = 0;
	channel->QueueOnSend = 0;
	channel->Queue->SendQueued = 0;
	channel->unknown_C8 = true;
	WinsockInterfaceClass::Instance = nullptr;
	MessageListClass::Instance.Init(10, 20, 4, 100, 0, 5, 5, 0, 0, 0, 2000);
	Pumps();
}

// The probes' sends: the host and the port of each, all of command 0x29,
// 0x5B bytes, "me" as the name, the route off and no acknowledgement.
bool Probes(std::vector<std::pair<int, unsigned short>> const & expected)
{
	if (channel->Sends.size() != expected.size()) {
		return false;
	}
	for (std::size_t i = 0; i < expected.size(); ++i) {
		Sent const & sent = channel->Sends[i];
		if (sent.Command != 0x29 || sent.Length != 0x5B || sent.Name != "me" || sent.Routed || sent.Ack != 0
			|| sent.Host != expected[i].first || sent.Port != expected[i].second) {
			return false;
		}
		for (int b = 4 + 3; b < 0x5B; ++b) { // past "me" and its terminator: zero
			if (sent.Bytes[static_cast<std::size_t>(b)] != 0) {
				return false;
			}
		}
	}
	return true;
}

bool Timer_Restarted(unsigned before)
{
	unsigned const after = SystemTimer::GetTime();
	return Game::PortProbeTimer.TimeLeft == 1200 && static_cast<unsigned>(Game::PortProbeTimer.StartTime) >= before
		&& static_cast<unsigned>(Game::PortProbeTimer.StartTime) <= after;
}

void TestFirstRun()
{
	Fresh();
	Game::PortProbeTimerMade = false;
	Game::PortProbeTimer.StartTime = -1;
	Game::PortProbeTimer.TimeLeft = 0;
	unsigned const before = SystemTimer::GetTime();
	Game::Service_Global_Channel();
	Check("first run: the countdown made (1,200 from now), no probes", Game::PortProbeTimerMade
		&& Timer_Restarted(before) && channel->Sends.empty());
	Check("first run: one pump, the channel asked once", Pumps() == 1 && channel->Asks == 1);
}

void TestProbes()
{
	// Not due: nothing sent.
	Fresh();
	Game::Service_Global_Channel();
	Check("probes not due: nothing sent, one pump, asked once", channel->Sends.empty() && Pumps() == 1
		&& channel->Asks == 1 && Game::PortProbeTimer.TimeLeft == 5);

	// Due: ann (port 0x1001; her row's last probe 2,401 ticks ago: again to
	// her mangled port 0x0500) and bob (0x1003; 2,400 ago: not again).
	Fresh();
	Game::PortProbeTimer.TimeLeft = 0;
	SessionClass::Instance.PortProbeTimes[1] = 5000 - 2401;
	SessionClass::Instance.PortProbeTimes[3] = 5000 - 2400;
	unsigned const before = SystemTimer::GetTime();
	Game::Service_Global_Channel();
	Check("probes: ann, ann's mangled port, bob; the route off", Probes({{2, 0x1001}, {2, 0x0500}, {3, 0x1003}}));
	Check("probes: the route on again, the countdown restarted", channel->unknown_C8 && Timer_Restarted(before));
	Check("probes: pumps (first, before, one a node), asked once", Pumps() == 4 && channel->Asks == 1);

	// A mangled port that is the port, or below 0x400: not again.
	Fresh();
	Game::PortProbeTimer.TimeLeft = 0;
	Nodes[1].unknown_byte_83 = 0xFF; // 0x03FF
	Nodes[1].unknown_byte_84 = 0x03;
	SessionClass::Instance.PortProbeTimes[1] = -100000;
	SessionClass::Instance.PortProbeTimes[3] = -100000;
	Game::Service_Global_Channel();
	Check("probes: no resend to 0x3FF nor to the port itself", Probes({{2, 0x1001}, {3, 0x1003}}));

	// A node without a port is passed over; one in no row gets no resend.
	Fresh();
	Game::PortProbeTimer.TimeLeft = 0;
	SessionClass::Instance.Ports[2] = 0;
	SessionClass::Instance.PlayerRowNodes[1] = &OpenRow;
	Game::Service_Global_Channel();
	Check("probes: bob without a port, ann in no row", Probes({{2, 0x1001}}) && Pumps() == 3);
	if constexpr (Fixes::Enabled) {
		// FIX GameRowOfNodeNullRow: empty rows (null) are passed over.
		Fresh();
		Game::PortProbeTimer.TimeLeft = 0;
		SessionClass::Instance.Ports[2] = 0;
		for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
			if (row == &OpenRow) {
				row = nullptr;
			}
		}
		SessionClass::Instance.PlayerRowNodes[1] = nullptr;
		Game::Service_Global_Channel();
		Check("probes (null rows): bob without a port, ann in no row", Probes({{2, 0x1001}}) && Pumps() == 3);
	}

	// The flag sends them before the countdown ends, and is cleared.
	Fresh();
	SessionClass::Instance.unknown_306C = true;
	SessionClass::Instance.PortProbeTimes[1] = 5000;
	SessionClass::Instance.PortProbeTimes[3] = 5000;
	Game::Service_Global_Channel();
	Check("probes: the flag", Probes({{2, 0x1001}, {3, 0x1003}}) && !SessionClass::Instance.unknown_306C
		&& Game::PortProbeTimer.TimeLeft == 1200);

	// Sends waiting on the channel: no probes, the countdown left run out.
	Fresh();
	Game::PortProbeTimer.TimeLeft = 0;
	channel->Queue->SendQueued = 1;
	Game::Service_Global_Channel();
	Check("probes: sends waiting, none", channel->Sends.empty() && Game::PortProbeTimer.TimeLeft == 0
		&& Pumps() == 2 && channel->Asks == 1);
	channel->Queue->SendQueued = 0;

	// No nodes: none.
	Fresh();
	Game::PortProbeTimer.TimeLeft = 0;
	NodeNameType::Array.Clear();
	Game::Service_Global_Channel();
	Check("probes: no nodes, none", channel->Sends.empty() && Game::PortProbeTimer.TimeLeft == 0 && Pumps() == 1);

	// A LAN game probes nothing; the lobby stops everything.
	Fresh();
	SessionClass::Instance.GameMode = 3;
	Game::PortProbeTimer.TimeLeft = 0;
	Game::Service_Global_Channel();
	Check("LAN: no probes, the channel read", channel->Sends.empty() && channel->Asks == 1);
	Fresh();
	SessionClass::Instance.InLobby = true;
	Game::PortProbeTimer.TimeLeft = 0;
	channel->Script.push_back({Packet(0x1C, "ann"), Address(2, 0x1001)});
	Game::Service_Global_Channel();
	Check("lobby: one pump, nothing sent or read", channel->Sends.empty() && channel->Asks == 0 && Pumps() == 1);
	SessionClass::Instance.GameMode = 3;
	Game::Service_Global_Channel();
	Check("lobby in a LAN game: nothing read either", channel->Asks == 0);

	// The wait while sends are queued: each send says three wait; each
	// pump takes one. After bob's send and pump two are left: two rounds.
	Fresh();
	Game::PortProbeTimer.TimeLeft = 0;
	SessionClass::Instance.Ports[1] = 0;
	channel->QueueOnSend = 3;
	Game::Service_Global_Channel();
	Check("probes: the wait pumps until nothing is queued", Probes({{3, 0x1003}}) && Pumps() == 5
		&& channel->Queue->SendQueued == 0 && Game::PortProbeTimer.TimeLeft == 1200);
}

void TestProbeIn()
{
	// From ann's computer with another port: her row's time, her port.
	Fresh();
	std::vector<unsigned char> probe = Packet(0x29, "ANN");
	channel->Script.push_back({probe, Address(2, 0x2002)});
	// From bob's computer with port 0: 1234 (his row 3 timed too).
	channel->Script.push_back({Packet(0x29, "bob"), Address(3, 0)});
	Game::Service_Global_Channel();
	SessionClass const & session = SessionClass::Instance;
	IPXAddressClass const & ann = *reinterpret_cast<IPXAddressClass const *>(Nodes[1].Address);
	IPXAddressClass const & bob = *reinterpret_cast<IPXAddressClass const *>(Nodes[2].Address);
	Check("probe in: ann's row timed, her port moved", session.PortProbeTimes[1] == 5000
		&& session.Ports[1] == 0x2002 && ann.NetworkNumber[0] == 0x02 && ann.NetworkNumber[1] == 0x20);
	Check("probe in: bob's port 0 becomes 1234", session.Ports[2] == 1234 && bob.NetworkNumber[0] == 0xD2
		&& bob.NetworkNumber[1] == 0x04 && session.PortProbeTimes[3] == 5000);
	Check("probe in: a pump after each packet", Pumps() == 3 && channel->Asks == 3);

	// The same port everywhere: only the time. Another computer with
	// ann's name: nothing.
	Fresh();
	SessionClass::Instance.PlayerRowNodes[3] = &OpenRow;
	channel->Script.push_back({Packet(0x29, "ann"), Address(2, 0x1001)});
	channel->Script.push_back({Packet(0x29, "ann"), Address(3, 0x7777)});
	Game::Service_Global_Channel();
	Check("probe in: the time only", session.PortProbeTimes[1] == 5000 && session.Ports[1] == 0x1001
		&& session.Ports[2] == 0x1003 && session.PortProbeTimes[3] == 0);

	// The node's address agrees but not its Ports entry: moved anyway.
	Fresh();
	SessionClass::Instance.Ports[1] = 0x1111;
	channel->Script.push_back({Packet(0x29, "ann"), Address(2, 0x1001)});
	Game::Service_Global_Channel();
	Check("probe in: the entry follows the address", session.Ports[1] == 0x1001);
}

void TestChat()
{
	SessionClass & session = SessionClass::Instance;
	Fresh();
	std::vector<unsigned char> chat = Packet(0xC, "ann");
	GlobalPacketType * const fields = reinterpret_cast<GlobalPacketType *>(chat.data());
	Copy(fields->Message, u"hi there");
	fields->Color = 2;
	fields->NameCRC = Game::Name_CRC(Game::NetworkText);
	channel->Script.push_back({chat, Address(2, 0x1001)});
	Game::Service_Global_Channel();
	std::vector<TextLabelClass *> lines = Lines();
	Check("chat: the line", lines.size() == 1 && Same(lines[0]->Text, u"ann:hi there")
		&& lines[0]->ColorSchemeIndex == 21 && reinterpret_cast<std::intptr_t>(lines[0]->UserData2) == 2
		&& reinterpret_cast<std::intptr_t>(lines[0]->UserData1) == 5000 + 450);
	Check("chat: the last message", Same(session.LastMessage, u"hi there"));

	// Another game's CRC: refused; with the check off, taken.
	Fresh();
	Copy(session.LastMessage, u"old");
	fields->NameCRC ^= 1;
	channel->Script.push_back({chat, Address(2, 0x1001)});
	Game::Service_Global_Channel();
	Check("chat: another CRC refused", Lines().empty() && Same(session.LastMessage, u"old"));
	Fresh();
	session.unknown_23D5 = false;
	channel->Script.push_back({chat, Address(2, 0x1001)});
	Game::Service_Global_Channel();
	Check("chat: no check, taken", Lines().size() == 1);

	// Through the route server: only with the first node's house's
	// channel (4) among the packet's.
	OwnerTalkClass::ConnectionListStruct record;
	record.ID = 0;
	record.Channel = 4;
	OwnerTalkClass::Instance.Connections.AddItem(&record);
	Fresh();
	Game::Network::UseRouteServer = true;
	fields->NameCRC ^= 1;
	fields->ChatMask = 3;
	channel->Script.push_back({chat, Address(2, 0x1001)});
	fields->ChatMask = 6;
	channel->Script.push_back({chat, Address(2, 0x1001)});
	Game::Service_Global_Channel();
	Check("chat: the route server's channels", Lines().size() == 1);
	OwnerTalkClass::Instance.Connections.Clear();
	Game::Network::UseRouteServer = false;
}

void TestProgress()
{
	Fresh();
	ProgressScreenClass & screen = ProgressScreenClass::Instance;
	screen.field_60 = false;
	screen.hWnd = nullptr;
	screen.LoadManager = nullptr;
	screen.TotalPlayers = 3;
	screen.MainProgress = 200.0;
	for (double & share : screen.PlayerProgresses) {
		share = 0.0;
	}
	std::vector<unsigned char> report = Packet(0xF, "bob");
	Put_Int(report, 0x2F, 40);
	channel->Script.push_back({report, Address(3, 0x9999)});
	// bob's name from ann's computer: nobody.
	Put_Int(report, 0x2F, 90);
	channel->Script.push_back({report, Address(2, 0x9999)});
	Game::Service_Global_Channel();
	Check("progress: bob's share (node 2)", screen.PlayerProgresses[2] == 80.0 && screen.PlayerProgresses[1] == 0.0
		&& screen.PlayerProgresses[0] == 0.0);
}

void TestBeacons()
{
	Fresh();
	BeaconManagerClass & beacons = BeaconManagerClass::Instance;
	std::vector<unsigned char> place = Packet(0x20, "bob");
	Put_Int(place, 0x2F, 0x100);
	Put_Int(place, 0x33, 0x200);
	Put_Int(place, 0x37, 0x30);
	place[0x3B] = 1; // the slot
	place[0x3C] = 2; // the house
	channel->Script.push_back({place, Address(3, 0x1003)});
	std::vector<unsigned char> text = Packet(0x22, "bob");
	text[0x2F] = 1; // the slot
	text[0x30] = 2; // the house
	char16_t const go[3] = {u'g', u'o', 0};
	Put(text, 0x31, go, sizeof go); // unaligned
	channel->Script.push_back({text, Address(3, 0x1003)});
	Game::Service_Global_Channel();
	BeaconClass const * const beacon = beacons.Beacons[2][1];
	Check("beacon placed: house 2, slot 1, the position", beacon != nullptr && beacon->HouseID == 2
		&& beacon->Coord.X == 0x100 && beacon->Coord.Y == 0x200 && beacon->Coord.Z == 0x30
		&& beacons.AllocatedCount == 1);
	Check("beacon text", beacon != nullptr && Same(beacon->Text, u"go") && channel->Sends.empty());

	std::vector<unsigned char> remove = Packet(0x21, "bob");
	remove[0x3B] = 1;
	remove[0x3C] = 2;
	channel->Script.push_back({remove, Address(3, 0x1003)});
	Game::Service_Global_Channel();
	Check("beacon deleted", beacons.Beacons[2][1] == nullptr && beacons.AllocatedCount == 0);

	// The bytes are signed: 0xFF, 0xFF is the selected beacon (the
	// player's own, deleted and the deletion sent to ann and bob).
	Fresh();
	auto * const own = new BeaconClass();
	own->HouseID = 0;
	own->Bitfield = BeaconClass::Flag2;
	beacons.Beacons[0][2] = own;
	beacons.AllocatedCount = 1;
	remove[0x3B] = 0xFF;
	remove[0x3C] = 0xFF;
	channel->Script.push_back({remove, Address(3, 0x1003)});
	Game::Service_Global_Channel();
	Check("beacon -1, -1: the selected one", beacons.Beacons[0][2] == nullptr && beacons.AllocatedCount == 0
		&& channel->Sends.size() == 2 && channel->Sends[0].Command == 0x21 && channel->Sends[0].Host == 2
		&& channel->Sends[1].Host == 3 && channel->Sends[0].Bytes[0x3B] == 2 && channel->Sends[0].Bytes[0x3C] == 0);
}

void TestStillHere()
{
	Fresh();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	IPXConnClass first;
	IPXConnClass second;
	first.ID = 5;
	second.ID = 6;
	manager.Connection[0] = &first;
	manager.Connection[1] = &second;
	manager.NumConnections = 2;
	for (NetQueue::PlayerTiming & timing : NetQueue::Timings) {
		timing.LastTime = 0;
	}
	std::vector<unsigned char> here = Packet(0x27, "bob");
	Put_Int(here, 0x2F, 6);
	channel->Script.push_back({here, Address(3, 0x1003)});
	// Not through the route server: not marked.
	Game::Service_Global_Channel();
	Check("still here: no route server, no mark", NetQueue::Timings[1].LastTime == 0);
	Game::Network::UseRouteServer = true;
	channel->Script.push_back({here, Address(3, 0x1003)});
	unsigned const before = Platform_TimeGetTime();
	Game::Service_Global_Channel();
	unsigned const after = Platform_TimeGetTime();
	Check("still here: the second connection's record (by index)", NetQueue::Timings[1].LastTime >= before
		&& NetQueue::Timings[1].LastTime <= after && NetQueue::Timings[0].LastTime == 0);
	// A LAN game: not marked.
	NetQueue::Timings[1].LastTime = 0;
	SessionClass::Instance.GameMode = 3;
	channel->Script.push_back({here, Address(3, 0x1003)});
	Game::Service_Global_Channel();
	Check("still here: a LAN game, no mark", NetQueue::Timings[1].LastTime == 0);
	Game::Network::UseRouteServer = false;
	manager.Connection[0] = nullptr;
	manager.Connection[1] = nullptr;
	manager.NumConnections = 0;
}

void TestGone()
{
	// Connections 1 .. 4; 2 and 3 have the sender's address (10.0.0.3,
	// 0x1003). Connection 2 goes (its house a human player's: the
	// connection deleted, the player count one down); 3 moves into its
	// place and is passed over (quirk kept). No node has house 2 (the
	// destroyed player's node would be freed).
	Fresh();
	Nodes[2].HouseIndex = 7;
	IPXManagerClass & manager = IPXManagerClass::Instance;
	int const hosts[4] = {2, 3, 3, 4};
	for (int i = 0; i < 4; ++i) {
		auto * const connection = new IPXConnClass;
		connection->ID = i + 1;
		connection->Address = Address(hosts[i], 0x1003);
		manager.Connection[i] = connection;
	}
	manager.NumConnections = 4;
	channel->Script.push_back({Packet(10, "bob"), Address(3, 0x1003)});
	Game::Service_Global_Channel();
	std::vector<int> ids;
	for (int i = 0; i < manager.NumConnections; ++i) {
		ids.push_back(manager.Connection[i]->ID);
	}
	Check("gone: connection 2 destroyed, 3 passed over", ids == std::vector<int>{1, 3, 4}
		&& SessionClass::Instance.MPlayerCount == 2);
	for (int i = 0; i < manager.NumConnections; ++i) {
		delete manager.Connection[i];
		manager.Connection[i] = nullptr;
	}
	manager.NumConnections = 0;
}

void TestUnreachable()
{
	Fresh();
	auto * const udp = new UDPInterfaceClass();
	WinsockInterfaceClass::Instance = udp;
	OwnerTalkClass::ConnectionListStruct record;
	std::strcpy(record.Name, "bob");
	unsigned char const internet[4] = {10, 0, 0, 3};
	std::memcpy(record.Address, internet, 4);
	record.Port = 0x1003;
	OwnerTalkClass::Instance.Connections.AddItem(&record);
	channel->Script.push_back({Packet(0x2F, "BOB"), Address(3, 0x1003)});
	Game::Service_Global_Channel();
	unsigned expected = 0;
	std::memcpy(&expected, internet, 4);
	Check("unreachable: bob's address and port marked", udp->NextAddressPort == 1
		&& static_cast<unsigned>(udp->Addresses[0]) == expected && static_cast<unsigned short>(udp->Ports[0]) == 0x1003);
	// A LAN game: not marked.
	SessionClass::Instance.GameMode = 3;
	channel->Script.push_back({Packet(0x2F, "bob"), Address(3, 0x1003)});
	Game::Service_Global_Channel();
	Check("unreachable: a LAN game, nothing", udp->NextAddressPort == 1);
	OwnerTalkClass::Instance.Connections.Clear();
	WinsockInterfaceClass::Instance = nullptr;
	delete udp;
}

void TestKeptAndOthers()
{
	SessionClass & session = SessionClass::Instance;
	Fresh();
	std::vector<unsigned char> kept = Packet(0x1C, "ann");
	kept[0x1C6] = 0x5A;
	channel->Script.push_back({kept, Address(2, 0x1001)});
	// Another product: passed over (still a pump after it).
	Step other{Packet(0x1C, "ann"), Address(2, 0x1001)};
	other.Product = 0x1234;
	channel->Script.push_back(other);
	// 0x10 and 0x13: nothing; 0x11, 9 (below the table) and 0x30: the
	// query answer, which takes none of them; 0 (a game query, this
	// computer's handle its network name): answered to ann.
	channel->Script.push_back({Packet(0x10, "ann"), Address(2, 0x1001)});
	channel->Script.push_back({Packet(0x13, "ann"), Address(2, 0x1001)});
	channel->Script.push_back({Packet(0x11, "ann"), Address(2, 0x1001)});
	channel->Script.push_back({Packet(9, "ann"), Address(2, 0x1001)});
	channel->Script.push_back({Packet(0x30, "ann"), Address(2, 0x1001)});
	channel->Script.push_back({Packet(0, "ann"), Address(2, 0x1001)});
	char savedHandle[sizeof session.Handle];
	std::memcpy(savedHandle, session.Handle, sizeof savedHandle);
	std::strcpy(session.Handle, "me");
	session.unknown_23D4 = false;
	Game::Service_Global_Channel();
	std::memcpy(session.Handle, savedHandle, sizeof savedHandle);
	DynamicVectorClass<GlobalPacketType *> & list = session.unknown_vector_8F0;
	Check("kept: one copy of 0x1C", list.Count == 1 && list.Items[0] != &session.GlobalReceivePacket
		&& list.Items[0]->Command == 0x1C && reinterpret_cast<unsigned char const *>(list.Items[0])[0x1C6] == 0x5A);
	Check("others: one answer, to the game query", channel->Sends.size() == 1);
	if (channel->Sends.size() == 1) {
		Sent const & sent = channel->Sends[0];
		bool rest = true;
		for (std::size_t b = 4 + 3; b < sent.Bytes.size(); ++b) { // past "me" and its terminator: zero
			rest = rest && sent.Bytes[b] == 0;
		}
		Check("others: command 1 to ann, this computer's name, no lobby flag, acknowledged", sent.Command == 1
			&& sent.Length == 0x1C7 && sent.Name == "me" && sent.Host == 2 && sent.Ack == 1 && rest);
	}
	Check("others: a pump after each of the eight", Pumps() == 9 && channel->Asks == 9);
	for (int i = 0; i < list.Count; ++i) {
		::operator delete(list.Items[i]);
	}
	list.Clear();
}

void TestRouteOff()
{
	Fresh();
	channel->unknown_C8 = true;
	SessionClass::Instance.GameMode = 3;
	NetQueue::Route_Off_Online();
	Check("route off: not in a LAN game", channel->unknown_C8);
	SessionClass::Instance.GameMode = 4;
	NetQueue::Route_Off_Online();
	Check("route off: in an internet game", !channel->unknown_C8);
}

// A network interface that counts its deletion.
int InterfacesDeleted = 0;
struct CountedInterface : WinsockInterfaceClass
{
	~CountedInterface() override { ++InterfacesDeleted; }
};

void TestFreeNetwork()
{
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(new NodeNameType());
	NetShare::OpenSlot = new NodeNameType();
	Copy(Game::NetworkText, u"me");
	WinsockInterfaceClass::Instance = new CountedInterface();
	Game::FreeNetworkAndPlaceholders();
	Check("free: the placeholders and nodes, the text, the interface", NetShare::OpenSlot == nullptr
		&& NodeNameType::Array.Count == 0 && Game::NetworkText[0] == 0 && WinsockInterfaceClass::Instance == nullptr
		&& InterfacesDeleted == 1);
	Game::FreeNetworkAndPlaceholders();
	Check("free: again, nothing to delete", InterfacesDeleted == 1);
}

} // namespace

int main()
{
	IPXAddressClass::SetProtocol(2);
	static RulesClass rules;
	rules.MessageDelay = 0.5; // 450 ticks
	RulesClass::Instance = &rules;
	static BitFont font;
	Make_Font(font);
	BitFont::Instance = &font;
	// The string table: no labels (texts read "MISSING:...").
	static CSFLabel noLabels[1] = {};
	StringTable::Labels = noLabels;
	StringTable::LabelCount = 0;

	auto * const country = new HouseTypeClass; // left alive
	country->ColorSchemeIndex = 9;
	for (int i = 0; i < 3; ++i) {
		Houses[i] = new HouseClass; // left alive
		Houses[i]->ArrayIndex = i;
		Houses[i]->Type = country;
		Houses[i]->IsHumanPlayer = true;
	}
	HouseClass ** const savedItems = HouseClass::ArrayItems;
	int const savedCount = HouseClass::ArrayCount;
	HouseClass::ArrayItems = Houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = Houses[0];

	channel = new Channel;
	channel->Init();
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.GlobalChannel = channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	static char window = 0;
	void * const savedWindow = Game::hWnd;
	Game::hWnd = &window;
	Platform::PeekWindowMessageHandler = [](Platform::Message *, void *, unsigned, unsigned, unsigned) -> int {
		if (channel->QueueOnSend != 0 && channel->Queue->SendQueued > 0) {
			--channel->Queue->SendQueued;
		}
		return 0;
	};
	TestFirstRun();
	TestProbes();
	TestProbeIn();
	TestChat();
	TestProgress();
	TestBeacons();
	TestStillHere();
	TestGone();
	TestUnreachable();
	TestKeptAndOthers();
	TestRouteOff();
	TestFreeNetwork();

	Platform::PeekWindowMessageHandler = nullptr;
	Game::hWnd = savedWindow;
	manager.GlobalChannel = nullptr;
	manager.IPXStatus = 0;
	manager.Listening = 0;
	delete channel;
	NodeNameType::Array.Clear();
	SessionClass & session = SessionClass::Instance;
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	session.GameMode = 0;
	MessageListClass::Instance.Init(10, 20, 4, 100, 0, 5, 5, 0, 0, 0, 2000);
	HouseClass::ArrayItems = savedItems;
	HouseClass::ArrayCount = savedCount;
	HouseClass::CurrentPlayer = nullptr;
	RulesClass::Instance = nullptr;
	BitFont::Instance = nullptr;
	StringTable::Labels = nullptr;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
