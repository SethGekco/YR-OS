// The global (out-of-band) connection (IPXGlobalConnClass), wave 16a
// network pass: the constructor and destructor, the packets queued for an
// address, those taken in (the ring of the last acknowledged), read,
// marked and discarded, and the sends through the interface's in-memory
// queues. The CRC step (Game::Add_CRC 0x64DE80) and the peers' channel
// (OwnerTalkClass::GetChannel 0x663D60, given peer records here) are real
// since wave 16b. Expected values by hand from the disassembly.
// VERIFIES 0x53FA90
// VERIFIES 0x53FB70
// VERIFIES 0x540670
// VERIFIES 0x540610
// VERIFIES 0x540630
// VERIFIES 0x540650
// VERIFIES 0x5402D0
// VERIFIES 0x5400D0
// VERIFIES 0x540050
// VERIFIES 0x5403F0
// VERIFIES 0x53FBD0
// VERIFIES 0x53FCB0
// VERIFIES 0x53FF10
// VERIFIES 0x53FFA0
// VERIFIES 0x540030
// VERIFIES 0x540340
// VERIFIES 0x540110
#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxglobalconnclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "runtime/pending.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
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

void Set_Time(int ticks)
{
	TickStopwatch::Instance.Started = -1;
	TickStopwatch::Instance.Accumulated = ticks;
}

unsigned char const Net[4] = {1, 2, 3, 4};
unsigned char const NodeA[6] = {10, 11, 12, 13, 14, 15};
unsigned char const NodeB[6] = {20, 21, 22, 23, 24, 25};
unsigned char const NodeR[6] = {30, 31, 32, 33, 34, 35};

unsigned short const Magic = 0x3333;
unsigned short const Product = 0x00AA;

// A global packet: the header, the product id and the data.
std::string Packet(unsigned short magic, unsigned char code, unsigned id, char const * data)
{
	CommHeaderType header;
	header.MagicNumber = magic;
	header.Code = code;
	header.PacketID = id;
	std::string packet(reinterpret_cast<char const *>(&header), sizeof(header));
	packet.append(reinterpret_cast<char const *>(&Product), 2);
	return packet + data;
}

CommHeaderType Header_Of(char const * packet)
{
	CommHeaderType header;
	std::memcpy(&header, packet, sizeof(header));
	return header;
}

unsigned short Product_Of(char const * packet)
{
	unsigned short product;
	std::memcpy(&product, packet + 0x0E, 2);
	return product;
}

int Receive(IPXGlobalConnClass & connection, std::string const & packet, IPXAddressClass const & from,
	unsigned short port = 0)
{
	return connection.Receive_Packet(packet.data(), static_cast<int>(packet.size()), &from, port);
}

WinsockInterfaceClass::WinsockBufferType const * Last(DynamicVectorClass<WinsockInterfaceClass::WinsockBufferType *> const & queue)
{
	return queue.Count > 0 ? queue.Items[queue.Count - 1] : nullptr;
}

void TestConstruction()
{
	IPXGlobalConnClass connection(3, 4, 20, Product, Magic);
	Check("ctor: IPXConnClass's", connection.MaxPacketLen == 36 && connection.Queue->MaxExtraSize == 12
		&& connection.Queue->MaxReceive == 4 && connection.MagicNum == Magic && connection.Address.IsBroadcast()
		&& connection.ID == 0 && connection.Name[0] == 0 && connection.Timeout == 0x3C);
	Check("ctor: its own", connection.ProductID == Product && connection.unknown_C4 == 0 && connection.unknown_C8
		&& connection.LastCount == 4 && connection.LastIndex == 0 && connection.LastPacketIDs[0] == -1
		&& connection.LastPacketIDs[3] == -1 && connection.LastAddresses[3].IsBroadcast());
	ConnectionClass * heap = new IPXGlobalConnClass(2, 2, 8, 1, 2);
	delete heap;
}

