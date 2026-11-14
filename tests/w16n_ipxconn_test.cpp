// The connection to one other player (IPXConnClass), wave 16a network
// pass: the constructor and destructor, the socket statics and the packets
// it sends through the interface's in-memory queues (LAN, Internet with and
// without the route server), and SessionClass::Port_Of_House. The CRC step
// (Game::Add_CRC 0x64DE80) and the peers' channel (OwnerTalkClass::
// GetChannel 0x663D60, given a peer record here) are real since wave 16b.
// Expected values by hand from the disassembly.
// VERIFIES 0x53F430
// VERIFIES 0x53F850
// VERIFIES 0x53F4F0
// VERIFIES 0x53F540
// VERIFIES 0x53F5B0
// VERIFIES 0x53F830
// VERIFIES 0x53F5D0
// VERIFIES 0x53F650
// VERIFIES 0x69BC20
// VERIFIES 0x69BBF0
#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "platform/winsock.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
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

// An interface whose slot 15 opens what it is told to.
class FakeWinsock : public WinsockInterfaceClass
{
public:
	bool Open_Socket(unsigned short socket) override
	{
		Opened = socket;
		return OpenAnswer;
	}

	unsigned short Opened = 0;
	bool OpenAnswer = true;
};

struct Select
{
	int Socket;
	unsigned Message;
	long Events;
};

std::vector<Select> selects;
int selectAnswer = 0;
std::vector<int> closed;

int Record_Select(int socket, void *, unsigned message, long events)
{
	selects.push_back({socket, message, events});
	return selectAnswer;
}

int Record_Close(int socket)
{
	closed.push_back(socket);
	return 0;
}

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};
unsigned char const NodeR[6] = {30, 31, 32, 33, 34, 35};

WinsockInterfaceClass::WinsockBufferType const * Last(DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *> const & queue)
{
	return queue.Count > 0 ? queue.Items[queue.Count - 1] : nullptr;
}

// A packet of 0x0E header bytes 0x11 .. 0x1E and two bytes of data.
struct Wire
{
	unsigned char Bytes[16];
	Wire()
	{
		for (int i = 0; i < 16; ++i) {
			Bytes[i] = static_cast<unsigned char>(0x11 + i);
		}
	}
};

bool Header_Bytes_Cleared(WinsockInterfaceClass::WinsockBufferType const * sent)
{
	unsigned char zero[6] = {};
	return std::memcmp(sent->Buffer + 8, zero, 6) == 0;
}

void TestConstruction()
{
	IPXAddressClass const address(Net, NodeA, 0);
	WideChar name[50] = {};
	for (int i = 0; i < 45; ++i) {
		name[i] = static_cast<WideChar>(u'a' + i % 26);
	}
	IPXConnClass connection(4, 3, 20, 0x2222, &address, 2, name, 0);
	Check("ctor: the address and its node", std::memcmp(&connection.Address, &address, 10) == 0
		&& std::memcmp(connection.Node, NodeA, 6) == 0);
	Check("ctor: the id and the name cut at 39", connection.ID == 2 && connection.Name[0] == u'a'
		&& connection.Name[38] == name[38] && connection.Name[39] == 0);
	Check("ctor: ConnectionClass's", connection.MaxPacketLen == 34 && connection.MagicNum == 0x2222
		&& connection.RetryDelta == 2 && connection.MaxRetries == 0xFFFFFFFFu && connection.Timeout == 0x3C
		&& connection.Queue->MaxSend == 4 && connection.unknown_60 == 0);
	IPXConnClass bare(1, 1, 8, 1, nullptr, 0, u"bob", 0);
	Check("ctor: no address, the broadcast one", bare.Address.IsBroadcast() && bare.Name[2] == u'b'
		&& bare.Name[3] == 0);
	ConnectionClass * heap = new IPXConnClass(2, 2, 8, 1, &address, 1, u"x", 0);
	delete heap;
}

