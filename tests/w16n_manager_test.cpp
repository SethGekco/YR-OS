// The network manager's messages (IPXManagerClass), wave 16a network pass:
// a connection deleted, the global, named, second and private messages
// sent and read, the connection address and response, the statistics, the
// response reset, the queue configuration and the idle slot, on a manager
// of its own over connections with real queues (no interface: nothing
// leaves the queues). Expected values by hand from the disassembly.
// VERIFIES 0x540F00
// VERIFIES 0x5410F0
// VERIFIES 0x541260
// VERIFIES 0x541370
// VERIFIES 0x5413B0
// VERIFIES 0x5413F0
// VERIFIES 0x541410
// VERIFIES 0x541480
// VERIFIES 0x5414C0
// VERIFIES 0x5415F0
// VERIFIES 0x542280
// VERIFIES 0x5424A0
// VERIFIES 0x542520
// VERIFIES 0x542EC0
// VERIFIES 0x542FE0
// VERIFIES 0x543040
// VERIFIES 0x5424C0
// VERIFIES 0x542500
// VERIFIES 0x543080
// VERIFIES 0x543090
// VERIFIES 0x543050
// VERIFIES 0x542FC0
// VERIFIES 0x5402B0
// VERIFIES 0x5430C0
#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "session/nodenametype.h"
#include "session/sessionclass.h"
#include "runtime/fixes.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};

unsigned short const Magic = 0x4444;
unsigned short const Product = 0x00BB;

CommHeaderType Header_Of(char const * packet)
{
	CommHeaderType header;
	std::memcpy(&header, packet, sizeof(header));
	return header;
}

std::string Packet(unsigned char code, unsigned id, char const * data, bool global)
{
	CommHeaderType header;
	header.MagicNumber = Magic;
	header.Code = code;
	header.PacketID = id;
	std::string packet(reinterpret_cast<char const *>(&header), sizeof(header));
	if (global) {
		packet.append(reinterpret_cast<char const *>(&Product), 2);
	}
	return packet + data;
}

// The last packet queued for sending on `connection`.
CommBufferClass::SendEntry const * Last_Sent(ConnectionClass const & connection)
{
	CommBufferClass * queue = connection.Queue;
	return queue->SendQueued > 0 ? queue->Get_Send(queue->SendQueued - 1) : nullptr;
}

struct World
{
	IPXManagerClass Manager;
	IPXConnClass * Players[3];
	IPXGlobalConnClass Global{4, 4, 20, Product, Magic};
	IPXGlobalConnClass Second{2, 2, 20, Product, Magic};
	ConnectionClass Multicast{2, 2, 20, Magic, 2, 3, 60, 0};

	World()
	{
		IPXAddressClass const a(Net, NodeA, 0);
		int const ids[3] = {1, 2, 3};
		WideChar const * names[3] = {u"ann", u"bob", u"cy"};
		for (int i = 0; i < 3; ++i) {
			Players[i] = new IPXConnClass(2, 3, 20, Magic, &a, ids[i], names[i], 0);
			Players[i]->Init();
			Manager.Connection[i] = Players[i];
		}
		Global.Init();
		Second.Init();
		Multicast.Init();
		Manager.NumConnections = 3;
		Manager.GlobalChannel = &Global;
		Manager.IPXGlobalConn2 = &Second;
		Manager.MulticastConnection = &Multicast;
		Manager.IPXStatus = 1;
		Manager.Listening = 1;
	}

	// The manager's destructor (0x5409F0) deletes its channels and
	// connections: these are the world's own.
	~World()
	{
		Manager.Listening = 0;
		Manager.GlobalChannel = nullptr;
		Manager.IPXGlobalConn2 = nullptr;
		Manager.MulticastConnection = nullptr;
		Manager.NumConnections = 0;
		for (IPXConnClass * player : Players) {
			delete player;
		}
	}
};