void TestQueued()
{
	IPXAddressClass const a(Net, NodeA, 0);
	IPXGlobalConnClass connection(4, 4, 20, Product, Magic);
	connection.Init();
	Check("Send_Packet: to an address", connection.Send_Packet("hey", 3, &a, 1, 0x1234, 0) == 1);
	CommBufferClass::SendEntry const & first = connection.Queue->SendQueue[0];
	CommHeaderType header = Header_Of(first.Buffer);
	Check("Send_Packet: the header", first.BufLen == 19 && header.MagicNumber == Magic
		&& header.Code == CommHeaderType::PACKET_DATA_ACK && header.PacketID == 0 && header.Forward == 0
		&& header.Unknown08 == 0 && header.RoutePort == 0 && Product_Of(first.Buffer) == Product
		&& std::memcmp(first.Buffer + 16, "hey", 3) == 0);
	Check("Send_Packet: the address and port", first.ExtraLen == 12 && std::memcmp(first.ExtraBuffer, &a, 12) == 0
		&& first.Port == 0x1234);
	connection.Send_Packet("yo", 2, nullptr, 1, 0, 0);
	CommBufferClass::SendEntry const & second = connection.Queue->SendQueue[1];
	header = Header_Of(second.Buffer);
	IPXAddressClass broadcast;
	Check("Send_Packet: no address, broadcast and no ack", header.Code == CommHeaderType::PACKET_DATA_NOACK
		&& header.PacketID == 1 && std::memcmp(second.ExtraBuffer, &broadcast, 12) == 0);
	connection.Send_Packet("id", 2, &a, 0, 0, 55);
	Check("Send_Packet: the id given", Header_Of(connection.Queue->SendQueue[2].Buffer).PacketID == 55
		&& Header_Of(connection.Queue->SendQueue[2].Buffer).Code == CommHeaderType::PACKET_DATA_NOACK);
	char big[24] = {};
	Check("Send_Packet: too long", connection.Send_Packet(big, 21, &a, 1, 0, 0) == 0
		&& connection.Queue->SendQueued == 3);

	// ConnectionClass's slots 2, 3 and 4 (no product id, no address).
	Check("slot 2: ConnectionClass's", connection.Send_Packet("abc", 3, 1, static_cast<unsigned char>(0)) == 1
		&& connection.Queue->SendQueue[3].BufLen == 17 && connection.Queue->SendQueue[3].ExtraLen == 0
		&& std::memcmp(connection.Queue->SendQueue[3].Buffer + 14, "abc", 3) == 0 && connection.NumSendAck == 1);

	// An ack marks the first entry to be acknowledged with its id.
	Check("Receive_Packet: an ack", Receive(connection, Packet(Magic, 2, 0, ""), a) == 1
		&& (connection.Queue->SendQueue[0].Flags & CommBufferClass::FlagDone) != 0
		&& (connection.Queue->SendQueue[3].Flags & CommBufferClass::FlagDone) == 0);

	// The sends to a computer and port not yet done go.
	IPXAddressClass const sameNode(Net, NodeA, 0);
	Check("Discard_Sends_To: to a node and port", connection.Discard_Sends_To(&sameNode, 0) == 1
		&& connection.Queue->SendQueued == 3);
	Check("Discard_Sends_To: the done one stays", connection.Discard_Sends_To(&sameNode, 0x1234) == 0);

	connection.Queue->SendQueue[1].Flags |= CommBufferClass::FlagBad;
	connection.Queue->SendQueue[0].Flags |= CommBufferClass::FlagBad;
	Check("Discard_Bad_Sends: bad and not done", connection.Discard_Bad_Sends() == 1
		&& connection.Queue->SendQueued == 2 && connection.Queue->Get_Send(0) == &connection.Queue->SendQueue[0]
		&& connection.Queue->Get_Send(1) == &connection.Queue->SendQueue[3]);
}

