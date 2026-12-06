// VERIFIES 0x793D20
// WOL::Start_Talking_To (wave 22u), the connection to one other player
// before an internet game: the row's node looked up (none: "Z10" and
// false); port mangling off behind the same NAT or with plain firewalls
// (the send port then the node's port), on otherwise (an earlier
// connection's port to the same address told privately as "Z4<port>",
// the other side's port awaited); then NET_PORT_PROBE sent and the other
// side's probe looked for among the global messages (pings and other
// senders marked read and passed over, other products left), "Z1;<name>"
// sent, the verification box ticked, a keepalive and the pair word set up;
// true once the other side's result is 0x0B. A later try reported by the
// other side moves this side's try on: "trying >= retries" ends it, or
// "Z1<'1' + try><name>" announces the next round. Every case here ends
// without a countdown running out (the clock is the real one). Expected
// values by hand from the disassembly.
#include "game/initialvalues.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/postmessage.h"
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
#include <utility>
#include <vector>

namespace
{

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// What the global channel sent: command, node (the address's first
// byte), name, length, acknowledgement.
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
	Global() { Queue = new CommBufferClass(4, 8, 0x400, 0x20); }
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack, unsigned short, int) override
	{
		GlobalPacketType packet{};
		std::memcpy(&packet, buf, static_cast<std::size_t>(buflen) < sizeof packet ? buflen : sizeof packet);
		Sends.push_back(Sent{packet.Command, address != nullptr ? address->NodeAddress[0] : -1, packet.Name, buflen,
			ack});
		return 1;
	}
};

// The chat object: the public options (W21w::Chat), the private ones by
// user, and a function run on each pump with its count.
struct TalkChat : W21w::Chat
{
	std::vector<std::pair<std::string, std::string>> Privates;
	std::function<void(int)> OnPump;
	long OPENYR_SYSTEM_CALL RequestPrivateGameOptions(WOL::TUser * user, char * options) override
	{
		Privates.emplace_back(user->name, options);
		return 0;
	}
	long OPENYR_SYSTEM_CALL PumpMessages() override
	{
		++Pumps;
		if (OnPump) {
			OnPump(Pumps);
		}
		return 0;
	}
};

NodeNameType Nodes[3]{};
NodeNameType Stranger{}; // a row whose name no node has
NodeNameType Twin{};     // a row at the host's address
unsigned char const Network[4] = {0, 0, 0, 0};
unsigned char const NodeAddresses[3][6] = {{1, 1, 1, 1, 1, 1}, {2, 2, 2, 2, 2, 2}, {3, 3, 3, 3, 3, 3}};

void Name(NodeNameType & node, char16_t const * name)
{
	for (int c = 0;; ++c) {
		node.Name[c] = name[c];
		if (name[c] == 0) {
			break;
		}
	}
}

IPXAddressClass & Address(NodeNameType & node)
{
	return *reinterpret_cast<IPXAddressClass *>(node.Address);
}

// Nodes and rows "Me", "Host" and "Guest" (this player "Me"), each node's
// port 1300 + its index; nothing else set.
void Players()
{
	SessionClass & session = SessionClass::Instance;
	NodeNameType::Array.Clear();
	char16_t const * const names[3] = {u"Me", u"Host", u"Guest"};
	for (int i = 0; i < 3; ++i) {
		Nodes[i] = NodeNameType{};
		Name(Nodes[i], names[i]);
		Address(Nodes[i]).Set(Network, NodeAddresses[i], static_cast<unsigned short>(5000 + i));
		NodeNameType::Array.AddItem(&Nodes[i]);
		session.PlayerRowNodes[i] = &Nodes[i];
		session.PlayerFirewall[i] = 0;
		session.Ports[i] = static_cast<unsigned short>(1300 + i);
	}
	Stranger = NodeNameType{};
	Name(Stranger, u"Nobody");
	Twin = NodeNameType{};
	Name(Twin, u"Twin");
	Address(Twin).Set(Network, NodeAddresses[1], 6000);
	for (int row = 3; row < 8; ++row) {
		session.PlayerRowNodes[row] = nullptr;
	}
	std::memset(session.SendPorts, 0, sizeof(session.SendPorts));
	std::memset(session.SameNatNames, 0, sizeof(session.SameNatNames));
	std::memset(session.unknown_2C14, 0, sizeof(session.unknown_2C14));
	std::memset(WOL::Session_Pair_Words(), 0, 8 * sizeof(int));
	WOL::Keepalive_Count() = 0;
	for (CDTimerClass & timer : session.unknown_2F8C) {
		timer.StartTime = -1;
		timer.TimeLeft = 0;
	}
	FirewallHelperClass::Instance.Behavior = 0;
	InitialValues::g_b73e40 = "Me";
	Sends.clear();
}

