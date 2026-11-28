// The network manager's service (IPXManagerClass::Service), wave 17a
// network pass, on the manager object (OwnerTalkClass's service reads its
// second global connection there) over connections with real queues and
// an interface whose Read hands out the packets a test queued (nothing
// leaves): the global channel's, the second global connection's (only
// with a route server), a player's by address, by the route server's
// channel and the broadcast ones, a receive queue's overflow ending the
// reading, the address of a player's event 0x19 taken in an Internet game,
// a translated port (NAT) followed, the route server's address changes
// read by OwnerTalkClass's service unless a host is being chosen, and the
// connections' state; then the player row of a node
// (SessionClass::Row_Of_Node). Expected values by hand from the
// disassembly of 0x541820 and the pseudocode of 0x69BC60.
// VERIFIES 0x541820 (IPXManagerClass::Service())
// VERIFIES 0x69BC60 (SessionClass::Row_Of_Node(int))
#include "event/eventclass.h"
#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "runtime/fixes.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdio>
#include <cstring>
#include <deque>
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
unsigned char const NodeC[6] = {30, 31, 32, 33, 34, 35};
unsigned char const NodeR[6] = {40, 41, 42, 43, 44, 45};

unsigned short const Product = 0x1234;
unsigned short const GlobalMagic = 0x5555;
unsigned short const SecondMagic = 0x6666;

class FakeWinsock : public WinsockInterfaceClass
{
public:
	struct Incoming
	{
		std::string Bytes;
		IPXAddressClass From;
		unsigned short Port;
	};

	int Read(void * buffer, int * buflen, void * address, int * addresslen, unsigned short * port) override
	{
		++Reads;
		if (Queue.empty()) {
			return 0;
		}
		Incoming const in = Queue.front();
		Queue.pop_front();
		int const length = static_cast<int>(in.Bytes.size());
		Check("Read: the room given", *buflen == 0x400 && *addresslen == 0x80);
		std::memcpy(buffer, in.Bytes.data(), in.Bytes.size());
		*buflen = length;
		std::memcpy(address, &in.From, 12);
		*addresslen = 12;
		*port = in.Port;
		return length;
	}

	void Arrive(std::string const & bytes, IPXAddressClass const & from, unsigned short port = 0)
	{
		Queue.push_back({bytes, from, port});
	}

	std::deque<Incoming> Queue;
	int Reads = 0;
};

// A private packet (the header only), with `data` after it.
std::string Private(unsigned char code, unsigned char forward, unsigned id, std::string const & data,
	unsigned short magic = Product)
{
	CommHeaderType header;
	header.MagicNumber = magic;
	header.Code = code;
	header.Forward = forward;
	header.PacketID = id;
	return std::string(reinterpret_cast<char const *>(&header), sizeof(header)) + data;
}

// A global packet: the header, the product id, `data`.
std::string Global(unsigned short magic, unsigned id, std::string const & data)
{
	std::string packet = Private(CommHeaderType::PACKET_DATA_NOACK, 0, id, std::string(), magic);
	packet.append(reinterpret_cast<char const *>(&Product), 2);
	return packet + data;
}

int Received(ConnectionClass const & connection)
{
	return connection.Queue->ReceiveQueued;
}

struct World
{
	FakeWinsock * Winsock = new FakeWinsock;
	IPXConnClass * Players[2] = {};
	IPXConnClass * Multicast = nullptr;
	IPXGlobalConnClass Global{4, 4, 0x100, Product, GlobalMagic};
	IPXGlobalConnClass Second{4, 4, 0x200, Product, SecondMagic};
	NodeNameType Nodes[2] = {};
	NodeNameType EmptyRow = {}; // a placeholder row (no name)
	IPXAddressClass A{Net, NodeA, 0};
	IPXAddressClass B{Net, NodeB, 0};
	IPXAddressClass C{Net, NodeC, 0};

