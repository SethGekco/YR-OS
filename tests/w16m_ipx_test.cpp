// The network manager's life cycle (IPXManagerClass), wave 16b middle:
// the constructor with its throwaway IPX interface (counted through the
// Windows sockets shim), the destructors, Init with the channels it makes,
// the connections it makes and the route server forwarding, and the
// empty base ConnManClass. Expected values by hand from the disassembly.
#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/connmanclass.h"
#include "ipx/ipxaddressclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/winsock.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

namespace {

int failures = 0;

void Check(char const * what, bool ok)
{
	if (!ok) {
		std::printf("FAIL %s\n", what);
		++failures;
	}
}

// An interface that records the slots the manager reaches and counts its
// deletions; its sockets set up already (Init answers true at once) unless
// told otherwise.
struct Recorder : WinsockInterfaceClass
{
	static int Deleted;

	explicit Recorder(bool ready = true)
	{
		WinsockInitialised = ready;
	}

	~Recorder() override
	{
		WinsockInitialised = false; // no StopListening / WSACleanup on the way out
		++Deleted;
	}

	void DiscardInBuffers() override
	{
		++DiscardedIn;
		WinsockInterfaceClass::DiscardInBuffers();
	}

	void DiscardOutBuffers() override
	{
		++DiscardedOut;
		WinsockInterfaceClass::DiscardOutBuffers();
	}

	void StopListening() override
	{
		++Stopped;
	}

	bool Open_Socket(unsigned short socket) override
	{
		OpenedSocket = socket;
		++Opens;
		return OpenAnswer;
	}

	bool StartListening() override
	{
		return true;
	}

	void Close_Sockets() override
	{
	}

	int DiscardedIn = 0;
	int DiscardedOut = 0;
	int Stopped = 0;
	int Opens = 0;
	unsigned short OpenedSocket = 0;
	bool OpenAnswer = true;
};

int Recorder::Deleted = 0;

// A connection that counts its deletions.
struct Counted : IPXConnClass
{
	static int Deleted;

	Counted()
		: IPXConnClass(1, 1, 8, 1, nullptr, 0, u"", 0)
	{
	}

