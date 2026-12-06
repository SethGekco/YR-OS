// VERIFIES 0x7947B0
// VERIFIES 0x793BB0
// VERIFIES 0x7930A0
// VERIFIES 0x7937B0
// VERIFIES 0x793930
// VERIFIES 0x793A10
//
// The connection paths' check before an internet game (wave 22w):
// WOL::Verify_Connection_Paths (the keepalives and pair words cleared,
// ChatHeld 0; false without pairs; the ports allocated, SessionClass::
// Allocate_Ports, by its mark; this player's box on the verification
// dialog ticked; each pair either talked to through
// Start_Talking_To with the larger firewall retries or waited for; both
// results 0x0B or false) and WOL::Send_Keepalives (NET_PING to the row of
// each keepalive whose countdown ran out, the countdown restarted at
// 1,200). Start_Talking_To (0x793D20, converted in wave 22u; its own test
// w22u_starttalking) runs for real: the other side's probe queued on the
// global channel, its result preset, its port (for mangled ports) preset
// or sent on a pump; the retries it is given are seen through its tries
// (the other side reporting tries so that only the expected retries end
// at once with one announcement). Expected values by hand from the
// disassembly; Contact_Retries' values (2, 3 with bit 0, 1 more for bit
// 1, 1 for bit 2, 5 for bit 5) by hand from it. Also the helpers around them: Is_Channel_Host,
// Build_Connection_Pairs (bubble sort by Reach_Cost, larger first; the
// node count drives the sort and the pairing), Register_Connection_State
// and Set_Player_Send_Port, by hand from their disassembly. The waits run
// on the real clock: Sleep's handler
// gives the other pair's results, so each wait ends at once. The 960-tick
// time-out itself (15 seconds) is not run.

#include "game/initialvalues.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/postmessage.h"
#include "platform/sleep.h"
#include "platform/window.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w21w_fakes.h"
#include "winsock/firewallhelperclass.h"
#include "wol/gamestart.h"
#include "wol/lists.h"

#include <cstdint>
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

// ---- the network -----------------------------------------------------------

// What the global channel sent: the command, the node (the address's first
// byte, 1 "Me" to 3 "Guest"), the name in the packet, its length and
// whether an acknowledgement was asked.
struct Sent
{
	int Command;
	int Node;
	std::string Name;
	int Length;
	int Ack;

	bool operator==(Sent const &) const = default;
};
std::vector<Sent> Sends;

struct Global : IPXGlobalConnClass
{
	// Room for the other sides' probes (8 received packets).
	Global()
	{
		Queue = new CommBufferClass(4, 8, 0x400, 0x20);
	}
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack, unsigned short, int) override
	{
		GlobalPacketType packet{};
		std::memcpy(&packet, buf, static_cast<std::size_t>(buflen) < sizeof packet ? buflen : sizeof packet);
		Sends.push_back(Sent{packet.Command, address != nullptr ? address->NodeAddress[0] : -1, packet.Name, buflen,
			ack});
		return 1;
	}
};

Global * Channel = nullptr;

NodeNameType Nodes[3]{};
NodeNameType Stranger{}; // a row whose name no node has
unsigned char const Network[4] = {0, 0, 0, 0};
unsigned char const NodeAddresses[3][6] = {{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}};

// Nodes and lobby rows "Me", "Host" and "Guest"; this player is "Me".
void Players()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType::Array.Clear();
	char16_t const * const names[3] = {u"Me", u"Host", u"Guest"};
	for (int i = 0; i < 3; ++i) {
		Nodes[i] = NodeNameType{};
		for (int c = 0;; ++c) {
			Nodes[i].Name[c] = names[i][c];
			if (names[i][c] == 0) {
				break;
			}
		}
		reinterpret_cast<IPXAddressClass *>(Nodes[i].Address)->Set(Network, NodeAddresses[i],
			static_cast<unsigned short>(5000 + i));
		NodeNameType::Array.AddItem(&Nodes[i]);
		session.PlayerRowNodes[i] = &Nodes[i];
		session.PlayerFirewall[i] = 0;
	}
	Stranger = NodeNameType{};
	Stranger.Name[0] = u'X';
	InitialValues::g_b73e40 = "Me";
}

