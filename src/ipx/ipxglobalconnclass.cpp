#include "ipx/ipxglobalconnclass.h"

#include "game/globals.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxmanagerclass.h"
#include "messagelist/messagelistclass.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstring>

namespace {

CommHeaderType Read_Header(void const * packet)
{
	CommHeaderType header;
	std::memcpy(&header, packet, sizeof(header));
	return header;
}

// The global packet's product id, after the connection header.
unsigned short Read_Product(void const * packet)
{
	unsigned short product;
	std::memcpy(&product, static_cast<char const *>(packet) + 0x0E, 2);
	return product;
}

IPXAddressClass Read_Address(void const * extra)
{
	IPXAddressClass address;
	std::memcpy(&address, extra, sizeof(address));
	return address;
}

bool Is_Second_Global(ConnectionClass const * connection)
{
	return connection == IPXManagerClass::Instance.IPXGlobalConn2; // 0xA8EA0C
}

// The empty wide string at 0x887734 every global connection is named.
WideChar const EmptyName[] = u"";

} // namespace

// gamemd 0x53FA90 IPXGlobalConnClass::IPXGlobalConnClass(int, int, int, unsigned short, unsigned short) (?)
IPXGlobalConnClass::IPXGlobalConnClass(int numsend, int numreceive, int maxlen, unsigned short productid,
	unsigned short magicnum)
	: IPXConnClass(numsend, numreceive, maxlen + 2, magicnum, nullptr, 0, EmptyName, 0x0C) // 0x53F430
{
	ProductID = productid; // +0xB8
	unknown_C4 = 0;
	unknown_C8 = true;
	LastCount = numreceive; // +0xD4
	LastPacketIDs = new int[numreceive > 0 ? numreceive : 0]; // +0xD0
	LastAddresses = new IPXAddressClass[numreceive > 0 ? numreceive : 0]; // +0xCC; each 0x53ECB0
	for (int i = 0; i < LastCount; ++i) {
		LastPacketIDs[i] = -1;
	}
	LastIndex = 0; // +0xD8
}

// gamemd 0x53FB70 IPXGlobalConnClass::~IPXGlobalConnClass()
// gamemd 0x540670 IPXGlobalConnClass::~IPXGlobalConnClass() (the deleting one, slot 0)
IPXGlobalConnClass::~IPXGlobalConnClass()
{
	if (LastPacketIDs != nullptr) {
		delete[] LastPacketIDs; // 0x7C8B3D
		LastPacketIDs = nullptr;
	}
	if (LastAddresses != nullptr) {
		delete[] LastAddresses;
		LastAddresses = nullptr;
	}
	// Then ConnectionClass's (0x48BEE0).
}

// gamemd 0x540610 IPXGlobalConnClass::Send_Packet(void *, int, int, char)
int IPXGlobalConnClass::Send_Packet(void const * buf, int buflen, int ack_req, unsigned char forward)
{
	return ConnectionClass::Send_Packet(buf, buflen, ack_req, forward); // 0x48BF40
}

// gamemd 0x540630 IPXGlobalConnClass::Receive_Packet(void *, int)
int IPXGlobalConnClass::Receive_Packet(void const * buf, int buflen)
{
	return ConnectionClass::Receive_Packet(buf, buflen); // 0x48C040
}

// gamemd 0x540650 IPXGlobalConnClass::Get_Packet(void *, int *)
int IPXGlobalConnClass::Get_Packet(void * buf, int * buflen)
{
	return ConnectionClass::Get_Packet(buf, buflen); // 0x48C320
}

// gamemd 0x5402D0 IPXGlobalConnClass::Discard_Bad_Sends() (?)
int IPXGlobalConnClass::Discard_Bad_Sends()
{
	int discarded = 0;
	for (int i = 0; i < Queue->SendQueued; ++i) {
		CommBufferClass::SendEntry * entry = Queue->Get_Send(i); // read unchecked in the executable
		if (entry == nullptr) {
			continue;
		}
		if ((entry->Flags & CommBufferClass::FlagBad) != 0 && (entry->Flags & CommBufferClass::FlagDone) == 0) {
			// The executable takes the entry out into 1,024 bytes of stack
			// (and its address into twelve) and drops it; nothing is copied
			// here (a packet over 1,024 bytes would overrun that buffer).
			Queue->UnQueue_Send(nullptr, nullptr, i, nullptr, nullptr, nullptr); // 0x48B570
			--i;
			++discarded;
		}
	}
	return discarded;
}