	explicit World(int numreceive = 4)
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		Players[0] = new IPXConnClass(4, numreceive, 0x100, Product, &A, 1, u"Ann", 0);
		Players[1] = new IPXConnClass(4, numreceive, 0x100, Product, &B, 2, u"Bob", 0);
		IPXAddressClass const router(Net, NodeR, 0);
		Multicast = new IPXConnClass(4, 4, 0x100, Product, &router, -1, u"Multicast", 0);
		for (IPXConnClass * player : Players) {
			player->Init();
		}
		Multicast->Init();
		Global.Init();
		Second.Init();
		manager.Connection[0] = Players[0];
		manager.Connection[1] = Players[1];
		manager.NumConnections = 2;
		manager.GlobalChannel = &Global;
		manager.IPXGlobalConn2 = &Second;
		manager.MulticastConnection = Multicast;
		manager.ProductID = Product;
		manager.IPXStatus = 1;
		manager.Listening = 1;
		manager.ReceiveOverflows = 0;
		manager.BadConnection = 5;
		WinsockInterfaceClass::Instance = Winsock;

		std::memcpy(Nodes[0].Name, u"Me", sizeof(u"Me"));
		std::memcpy(Nodes[1].Name, u"Bob", sizeof(u"Bob"));
		std::memcpy(Nodes[0].Address, &A, 12);
		std::memcpy(Nodes[1].Address, &B, 12);
		Nodes[0].HouseIndex = 0;
		Nodes[1].HouseIndex = 2;
		NodeNameType::Array.AddItem(&Nodes[0]);
		NodeNameType::Array.AddItem(&Nodes[1]);
		// The player rows (the port translation's Row_Of_Node and the row's
		// update read them unchecked, FIX RowOfNodeEmptyRow and IPXEmptyRow
		// guarding an empty one): the two nodes, then placeholders.
		for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
			row = &EmptyRow;
		}
		SessionClass::Instance.PlayerRowNodes[0] = &Nodes[0];
		SessionClass::Instance.PlayerRowNodes[1] = &Nodes[1];

		SessionClass::Instance.GameMode = 3;
		Game::Network::UseRouteServer = false;
		Unsorted::CurrentFrame = 0;
	}

	~World()
	{
		IPXManagerClass & manager = IPXManagerClass::Instance;
		manager.Connection[0] = nullptr;
		manager.Connection[1] = nullptr;
		manager.NumConnections = 0;
		manager.GlobalChannel = nullptr;
		manager.IPXGlobalConn2 = nullptr;
		manager.MulticastConnection = nullptr;
		manager.IPXStatus = 0;
		manager.Listening = 0;
		manager.ProductID = 0;
		manager.ReceiveOverflows = 0;
		manager.BadConnection = 0;
		WinsockInterfaceClass::Instance = nullptr;
		delete Winsock;
		for (IPXConnClass * player : Players) {
			delete player;
		}
		delete Multicast;
		NodeNameType::Array.Clear();
		for (NodeNameType *& row : SessionClass::Instance.PlayerRowNodes) {
			row = nullptr;
		}
		OwnerTalkClass::Instance.Reset();
		SessionClass::Instance.GameMode = 0;
		SessionClass::Instance.UseRouter = false;
		SessionClass::Instance.InLobby = false;
		SessionClass::Instance.ChoosingHost = false;
		for (unsigned short & port : SessionClass::Instance.Ports) {
			port = 0;
		}
		Game::Network::UseRouteServer = false;
		Unsorted::CurrentFrame = 0;
		Unsorted::ScenarioInit = 0;
		EventClass::OutList.Count = 0;
		EventClass::OutList.Head = 0;
		EventClass::OutList.Tail = 0;
		IPXAddressClass::SetProtocol(IPXAddressClass::ProtocolNetwork);
	}
};