void TestStatics()
{
	IPXConnClass::Configure(0x5150, 1, 2, 3, 4, 5, 6);
	Check("Configure", IPXConnClass::ConfiguredSocket == 0x5150 && IPXConnClass::ConfiguredValue548 == 1
		&& IPXConnClass::ConfiguredValue55C == 2 && IPXConnClass::ConfiguredValue578 == 3
		&& IPXConnClass::ConfiguredValue530 == 4 && IPXConnClass::ConfiguredValue508 == 5
		&& IPXConnClass::ConfiguredValue56C == 6 && IPXConnClass::Configured == 1);

	FakeWinsock * winsock = new FakeWinsock;
	WinsockInterfaceClass::Instance = winsock;
	Platform::AsyncSelectHandler = Record_Select;
	Platform::CloseSocketHandler = Record_Close;
	IPXConnClass::NetCard = 3;
	selects.clear();
	Check("Open_Socket: opened and listening", IPXConnClass::Open_Socket() == 1 && winsock->NetCard == 3
		&& winsock->Opened == 0x5150 && IPXConnClass::SocketOpened == 1 && IPXConnClass::Listening == 1
		&& selects.size() == 1 && selects[0].Socket == -1 && selects[0].Events == 3);

	IPXConnClass::Listening = 0;
	selectAnswer = -1;
	winsock->Socket = 7;
	closed.clear();
	Check("Open_Socket: not listening, the sockets closed", IPXConnClass::Open_Socket() == 0
		&& IPXConnClass::SocketOpened == 0 && IPXConnClass::Listening == 0 && closed.size() == 1
		&& closed[0] == 7 && winsock->Socket == -1);
	selectAnswer = 0;
	winsock->OpenAnswer = false;
	selects.clear();
	Check("Open_Socket: not opened", IPXConnClass::Open_Socket() == 0 && IPXConnClass::SocketOpened == 0
		&& selects.empty());

	int window = 0;
	Game::hWnd = &window;
	winsock->Socket = 9;
	IPXConnClass::Listening = 1;
	selects.clear();
	Check("Close_Socket", IPXConnClass::Close_Socket() == 1 && IPXConnClass::Listening == 0 && selects.size() == 1
		&& selects[0].Socket == 9 && selects[0].Message == 0 && selects[0].Events == 0);
	Game::hWnd = nullptr;

	unsigned char const data[5] = {5, 6, 7, 8, 9};
	Check("Broadcast", IPXConnClass::Broadcast(data, 5) == 1 && winsock->OutBuffers.Count == 1
		&& winsock->OutBuffers.Items[0]->IsBroadcast && winsock->OutBuffers.Items[0]->BufferLen == 5
		&& std::memcmp(winsock->OutBuffers.Items[0]->Buffer, data, 5) == 0);
	winsock->DiscardOutBuffers();
	WinsockInterfaceClass::Instance = nullptr;
	IPXConnClass::Listening = 1;
	Check("Close_Socket: no interface", IPXConnClass::Close_Socket() == 1 && IPXConnClass::Listening == 0);
	Check("Broadcast: no interface", IPXConnClass::Broadcast(data, 5) == 1);
	delete winsock;
	Platform::AsyncSelectHandler = nullptr;
	Platform::CloseSocketHandler = nullptr;
}