// gamemd 0x5400D0 IPXGlobalConnClass::Service_Receive_Queue()
int IPXGlobalConnClass::Service_Receive_Queue()
{
	for (int i = 0; i < Queue->ReceiveQueued; ++i) {
		CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(i); // unchecked in the executable
		if (entry != nullptr && (entry->Flags & CommBufferClass::FlagDone) != 0) {
			Queue->UnQueue_Receive(nullptr, nullptr, i, nullptr, nullptr); // 0x48B890
			--i;
		}
	}
	return 1;
}

// gamemd 0x540050 IPXGlobalConnClass::Send(void *, int, void *, int, bool, unsigned short) (?)
int IPXGlobalConnClass::Send(void const * buf, int buflen, void const * extrabuf, int, bool alternate,
	unsigned short port)
{
	IPXAddressClass const * address = static_cast<IPXAddressClass const *>(extrabuf);
	if (address->IsBroadcast()) { // 0x53EE00
		return Broadcast(buf, buflen); // 0x53F830
	}
	if (SessionClass::Instance.GameMode == 3 && unknown_C4 != 0 // 0xA8B238
		&& std::memcmp(address, unknown_BA, 4) == 0) {
		return Send_To(const_cast<void *>(buf), buflen, address, unknown_BE, alternate, 0); // slot 10
	}
	return Send_To(const_cast<void *>(buf), buflen, address, nullptr, alternate, port);
}

// gamemd 0x5403F0 IPXGlobalConnClass::Send_To(void *, int, IPXAddressClass *, void *, bool, unsigned short) (?)
int IPXGlobalConnClass::Send_To(void * buf, int buflen, IPXAddressClass const * address, void const * network,
	bool alternate, unsigned short port)
{
	unsigned char * const packet = static_cast<unsigned char *>(buf);
	IPXAddressClass to = *address;
	if (network != nullptr) {
		unsigned char ignored[4];
		unsigned char node[6];
		address->Get(ignored, node); // 0x53EDA0
		to.Set(static_cast<unsigned char const *>(network), node, 0); // 0x53ED20
	}
	int sendPort = port;
	bool routed = false;
	if (SessionClass::Instance.GameMode == 4 && !alternate && Game::Network::UseRouteServer && unknown_C8) {
		if (packet[3] == 0) {
			// The player the address (with this port) belongs to; its
			// channel, 1 when it has none.
			IPXAddressClass withPort = to;
			unsigned char net[4];
			unsigned char node[6];
			withPort.Get(net, node);
			withPort.Set(net, node, port);
			int house = -1;
			for (int i = 0; i < NodeNameType::Array.Count; ++i) { // 0xA8DA84
				IPXAddressClass const & theirs = reinterpret_cast<IPXAddressClass const &>(NodeNameType::Array.Items[i]->Address);
				if (theirs == withPort) { // 0x53EE70
					house = NodeNameType::Array.Items[i]->HouseIndex; // +0x6F
					break;
				}
			}
			char channel = OwnerTalkClass::Instance.GetChannel(house); // 0x663D60 on 0xB052D0
			if (channel == 0) { // never: GetChannel answers -1 (0xFF) for none
				channel = 1;
			}
			packet[3] = static_cast<unsigned char>(channel);
		}
		sendPort = RouteServer::Port; // 0x841F3C
		to = RouteServer::Address;    // 0xA8DBA4
		bool own = false; // the executable reads the first node unchecked
		if (NodeNameType::Array.Count > 0) {
			IPXAddressClass const & mine = reinterpret_cast<IPXAddressClass const &>(NodeNameType::Array.Items[0]->Address);
			own = to == mine && to.IsSameNode(mine); // 0x53EE70, 0x53EF30
		}
		if (!own) {
			sendPort = RouteServer::OwnPort; // 0xA8DBBC
			std::uint16_t const routePort = static_cast<std::uint16_t>(RouteServer::Port);
			std::memcpy(packet + 0x0C, &routePort, 2);
			std::memset(packet + 0x08, 0, 4);
			routed = true;
		}
	}
	if (!routed) {
		std::memset(packet + 0x0C, 0, 2);
		std::memset(packet + 0x08, 0, 4);
	}
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		WinsockInterfaceClass::Instance->WriteTo(buf, buflen, &to, 0x0C, alternate, !unknown_C8,
			static_cast<unsigned short>(sendPort)); // slot 3
	}
	return 1;
}