void TestReceived(WinsockInterfaceClass & winsock)
{
	SessionClass::Instance.GameMode = 3;
	Game::Network::UseRouteServer = false;
	IPXAddressClass const a(Net, NodeA, 0);
	IPXAddressClass const b(Net, NodeB, 0);
	IPXGlobalConnClass connection(2, 3, 20, Product, Magic);
	connection.Init();

	Check("Receive_Packet: another magic number", Receive(connection, Packet(0x1111, 0, 9, "zz"), a) == 0
		&& connection.Queue->ReceiveQueued == 0);
	Set_Time(100);
	int const sentBefore = winsock.OutBuffers.Count;
	Check("Receive_Packet: to acknowledge", Receive(connection, Packet(Magic, 0, 9, "d1"), a) == 1
		&& connection.Queue->ReceiveQueued == 1 && connection.LastIndex == 1 && connection.LastPacketIDs[0] == 9
		&& connection.LastAddresses[0] == a);
	WinsockInterfaceClass::WinsockBufferType const * ack = Last(winsock.OutBuffers);
	Check("Receive_Packet: the ack sent to the sender", winsock.OutBuffers.Count == sentBefore + 1
		&& ack->BufferLen == 16 && Header_Of(ack->Buffer).Code == CommHeaderType::PACKET_ACK
		&& Header_Of(ack->Buffer).PacketID == 9 && Header_Of(ack->Buffer).MagicNumber == Magic
		&& Product_Of(ack->Buffer) == Product && std::memcmp(ack->Header, &a, 10) == 0 && ack->SrcPort == 0);
	Check("Receive_Packet: a repeat only acknowledged", Receive(connection, Packet(Magic, 0, 9, "d1"), a) == 1
		&& connection.Queue->ReceiveQueued == 1 && winsock.OutBuffers.Count == sentBefore + 2);
	Set_Time(150);
	Check("Receive_Packet: the same id from another", Receive(connection, Packet(Magic, 0, 9, "d2"), b) == 1
		&& connection.Queue->ReceiveQueued == 2 && connection.LastIndex == 2);
	Check("Receive_Packet: no ack needed", Receive(connection, Packet(Magic, 1, 4, "n3"), b) == 1
		&& connection.Queue->ReceiveQueued == 3 && winsock.OutBuffers.Count == sentBefore + 3
		&& connection.LastIndex == 2);
	Check("Receive_Packet: an unknown code", Receive(connection, Packet(Magic, 7, 4, ""), b) == 1);
	Check("Receive_Packet: no room, not acknowledged", Receive(connection, Packet(Magic, 0, 12, "x"), b) == 1
		&& connection.LastIndex == 2 && winsock.OutBuffers.Count == sentBefore + 3);

	char data[32] = {};
	int length = 0;
	IPXAddressClass from;
	unsigned short product = 0;
	Check("Get_Packet: the first", connection.Get_Packet(data, &length, &from, &product) == 1 && length == 2
		&& std::memcmp(data, "d1", 2) == 0 && product == Product && std::memcmp(&from, &a, 12) == 0);
	Check("Get_Packet: only the first is looked at", connection.Get_Packet(data, &length, &from, &product) == 0);
	int id = 0;
	Check("Get_Packet by index", connection.Get_Packet(1, data, &length, &from, &product, &id) == 1 && length == 2
		&& std::memcmp(data, "d2", 2) == 0 && id == 9 && std::memcmp(&from, &b, 12) == 0);
	Check("Get_Packet by index: not marked read", connection.Get_Packet(1, data, &length, &from, &product, nullptr) == 1);
	Check("Get_Packet by index: a read one", connection.Get_Packet(0, data, &length, &from, &product, &id) == 0);
	Check("Get_Packet by index: past the count", connection.Get_Packet(4, data, &length, &from, &product, &id) == 0);
	connection.Mark_Read(2);
	connection.Mark_Read(3);
	Check("Mark_Read", (connection.Queue->ReceiveQueue[2].Flags & CommBufferClass::FlagDone) != 0
		&& connection.Get_Packet(2, data, &length, &from, &product, &id) == 0);

	Check("Service_Receive_Queue: the read ones go", connection.Service_Receive_Queue() == 1
		&& connection.Queue->ReceiveQueued == 1 && connection.Queue->Get_Receive(0) == &connection.Queue->ReceiveQueue[1]);
	// The slot past the count names entry 0 once closed up (here free).
	Check("Get_Packet by index: the count itself", connection.Get_Packet(1, data, &length, &from, &product, &id) == 0);

	// Older than 30 ticks at 181: the one of time 150 goes, its id forgotten
	// in the ring (the first 9 there, the sender's or not); that of 170 stays.
	Set_Time(170);
	connection.Queue->Queue_Receive(Packet(Magic, 0, 21, "e").data(), 17, &a, 12);
	Set_Time(181);
	connection.Discard_Old_Receives(30);
	Check("Discard_Old_Receives", connection.Queue->ReceiveQueued == 1 && connection.LastPacketIDs[0] == -1
		&& connection.LastPacketIDs[1] == 9 && Header_Of(connection.Queue->Get_Receive(0)->Buffer).PacketID == 21);

	// ConnectionClass's slots 3 and 4.
	IPXGlobalConnClass plain(2, 3, 20, Product, Magic);
	plain.Init();
	std::string noack = Packet(Magic, 1, 3, "p");
	Check("slot 3: ConnectionClass's", plain.Receive_Packet(noack.data(), static_cast<int>(noack.size())) == 1
		&& plain.NumRecNoAck == 1);
	Check("slot 4: ConnectionClass's", plain.Get_Packet(data, &length) == 1 && length == 3
		&& std::memcmp(data, "\xAA\x00p", 3) == 0);

	// The second global connection acknowledges through the alternate socket.
	IPXManagerClass::Instance.IPXGlobalConn2 = &plain;
	int const altBefore = winsock.AltOutBuffers.Count;
	Receive(plain, Packet(Magic, 0, 5, "s"), a, 0);
	Check("Receive_Packet: the second's ack", winsock.AltOutBuffers.Count == altBefore + 1);
	IPXManagerClass::Instance.IPXGlobalConn2 = nullptr;
}