void TestNoInterface()
{
	World world;
	WinsockInterfaceClass::Instance = nullptr;
	// The answer (wave 22b): 1, nothing failed.
	Check("Service: no interface, answered 1", IPXManagerClass::Instance.Service() == 1);
	Check("Service: no interface, nothing read", world.Winsock->Reads == 0);
	Check("Service: no interface, all fine", IPXManagerClass::Instance.BadConnection == -1);
}

void TestSorting()
{
	World world;
	FakeWinsock & winsock = *world.Winsock;
	winsock.Arrive(Global(GlobalMagic, 0, "g"), world.C);
	winsock.Arrive(Global(SecondMagic, 0, "s"), world.C);
	winsock.Arrive(Private(1, 0, 0, "x", 0x7777), world.B);
	winsock.Arrive(Private(1, 0, 0, "b"), world.B);
	winsock.Arrive(Private(1, 0, 0, "c"), world.C);
	Check("Service: answered 1", IPXManagerClass::Instance.Service() == 1);
	Check("Service: read to the end", winsock.Reads == 6 && winsock.Queue.empty());
	Check("Service: the global channel's", Received(world.Global) == 1);
	Check("Service: no route server, the second connection's dropped", Received(world.Second) == 0);
	Check("Service: by the address", Received(*world.Players[1]) == 1 && Received(*world.Players[0]) == 0);
	Check("Service: all fine", IPXManagerClass::Instance.BadConnection == -1
		&& IPXManagerClass::Instance.ReceiveOverflows == 0);
}

void TestOverflow()
{
	// Two entries: the second packet finds one free and is refused.
	World world(2);
	FakeWinsock & winsock = *world.Winsock;
	winsock.Arrive(Private(1, 0, 0, "1"), world.B);
	winsock.Arrive(Private(1, 0, 1, "2"), world.B);
	winsock.Arrive(Private(1, 0, 2, "3"), world.A);
	IPXManagerClass::Instance.Service();
	Check("Service: an overflow ends the reading", winsock.Reads == 2 && winsock.Queue.size() == 1
		&& IPXManagerClass::Instance.ReceiveOverflows == 1);
	Check("Service: the first kept", Received(*world.Players[1]) == 1 && Received(*world.Players[0]) == 0);
}

void TestRouteServer()
{
	World world;
	FakeWinsock & winsock = *world.Winsock;
	Game::Network::UseRouteServer = true;
	// The route server's channel 4 is player 2's.
	OwnerTalkClass::ConnectionListStruct * record = new OwnerTalkClass::ConnectionListStruct;
	record->ID = 2;
	record->Channel = 4;
	OwnerTalkClass::Instance.Connections.AddItem(record);
	// The multicast connection waits for an acknowledgement.
	world.Multicast->Send_Packet("m", 1, 1, 0);
	CommHeaderType sent;
	std::memcpy(&sent, world.Multicast->Queue->Get_Send(0)->Buffer, sizeof(sent));

	winsock.Arrive(Private(1, 0xFF, 0, "everyone"), world.C);
	winsock.Arrive(Private(2, 0xFF, sent.PacketID, ""), world.C);
	winsock.Arrive(Private(1, 4, 0, "to 2"), world.C);
	winsock.Arrive(Private(1, 9, 0, "nobody's"), world.A);
	unsigned char const change[6] = {5, 3, 7, 7, 7, 7};
	winsock.Arrive(Global(SecondMagic, 0, std::string(reinterpret_cast<char const *>(change), 6)), world.C);
	Unsorted::CurrentFrame = 3;
	HouseClass * const savedPlayer = HouseClass::CurrentPlayer;
	static HouseClass player;
	player.ArrayIndex = 1;
	HouseClass::CurrentPlayer = &player;
	EventClass::OutList.Count = 0;
	EventClass::OutList.Head = 0;
	EventClass::OutList.Tail = 0;

	IPXManagerClass::Instance.Service();
	Check("Service: a broadcast to the first connection", Received(*world.Players[0]) == 1);
	Check("Service: by the route server's channel", Received(*world.Players[1]) == 1);
	Check("Service: an acknowledgement for everyone to the multicast connection",
		world.Multicast->Queue->SendQueued == 0);
	Check("Service: the router's message read by OwnerTalkClass", EventClass::OutList.Count == 1
		&& EventClass::OutList[0].Type == EventType::AddressChange && EventClass::OutList[0].HouseIndex == 1
		&& EventClass::OutList[0].AddressChange.PlayerID == 3);
	Check("Service: route server, all fine", IPXManagerClass::Instance.BadConnection == -1);

	// While a host is being chosen the router's messages wait.
	SessionClass::Instance.ChoosingHost = true;
	world.Second.Service_Receive_Queue();
	winsock.Arrive(Global(SecondMagic, 1, std::string(reinterpret_cast<char const *>(change), 6)), world.C);
	IPXManagerClass::Instance.Service();
	Check("Service: choosing a host", EventClass::OutList.Count == 1 && Received(world.Second) == 1
		&& (world.Second.Queue->Get_Receive(0)->Flags & CommBufferClass::FlagDone) == 0);
	HouseClass::CurrentPlayer = savedPlayer;
}