void TestDelete()
{
	IPXManagerClass manager;
	IPXConnClass * players[3];
	int const ids[3] = {4, 9, 2};
	for (int i = 0; i < 3; ++i) {
		players[i] = new IPXConnClass(1, 1, 8, Magic, nullptr, ids[i], u"", 0);
		manager.Connection[i] = players[i];
	}
	manager.NumConnections = 3;
	Check("Delete_Connection: without IPXStatus", !manager.Delete_Connection(9));
	manager.IPXStatus = 1;
	manager.CurConnection = 2;
	Check("Delete_Connection: an unknown id", !manager.Delete_Connection(7) && manager.NumConnections == 3);
	Check("Delete_Connection", manager.Delete_Connection(9) && manager.NumConnections == 2
		&& manager.Connection[0] == players[0] && manager.Connection[1] == players[2] && manager.CurConnection == 0);
	Check("Delete_Connection: the last slot keeps its pointer", manager.Connection[2] == players[2]);
	manager.CurConnection = 0;
	Check("Delete_Connection: the first", manager.Delete_Connection(4) && manager.NumConnections == 1
		&& manager.Connection[0] == players[2] && manager.CurConnection == 0);
	manager.NumConnections = 0;
	Check("Delete_Connection: no connections", !manager.Delete_Connection(2));
	delete players[2];
}

void TestGlobal()
{
	World world;
	IPXManagerClass & manager = world.Manager;
	IPXAddressClass const a(Net, NodeA, 0);
	IPXAddressClass const broadcast;

	Check("Send_Global_Message: to an address", manager.Send_Global_Message("g", 1, 1, &a, 0x10, 0) == 1);
	CommBufferClass::SendEntry const * sent = Last_Sent(world.Global);
	Check("Send_Global_Message: needing an ack", Header_Of(sent->Buffer).Code == CommHeaderType::PACKET_DATA_ACK
		&& sent->Port == 0x10 && std::memcmp(sent->ExtraBuffer, &a, 10) == 0);
	manager.Send_Global_Message("g", 1, 1, &broadcast, 0, 0);
	Check("Send_Global_Message: no ack to the broadcast address",
		Header_Of(Last_Sent(world.Global)->Buffer).Code == CommHeaderType::PACKET_DATA_NOACK);
	manager.Send_Global_Message("g", 1, 1, nullptr, 0, 77);
	Check("Send_Global_Message: no address, the id",
		Header_Of(Last_Sent(world.Global)->Buffer).Code == CommHeaderType::PACKET_DATA_NOACK
		&& Header_Of(Last_Sent(world.Global)->Buffer).PacketID == 77);
	manager.Send_Global_Message("g", 1);
	Check("Send_Global_Message: the queue full", manager.Send_Global_Message("g", 1) == 0 && manager.SendOverflows == 1);
	manager.Listening = 0;
	Check("Send_Global_Message: not listening", manager.Send_Global_Message("g", 1) == 0 && manager.SendOverflows == 1);
	manager.Listening = 1;

	// Named: the node's address and its port; the first node is this computer.
	world.Global.Queue->Init_Send_Queue();
	NodeNameType me{};
	NodeNameType bob{};
	NodeNameType cy{};
	std::memcpy(me.Name, u"Me", sizeof(u"Me"));
	std::memcpy(bob.Name, u"Bob", sizeof(u"Bob"));
	std::memcpy(cy.Name, u"Cy", sizeof(u"Cy"));
	IPXAddressClass const b(Net, NodeB, 0);
	std::memcpy(bob.Address, &b, sizeof(b));
	std::memcpy(cy.Address, &broadcast, sizeof(broadcast));
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&bob);
	NodeNameType::Array.AddItem(&cy);
	SessionClass::Instance.Ports[1] = 0x1F90;
	SessionClass::Instance.Ports[2] = 0x1F91;
	Check("Send_Named_Message: by name, any case", manager.Send_Named_Message("n", 1, 1, u"bOB") == 1);
	sent = Last_Sent(world.Global);
	Check("Send_Named_Message: the node's address and port", sent->Port == 0x1F90
		&& std::memcmp(sent->ExtraBuffer, &b, 10) == 0 && Header_Of(sent->Buffer).Code == CommHeaderType::PACKET_DATA_ACK);
	manager.Send_Named_Message("n", 1, 1, u"cy");
	sent = Last_Sent(world.Global);
	Check("Send_Named_Message: a broadcast address, no ack", sent->Port == 0x1F91
		&& Header_Of(sent->Buffer).Code == CommHeaderType::PACKET_DATA_NOACK);
	Check("Send_Named_Message: this computer's", manager.Send_Named_Message("n", 1, 1, u"ME") == 0);
	Check("Send_Named_Message: nobody", manager.Send_Named_Message("n", 1, 1, u"dee") == 0
		&& world.Global.Queue->SendQueued == 2);
	manager.IPXStatus = 0;
	Check("Send_Named_Message: without IPXStatus", manager.Send_Named_Message("n", 1, 1, u"bob") == 0);
	manager.IPXStatus = 1;
	NodeNameType::Array.Clear();
	SessionClass::Instance.Ports[1] = 0;
	SessionClass::Instance.Ports[2] = 0;

	// Reading the global channel.
	std::string const first = Packet(1, 0, "r1", true);
	std::string const second = Packet(1, 0, "r2", true);
	world.Global.Receive_Packet(first.data(), static_cast<int>(first.size()), &a, 0);
	world.Global.Receive_Packet(second.data(), static_cast<int>(second.size()), &b, 0);
	char data[32] = {};
	int length = 0;
	IPXAddressClass from;
	unsigned short product = 0;
	int id = -1;
	manager.Listening = 0;
	Check("Get_Global_Message: not listening", manager.Get_Global_Message(data, &length, &from, &product) == 0
		&& manager.Get_Global_Message(1, data, &length, &from, &product, &id) == 0);
	manager.Mark_Global_Read(1);
	Check("Mark_Global_Read: not listening", (world.Global.Queue->ReceiveQueue[1].Flags & CommBufferClass::FlagDone) == 0);
	manager.Listening = 1;
	Check("Get_Global_Message", manager.Get_Global_Message(data, &length, &from, &product) == 1 && length == 2
		&& std::memcmp(data, "r1", 2) == 0 && product == Product && std::memcmp(&from, &a, 10) == 0);
	Check("Get_Global_Message by index", manager.Get_Global_Message(1, data, &length, &from, &product, &id) == 1
		&& std::memcmp(data, "r2", 2) == 0 && id == 0 && std::memcmp(&from, &b, 10) == 0);
	manager.Mark_Global_Read(1);
	Check("Mark_Global_Read", manager.Get_Global_Message(1, data, &length, &from, &product, &id) == 0);

	// The second global connection: to its own address.
	Check("Send_Second_Message", manager.Send_Second_Message("s", 1, true) == 1);
	sent = Last_Sent(world.Second);
	Check("Send_Second_Message: its address, an ack wanted", Header_Of(sent->Buffer).Code == CommHeaderType::PACKET_DATA_ACK
		&& std::memcmp(sent->ExtraBuffer, &world.Second.Address, 12) == 0 && sent->Port == 0);
	manager.Send_Second_Message("s", 1, false);
	Check("Send_Second_Message: the queue full", manager.Send_Second_Message("s", 1, false) == 0
		&& manager.SendOverflows == 2);
	std::string const third = Packet(1, 0, "q", true);
	world.Second.Receive_Packet(third.data(), static_cast<int>(third.size()), &b, 0);
	Check("Get_Second_Message", manager.Get_Second_Message(data, &length, &from, &product) == 1 && length == 1
		&& data[0] == 'q');
	manager.IPXGlobalConn2 = nullptr;
	Check("Send_Second_Message: none", manager.Send_Second_Message("s", 1, false) == 0 && manager.SendOverflows == 2);
	manager.Listening = 0;
	Check("Get_Second_Message: not listening", manager.Get_Second_Message(data, &length, &from, &product) == 0);
}