	~Counted() override
	{
		++Deleted;
	}
};

int Counted::Deleted = 0;

int Startup_Fails(unsigned short, void *)
{
	return 10091; // WSASYSNOTREADY
}

bool Timed(ConnectionClass const * connection, unsigned delta, unsigned retries, unsigned timeout)
{
	return connection->RetryDelta == delta && connection->MaxRetries == retries && connection->Timeout == timeout;
}

int Startups = 0;
int Cleanups = 0;

int Startup_Counts(unsigned short version, void * data)
{
	++Startups;
	unsigned char * const bytes = static_cast<unsigned char *>(data);
	bytes[0] = static_cast<unsigned char>(version); // 1.1
	bytes[1] = static_cast<unsigned char>(version >> 8);
	return 0;
}

int Cleanup_Counts()
{
	++Cleanups;
	return 0;
}

void TestConstruction()
{
	// The static initializer's arguments (0x4E80A0).
	Recorder * old = new Recorder;
	WinsockInterfaceClass::Instance = old;
	Recorder::Deleted = 0;
	Platform::StartupHandler = &Startup_Counts;
	Platform::CleanupHandler = &Cleanup_Counts;
	{
		IPXManagerClass manager(0x1C7, 0x22E, 0xA0, 0x20, 0x8813, 0xAA04);
		// The made interface (IPXInterfaceClass) was set up (WSAStartup
		// once) and deleted (its destructor's Close: WSACleanup once).
		Check("ctor: the old interface and the made one deleted, none left", Recorder::Deleted == 1
			&& Startups == 1 && Cleanups == 1 && WinsockInterfaceClass::Instance == nullptr);
		Check("ctor: IPXStatus the interface's Init", manager.IPXStatus == 1 && manager.Listening == 0);
		Check("ctor: the sizes", manager.Glb_MaxPacketLen == 0x1C7 && manager.Ext_MaxPacketLen == 0x1C7
			&& manager.Pvt_MaxPacketLen == 0x22E && manager.Glb_NumPackets == 0xA0 && manager.Pvt_NumPackets == 0x20
			&& manager.Ext_MaxPackets == 0x20);
		Check("ctor: the product and the socket swapped", manager.ProductID == 0xAA04 && manager.Socket == 0x1388);
		Check("ctor: the timing", manager.RetryDelta == 2 && manager.MaxRetries == 0xFFFFFFFFu
			&& manager.Timeout == 60 && manager.BadConnection == -1);
		bool empty = manager.NumConnections == 0 && manager.CurConnection == 0 && manager.ConnectionNum == 0
			&& manager.GlobalChannel == nullptr && manager.IPXGlobalConn2 == nullptr
			&& manager.MulticastConnection == nullptr && manager.SendOverflows == 0 && manager.ReceiveOverflows == 0;
		for (IPXConnClass * connection : manager.Connection) {
			empty = empty && connection == nullptr;
		}
		Check("ctor: no connections", empty);
	}
	// Without Windows sockets: IPXStatus 0 (nothing to clean up).
	Platform::StartupHandler = &Startup_Fails;
	IPXManagerClass refused(1, 2, 3, 4, 0x1234, 5);
	Platform::StartupHandler = nullptr;
	Platform::CleanupHandler = nullptr;
	Check("ctor: Init failed, IPXStatus 0", refused.IPXStatus == 0 && refused.Socket == 0x3412
		&& Cleanups == 1 && WinsockInterfaceClass::Instance == nullptr);
}

void TestDestruction()
{
	Recorder * winsock = new Recorder;
	WinsockInterfaceClass::Instance = winsock;
	IPXManagerClass * manager = new IPXManagerClass;
	Counted::Deleted = 0;
	manager->Connection[0] = new Counted;
	manager->Connection[2] = new Counted;
	manager->Connection[3] = new Counted; // past NumConnections: not deleted
	Counted * spare = static_cast<Counted *>(manager->Connection[3]);
	manager->NumConnections = 3;
	manager->GlobalChannel = new IPXGlobalConnClass(2, 4, 16, 7, 0x1236);
	manager->IPXGlobalConn2 = new IPXGlobalConnClass(2, 4, 16, 7, 0xCDEF);
	manager->MulticastConnection = new Counted;
	manager->Listening = 1;
	IPXConnClass::Listening = 1;
	delete manager; // the deleting destructor
	Check("dtor: listening stopped (Close_Socket)", winsock->Stopped == 1 && IPXConnClass::Listening == 0);
	Check("dtor: the connections up to the count and the multicast one deleted", Counted::Deleted == 3);
	delete spare;

	// Not listening: the interface is not told.
	{
		IPXManagerClass quiet;
		quiet.GlobalChannel = new IPXGlobalConnClass(2, 4, 16, 7, 0x1236);
	}
	Check("dtor: not listening, nothing stopped", winsock->Stopped == 1);
	WinsockInterfaceClass::Instance = nullptr;
	delete winsock;

	ConnManClass * base = new ConnManClass;
	delete base; // 0x543100: nothing but the free
	Check("ConnManClass: no fields of its own", sizeof(ConnManClass) == 1);
}

void TestInit()
{
	Recorder * winsock = new Recorder;
	WinsockInterfaceClass::Instance = winsock;
	IPXManagerClass manager;
	manager.Glb_MaxPacketLen = 0x40;
	manager.Glb_NumPackets = 5;
	manager.Ext_MaxPacketLen = 0x30;
	manager.Ext_MaxPackets = 3;
	manager.ProductID = 0xAA04;
	manager.Socket = 0x1388;
	manager.ConnectionNum = 9;
	for (int i = 0; i < 12; ++i) {
		manager.unknown_70[i] = 0x700 + i;
	}
	manager.RetryDelta = 4;
	manager.MaxRetries = 6;
	manager.Timeout = 80;

	// Not an Internet game and no IPXStatus: 0, nothing made.
	SessionClass::Instance.GameMode = 3;
	Check("Init: no IPXStatus", manager.Init() == 0 && manager.GlobalChannel == nullptr);
	Check("Init: the queues emptied first", winsock->DiscardedIn == 1 && winsock->DiscardedOut == 1);

	// A LAN game: the old channels go, new ones are made, the socket opens.
	manager.IPXStatus = 1;
	manager.Listening = 1;
	Counted::Deleted = 0;
	manager.Connection[0] = new Counted;
	manager.NumConnections = 1;
	manager.MulticastConnection = new Counted;
	IPXConnClass::Configured = 0;
	Check("Init: a LAN game", manager.Init() == 1 && manager.Listening == 1);
	Check("Init: listening stopped first, the old connections deleted", winsock->Stopped == 1
		&& Counted::Deleted == 2 && manager.NumConnections == 0 && manager.Connection[0] == nullptr
		&& manager.MulticastConnection == nullptr);
	IPXGlobalConnClass * global = manager.GlobalChannel;
	IPXGlobalConnClass * second = manager.IPXGlobalConn2;
	Check("Init: the global channel", global != nullptr && global->Queue->MaxSend == 5
		&& global->Queue->MaxReceive == 10 && global->MaxPacketLen == 0x40 + 2 + 0x0E
		&& global->ProductID == 0xAA04 && global->MagicNum == 0x1236 && Timed(global, 4, 6, 80));
	Check("Init: the second global connection", second != nullptr && second->Queue->MaxSend == 3
		&& second->Queue->MaxReceive == 6 && second->MaxPacketLen == 0x30 + 2 + 0x0E
		&& second->MagicNum == 0xCDEF && Timed(second, 4, 6, 80));
	Check("Init: Configure's words", IPXConnClass::Configured == 1 && IPXConnClass::ConfiguredSocket == 0x1388
		&& IPXConnClass::ConfiguredValue548 == 9 && IPXConnClass::ConfiguredValue55C == 0x703
		&& IPXConnClass::ConfiguredValue578 == 0x709 && IPXConnClass::ConfiguredValue530 == 0x704
		&& IPXConnClass::ConfiguredValue508 == 0x70A && IPXConnClass::ConfiguredValue56C == 0x701);
	Check("Init: the socket opened", winsock->Opens == 1 && winsock->OpenedSocket == 0x1388);

	// The socket does not open: 0, not listening.
	manager.Listening = 0;
	winsock->OpenAnswer = false;
	Check("Init: the socket refused", manager.Init() == 0 && manager.Listening == 0 && winsock->Opens == 2
		&& manager.GlobalChannel != nullptr);

	// An Internet game: IPXStatus set, listening kept, no socket opened.
	SessionClass::Instance.GameMode = 4;
	manager.IPXStatus = 0;
	manager.Listening = 1;
	int const stops = winsock->Stopped;
	Check("Init: an Internet game", manager.Init() == 1 && manager.IPXStatus == 1 && manager.Listening == 1
		&& winsock->Opens == 2 && winsock->Stopped == stops);

	// No interface: the channels are made, 0.
	WinsockInterfaceClass::Instance = nullptr;
	manager.Listening = 0;
	Check("Init: no interface", manager.Init() == 0 && manager.GlobalChannel != nullptr && manager.Listening == 0);
	SessionClass::Instance.GameMode = 0;
	delete winsock;
}

void TestConnections()
{
	IPXManagerClass manager;
	manager.Pvt_NumPackets = 4;
	manager.Pvt_MaxPacketLen = 0x20;
	manager.ProductID = 0x1234;
	manager.RetryDelta = 3;
	manager.MaxRetries = 5;
	manager.Timeout = 70;
	unsigned char const net[4] = {1, 2, 3, 4};
	unsigned char const node[6] = {9, 8, 7, 6, 5, 4};
	IPXAddressClass const address(net, node, 0);
	Check("Create_Connection: no IPXStatus", manager.Create_Connection(2, u"ann", &address) == 0
		&& manager.NumConnections == 0);
	manager.IPXStatus = 1;
	Check("Create_Connection", manager.Create_Connection(2, u"ann", &address) == 1 && manager.NumConnections == 1);
	IPXConnClass * made = manager.Connection[0];
	Check("Create_Connection: the player's connection", made != nullptr && made->ID == 2 && made->Name[0] == u'a'
		&& made->Name[3] == 0 && made->Address == address && made->MagicNum == 0x1234
		&& made->Queue->MaxSend == 4 && made->Queue->MaxReceive == 4 && made->MaxPacketLen == 0x20 + 0x0E
		&& Timed(made, 3, 5, 70) && made->LastSeqID == 0xFFFFFFFFu);
	manager.NumConnections = 7;
	Check("Create_Connection: seven already", manager.Create_Connection(3, u"bob", &address) == 0);
	manager.NumConnections = 1;

	// The multicast connection, at the first node's address.
	NodeNameType me{};
	std::memcpy(me.Address, &address, sizeof(address));
	NodeNameType::Array.AddItem(&me);
	Check("Create_Multicast_Connection", manager.Create_Multicast_Connection() == 1);
	IPXConnClass * multicast = static_cast<IPXConnClass *>(manager.MulticastConnection);
	Check("Create_Multicast_Connection: ID -1, named, the node's address", multicast != nullptr
		&& multicast->ID == -1 && std::memcmp(multicast->Name, u"Multicast", sizeof(u"Multicast")) == 0
		&& multicast->Address == address && multicast->MagicNum == 0x1234 && Timed(multicast, 3, 5, 70));
	NodeNameType::Array.Clear();
	manager.IPXStatus = 0;
	Check("Create_Multicast_Connection: no IPXStatus", manager.Create_Multicast_Connection() == 0
		&& manager.MulticastConnection == multicast);
	// The destructor deletes them.
}

WinsockInterfaceClass::WinsockBufferType const * Last(WinsockInterfaceClass const & winsock)
{
	return winsock.OutBuffers.Count > 0 ? winsock.OutBuffers.Items[winsock.OutBuffers.Count - 1] : nullptr;
}

void TestForward()
{
	WinsockInterfaceClass * winsock = new WinsockInterfaceClass;
	WinsockInterfaceClass::Instance = winsock;
	IPXAddressClass::SetProtocol(2);
	SessionClass::Instance.GameMode = 4;
	Game::Network::UseRouteServer = true;
	int router = 0;
	OwnerTalkClass::Instance.RouterProcess = &router;
	unsigned char const ownNode[6] = {192, 168, 0, 9, 0, 0};
	IPXAddressClass const own(nullptr, ownNode, 0x1F90);
	NodeNameType me{};
	std::memcpy(me.Address, &own, sizeof(own));
	NodeNameType::Array.AddItem(&me);
	SessionClass::Instance.Ports[0] = 0x1F90;
	unsigned char const senderNode[6] = {10, 0, 0, 5, 0, 0};
	IPXAddressClass const sender(nullptr, senderNode, 0x2222);

	// A packet for the route server: to the route server process here.
	unsigned char packet[20] = {};
	for (int i = 0; i < 20; ++i) {
		packet[i] = static_cast<unsigned char>(0x40 + i);
	}
	std::uint16_t const routePort = 0x4D5;
	std::memcpy(packet + 0x0C, &routePort, 2);
	Check("Forward: to the route server process", IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0x3333));
	WinsockInterfaceClass::WinsockBufferType const * sent = Last(*winsock);
	unsigned char const loopback[12] = {0, 0, 0, 0, 0x7F, 0, 0, 1, 0, 0, 0, 0};
	Check("Forward: at 127.0.0.1 on the route server's port", sent != nullptr && winsock->OutBuffers.Count == 1
		&& std::memcmp(sent->Header, loopback, 12) == 0 && sent->SrcPort == 0x4D5 && sent->Bool2
		&& sent->BufferLen == 20);
	unsigned char const senderAddress[4] = {10, 0, 0, 5};
	std::uint16_t const senderPort = 0x3333;
	Check("Forward: the sender's address and port in the header", std::memcmp(packet + 8, senderAddress, 4) == 0
		&& std::memcmp(packet + 0x0C, &senderPort, 2) == 0 && std::memcmp(sent->Buffer, packet, 20) == 0);