void TestEventAddress()
{
	// An Internet game past frame 8: an event 0x19 packet from an address
	// no connection has gives the nodes (from the second) of house 2 and
	// house 2's connection that address.
	World world;
	FakeWinsock & winsock = *world.Winsock;
	SessionClass::Instance.GameMode = 4;
	world.Nodes[0].HouseIndex = 2;
	std::string data(4, '\0');
	data[0] = 0x19;
	data[2] = 2;
	Unsorted::CurrentFrame = 8;
	winsock.Arrive(Private(1, 0, 0, data), world.C);
	IPXManagerClass::Instance.Service();
	Check("Service: not before frame 9", std::memcmp(world.Nodes[1].Address, &world.B, 12) == 0
		&& world.Players[1]->Address == world.B);
	Unsorted::CurrentFrame = 9;
	Unsorted::ScenarioInit = 1;
	winsock.Arrive(Private(1, 0, 0, data), world.C);
	IPXManagerClass::Instance.Service();
	Check("Service: not while a scenario starts", std::memcmp(world.Nodes[1].Address, &world.B, 12) == 0);
	Unsorted::ScenarioInit = 0;
	winsock.Arrive(Private(0, 0, 0, data), world.C);
	IPXManagerClass::Instance.Service();
	Check("Service: an acknowledged packet is not looked at", std::memcmp(world.Nodes[1].Address, &world.B, 12) == 0);
	winsock.Arrive(Private(1, 0, 0, data), world.C);
	IPXManagerClass::Instance.Service();
	Check("Service: the node's address", std::memcmp(world.Nodes[1].Address, &world.C, 12) == 0);
	Check("Service: the first node not looked at", std::memcmp(world.Nodes[0].Address, &world.A, 12) == 0);
	Check("Service: the connection's address", world.Players[1]->Address == world.C
		&& world.Players[0]->Address == world.A);
	Check("Service: nobody took the packets", Received(*world.Players[0]) == 0 && Received(*world.Players[1]) == 0);
}