// gamemd 0x53FBD0 IPXGlobalConnClass::Send_Packet(void *, int, IPXAddressClass *, int, unsigned short, int) (?)
int IPXGlobalConnClass::Send_Packet(void const * buf, int buflen, IPXAddressClass const * address, int ack_req,
	unsigned short port, int id)
{
	IPXAddressClass to; // the broadcast address (0x53ECB0)
	CommHeaderType header;
	header.MagicNumber = MagicNum;
	header.Code = (ack_req == 0 || address == nullptr) ? CommHeaderType::PACKET_DATA_NOACK : CommHeaderType::PACKET_DATA_ACK;
	header.PacketID = static_cast<unsigned>(id != 0 ? id : Queue->SendTotal); // +0x2C
	header.Forward = 0;
	header.Unknown08 = 0;
	header.RoutePort = 0;
	std::memcpy(PacketBuf, &header, sizeof(header));
	std::memcpy(PacketBuf + 0x0E, &ProductID, 2); // +0xB8
	if (address != nullptr) {
		to = *address;
	}
	// The executable copies the data first and lets Queue_Send refuse a
	// packet longer than MaxPacketLen with its header, writing past the
	// buffer; refused before the copy here.
	if (buflen + 0x10 > MaxPacketLen) {
		return 0;
	}
	if (buflen > 0) {
		std::memcpy(PacketBuf + 0x10, buf, static_cast<std::size_t>(buflen));
	}
	return Queue->Queue_Send(PacketBuf, buflen + 0x10, &to, 0x0C, port); // 0x48B410
}

// gamemd 0x53FCB0 IPXGlobalConnClass::Receive_Packet(void *, int, IPXAddressClass *, unsigned short) (?)
int IPXGlobalConnClass::Receive_Packet(void const * buf, int buflen, IPXAddressClass const * address,
	unsigned short port)
{
	CommHeaderType const header = Read_Header(buf);
	if (header.MagicNumber != MagicNum) {
		return 0;
	}
	if (header.Code == CommHeaderType::PACKET_DATA_ACK) {
		IPXAddressClass from = *address;
		if (port != 0) {
			from.SetPort(port); // 0x53F200
		}
		bool seen = false;
		// The ring, as far as packets were received at all (the receive
		// total, unsigned).
		for (int i = 0; i < LastCount; ++i) {
			if (static_cast<unsigned>(Queue->ReceiveTotal) <= static_cast<unsigned>(i)) {
				break;
			}
			if (LastAddresses[i] == from && static_cast<int>(header.PacketID) == LastPacketIDs[i]) { // 0x53EE70
				seen = true;
				break;
			}
		}
		if (!seen) {
			if (Queue->Queue_Receive(buf, buflen, &from, 0x0C) == 0) { // 0x48B750
				return 1; // "Failed to queue incoming packet" (compiled out); not acknowledged
			}
			LastAddresses[LastIndex] = from;
			LastPacketIDs[LastIndex] = static_cast<int>(header.PacketID);
			if (++LastIndex >= LastCount) {
				LastIndex = 0;
			}
		}
		// The acknowledgement: 0x10 bytes from the stack, the bytes +0x08
		// to +0x0D not set by the executable (zero here).
		unsigned char ack[0x10] = {};
		CommHeaderType reply;
		reply.MagicNumber = MagicNum;
		reply.Code = CommHeaderType::PACKET_ACK;
		reply.Forward = 0;
		reply.PacketID = header.PacketID;
		std::memcpy(ack, &reply, 8);
		std::memcpy(ack + 0x0E, &ProductID, 2);
		// "Sending global ack packet to port %d" (compiled out); to the
		// address as it came (not the one with the port set).
		Send(ack, 0x10, address, 0x0C, Is_Second_Global(this), port); // slot 9
		return 1; // "Failed to ack global packet" when that answered 0
	}
	if (header.Code == CommHeaderType::PACKET_DATA_NOACK) {
		IPXAddressClass from = *address;
		if (port != 0) {
			from.SetPort(port);
		}
		Queue->Queue_Receive(buf, buflen, &from, 0x0C);
		return 1;
	}
	if (header.Code == CommHeaderType::PACKET_ACK) {
		for (int i = 0; i < Queue->SendQueued; ++i) {
			CommBufferClass::SendEntry * entry = Queue->Get_Send(i); // unchecked in the executable
			if (entry == nullptr) {
				continue;
			}
			CommHeaderType const sent = Read_Header(entry->Buffer);
			if (sent.PacketID == header.PacketID && sent.Code == CommHeaderType::PACKET_DATA_ACK) {
				entry->Flags |= CommBufferClass::FlagDone;
				break;
			}
		}
	}
	return 1;
}