char const * const RowNames[3] = {"Me", "Host", "Guest"};

// The other side's NET_PORT_PROBE (0x29) from row `row`'s node, named as
// the row, queued on the global channel: the 0x10-byte header (the
// product id at +0x0E) and the packet.
void Probe(int row)
{
	unsigned char buffer[0x10 + sizeof(GlobalPacketType)] = {};
	unsigned short const product = 0xAA04;
	std::memcpy(buffer + 0x0E, &product, 2);
	GlobalPacketType packet{};
	packet.Command = 0x29;
	std::strcpy(packet.Name, RowNames[row]);
	std::memcpy(buffer + 0x10, &packet, sizeof packet);
	IPXAddressClass const address = *reinterpret_cast<IPXAddressClass *>(Nodes[row].Address);
	Channel->Queue->Queue_Receive(buffer, sizeof buffer, &address, sizeof address);
}

// ---- windows ---------------------------------------------------------------

char Verify = 0;    // the verification dialog (0x130)
char Boxes[8] = {}; // its check boxes

void * Item(void * dialog, int id)
{
	if (dialog == &Verify) {
		for (int i = 0; i < 8; ++i) {
			if (WOL::NodeCheckIds[i] == id) {
				return &Boxes[i];
			}
		}
	}
	return nullptr;
}

struct Message
{
	void * Window;
	unsigned Id;
	std::uintptr_t WParam;
	std::intptr_t LParam;

	bool operator==(Message const &) const = default;
};
std::vector<Message> SentMessages;
std::vector<Message> PostedMessages;

// ---- the other sides -------------------------------------------------------

// The chat object: the public options sent (W21w::Chat) and the test's
// function run on each pump (with its count).
struct TalkChat : W21w::Chat
{
	std::function<void(int)> OnPump;
	long OPENYR_SYSTEM_CALL PumpMessages() override
	{
		++Pumps;
		if (OnPump) {
			OnPump(Pumps);
		}
		return 0;
	}
};
TalkChat * Talker = nullptr;

// Sleep's calls, and the test's function run on each (with its count).
int Sleeps = 0;
std::function<void(int)> Sleeper;

void Reset(int pairs)
{
	SessionClass & session = SessionClass::Instance;
	Players(); // the nodes' addresses again (a talk sets their ports)
	session.unknown_2E14 = pairs;
	std::memset(session.unknown_2C14, 0, sizeof(session.unknown_2C14));
	std::memset(session.SendPorts, 0, sizeof(session.SendPorts));
	Channel->Queue->Init();
	Talker->PublicOptions.clear();
	Talker->Pumps = 0;
	Talker->OnPump = nullptr;
	FirewallHelperClass::Instance.Behavior = 0;
	session.unknown_3018 = false; // Allocate_Ports' mark
	std::memset(session.Ports, 0, sizeof(session.Ports));
	Sleeps = 0;
	Sleeper = [](int) {};
	Sends.clear();
	SentMessages.clear();
	PostedMessages.clear();
	WOL::Keepalive_Count() = 0;
}

// The pair `pair` set to rows `first` and `second`.
void Pair(int pair, int first, int second)
{
	SessionClass::Instance.unknown_2A14[pair * 2] = first;
	SessionClass::Instance.unknown_2A14[pair * 2 + 1] = second;
}

// The talk to row `row` that connects: its probe queued, its result (in
// `slot`) 0x0B, the port it sent (used when ports are mangled) 0x5000 and
// the row.
void Connect(int row, int slot)
{
	Probe(row);
	SessionClass::Instance.unknown_2C14[slot] = 0x0B;
	SessionClass::Instance.SendPorts[row] = static_cast<unsigned short>(0x5000 + row);
}