// A global message queued as received from node `from`: the 0x10-byte
// header (its product id at +0x0E) and a packet of `command` named `name`.
void Receive(CommBufferClass & queue, int command, char const * name, int from, unsigned short product = 0xAA04)
{
	unsigned char buffer[0x10 + sizeof(GlobalPacketType)] = {};
	std::memcpy(buffer + 0x0E, &product, 2);
	GlobalPacketType packet{};
	packet.Command = command;
	std::strncpy(packet.Name, name, sizeof(packet.Name) - 1);
	std::memcpy(buffer + 0x10, &packet, sizeof packet);
	IPXAddressClass const address = Address(Nodes[from]);
	queue.Queue_Receive(buffer, sizeof buffer, &address, sizeof address);
}

bool Read(CommBufferClass & queue, int index)
{
	return (queue.ReceiveQueue[index].Flags & CommBufferClass::FlagDone) != 0;
}

// ---- windows ---------------------------------------------------------------

char Verify = 0;
char Boxes[8] = {};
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

// ---- tests -----------------------------------------------------------------

void TestUnknownRow()
{
	Players();
	TalkChat chat;
	SessionClass::Instance.PlayerRowNodes[3] = &Stranger;
	Check("unknown row: false", !WOL::Start_Talking_To(3, 1, 2));
	Check("unknown row: Z10, nothing sent, no pump", chat.PublicOptions == std::vector<std::string>{"Z10"}
		&& Sends.empty() && chat.Pumps == 0);
}

void TestPlain()
{
	SessionClass & session = SessionClass::Instance;
	Players();
	TalkChat chat;
	Global global;
	IPXManagerClass::Instance.GlobalChannel = &global;
	UI::DialogStack[0] = UI::DialogStackEntry{&Verify, 0x130};
	UI::DialogCount = 1;
	SentMessages.clear();
	PostedMessages.clear();
	WOL::NodeConnected[1] = 0;
	Receive(*global.Queue, 0x29, "Host", 1);
	session.unknown_2C14[1] = 0x0B;
	int const before = static_cast<int>(SystemTimer::GetTime());
	Check("plain: true", WOL::Start_Talking_To(1, 1, 2));
	Check("plain: the send port is the node's", session.SendPorts[1] == 1301 && session.Ports[1] == 1301);
	Check("plain: one probe to the host", Sends == std::vector<Sent>{{0x29, 2, "Me", 0x2F, 0}});
	Check("plain: Z1; and the name", chat.PublicOptions == std::vector<std::string>{"Z1;Host"}
		&& chat.Privates.empty());
	Check("plain: the probe read", Read(*global.Queue, 0));
	Check("plain: a keepalive to the host, 1,200 ticks", WOL::Keepalive_Count() == 1 && WOL::Keepalive_Rows()[0] == 1
		&& session.unknown_2F8C[0].TimeLeft == 0x4B0 && session.unknown_2F8C[0].StartTime >= before);
	Check("plain: the pair word, nothing told", WOL::Session_Pair_Words()[1] == 0);
	Check("plain: the host's box ticked", WOL::NodeConnected[1] == 1
		&& SentMessages == std::vector<Message>{{&Boxes[1], 0xF1, 1, 0}}
		&& PostedMessages == std::vector<Message>{{&Verify, 0x0F, 0, 0}});
	Check("plain: one pump", chat.Pumps == 1);
	UI::DialogCount = 0;
	IPXManagerClass::Instance.GlobalChannel = nullptr;
}