void TestSend(WinsockInterfaceClass & winsock)
{
	IPXAddressClass const a(Net, NodeA, 0);
	IPXAddressClass const broadcast;
	IPXGlobalConnClass connection(2, 2, 20, Product, Magic);
	connection.Init();
	SessionClass::Instance.GameMode = 3;
	Game::Network::UseRouteServer = false;

	unsigned char packet[18];
	for (int i = 0; i < 18; ++i) {
		packet[i] = static_cast<unsigned char>(0x41 + i);
	}
	Check("Send: the broadcast address", connection.Send(packet, 18, &broadcast, 12, false, 5) == 1
		&& Last(winsock.OutBuffers)->IsBroadcast && Last(winsock.OutBuffers)->BufferLen == 18);
	Check("Send: to an address", connection.Send(packet, 18, &a, 12, false, 0x77) == 1);
	WinsockInterfaceClass::WinsockBufferType const * sent = Last(winsock.OutBuffers);
	unsigned char zero[6] = {};
	Check("Send_To: the address, the port, the header bytes cleared", !sent->IsBroadcast && sent->SrcPort == 0x77
		&& std::memcmp(sent->Header, &a, 12) == 0 && std::memcmp(sent->Buffer + 8, zero, 6) == 0 && !sent->Bool2);

	connection.unknown_C4 = 1;
	std::memcpy(connection.unknown_BA, Net, 4);
	unsigned char const translated[4] = {7, 7, 7, 7};
	std::memcpy(connection.unknown_BE, translated, 4);
	connection.Send(packet, 18, &a, 12, false, 0x77);
	sent = Last(winsock.OutBuffers);
	Check("Send: the network number translated in a LAN game, no port",
		std::memcmp(sent->Header, translated, 4) == 0 && std::memcmp(sent->Header + 4, NodeA, 6) == 0
		&& sent->SrcPort == 0);
	connection.unknown_C4 = 0;
	connection.unknown_C8 = false;
	connection.Send(packet, 18, &a, 12, true, 0);
	Check("Send_To: not through the route server, the buffer says so", Last(winsock.AltOutBuffers)->Bool2);
	connection.unknown_C8 = true;

	// Over the route server: the channel of the player the address is.
	OwnerTalkClass::ConnectionListStruct peer{};
	peer.ID = 3;
	peer.Channel = 5;
	OwnerTalkClass::Instance.Connections.AddItem(&peer);
	SessionClass::Instance.GameMode = 4;
	Game::Network::UseRouteServer = true;
	RouteServer::Address = IPXAddressClass(Net, NodeR, 0);
	RouteServer::OwnPort = 0x2100;
	NodeNameType me{};
	NodeNameType them{};
	IPXAddressClass const mine(Net, NodeB, 0);
	std::memcpy(me.Address, &mine, sizeof(mine));
	std::memcpy(them.Address, &a, sizeof(a));
	me.HouseIndex = 0;
	them.HouseIndex = 3;
	NodeNameType::Array.AddItem(&me);
	NodeNameType::Array.AddItem(&them);
	packet[3] = 0;
	connection.Send(packet, 18, &a, 12, false, 0x77);
	sent = Last(winsock.OutBuffers);
	std::uint16_t routePort = 0;
	std::memcpy(&routePort, sent->Buffer + 0x0C, 2);
	Check("Send_To: the channel of the address's player (house 3)", sent->Buffer[3] == 5);
	Check("Send_To: to the route server", std::memcmp(sent->Header, &RouteServer::Address, 12) == 0
		&& sent->SrcPort == 0x2100 && routePort == 0x4D5 && std::memcmp(sent->Buffer + 8, zero, 4) == 0);
	// GetChannel answers -1 (never 0, so never the 1 of a 0 answer) for
	// house -1 and for a peer without a channel.
	packet[3] = 0;
	IPXAddressClass const stranger(Net, NodeR, 0);
	connection.Send(packet, 18, &stranger, 12, false, 0);
	Check("Send_To: an address of no player, 0xFF",
		static_cast<unsigned char>(Last(winsock.OutBuffers)->Buffer[3]) == 0xFF);
	peer.Channel = 0;
	packet[3] = 0;
	connection.Send(packet, 18, &a, 12, false, 0);
	Check("Send_To: a peer without a channel, 0xFF",
		static_cast<unsigned char>(Last(winsock.OutBuffers)->Buffer[3]) == 0xFF);
	packet[3] = 2;
	connection.Send(packet, 18, &a, 12, false, 0);
	Check("Send_To: a Forward byte given", Last(winsock.OutBuffers)->Buffer[3] == 2);
	connection.Send(packet, 18, &a, 12, true, 0x99);
	sent = Last(winsock.AltOutBuffers);
	Check("Send_To: the alternate socket, not routed", sent->SrcPort == 0x99 && std::memcmp(sent->Header, &a, 10) == 0);

	OwnerTalkClass::Instance.Connections.Clear();
	NodeNameType::Array.Clear();
	RouteServer::Address = IPXAddressClass();
	RouteServer::OwnPort = 0;
	Game::Network::UseRouteServer = false;
	SessionClass::Instance.GameMode = 0;
}

} // namespace

int main()
{
	WinsockInterfaceClass * winsock = new WinsockInterfaceClass;
	WinsockInterfaceClass::Instance = winsock;
	TestConstruction();
	TestQueued();
	TestReceived(*winsock);
	TestSend(*winsock);
	WinsockInterfaceClass::Instance = nullptr;
	winsock->DiscardOutBuffers();
	delete winsock;
	if (failures != 0) {
		std::printf("%d failure(s)\n", failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