// gamemd 0x53FF10 IPXGlobalConnClass::Get_Packet(void *, int *, IPXAddressClass *, unsigned short *) (?)
int IPXGlobalConnClass::Get_Packet(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid)
{
	if (Queue->ReceiveQueued == 0) {
		return 0;
	}
	CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(0);
	if (entry == nullptr || (entry->Flags & CommBufferClass::FlagDone) != 0) {
		return 0;
	}
	int const length = entry->BufLen - 0x10;
	entry->Flags |= CommBufferClass::FlagDone;
	if (length > 0) {
		std::memcpy(buf, entry->Buffer + 0x10, static_cast<std::size_t>(length));
	}
	*buflen = length;
	*productid = Read_Product(entry->Buffer);
	*address = Read_Address(entry->ExtraBuffer);
	return 1;
}

// gamemd 0x53FFA0 IPXGlobalConnClass::Get_Packet(int, void *, int *, IPXAddressClass *, unsigned short *, int *) (?)
int IPXGlobalConnClass::Get_Packet(int index, void * buf, int * buflen, IPXAddressClass * address,
	unsigned short * productid, int * id)
{
	// An index up to the count, that one included (the slot past the last
	// names entry 0 once closed up); beyond the table the executable reads
	// past it.
	if (index > Queue->ReceiveQueued) {
		return 0;
	}
	CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(index); // 0x48B9E0
	if (entry == nullptr || (entry->Flags & CommBufferClass::FlagDone) != 0) {
		return 0;
	}
	int const length = entry->BufLen - 0x10;
	if (length > 0) {
		std::memcpy(buf, entry->Buffer + 0x10, static_cast<std::size_t>(length));
	}
	*buflen = length;
	*productid = Read_Product(entry->Buffer);
	*address = Read_Address(entry->ExtraBuffer);
	if (id != nullptr) {
		*id = static_cast<int>(Read_Header(entry->Buffer).PacketID);
	}
	return 1;
}

// gamemd 0x540030 IPXGlobalConnClass::Mark_Read(int) (?)
void IPXGlobalConnClass::Mark_Read(int index)
{
	if (index < Queue->ReceiveQueued) {
		CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(index); // unchecked in the executable
		if (entry != nullptr) {
			entry->Flags |= CommBufferClass::FlagDone;
		}
	}
}

// gamemd 0x540340 IPXGlobalConnClass::Discard_Sends_To(IPXAddressClass *, unsigned short) (?)
int IPXGlobalConnClass::Discard_Sends_To(IPXAddressClass const * address, unsigned short port)
{
	int discarded = 0;
	for (int i = 0; i < Queue->SendQueued; ++i) {
		CommBufferClass::SendEntry * entry = Queue->Get_Send(i);
		if (entry == nullptr || (entry->Flags & CommBufferClass::FlagDone) != 0 || entry->ExtraLen == 0) {
			continue;
		}
		IPXAddressClass const to = Read_Address(entry->ExtraBuffer);
		if (to.IsSameNode(*address) && entry->Port == port) { // 0x53EF30
			// Taken out into stack buffers and dropped (see Discard_Bad_Sends).
			Queue->UnQueue_Send(nullptr, nullptr, i, nullptr, nullptr, nullptr);
			--i;
			++discarded;
		}
	}
	return discarded;
}

// gamemd 0x540110 IPXGlobalConnClass::Discard_Old_Receives(unsigned) (?)
void IPXGlobalConnClass::Discard_Old_Receives(unsigned age)
{
	// The debug texts ("Stripping queue entries older than %d seconds",
	// "i = %d", "Checking packet %d", ...) are compiled out.
	for (int i = 0; i < Queue->ReceiveQueued; ++i) {
		CommBufferClass::ReceiveEntry * entry = Queue->Get_Receive(i);
		if (entry == nullptr) {
			continue;
		}
		int const now = TickStopwatch::Instance.Value(); // 0x887338
		if (static_cast<int>(entry->ReceiveTime + age) < now) {
			int const id = static_cast<int>(Read_Header(entry->Buffer).PacketID);
			for (int j = 0; j < LastCount; ++j) {
				if (LastPacketIDs[j] == id) {
					LastPacketIDs[j] = -1;
					break;
				}
			}
			Queue->UnQueue_Receive(nullptr, nullptr, i, nullptr, nullptr); // 0x48B890
			--i;
		}
	}
}

// gamemd 0x5402B0 IPXGlobalConnClass::Clear_Translation(int) (?)
void IPXGlobalConnClass::Clear_Translation(int)
{
	if (IPXConnClass::Configured != 0) { // 0xAA05A4
		unknown_C4 = 0; // +0xC4
	}
}