// The retries Verify_Connection_Paths gives Start_Talking_To for the pair
// set up (one pair, this player in it), seen through its tries (no probe
// arrives): the other side reports at once its try `retries` (result
// retries + 1), so this side, on from the try before, announces its last
// ("Z1", '1' + retries and the other's name); once that is announced the
// other side reports one try more and this side, at its last, gives up.
// The announcements, and "connected" if the check answered true. Fewer
// retries announce nothing, more another try (each after a countdown).
// `retries` at most 8 (results up to 10 are tries). The other side sends a
// new port each pump (for the mangled ports' wait).
std::vector<std::string> Tries(int first, int second, int retries)
{
	SessionClass & session = SessionClass::Instance;
	int const other = first == 0 ? second : first;
	int const slot = first == 0 ? 1 : 0;
	session.unknown_2C14[slot] = retries + 1;
	Talker->OnPump = [&session, other, slot, retries](int pumps) {
		session.SendPorts[other] = static_cast<unsigned short>(0x5000 + pumps);
		if (!Talker->PublicOptions.empty()) {
			session.unknown_2C14[slot] = retries + 2;
		}
	};
	bool const ok = WOL::Verify_Connection_Paths();
	Talker->OnPump = nullptr;
	std::vector<std::string> said = Talker->PublicOptions;
	if (ok) {
		said.emplace_back("connected");
	}
	return said;
}

// ---- tests -----------------------------------------------------------------

void TestNoPairs()
{
	Reset(0);
	WOL::Keepalive_Count() = 3;
	WOL::Session_Pair_Words()[0] = 4;
	WOL::Session_Pair_Words()[7] = 9;
	WOL::ChatHeld = 1;
	bool const ok = WOL::Verify_Connection_Paths();
	Check("no pairs: false", !ok);
	Check("no pairs: keepalives and pair words cleared, ChatHeld 0", WOL::Keepalive_Count() == 0
		&& WOL::Session_Pair_Words()[0] == 0 && WOL::Session_Pair_Words()[7] == 0 && WOL::ChatHeld == 0);
	Check("no pairs: no ports, no talk", !SessionClass::Instance.unknown_3018 && Talker->PublicOptions.empty()
		&& Sends.empty() && Talker->Pumps == 0);
}