void TestTranslation()
{
	// Over protocol 2 (the port in the network number's first word) in an
	// Internet game through a router: Bob's node is at C, port 0x1F90; a
	// packet of event 0x27 naming him comes from C, port 0x2000.
	World world;
	FakeWinsock & winsock = *world.Winsock;
	IPXAddressClass::SetProtocol(IPXAddressClass::ProtocolPort);
	SessionClass & session = SessionClass::Instance;
	session.GameMode = 4;
	session.UseRouter = true;
	session.InLobby = true;
	IPXAddressClass bob(Net, NodeC, 0x1F90);
	std::memcpy(world.Nodes[1].Address, &bob, 12);
	world.Nodes[1].HouseIndex = 1;
	session.Ports[1] = 0x1F90;
	OwnerTalkClass::ConnectionListStruct * record = new OwnerTalkClass::ConnectionListStruct;
	record->ID = 1;
	record->Port = 0x1F90;
	OwnerTalkClass::Instance.Connections.AddItem(record);
	unsigned char const zeroNet[4] = {};
	IPXAddressClass const from(zeroNet, NodeC, 0);

	// From the node's own port: nothing to translate.
	std::string data(0x30, '\0');
	int const event = 0x27;
	std::memcpy(&data[0], &event, 4);
	std::memcpy(&data[4], "bob", 3);
	winsock.Arrive(Global(GlobalMagic, 0, data), from, 0x1F90);
	world.Global.Init();
	IPXManagerClass::Instance.Service();
	Check("Service: the same port", session.Ports[1] == 0x1F90 && record->Port == 0x1F90);

	winsock.Arrive(Global(GlobalMagic, 1, data), from, 0x2000);
	IPXManagerClass::Instance.Service();
	Check("Service: the node's port", session.Ports[1] == 0x2000);
	unsigned char const moved[2] = {0x00, 0x20};
	Check("Service: the node's address", std::memcmp(world.Nodes[1].Address, moved, 2) == 0
		&& std::memcmp(world.Nodes[1].Address + 4, NodeC, 6) == 0);
	Check("Service: the route server's record", record->Port == 0x2000
		&& std::memcmp(record->Address, NodeC, 4) == 0);
	Check("Service: the connection of that name", world.Players[1]->Address.NetworkNumber[0] == 0x00
		&& world.Players[1]->Address.NetworkNumber[1] == 0x20
		&& std::memcmp(world.Players[1]->Address.NodeAddress, NodeC, 4) == 0);
	Check("Service: the global channel took both", Received(world.Global) == 2);

	// Another event is not looked at.
	int const other = 0x28;
	std::memcpy(&data[0], &other, 4);
	winsock.Arrive(Global(GlobalMagic, 2, data), from, 0x3000);
	IPXManagerClass::Instance.Service();
	Check("Service: another event", session.Ports[1] == 0x2000);
}

void TestRow()
{
	NodeNameType me{};
	NodeNameType bob{};
	NodeNameType rowBob{};
	NodeNameType rowCy{};
	std::memcpy(me.Name, u"Me", sizeof(u"Me"));
	std::memcpy(bob.Name, u"Bob", sizeof(u"Bob"));
	std::memcpy(rowBob.Name, u"BOB", sizeof(u"BOB"));
	std::memcpy(rowCy.Name, u"Cy", sizeof(u"Cy"));
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&bob);
	SessionClass & session = SessionClass::Instance;
	// Every row is filled: an empty row's null name goes to _stricmp in
	// the executable (FIX RowOfNodeEmptyRow).
	NodeNameType other{};
	std::memcpy(other.Name, u"Zed", sizeof(u"Zed"));
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = &other;
	}
	session.PlayerRowNodes[1] = &rowCy;
	session.PlayerRowNodes[3] = &rowBob;
	session.PlayerRowNodes[5] = &bob;
	Check("Row_Of_Node: the first row of the name, any case", session.Row_Of_Node(1) == 3);
	Check("Row_Of_Node: none", session.Row_Of_Node(0) == 0);
	session.PlayerRowNodes[0] = &me;
	Check("Row_Of_Node: row 0", session.Row_Of_Node(0) == 0);
	if constexpr (Fixes::Enabled) {
		// Empty rows match nothing.
		session.PlayerRowNodes[2] = nullptr;
		session.PlayerRowNodes[3] = nullptr;
		Check("Row_Of_Node: empty rows passed over", session.Row_Of_Node(1) == 5);
	}
	for (NodeNameType *& row : session.PlayerRowNodes) {
		row = nullptr;
	}
	NodeNameType::Array.Clear();
}

} // namespace

int main()
{
	TestNoInterface();
	TestSorting();
	TestOverflow();
	TestRouteServer();
	TestEventAddress();
	TestTranslation();
	TestRow();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("ok\n");
	return 0;
}