void TestMessages()
{
	SessionClass & session = SessionClass::Instance;
	Players();
	TalkChat chat;
	Global global;
	IPXManagerClass::Instance.GlobalChannel = &global;
	CommBufferClass & queue = *global.Queue;
	Receive(queue, 0x0D, "Host", 1);         // a ping: read, passed over
	Receive(queue, 0x29, "Host", 1, 0x1234); // another product: left
	Receive(queue, 0x29, "Guest", 1);        // another name: read, passed over
	Receive(queue, 0x29, "Host", 2);         // another node: read, passed over
	Receive(queue, 0x29, "host", 1);         // the probe (the name without case)
	// The other side's result arrives on the sixth pump.
	chat.OnPump = [&session](int pumps) {
		if (pumps == 6) {
			session.unknown_2C14[1] = 0x0B;
		}
	};
	Check("messages: true", WOL::Start_Talking_To(1, 1, 2));
	Check("messages: one message a pump, then the result", chat.Pumps == 6);
	Check("messages: read but the other product's", Read(queue, 0) && !Read(queue, 1) && Read(queue, 2)
		&& Read(queue, 3) && Read(queue, 4));
	Check("messages: one probe sent (every 30 ticks)", Sends.size() == 1);
	Check("messages: the probe's name sent back", chat.PublicOptions == std::vector<std::string>{"Z1;host"});
	IPXManagerClass::Instance.GlobalChannel = nullptr;
}

void TestRetries()
{
	SessionClass & session = SessionClass::Instance;
	Players();
	{
		TalkChat chat;
		Global global;
		IPXManagerClass::Instance.GlobalChannel = &global;
		// The other side at its try 2 (result 3): this side on to try 1,
		// which is its last.
		session.unknown_2C14[1] = 3;
		Check("retries: at the last try, false", !WOL::Start_Talking_To(1, 1, 1));
		Check("retries: nothing announced", chat.PublicOptions.empty() && chat.Pumps == 1 && Sends.size() == 1);
		IPXManagerClass::Instance.GlobalChannel = nullptr;
	}
	Players();
	{
		TalkChat chat;
		Global global;
		IPXManagerClass::Instance.GlobalChannel = &global;
		session.unknown_2C14[1] = 3;
		// Two retries: try 2 announced; in its round the other side reports
		// try 3 (result 4), so this side is at 2, its last.
		chat.OnPump = [&session](int pumps) {
			if (pumps == 2) {
				session.unknown_2C14[1] = 4;
			}
		};
		Check("retries: one more round, false", !WOL::Start_Talking_To(1, 1, 2));
		Check("retries: Z1, '1' + 2, the name", chat.PublicOptions == std::vector<std::string>{"Z13Host"});
		Check("retries: a probe each round", chat.Pumps == 2
			&& Sends == std::vector<Sent>{{0x29, 2, "Me", 0x2F, 0}, {0x29, 2, "Me", 0x2F, 0}});
		IPXManagerClass::Instance.GlobalChannel = nullptr;
	}
}