void TestOwnPairs()
{
	SessionClass & session = SessionClass::Instance;
	// Pair 0: this player first (its result slot 0 marked, the host's slot
	// 1 the other side's); pair 1: this player second. Each other side's
	// probe queued, its result connected. The host's firewall (bit 5, not
	// bit 0) has its ports mangled: its port the one it sent, this
	// player's (1234, no firewall behavior) recorded as told it.
	Reset(2);
	Pair(0, 0, 1);
	Pair(1, 2, 0);
	session.PlayerFirewall[0] = 0x01; // 3 retries
	session.PlayerFirewall[1] = 0x20; // 7
	session.PlayerFirewall[2] = 0x07; // 5
	Connect(1, 1);
	Connect(2, 2);
	bool const ok = WOL::Verify_Connection_Paths();
	Check("own pairs: true", ok);
	// The ports allocated (SessionClass::Allocate_Ports): its mark set, each
	// node's port word (the zero network number, protocol 1) 1234; then the
	// host's the port it sent.
	Check("own pairs: the ports allocated", session.unknown_3018 && session.Ports[0] == 0x4D2
		&& session.Ports[1] == 0x5001 && session.Ports[2] == 0x4D2 && session.SendPorts[2] == 0x4D2);
	Check("own pairs: a probe to each other side, in pair order",
		Sends == std::vector<Sent>{{0x29, 2, "Me", 0x2F, 0}, {0x29, 3, "Me", 0x2F, 0}});
	Check("own pairs: each probe answered", Talker->PublicOptions == std::vector<std::string>{"Z1;Host", "Z1;Guest"});
	Check("own pairs: keepalives to both, the port told kept", WOL::Keepalive_Count() == 2
		&& WOL::Keepalive_Rows()[0] == 1 && WOL::Keepalive_Rows()[1] == 2 && WOL::Session_Pair_Words()[1] == 0x4D2
		&& WOL::Session_Pair_Words()[2] == 0);
	Check("own pairs: all four results connected", session.unknown_2C14[0] == 0x0B && session.unknown_2C14[1] == 0x0B
		&& session.unknown_2C14[2] == 0x0B && session.unknown_2C14[3] == 0x0B);
	Check("own pairs: nothing waited for", Sleeps == 0);

	// The retries: the larger firewall's (the second's on a tie).
	Reset(1);
	Pair(0, 0, 1);
	session.PlayerFirewall[0] = 0x01; // 3
	session.PlayerFirewall[1] = 0x20; // 7 (its ports mangled)
	Check("own pairs: the host's retries, 7", Tries(0, 1, 7) == std::vector<std::string>{"Z18Host"});
	Reset(1);
	Pair(0, 2, 0);
	session.PlayerFirewall[0] = 0x01; // 3
	session.PlayerFirewall[2] = 0x07; // 5
	Check("own pairs: the guest's retries, 5", Tries(2, 0, 5) == std::vector<std::string>{"Z16Guest"});
	// The first player's firewall the larger: its retries.
	Reset(1);
	Pair(0, 0, 1);
	session.PlayerFirewall[0] = 0x24; // 2 + 1 + 5 = 8
	session.PlayerFirewall[1] = 0x00; // 2
	Check("own pairs: the first's retries, 8", Tries(0, 1, 8) == std::vector<std::string>{"Z19Host"});
	session.PlayerFirewall[0] = 0;
	session.PlayerFirewall[1] = 0;
	session.PlayerFirewall[2] = 0;
}

void TestOwnFailures()
{
	SessionClass & session = SessionClass::Instance;
	// The talk fails (no node of the host row's name: "Z10" at once):
	// false, the next pair not reached.
	Reset(2);
	Pair(0, 0, 1);
	Pair(1, 0, 2);
	session.PlayerRowNodes[1] = &Stranger;
	// "Host" is then in no row: the search for its row goes on to rows 3
	// to 7, here holding a node without a name (as the lobby's open slots
	// do); an empty row's null name goes to _stricmp in the executable
	// (FIX AllocatePortsEmptyRow).
	NodeNameType unnamed{};
	for (int row = 3; row < 8; ++row) {
		session.PlayerRowNodes[row] = &unnamed;
	}
	Check("talk fails: false", !WOL::Verify_Connection_Paths());
	Check("talk fails: one talk, own result marked", Talker->PublicOptions == std::vector<std::string>{"Z10"}
		&& Sends.empty() && session.unknown_2C14[0] == 0x0B && session.unknown_2C14[2] == 0);
	for (int row = 3; row < 8; ++row) {
		session.PlayerRowNodes[row] = nullptr;
	}
	session.PlayerRowNodes[1] = &Nodes[1];

	// The talk answers true but the other side is not connected: its probe
	// got through, then it reports tries past this side's two retries
	// (result 3 at once: this side on to try 2, "Z13Host"; then 4), so this
	// side gives up with the probe got.
	Reset(1);
	Pair(0, 0, 1);
	Probe(1);
	session.unknown_2C14[1] = 3;
	Talker->OnPump = [&session](int) {
		if (Talker->PublicOptions.size() == 2) {
			session.unknown_2C14[1] = 4;
		}
	};
	Check("other side not connected: false", !WOL::Verify_Connection_Paths()
		&& Talker->PublicOptions == std::vector<std::string>{"Z1;Host", "Z13Host"} && Sends.size() == 2
		&& session.unknown_2C14[0] == 0x0B && session.unknown_2C14[1] == 4);
	// This player second; the host's probe got through but it reports a try
	// (5: try 4) past this side's retries: the talk true at once.
	Reset(1);
	Pair(0, 1, 0);
	Probe(1);
	session.unknown_2C14[0] = 5; // a try, not connected
	Check("this player second, the first not connected: false", !WOL::Verify_Connection_Paths()
		&& Talker->PublicOptions == std::vector<std::string>{"Z1;Host"} && session.unknown_2C14[1] == 0x0B
		&& session.unknown_2C14[0] == 5);

	// The nickname compared without case.
	Reset(1);
	Pair(0, 0, 1);
	InitialValues::g_b73e40 = "ME";
	Connect(1, 1);
	Check("nickname without case: talked", WOL::Verify_Connection_Paths()
		&& Sends == std::vector<Sent>{{0x29, 2, "ME", 0x2F, 0}});
	InitialValues::g_b73e40 = "Me";
}

