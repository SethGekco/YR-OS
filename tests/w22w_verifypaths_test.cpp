// VERIFIES 0x7947B0
// VERIFIES 0x793BB0
// VERIFIES 0x7930A0
// VERIFIES 0x7937B0
// VERIFIES 0x793930
// VERIFIES 0x793A10
//
// The connection paths' check before an internet game (wave 22w):
// WOL::Verify_Connection_Paths (the keepalives and pair words cleared,
// ChatHeld 0; false without pairs; the ports seam; this player's box on
// the verification dialog ticked; each pair either talked to through
// Start_Talking_To with the larger firewall retries or waited for; both
// results 0x0B or false) and WOL::Send_Keepalives (NET_PING to the row of
// each keepalive whose countdown ran out, the countdown restarted at
// 1,200). Expected values by hand from the disassembly; Contact_Retries'
// values (2, 1 more for bit 0, 1 for bit 1, 1 for bit 2, 5 for bit 5) by
// hand from its comment. Also the helpers around them: Is_Channel_Host,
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
#include "runtime/pending.h"
#include "runtime/systemtimer.h"
#include "runtime/timer.h"
#include "session/globalpackettype.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "session/wol.h"
#include "ui/ui.h"
#include "w21w_fakes.h"
#include "wol/gamestart.h"
#include "wol/lists.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <tuple>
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
	Global()
	{
		Queue = new CommBufferClass();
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

NodeNameType Nodes[3]{};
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
	InitialValues::g_b73e40 = "Me";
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

// ---- seams -----------------------------------------------------------------

// Start_Talking_To's calls (other row, result slot, retries), and what it
// does: the test's function, which answers.
using Talk = std::tuple<int, int, int>;
std::vector<Talk> Talks;
std::function<bool(int, int)> Talker;
int PortsAllocated = 0;

// Sleep's calls, and the test's function run on each (with its count).
int Sleeps = 0;
std::function<void(int)> Sleeper;

void Reset(int pairs)
{
	SessionClass & session = SessionClass::Instance;
	session.unknown_2E14 = pairs;
	std::memset(session.unknown_2C14, 0, sizeof(session.unknown_2C14));
	Talks.clear();
	Talker = [](int, int) { return true; };
	PortsAllocated = 0;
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

// The talk that connects: the other side's result 0x0B.
bool Connect(int, int slot)
{
	SessionClass::Instance.unknown_2C14[slot] = 0x0B;
	return true;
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
	Check("no pairs: no ports, no talk", PortsAllocated == 0 && Talks.empty());
}

void TestOwnPairs()
{
	SessionClass & session = SessionClass::Instance;
	// Pair 0: this player first (its result slot 0 marked, the host's slot
	// 1 to be filled by the talk); pair 1: this player second.
	Reset(2);
	Pair(0, 0, 1);
	Pair(1, 2, 0);
	session.PlayerFirewall[0] = 0x01; // 3 retries
	session.PlayerFirewall[1] = 0x20; // 7
	session.PlayerFirewall[2] = 0x07; // 5
	Talker = &Connect;
	bool const ok = WOL::Verify_Connection_Paths();
	Check("own pairs: true", ok);
	Check("own pairs: the ports allocated once", PortsAllocated == 1);
	Check("own pairs: talks (other row, the other side's slot, the larger retries)",
		Talks == std::vector<Talk>{{1, 1, 7}, {2, 2, 5}});
	Check("own pairs: all four results connected", session.unknown_2C14[0] == 0x0B && session.unknown_2C14[1] == 0x0B
		&& session.unknown_2C14[2] == 0x0B && session.unknown_2C14[3] == 0x0B);
	Check("own pairs: nothing waited for", Sleeps == 0);

	// The first player's firewall the larger: its retries.
	Reset(1);
	Pair(0, 0, 1);
	session.PlayerFirewall[0] = 0x27; // 2 + 1 + 1 + 1 + 5 = 10
	session.PlayerFirewall[1] = 0x00; // 2
	Talker = &Connect;
	Check("own pairs: the first's retries", WOL::Verify_Connection_Paths() && Talks == std::vector<Talk>{{1, 1, 10}});
	session.PlayerFirewall[0] = 0;
	session.PlayerFirewall[1] = 0;
	session.PlayerFirewall[2] = 0;
}

void TestOwnFailures()
{
	SessionClass & session = SessionClass::Instance;
	// The talk fails: false, the next pair not reached.
	Reset(2);
	Pair(0, 0, 1);
	Pair(1, 0, 2);
	Talker = [](int, int) { return false; };
	Check("talk fails: false", !WOL::Verify_Connection_Paths());
	Check("talk fails: one talk, own result marked", Talks == std::vector<Talk>{{1, 1, 2}}
		&& session.unknown_2C14[0] == 0x0B && session.unknown_2C14[2] == 0);

	// The talk answers true but the other side is not connected.
	Reset(1);
	Pair(0, 0, 1);
	Check("other side not connected: false", !WOL::Verify_Connection_Paths() && Talks.size() == 1
		&& session.unknown_2C14[0] == 0x0B && session.unknown_2C14[1] == 0);
	Reset(1);
	Pair(0, 1, 0);
	session.unknown_2C14[0] = 5; // a try, not connected
	Check("this player second, the first not connected: false", !WOL::Verify_Connection_Paths()
		&& Talks == std::vector<Talk>{{1, 0, 2}} && session.unknown_2C14[1] == 0x0B && session.unknown_2C14[0] == 5);

	// The nickname compared without case.
	Reset(1);
	Pair(0, 0, 1);
	InitialValues::g_b73e40 = "ME";
	Talker = &Connect;
	Check("nickname without case: talked", WOL::Verify_Connection_Paths() && Talks.size() == 1);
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
	Check("other pair: true after two rounds", ok && Sleeps == 2 && Talks.empty());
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
	Talker = &Connect;
	WOL::NodeConnected[0] = 0;
	Check("dialog: true", WOL::Verify_Connection_Paths());
	Check("dialog: own box ticked, the dialog repainted", WOL::NodeConnected[0] == 1
		&& SentMessages == std::vector<Message>{{&Boxes[0], 0xF1, 1, 0}}
		&& PostedMessages == std::vector<Message>{{&Verify, 0x0F, 0, 0}});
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
	std::memset(session.unknown_2E18, 0, sizeof(session.unknown_2E18));
	WOL::Set_Player_Send_Port("host", 0x1234);
	Check("port: row 1's word", WOL::Row_Send_Port(1) == 0x1234 && session.unknown_2E18[0] == 0x12340000
		&& session.unknown_2E18[1] == 0);
	WOL::Set_Player_Send_Port("Nobody", 0x4321);
	Check("port: unknown name, nothing", session.unknown_2E18[0] == 0x12340000 && session.unknown_2E18[1] == 0
		&& session.unknown_2E18[2] == 0 && session.unknown_2E18[3] == 0);
	// The first row of a name.
	Name3 = Nodes[2];
	session.PlayerRowNodes[3] = &Name3;
	WOL::Set_Player_Send_Port("Guest", 0xBEEF);
	Check("port: the first row of the name", WOL::Row_Send_Port(2) == 0xBEEF && WOL::Row_Send_Port(3) == 0);
	std::memset(session.unknown_2E18, 0, sizeof(session.unknown_2E18));
	ClearRows();
}

} // namespace

int main()
{
	Pending::Handler ports(0x69BD60, [](SessionClass * self) {
		if (self == &SessionClass::Instance) {
			++PortsAllocated;
		}
	});
	Pending::Handler talk(0x793D20, [](int other, int slot, int retries) -> bool {
		Talks.emplace_back(other, slot, retries);
		return Talker(other, slot);
	});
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