void TestPrivate()
{
	World world;
	IPXManagerClass & manager = world.Manager;
	SessionClass::Instance.GameMode = 3;
	Game::Network::UseRouteServer = false;

	Check("Send_Private_Message: to everyone", manager.Send_Private_Message("p", 1, 1, -1) == 1
		&& world.Players[0]->Queue->SendQueued == 1 && world.Players[2]->Queue->SendQueued == 1);
	Check("Send_Private_Message: to one", manager.Send_Private_Message("q", 1, 0, 2) == 1
		&& world.Players[1]->Queue->SendQueued == 2 && world.Players[0]->Queue->SendQueued == 1);
	Check("Send_Private_Message: one full, nobody", manager.Send_Private_Message("p", 1, 1, -1) == 0
		&& manager.SendOverflows == 1 && world.Players[0]->Queue->SendQueued == 1);
	Check("Send_Private_Message: that one full", manager.Send_Private_Message("p", 1, 1, 2) == 0
		&& manager.SendOverflows == 2);
	Check("Send_Private_Message: an unknown id", manager.Send_Private_Message("p", 1, 1, 8) == 0
		&& manager.SendOverflows == 3);

	SessionClass::Instance.GameMode = 4;
	Game::Network::UseRouteServer = true;
	Check("Send_Private_Message: over the route server, the multicast connection",
		manager.Send_Private_Message("m", 1, 1, -1) == 1 && world.Multicast.Queue->SendQueued == 1
		&& Header_Of(Last_Sent(world.Multicast)->Buffer).Forward == 0xFF);
	manager.Send_Private_Message("m", 1, 1, -1);
	Check("Send_Private_Message: the multicast queue full", manager.Send_Private_Message("m", 1, 1, -1) == 0
		&& manager.SendOverflows == 4);
	SessionClass::Instance.GameMode = 0;
	Game::Network::UseRouteServer = false;
	manager.NumConnections = 0;
	Check("Send_Private_Message: no connections", manager.Send_Private_Message("p", 1, 1, 1) == 0
		&& manager.SendOverflows == 4);
	manager.NumConnections = 3;

	// Read in turn from CurConnection.
	std::string const p0 = Packet(1, 0, "p0", false);
	std::string const p2 = Packet(1, 0, "p2", false);
	world.Players[0]->Receive_Packet(p0.data(), static_cast<int>(p0.size()));
	world.Players[2]->Receive_Packet(p2.data(), static_cast<int>(p2.size()));
	char data[16] = {};
	int length = 0;
	int id = 0;
	manager.CurConnection = 5;
	Check("Get_Private_Message: the first", manager.Get_Private_Message(data, &length, &id) == 1 && id == 1
		&& std::memcmp(data, "p0", 2) == 0 && manager.CurConnection == 1);
	Check("Get_Private_Message: the next with one", manager.Get_Private_Message(data, &length, &id) == 1 && id == 3
		&& std::memcmp(data, "p2", 2) == 0 && manager.CurConnection == 0);
	Check("Get_Private_Message: none", manager.Get_Private_Message(data, &length, &id) == 0
		&& manager.CurConnection == 0);
	manager.Listening = 0;
	Check("Get_Private_Message: not listening", manager.Get_Private_Message(data, &length, &id) == 0);
}