void TestOtherPair()
{
	SessionClass & session = SessionClass::Instance;
	// The host and the guest: waited for, both at their first try (1). The
	// first round reports a later try (3: try 2), the second both
	// connected; a keepalive is due in each round once the first has set
	// one up.
	Reset(1);
	Pair(0, 1, 2);
	session.unknown_2C14[0] = 1;
	session.unknown_2C14[1] = 1;
	Sleeper = [&session](int count) {
		if (count == 1) {
			session.unknown_2C14[0] = 3;
			WOL::Keepalive_Count() = 1;
			WOL::Keepalive_Rows()[0] = 1;
			session.unknown_2F8C[0].StartTime = -1;
			session.unknown_2F8C[0].TimeLeft = 0;
		} else if (count == 2) {
			session.unknown_2C14[0] = 0x0B;
			session.unknown_2C14[1] = 0x0B;
			session.unknown_2F8C[0].StartTime = -1;
			session.unknown_2F8C[0].TimeLeft = 0;
		}
	};
	bool const ok = WOL::Verify_Connection_Paths();
	Check("other pair: true after two rounds", ok && Sleeps == 2 && Talker->PublicOptions.empty());
	Check("other pair: a keepalive to the host each round",
		Sends == std::vector<Sent>{{0x0D, 2, "Me", 0x2F, 0}, {0x0D, 2, "Me", 0x2F, 0}});

	// 0 ends the wait as 0x0B does, but 0 is not connected: a pair whose
	// results are still both 0 is not waited for past the first round.
	Reset(1);
	Pair(0, 1, 2);
	Check("other pair: both 0 from the start, false after one round", !WOL::Verify_Connection_Paths() && Sleeps == 1);
	Reset(1);
	Pair(0, 1, 2);
	session.unknown_2C14[0] = 1;
	session.unknown_2C14[1] = 1;
	Sleeper = [&session](int count) {
		if (count == 1) {
			session.unknown_2C14[0] = 0;
			session.unknown_2C14[1] = 0x0B;
		}
	};
	Check("other pair: 0 ends the wait, then false", !WOL::Verify_Connection_Paths() && Sleeps == 1);
	Reset(1);
	Pair(0, 1, 2);
	session.unknown_2C14[0] = 1;
	session.unknown_2C14[1] = 1;
	Sleeper = [&session](int count) {
		if (count == 3) {
			session.unknown_2C14[0] = 0x0B;
			session.unknown_2C14[1] = 0;
		}
	};
	Check("other pair: the second 0, false after three rounds", !WOL::Verify_Connection_Paths() && Sleeps == 3);
	WOL::Keepalive_Count() = 0;
}