	// A packet from the route server for another computer: passed on there.
	unsigned char const target[4] = {172, 16, 0, 2};
	std::memcpy(packet + 8, target, 4);
	std::uint16_t const targetPort = 0x5000;
	std::memcpy(packet + 0x0C, &targetPort, 2);
	Check("Forward: to the named computer", IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0));
	sent = Last(*winsock);
	unsigned char const to[10] = {0x00, 0x50, 0xFF, 0xFF, 172, 16, 0, 2, 0, 0};
	unsigned char const zero[6] = {};
	Check("Forward: its address and port, cleared in the header", winsock->OutBuffers.Count == 2
		&& std::memcmp(sent->Header, to, 10) == 0 && sent->SrcPort == 0x5000 && sent->Bool2
		&& std::memcmp(packet + 8, zero, 6) == 0 && std::memcmp(sent->Buffer + 8, zero, 6) == 0);

	// This computer's own address and port: kept.
	unsigned char const mine[4] = {192, 168, 0, 9};
	std::memcpy(packet + 8, mine, 4);
	std::uint16_t const ownPort = 0x1F90;
	std::memcpy(packet + 0x0C, &ownPort, 2);
	Check("Forward: for this computer, not forwarded", !IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0)
		&& winsock->OutBuffers.Count == 2 && std::memcmp(packet + 8, mine, 4) == 0);
	SessionClass::Instance.Ports[0] = 0x1F91;
	Check("Forward: the own address on another port is", IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0)
		&& winsock->OutBuffers.Count == 3);
	std::memcpy(packet + 0x0C, &ownPort, 2);
	Check("Forward: address 0, not forwarded", !IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0)
		&& winsock->OutBuffers.Count == 3);
	std::memcpy(packet + 8, mine, 4);
	std::memset(packet + 0x0C, 0, 2);
	Check("Forward: port 0, not forwarded", !IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0));
	std::memcpy(packet + 0x0C, &routePort, 2);
	OwnerTalkClass::Instance.RouterProcess = nullptr;
	Check("Forward: no route server process here", !IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0));
	OwnerTalkClass::Instance.RouterProcess = &router;
	Game::Network::UseRouteServer = false;
	Check("Forward: not over the route server", !IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0));
	Game::Network::UseRouteServer = true;
	SessionClass::Instance.GameMode = 3;
	Check("Forward: not an Internet game", !IPXManagerClass::Forward_Packet(packet, packet, 20, &sender, 0)
		&& winsock->OutBuffers.Count == 3);

	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.Ports[0] = 0;
	Game::Network::UseRouteServer = false;
	OwnerTalkClass::Instance.RouterProcess = nullptr;
	NodeNameType::Array.Clear();
	IPXAddressClass::SetProtocol(1);
	WinsockInterfaceClass::Instance = nullptr;
	winsock->DiscardOutBuffers();
	delete winsock;
}

} // namespace

int main()
{
	// VERIFIES 0x5408F0
	TestConstruction();
	// VERIFIES 0x5409F0
	// VERIFIES 0x5430E0
	// VERIFIES 0x543100
	TestDestruction();
	// VERIFIES 0x540A80
	TestInit();
	// VERIFIES 0x540DC0
	// VERIFIES 0x540E70
	TestConnections();
	// VERIFIES 0x541680
	TestForward();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
