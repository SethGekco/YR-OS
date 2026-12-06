// Two IPXManagerClass functions of wave 27, batch b14. Expected values by
// hand from the disassembly:
// - 0x541170 Send_House_Message(buf, buflen, ack, house): 0 when the first
//   node (NodeNameType::Array, items 0xA8DA78, count 0xA8DA84) is the
//   house's (+0x6F; this computer's player); otherwise the first node from
//   index 1 whose house it is: 0 unless IPXStatus (+0x04) and Listening
//   (+0x05); the node's twelve address bytes (+0x28) copied, the ack
//   dropped for a broadcast address (0x53EE00), then the global channel's
//   slot 11 (+0x48) with (buf, buflen, &address, ack, the session's port
//   of that index (0xA8E2B2), 0); a send of 0 counts an overflow (+0xA0)
//   and logs it. Its answer; 0 for no node of the house. (The port is
//   pushed as the house's high word over the port's word; the channel keeps
//   only the word.)
// - 0x542F30 First_Unacknowledged(): over the connections (+0x28, count
//   +0x44), in each queue (+0x04) the first send entry (0x48B720) whose
//   packet's code (Buffer +0x14, byte 2) is 0 (PACKET_DATA_ACK) and that is
//   not done (Flags bit 2) is that queue's; the one sent first (FirstTime
//   +0x04, unsigned, strictly less than the earliest so far, which starts
//   at 0xFFFFFFFF) gives its packet's buffer; null for none.
// The global channel is a recorder of its slot 11.
// VERIFIES 0x541170
// VERIFIES 0x542F30
#include "ipx/commbufferclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"

#include <cstdio>
#include <cstring>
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

struct Channel : IPXGlobalConnClass
{
	struct Sent
	{
		void const * Buffer;
		int Length;
		IPXAddressClass Address;
		int Ack;
		unsigned short Port;
		int Id;
	};
	int Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req, unsigned short port,
		int id) override
	{
		Sends.push_back(Sent{buf, buflen, *address, ack_req, port, id});
		return Answer;
	}
	std::vector<Sent> Sends;
	int Answer = 1;
};

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};

void TestHouseMessage()
{
	IPXManagerClass manager;
	Channel channel;
	manager.GlobalChannel = &channel;
	manager.IPXStatus = 1;
	manager.Listening = 1;
	manager.SendOverflows = 0;

	IPXAddressClass const a(Net, NodeA, 0);
	IPXAddressClass const b(Net, NodeB, 0);
	IPXAddressClass const broadcast;
	NodeNameType me{};
	NodeNameType first{};
	NodeNameType second{};
	NodeNameType third{};
	me.HouseIndex = 0;
	first.HouseIndex = 3;
	second.HouseIndex = 5;
	third.HouseIndex = 5;
	std::memcpy(first.Address, &a, sizeof(a));
	std::memcpy(second.Address, &b, sizeof(b));
	std::memcpy(third.Address, &broadcast, sizeof(broadcast));
	SessionClass & session = SessionClass::Instance;
	unsigned short savedPorts[4];
	std::memcpy(savedPorts, session.Ports, sizeof(savedPorts));
	session.Ports[0] = 0x1F8F;
	session.Ports[1] = 0x1F90;
	session.Ports[2] = 0x1F91;
	session.Ports[3] = 0x1F92;
	char const message[] = "msg";

	// No nodes: 0, nothing sent.
	NodeNameType::Array.Clear();
	Check("house: no nodes, 0", manager.Send_House_Message(message, 3, 1, 0) == 0 && channel.Sends.empty());

	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&first);
	NodeNameType::Array.AddItem(&second);
	NodeNameType::Array.AddItem(&third);

	// This computer's player: 0.
	Check("house: this computer's, 0", manager.Send_House_Message(message, 3, 1, 0) == 0 && channel.Sends.empty());
	// Nobody's house: 0.
	Check("house: nobody's, 0", manager.Send_House_Message(message, 3, 1, 7) == 0 && channel.Sends.empty());

	// House 5: the first of its nodes (index 2), its address and port,
	// the ack kept, id 0.
	Check("house 5: sent", manager.Send_House_Message(message, 3, 1, 5) == 1 && channel.Sends.size() == 1);
	Channel::Sent const & sent = channel.Sends.back();
	Check("house 5: the buffer, its length, the ack, port 2's, id 0", sent.Buffer == message && sent.Length == 3
		&& sent.Ack == 1 && sent.Port == 0x1F91 && sent.Id == 0);
	Check("house 5: the second node's address", std::memcmp(&sent.Address, &b, sizeof(b)) == 0);
	// Without an ack asked: none.
	manager.Send_House_Message(message, 2, 0, 3);
	Check("house 3: no ack, port 1's", channel.Sends.size() == 2 && channel.Sends.back().Ack == 0
		&& channel.Sends.back().Port == 0x1F90 && std::memcmp(&channel.Sends.back().Address, &a, sizeof(a)) == 0
		&& channel.Sends.back().Length == 2);

	// A broadcast address: the ack dropped.
	second.HouseIndex = 6;
	Check("house 5 at the broadcast address: sent", manager.Send_House_Message(message, 3, 1, 5) == 1);
	Check("house 5 at the broadcast address: no ack, port 3's", channel.Sends.size() == 3
		&& channel.Sends.back().Ack == 0 && channel.Sends.back().Port == 0x1F92);
	second.HouseIndex = 5;

	// Not ready: 0, nothing sent.
	manager.IPXStatus = 0;
	Check("house: no IPX, 0", manager.Send_House_Message(message, 3, 1, 5) == 0 && channel.Sends.size() == 3);
	manager.IPXStatus = 1;
	manager.Listening = 0;
	Check("house: not listening, 0", manager.Send_House_Message(message, 3, 1, 5) == 0 && channel.Sends.size() == 3);
	manager.Listening = 1;

	// A send refused: an overflow counted, the answer 0.
	channel.Answer = 0;
	Check("house: refused, 0", manager.Send_House_Message(message, 3, 1, 5) == 0 && channel.Sends.size() == 4
		&& manager.SendOverflows == 1);
	manager.Send_House_Message(message, 3, 1, 3);
	Check("house: refused again, two overflows", manager.SendOverflows == 2);
	channel.Answer = 1;

	// The first node is this computer's even when another has the house
	// too: 0.
	first.HouseIndex = 0;
	Check("house 0, also node 1's: 0", manager.Send_House_Message(message, 3, 1, 0) == 0 && channel.Sends.size() == 5);
	// One node only (this computer): 0 for any other house.
	NodeNameType::Array.Clear();
	NodeNameType::Array.AddItem(&first);
	Check("one node: 0", manager.Send_House_Message(message, 3, 1, 3) == 0 && channel.Sends.size() == 5);
	NodeNameType::Array.Clear();
	std::memcpy(session.Ports, savedPorts, sizeof(savedPorts));
	manager.GlobalChannel = nullptr;
	manager.Listening = 0;
	manager.IPXStatus = 0;
}