void TestDialog()
{
	SessionClass & session = SessionClass::Instance;
	UI::DialogStack[0] = UI::DialogStackEntry{&Verify, 0x130};
	UI::DialogCount = 1;
	Reset(1);
	Pair(0, 0, 1);
	Connect(1, 1);
	WOL::NodeConnected[0] = 0;
	WOL::NodeConnected[1] = 0;
	Check("dialog: true", WOL::Verify_Connection_Paths());
	// The host's box ticked by the talk once its probe got through.
	Check("dialog: own box ticked, then the host's, the dialog repainted each time", WOL::NodeConnected[0] == 1
		&& WOL::NodeConnected[1] == 1
		&& SentMessages == std::vector<Message>{{&Boxes[0], 0xF1, 1, 0}, {&Boxes[1], 0xF1, 1, 0}}
		&& PostedMessages == std::vector<Message>{{&Verify, 0x0F, 0, 0}, {&Verify, 0x0F, 0, 0}});
	// Without pairs the dialog is left alone.
	Reset(0);
	WOL::NodeConnected[0] = 0;
	Check("dialog: no pairs, untouched", !WOL::Verify_Connection_Paths() && WOL::NodeConnected[0] == 0
		&& SentMessages.empty() && PostedMessages.empty());
	UI::DialogCount = 0;
	(void)session;
}

void TestKeepalives()
{
	SessionClass & session = SessionClass::Instance;
	Sends.clear();
	WOL::Keepalive_Count() = 3;
	WOL::Keepalive_Rows()[0] = 1;
	WOL::Keepalive_Rows()[1] = 2;
	WOL::Keepalive_Rows()[2] = 2;
	int const now = static_cast<int>(SystemTimer::GetTime());
	session.unknown_2F8C[0].StartTime = now - 100; // ran out
	session.unknown_2F8C[0].TimeLeft = 10;
	session.unknown_2F8C[1].StartTime = now; // running
	session.unknown_2F8C[1].TimeLeft = 100000;
	session.unknown_2F8C[2].StartTime = -1; // never started, nothing left
	session.unknown_2F8C[2].TimeLeft = 0;
	WOL::Send_Keepalives();
	Check("keepalives: the two due sent", Sends == std::vector<Sent>{{0x0D, 2, "Me", 0x2F, 0}, {0x0D, 3, "Me", 0x2F, 0}});
	int const after = static_cast<int>(SystemTimer::GetTime());
	Check("keepalives: the due ones restarted at 1,200", session.unknown_2F8C[0].TimeLeft == 0x4B0
		&& session.unknown_2F8C[0].StartTime >= now && session.unknown_2F8C[0].StartTime <= after
		&& session.unknown_2F8C[2].TimeLeft == 0x4B0 && session.unknown_2F8C[2].StartTime >= now);
	Check("keepalives: the running one left", session.unknown_2F8C[1].StartTime == now
		&& session.unknown_2F8C[1].TimeLeft == 100000);
	// None: nothing.
	Sends.clear();
	WOL::Keepalive_Count() = 0;
	session.unknown_2F8C[0].StartTime = -1;
	session.unknown_2F8C[0].TimeLeft = 0;
	WOL::Send_Keepalives();
	Check("keepalives: none, nothing sent", Sends.empty());
	for (int i = 0; i < 3; ++i) {
		session.unknown_2F8C[i].StartTime = -1;
		session.unknown_2F8C[i].TimeLeft = 0;
	}
}

NodeNameType Name3{};

// Rows 3 to 7 hold a node without a name (as the lobby's open slots do).
NodeNameType Open{};

void OpenRows()
{
	for (int row = 3; row < 8; ++row) {
		SessionClass::Instance.PlayerRowNodes[row] = &Open;
	}
}

void ClearRows()
{
	for (int row = 3; row < 8; ++row) {
		SessionClass::Instance.PlayerRowNodes[row] = nullptr;
	}
}