void TestSend()
{
	WinsockInterfaceClass * winsock = new WinsockInterfaceClass;
	WinsockInterfaceClass::Instance = winsock;
	IPXAddressClass const address(Net, NodeA, 0);
	IPXConnClass connection(2, 2, 20, 0x2222, &address, 2, u"ann", 0);
	IPXManagerClass & manager = IPXManagerClass::Instance;
	manager.Connection[0] = &connection;
	manager.NumConnections = 1;

	// The route server's peer list: the connection's player (ID 2) has
	// channel 7.
	OwnerTalkClass::ConnectionListStruct farPeer{};
	farPeer.ID = 5;
	farPeer.Channel = 4;
	OwnerTalkClass::ConnectionListStruct peer{};
	peer.ID = 2;
	peer.Channel = 7;
	OwnerTalkClass::Instance.Connections.AddItem(&farPeer);
	OwnerTalkClass::Instance.Connections.AddItem(&peer);

	// A LAN game: to the connection's address, no port, +0x08 .. +0x0D cleared.
	SessionClass::Instance.GameMode = 3;
	Game::Network::UseRouteServer = false;
	Wire lan;
	Check("Send: sent", connection.Send(lan.Bytes, 16, nullptr, 0, false, 77) == 1 && winsock->OutBuffers.Count == 1);
	WinsockInterfaceClass::WinsockBufferType const * sent = Last(winsock->OutBuffers);
	Check("Send: to the connection's address", std::memcmp(sent->Header, &connection.Address, 12) == 0
		&& sent->SrcPort == 0 && sent->BufferLen == 16 && !sent->Bool2 && !sent->IsBroadcast);
	Check("Send: the header bytes cleared", Header_Bytes_Cleared(sent) && sent->Buffer[3] == 0x14
		&& sent->Buffer[14] == 0x1F);
	Wire alternate;
	connection.Send(alternate.Bytes, 16, nullptr, 0, true, 0);
	Check("Send: the alternate socket", winsock->AltOutBuffers.Count == 1 && winsock->OutBuffers.Count == 1);

	unsigned char const network[4] = {9, 9, 9, 9};
	Wire other;
	connection.Send_To(other.Bytes, 16, &address, network, false, 0);
	sent = Last(winsock->OutBuffers);
	IPXAddressClass const translated(network, NodeA, 0);
	Check("Send_To: another network number", std::memcmp(sent->Header, &translated, 10) == 0);

	// Over the route server.
	SessionClass::Instance.GameMode = 4;
	Game::Network::UseRouteServer = true;
	RouteServer::Address = IPXAddressClass(Net, NodeR, 0);
	RouteServer::OwnPort = 0x2000;
	NodeNameType me{};
	NodeNameType them{};
	IPXAddressClass const mine(Net, NodeB, 0);
	std::memcpy(me.Address, &mine, sizeof(mine));
	me.HouseIndex = 5;
	them.HouseIndex = 2;
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&them);

	Wire routed;
	routed.Bytes[3] = 0;
	Check("Send_To: routed", connection.Send_To(routed.Bytes, 16, &address, nullptr, false, 0) == 1);
	sent = Last(winsock->OutBuffers);
	std::uint16_t routePort = 0;
	std::memcpy(&routePort, sent->Buffer + 0x0C, 2);
	unsigned char zero[4] = {};
	Check("Send_To: the channel of the player's peer", sent->Buffer[3] == 7);
	Check("Send_To: to the route server's address and the own port",
		std::memcmp(sent->Header, &RouteServer::Address, 12) == 0 && sent->SrcPort == 0x2000 && routePort == 0x4D5
		&& std::memcmp(sent->Buffer + 8, zero, 4) == 0);
	Wire forwarded;
	forwarded.Bytes[3] = 3;
	connection.Send_To(forwarded.Bytes, 16, &address, nullptr, false, 0);
	Check("Send_To: a Forward byte given is kept", Last(winsock->OutBuffers)->Buffer[3] == 3);
	// A peer without a channel answers -1 (never 0): that byte is sent.
	peer.Channel = 0;
	Wire lost;
	lost.Bytes[3] = 0;
	int const before = winsock->OutBuffers.Count;
	Check("Send_To: no channel, sent with 0xFF", connection.Send_To(lost.Bytes, 16, &address, nullptr, false, 0) == 1
		&& winsock->OutBuffers.Count == before + 1
		&& static_cast<unsigned char>(Last(winsock->OutBuffers)->Buffer[3]) == 0xFF);
	peer.Channel = 7;

	// This computer is the route server: its port, not routed.
	std::memcpy(me.Address, &RouteServer::Address, sizeof(IPXAddressClass));
	Wire own;
	connection.Send_To(own.Bytes, 16, &address, nullptr, false, 0);
	sent = Last(winsock->OutBuffers);
	Check("Send_To: the route server itself", sent->SrcPort == 0x4D5 && Header_Bytes_Cleared(sent)
		&& std::memcmp(sent->Header, &RouteServer::Address, 12) == 0);
	Wire viaAlternate;
	connection.Send_To(viaAlternate.Bytes, 16, &address, nullptr, true, 0);
	sent = Last(winsock->AltOutBuffers);
	Check("Send_To: the alternate socket is not routed", sent->SrcPort == 0
		&& std::memcmp(sent->Header, &address, 10) == 0 && Header_Bytes_Cleared(sent));

	// An Internet game without the route server: the port of the player's
	// node (house 2, the second node).
	Game::Network::UseRouteServer = false;
	SessionClass::Instance.Ports[1] = 0x1F90;
	Wire direct;
	connection.Send_To(direct.Bytes, 16, &address, nullptr, false, 0);
	Check("Send_To: the player's port", Last(winsock->OutBuffers)->SrcPort == 0x1F90);
	IPXConnClass multicast(2, 2, 20, 0x2222, &address, 9, u"", 0);
	manager.MulticastConnection = &multicast;
	Wire many;
	multicast.Send_To(many.Bytes, 16, &address, nullptr, false, 0);
	Check("Send_To: the multicast connection's port", Last(winsock->OutBuffers)->SrcPort == 0x2000);
	RouteServer::OwnPort = 0x10000;
	multicast.Send_To(many.Bytes, 16, &address, nullptr, false, 0);
	Check("Send_To: none when its low word is 0", Last(winsock->OutBuffers)->SrcPort == 0);
	IPXConnClass stranger(2, 2, 20, 0x2222, &address, 2, u"", 0);
	stranger.Send_To(many.Bytes, 16, &address, nullptr, false, 0);
	Check("Send_To: a connection of no channel, no port", Last(winsock->OutBuffers)->SrcPort == 0);

	WinsockInterfaceClass::Instance = nullptr;
	Check("Send_To: no interface", connection.Send_To(many.Bytes, 16, &address, nullptr, false, 0) == 1);

	manager.Connection[0] = nullptr;
	manager.NumConnections = 0;
	manager.MulticastConnection = nullptr;
	OwnerTalkClass::Instance.Connections.Clear();
	NodeNameType::Array.Clear();
	SessionClass::Instance.GameMode = 0;
	SessionClass::Instance.Ports[1] = 0;
	RouteServer::OwnPort = 0;
	RouteServer::Address = IPXAddressClass();
	winsock->DiscardOutBuffers();
	delete winsock;
}