// --- 0x542F30 ---------------------------------------------------------------

// A queue entry of code `code`, acknowledged or not, first sent at
// `time`.
CommBufferClass::SendEntry * Queue(CommBufferClass & queue, char code, bool done, unsigned time)
{
	char packet[0x10] = {};
	packet[2] = code;
	int const index = queue.SendQueued;
	queue.Queue_Send(packet, sizeof(packet), nullptr, 0, 0);
	CommBufferClass::SendEntry * const entry = queue.Get_Send(index);
	if (entry != nullptr) {
		entry->FirstTime = time;
		if (done) {
			entry->Flags |= CommBufferClass::FlagDone;
		}
	}
	return entry;
}

void TestFirstUnacknowledged()
{
	IPXManagerClass manager;
	IPXConnClass players[3];
	CommBufferClass * queues[3];
	for (int i = 0; i < 3; ++i) {
		queues[i] = new CommBufferClass(8, 2, 0x20, 0);
		players[i].Queue = queues[i];
		manager.Connection[i] = &players[i];
	}
	manager.NumConnections = 0;
	Check("unacknowledged: no connections, null", manager.First_Unacknowledged() == nullptr);
	manager.NumConnections = 3;
	Check("unacknowledged: nothing queued, null", manager.First_Unacknowledged() == nullptr);

	// 0: a packet without ack (code 1), an acknowledged one, then one at 500.
	Queue(*queues[0], 1, false, 10);
	Queue(*queues[0], 0, true, 20);
	CommBufferClass::SendEntry * const at500 = Queue(*queues[0], 0, false, 500);
	Check("unacknowledged: the one at 500", at500 != nullptr && manager.First_Unacknowledged() == at500->Buffer);
	// 1: one at 900 first, then one at 100 the queue's search never reaches.
	CommBufferClass::SendEntry * const at900 = Queue(*queues[1], 0, false, 900);
	CommBufferClass::SendEntry * const at100 = Queue(*queues[1], 0, false, 100);
	Check("unacknowledged: a queue's first only (500, not 100)", at900 != nullptr
		&& manager.First_Unacknowledged() == at500->Buffer);
	// 2: one at 300: earlier.
	CommBufferClass::SendEntry * const at300 = Queue(*queues[2], 0, false, 300);
	Check("unacknowledged: the earliest, 300", at300 != nullptr && manager.First_Unacknowledged() == at300->Buffer);
	// The same time is not earlier: the first connection's kept.
	at300->FirstTime = 500;
	Check("unacknowledged: a tie, the first", manager.First_Unacknowledged() == at500->Buffer);
	// Unsigned: 0x80000000 is later than 500.
	at500->FirstTime = 0x80000000u;
	at300->FirstTime = 0x90000000u;
	Check("unacknowledged: unsigned times", manager.First_Unacknowledged() == at900->Buffer);
	// The latest time there is never beats the start.
	at500->FirstTime = 0xFFFFFFFFu;
	at900->FirstTime = 0xFFFFFFFFu;
	at300->FirstTime = 0xFFFFFFFFu;
	Check("unacknowledged: 0xFFFFFFFF never found", manager.First_Unacknowledged() == nullptr);
	// Acknowledged or not a data-ack packet: not looked at (queue 1's
	// search now reaches the one at 100).
	at500->FirstTime = 5;
	at500->Flags |= CommBufferClass::FlagDone;
	at900->FirstTime = 7;
	at900->Buffer[2] = 2;
	at300->FirstTime = 6;
	Check("unacknowledged: the one left (6)", manager.First_Unacknowledged() == at300->Buffer);
	// Only the counted connections: queue 1's at 100.
	manager.NumConnections = 2;
	Check("unacknowledged: two connections, queue 1's second", at100 != nullptr
		&& manager.First_Unacknowledged() == at100->Buffer);
	manager.NumConnections = 1;
	Check("unacknowledged: one connection, none", manager.First_Unacknowledged() == nullptr);

	manager.NumConnections = 0;
	for (int i = 0; i < 3; ++i) {
		manager.Connection[i] = nullptr;
	}
	// The connections' destructor deletes its queue.
}

} // namespace

int main()
{
	TestHouseMessage();
	TestFirstUnacknowledged();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