void TestConnections()
{
	World world;
	IPXManagerClass & manager = world.Manager;
	IPXAddressClass const b(Net, NodeB, 0);
	manager.Set_Connection_Address(2, &b);
	Check("Set_Connection_Address", std::memcmp(&world.Players[1]->Address, &b, 12) == 0);
	manager.Set_Connection_Address(8, nullptr);
	Check("Set_Connection_Address: an unknown id", world.Players[0]->Address.NodeAddress[0] == 10);

	world.Players[1]->Queue->AverageResponseTime = 33;
	Check("Connection_Response", manager.Connection_Response(1) == 33 && manager.Connection_Response(0) == 0);
	// Past the seven slots the executable reads on unchecked; 0 only with
	// FIX IPXConnectionSlots.
	if constexpr (Fixes::Enabled) {
		Check("Connection_Response: past the slots (fix)", manager.Connection_Response(7) == 0);
	}

	// The statistics: houses 0 (this player's), 1, 2; the third connection's
	// house 3 does not exist.
	HouseClass me;
	HouseClass one;
	HouseClass two;
	HouseClass * houses[3] = {&me, &one, &two};
	HouseClass::ArrayItems = houses;
	HouseClass::ArrayCount = 3;
	HouseClass::CurrentPlayer = &two;
	SessionClass::MPStatsType * stats = SessionClass::Instance.MPStats;
	for (int i = 0; i < 3; ++i) {
		stats[i] = SessionClass::MPStatsType();
	}
	IPXConnClass & ann = *world.Players[0];
	ann.Queue->MaxResponseTime = 7;
	ann.Queue->AverageResponseTime = 3;
	ann.Resends = 4;
	ann.Lost = 5;
	ann.PercentLost = 6;
	manager.Update_Stats();
	// 7 * 1000 / 60 = 116; 3 * 1000 / 60 = 50.
	Check("Update_Stats: the name and address once", std::strcmp(stats[0].Name, "ann") == 0
		&& std::memcmp(&stats[0].Address, &ann.Address, 10) == 0);
	Check("Update_Stats: the times", stats[0].MaxRoundTrip == 116 && stats[0].MaxAvgRoundTrip == 50);
	Check("Update_Stats: the counts", stats[0].Resends == 4 && stats[0].Lost == 5 && stats[0].PercentLost == 6);
	Check("Update_Stats: this player's and no house skipped", stats[1].Name[0] == 0 && stats[1].MaxRoundTrip == 0
		&& stats[2].Name[0] == 0);
	ann.Name[0] = u'z';
	ann.Queue->MaxResponseTime = 6;
	ann.Queue->AverageResponseTime = 6;
	ann.Resends = 1;
	manager.Update_Stats();
	Check("Update_Stats: the longest kept, the name not set again", stats[0].MaxRoundTrip == 116
		&& stats[0].MaxAvgRoundTrip == 100 && stats[0].Resends == 1 && stats[0].Name[0] == 'a');
	HouseClass::ArrayItems = nullptr;
	HouseClass::ArrayCount = 0;
	HouseClass::CurrentPlayer = nullptr;
	for (int i = 0; i < 3; ++i) {
		stats[i] = SessionClass::MPStatsType();
	}

	// Response times started over: the connections' as asked, the rest from 0.
	for (IPXConnClass * player : world.Players) {
		player->Queue->AverageResponseTime = 12;
		player->Queue->DelayCount = 9;
	}
	world.Global.Queue->AverageResponseTime = 12;
	world.Multicast.Queue->DelayCount = 4;
	manager.Reset_Response_Time(false);
	Check("Reset_Response_Time: the connections", world.Players[2]->Queue->DelayCount == 1
		&& world.Players[2]->Queue->MaxResponseTime == 12 && world.Players[0]->Queue->DelaySum == 12);
	Check("Reset_Response_Time: the others from 0", world.Global.Queue->AverageResponseTime == 0
		&& world.Multicast.Queue->DelayCount == 0);

	manager.Configure_Queue(-1, 1, 2, 3, 4, 5);
	manager.Configure_Queue(1, 6, 7, 8, 9, 10);
	manager.Configure_Queue(5, 6, 7, 8, 9, 10);
	Check("Configure_Queue", world.Global.Queue->Unknown44[0] == 1 && world.Global.Queue->Unknown44[4] == 5
		&& world.Players[1]->Queue->Unknown44[2] == 8 && world.Players[0]->Queue->Unknown44[2] == 0);

	manager.Idle();
	Check("Idle: nothing", manager.NumConnections == 3);
}