void TestPortOfHouse()
{
	NodeNameType nodes[3] = {};
	nodes[0].HouseIndex = 4;
	nodes[1].HouseIndex = 1;
	nodes[2].HouseIndex = 4;
	for (NodeNameType & node : nodes) {
		NodeNameType::Array.AddItem(&node);
	}
	SessionClass & session = SessionClass::Instance;
	session.Ports[0] = 100;
	session.Ports[1] = 200;
	session.Ports[2] = 300;
	Check("Port_Of_House: the first node of the house", session.Port_Of_House(4) == 100);
	Check("Port_Of_House: by node slot", session.Port_Of_House(1) == 200);
	Check("Port_Of_House: no node", session.Port_Of_House(3) == 0);
	NodeNameType::Array.Clear();
	for (int i = 0; i < 8; ++i) {
		session.Ports[i] = static_cast<unsigned short>(10 + i);
	}
	session.Remove_Port(2);
	Check("Remove_Port: the later ones down one, the last kept", session.Ports[1] == 11 && session.Ports[2] == 13
		&& session.Ports[6] == 17 && session.Ports[7] == 17);
	session.Remove_Port(7);
	Check("Remove_Port: the last slot, nothing", session.Ports[6] == 17 && session.Ports[7] == 17);
	for (unsigned short & port : session.Ports) {
		port = 0;
	}
}

} // namespace

int main()
{
	TestConstruction();
	TestStatics();
	TestSend();
	TestPortOfHouse();
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