void TestChannelHost()
{
	WOL::Users.Clear();
	WOL::Users.Insert(W21w::User("Guest"), 0);
	WOL::Users.Insert(W21w::User("Me", 1u), 1);
	Check("host: this player flagged", WOL::Is_Channel_Host()
		&& std::strcmp(WOL::FlaggedUser.name, "Me") == 0);
	InitialValues::g_b73e40 = "mE";
	Check("host: without case", WOL::Is_Channel_Host());
	InitialValues::g_b73e40 = "Me";
	WOL::Users.Clear();
	WOL::Users.Insert(W21w::User("Me"), 0);
	WOL::Users.Insert(W21w::User("Host", 1u), 1);
	Check("host: another flagged", !WOL::Is_Channel_Host());
	WOL::Users.Clear();
	WOL::Users.Insert(W21w::User("Me"), 0);
	Check("host: none flagged, the last user left copied", !WOL::Is_Channel_Host()
		&& std::strcmp(WOL::FlaggedUser.name, "Me") == 0);
	WOL::Users.Clear();
	Check("host: no users", !WOL::Is_Channel_Host());
}

void TestBuildPairs()
{
	SessionClass & session = SessionClass::Instance;
	ClearRows();
	int pairs[16];
	// Three players, costs 0, 10 and 3: order 1, 2, 0; pairs 1&2, 1&0, 2&0.
	std::memset(pairs, 0x55, sizeof(pairs));
	session.PlayerFirewall[0] = 0x00;
	session.PlayerFirewall[1] = 0x08;
	session.PlayerFirewall[2] = 0x04;
	int count = WOL::Build_Connection_Pairs(pairs);
	Check("pairs: three, larger cost first", count == 3 && pairs[0] == 1 && pairs[1] == 2 && pairs[2] == 1
		&& pairs[3] == 0 && pairs[4] == 2 && pairs[5] == 0 && pairs[6] == 0x55555555);
	// Equal costs keep row order.
	session.PlayerFirewall[1] = 0x00;
	session.PlayerFirewall[2] = 0x00;
	count = WOL::Build_Connection_Pairs(pairs);
	Check("pairs: equal costs in row order", count == 3 && pairs[0] == 0 && pairs[1] == 1 && pairs[2] == 0
		&& pairs[3] == 2 && pairs[4] == 1 && pairs[5] == 2);
	// Row 2 not a player while the node count stays 3: the zeroed word
	// takes its place as row 0.
	session.PlayerRowNodes[2] = nullptr;
	session.PlayerFirewall[1] = 0x08;
	count = WOL::Build_Connection_Pairs(pairs);
	Check("pairs: fewer players than nodes, row 0 again", count == 3 && pairs[0] == 1 && pairs[1] == 0
		&& pairs[2] == 1 && pairs[3] == 0 && pairs[4] == 0 && pairs[5] == 0);
	// A player in row 4 with two nodes.
	session.PlayerRowNodes[1] = nullptr;
	session.PlayerRowNodes[4] = &Nodes[1];
	session.PlayerFirewall[4] = 0x02;
	NodeNameType::Array.Count = 2;
	count = WOL::Build_Connection_Pairs(pairs);
	Check("pairs: rows 4 and 0", count == 1 && pairs[0] == 4 && pairs[1] == 0);
	NodeNameType::Array.Count = 0;
	Check("pairs: no nodes, none", WOL::Build_Connection_Pairs(pairs) == 0);
	NodeNameType::Array.Count = 3;
	session.PlayerRowNodes[4] = nullptr;
	session.PlayerFirewall[4] = 0;
	session.PlayerFirewall[1] = 0;
	session.PlayerRowNodes[1] = &Nodes[1];
	session.PlayerRowNodes[2] = &Nodes[2];
}