void TestMangled()
{
	SessionClass & session = SessionClass::Instance;
	Players();
	TalkChat chat;
	Global global;
	IPXManagerClass::Instance.GlobalChannel = &global;
	// Both firewalls of a kind that mangles (bit 1, no bit 0), no port
	// delta (bit 0x40): the port of the earlier connection to the host's
	// address (row 3's) is told, privately, to the users named "Host".
	session.PlayerFirewall[1] = 0x02;
	FirewallHelperClass::Instance.Behavior = 0x02;
	session.PlayerRowNodes[3] = &Twin;
	WOL::Keepalive_Count() = 1;
	WOL::Keepalive_Rows()[0] = 3;
	WOL::Session_Pair_Words()[3] = 4321;
	session.unknown_2F8C[0].StartTime = static_cast<int>(SystemTimer::GetTime());
	session.unknown_2F8C[0].TimeLeft = 100000; // not due
	WOL::TUser users[3] = {W21w::User("host"), W21w::User("Guest"), W21w::User("HOST")};
	WOL::Users.Items = users;
	WOL::Users.Count = 3;
	WOL::Users.Capacity = 3;
	// The other side's port (its "Z4") arrives on the first pump.
	chat.OnPump = [&session](int pumps) {
		if (pumps == 1) {
			session.SendPorts[1] = 5555;
		}
	};
	Receive(*global.Queue, 0x29, "Host", 1);
	session.unknown_2C14[1] = 0x0B;
	Check("mangled: true", WOL::Start_Talking_To(1, 1, 2));
	Check("mangled: Z4 and the earlier port to each Host",
		chat.Privates == (std::vector<std::pair<std::string, std::string>>{{"host", "Z44321"}, {"HOST", "Z44321"}}));
	Check("mangled: the other side's port taken", session.SendPorts[1] == 5555 && session.Ports[1] == 5555);
	Check("mangled: the pair word is the port told", WOL::Session_Pair_Words()[1] == 4321);
	Check("mangled: the second keepalive", WOL::Keepalive_Count() == 2 && WOL::Keepalive_Rows()[1] == 1);
	Check("mangled: two pumps, one probe", chat.Pumps == 2 && Sends.size() == 1);
	WOL::Users.Items = nullptr;
	WOL::Users.Count = 0;
	WOL::Users.Capacity = 0;
	IPXManagerClass::Instance.GlobalChannel = nullptr;
}

void TestSameNat()
{
	SessionClass & session = SessionClass::Instance;
	Players();
	TalkChat chat;
	Global global;
	IPXManagerClass::Instance.GlobalChannel = &global;
	// Firewalls that would mangle, but the host is behind the same NAT.
	session.PlayerFirewall[1] = 0x02;
	FirewallHelperClass::Instance.Behavior = 0x02;
	std::strcpy(session.SameNatNames[0], "Guest");
	std::strcpy(session.SameNatNames[1], "HOST");
	WOL::TUser users[1] = {W21w::User("Host")};
	WOL::Users.Items = users;
	WOL::Users.Count = 1;
	WOL::Users.Capacity = 1;
	Receive(*global.Queue, 0x29, "Host", 1);
	session.unknown_2C14[1] = 0x0B;
	Check("same NAT: true", WOL::Start_Talking_To(1, 1, 2));
	Check("same NAT: nothing told, the node's port", chat.Privates.empty() && session.SendPorts[1] == 1301);

	// Plain firewalls on both sides (bit 0): no mangling either.
	Players();
	TalkChat second;
	Global global2;
	IPXManagerClass::Instance.GlobalChannel = &global2;
	session.PlayerFirewall[1] = 0x03;
	FirewallHelperClass::Instance.Behavior = 0x05;
	Receive(*global2.Queue, 0x29, "Host", 1);
	session.unknown_2C14[1] = 0x0B;
	Check("plain firewalls: true, nothing told", WOL::Start_Talking_To(1, 1, 2) && second.Privates.empty()
		&& session.SendPorts[1] == 1301);
	WOL::Users.Items = nullptr;
	WOL::Users.Count = 0;
	WOL::Users.Capacity = 0;
	IPXManagerClass::Instance.GlobalChannel = nullptr;
}

} // namespace

int main()
{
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
	IPXManagerClass & ipx = IPXManagerClass::Instance;
	ipx.IPXStatus = 1;
	ipx.Listening = 1;
	UI::DialogCount = 0;
	WOL::ChatHeld = 0;

	TestUnknownRow();
	TestPlain();
	TestMessages();
	TestRetries();
	TestMangled();
	TestSameNat();

	ipx.IPXStatus = 0;
	ipx.Listening = 0;
	Platform::DialogItemHandler = nullptr;
	Platform::SendMessageHandler = nullptr;
	Platform::PostMessageHandler = nullptr;
	SessionClass & session = SessionClass::Instance;
	for (int i = 0; i < 8; ++i) {
		session.PlayerRowNodes[i] = nullptr;
		session.PlayerFirewall[i] = 0;
	}
	FirewallHelperClass::Instance.Behavior = 0;
	NodeNameType::Array.Clear();
	InitialValues::g_b73e40 = Wstring();
	if (failures == 0) {
		std::printf("w22u_starttalking: ok\n");
	}
	return failures == 0 ? 0 : 1;
}