void TestGlobalSmall()
{
	World world;
	IPXManagerClass & manager = world.Manager;
	world.Global.Queue->AverageResponseTime = 21;
	world.Multicast.Queue->AverageResponseTime = 34;
	Check("Global_Response_Time", manager.Global_Response_Time() == 21);
	Check("Multicast_Response_Time", manager.Multicast_Response_Time() == 34);
	manager.Global_Route_Off();
	Check("Global_Route_Off", !world.Global.unknown_C8);
	manager.Global_Route_On();
	Check("Global_Route_On", world.Global.unknown_C8);

	IPXAddressClass const b(Net, NodeB, 0);
	manager.Set_Second_Address(&b);
	Check("Set_Second_Address", std::memcmp(&world.Second.Address, &b, 12) == 0);

	world.Global.unknown_C4 = 1;
	IPXConnClass::Configured = 0;
	manager.Clear_Global_Translation(5);
	Check("Clear_Global_Translation: not configured, kept", world.Global.unknown_C4 == 1);
	IPXConnClass::Configured = 1;
	manager.Clear_Global_Translation(5);
	Check("Clear_Global_Translation", world.Global.unknown_C4 == 0);
	IPXConnClass::Configured = 0;

	// Received at 100: older than 30 ticks at 131.
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = 100;
	std::string const old = Packet(1, 0, "o", true);
	IPXAddressClass const a(Net, NodeA, 0);
	world.Global.Receive_Packet(old.data(), static_cast<int>(old.size()), &a, 0);
	TickStopwatch::Instance.Accumulated = 130;
	manager.Discard_Old_Global(30);
	Check("Discard_Old_Global: not yet", world.Global.Queue->ReceiveQueued == 1);
	TickStopwatch::Instance.Accumulated = 131;
	manager.Discard_Old_Global(30);
	Check("Discard_Old_Global", world.Global.Queue->ReceiveQueued == 0);

	manager.GlobalChannel = nullptr;
	manager.MulticastConnection = nullptr;
	manager.IPXGlobalConn2 = nullptr;
	manager.Global_Route_Off();
	manager.Set_Second_Address(nullptr);
	manager.Clear_Global_Translation(0);
	manager.Discard_Old_Global(1);
	Check("none of them: nothing", manager.Global_Response_Time() == 0 && manager.Multicast_Response_Time() == 0
		&& world.Global.unknown_C8);
}

} // namespace

int main()
{
	TestDelete();
	TestGlobal();
	TestPrivate();
	TestConnections();
	TestGlobalSmall();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