void TestRegisterState()
{
	SessionClass & session = SessionClass::Instance;
	OpenRows();
	Reset(2);
	Pair(0, 0, 1);
	Pair(1, 2, 0);
	WOL::Register_Connection_State("Me", "Host", 5);
	Check("state: from the first row, the first result", session.unknown_2C14[0] == 5 && session.unknown_2C14[1] == 0);
	WOL::Register_Connection_State("Host", "Me", 6);
	Check("state: from the second row, the second result", session.unknown_2C14[0] == 5 && session.unknown_2C14[1] == 6);
	WOL::Register_Connection_State("GUEST", "me", 7);
	Check("state: without case, the second pair", session.unknown_2C14[2] == 7 && session.unknown_2C14[3] == 0);
	WOL::Register_Connection_State("Me", "Nobody", 8);
	WOL::Register_Connection_State("Me", "Me", 8);
	Check("state: no pair, nothing", session.unknown_2C14[0] == 5 && session.unknown_2C14[1] == 6
		&& session.unknown_2C14[2] == 7 && session.unknown_2C14[3] == 0);
	// The last row of a name: "Host" in row 3 too, so no pair matches.
	Name3 = Nodes[1];
	session.PlayerRowNodes[3] = &Name3;
	WOL::Register_Connection_State("Me", "Host", 9);
	Check("state: the last row of the name", session.unknown_2C14[0] == 5);
	ClearRows();
}

void TestSendPort()
{
	SessionClass & session = SessionClass::Instance;
	OpenRows();
	std::memset(session.SendPorts, 0, sizeof(session.SendPorts));
	WOL::Set_Player_Send_Port("host", 0x1234);
	Check("port: row 1's word", WOL::Row_Send_Port(1) == 0x1234 && session.SendPorts[0] == 0
		&& session.SendPorts[1] == 0x1234 && session.SendPorts[2] == 0 && session.SendPorts[3] == 0);
	WOL::Set_Player_Send_Port("Nobody", 0x4321);
	bool others = session.SendPorts[0] == 0 && session.SendPorts[1] == 0x1234;
	for (int row = 2; row < 8; ++row) {
		others = others && session.SendPorts[row] == 0;
	}
	Check("port: unknown name, nothing", others);
	// The first row of a name.
	Name3 = Nodes[2];
	session.PlayerRowNodes[3] = &Name3;
	WOL::Set_Player_Send_Port("Guest", 0xBEEF);
	Check("port: the first row of the name", WOL::Row_Send_Port(2) == 0xBEEF && WOL::Row_Send_Port(3) == 0);
	std::memset(session.SendPorts, 0, sizeof(session.SendPorts));
	ClearRows();
}

} // namespace

int main()
{
	Platform::SleepHandler = [](unsigned milliseconds) {
		if (milliseconds == 5) {
			++Sleeps;
			Sleeper(Sleeps);
		}
	};
	Platform::DialogItemHandler = &Item;
	Platform::SendMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam,
		std::intptr_t lParam) -> std::intptr_t {
		SentMessages.push_back(Message{window, message, wParam, lParam});
		return 0;
	};
	Platform::PostMessageHandler = [](void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) {
		PostedMessages.push_back(Message{window, message, wParam, lParam});
		return 1;
	};
	WOL::PumpHeld = true;
	Global global;
	Channel = &global;
	TalkChat chat;
	Talker = &chat;
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	ipx.GlobalChannel = &global;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	UI::DialogCount = 0;
	Players();

	TestNoPairs();
	TestOwnPairs();
	TestOwnFailures();
	TestOtherPair();
	TestDialog();
	TestKeepalives();
	TestChannelHost();
	TestBuildPairs();
	TestRegisterState();
	TestSendPort();

	ipx.GlobalChannel = nullptr;
	Channel = nullptr;
	Talker = nullptr;
	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	WOL::PumpHeld = false;
	Platform::SleepHandler = nullptr;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::PostMessageHandler = nullptr;
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < 8; ++i) {
		session.PlayerRowNodes[i] = nullptr;
		session.PlayerFirewall[i] = 0;
	}
	session.unknown_2E14 = 0;
	NodeNameType::Array.Clear();
	InitialValues::g_b73e40 = Wstring();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
