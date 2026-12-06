#include "ipx/ipxmanagerclass.h"

#include "runtime/debuglog.h"

#include "game/globals.h"
#include "house/houseclass.h"
#include "ipx/commbufferclass.h"
#include "ipx/ipxconnclass.h"
#include "event/netqueue.h"
#include "game/game.h"
#include "ipx/ipxglobalconnclass.h"
#include "mpgamemode/mpgamemodeclass.h"
#include "platform/stricmp.h"
#include "runtime/fixes.h"
#include "platform/wcsicmp.h"
#include "runtime/systemtimer.h"
#include "session/nodenametype.h"
#include "session/ownertalkclass.h"
#include "session/sessionclass.h"
#include "text/convert.h"
#include "winsock/ipxinterfaceclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>
#include <cstring>
#include <new>

// gamemd 0x4E80A0 IPXManagerClass::Instance initializer (?)
// gamemd 0x4E80E0 IPXManagerClass::Instance exit routine (?)
IPXManagerClass IPXManagerClass::Instance(0x1C7, 0x22E, 0xA0, 0x20, 0x8813, 0xAA04); // 0xA8E9C0

namespace {

// The address Forward_Packet passes packets to the route server process
// by: twelve bytes at 0xAA06AC, a static of that function whose node's
// first four bytes (0xAA06B0) are set once to htonl(0x7F000001) (guard bit
// 1 of 0xAA0674); the rest stays 0.
unsigned char const LoopbackAddress[12] = {0, 0, 0, 0, 0x7F, 0, 0, 1, 0, 0, 0, 0};

// Whether a loop over Connection may look at slot `index`: always in the
// executable, whose loops run while NumConnections says so and read on
// past the seven slots; only the seven with FIX IPXConnectionSlots (see
// ResponseTime).
constexpr bool In_Slots(int index)
{
	if constexpr (Fixes::Enabled) {
		return index >= 0 && index < 7;
	}
	(void)index;
	return true;
}

// The destructor's and Init's work (not a game function): the global
// channel, the second global connection, the multicast connection and the
// connections deleted (slot 0 with 1) and nulled, NumConnections 0. The
// count is read again each round; the executable reads on past the seven
// slots while NumConnections says so (FIX IPXConnectionSlots stops there).
void Delete_Channels(IPXManagerClass & manager)
{
	if (manager.GlobalChannel != nullptr) { // +0x48
		delete manager.GlobalChannel;
		manager.GlobalChannel = nullptr;
	}
	if (manager.IPXGlobalConn2 != nullptr) { // +0x4C
		delete manager.IPXGlobalConn2;
		manager.IPXGlobalConn2 = nullptr;
	}
	if (manager.MulticastConnection != nullptr) { // +0x50
		delete manager.MulticastConnection;
		manager.MulticastConnection = nullptr;
	}
	for (int i = 0; i < manager.NumConnections && In_Slots(i); ++i) { // +0x44
		if (manager.Connection[i] != nullptr) { // +0x28
			delete manager.Connection[i];
		}
		manager.Connection[i] = nullptr;
	}
	manager.NumConnections = 0;
}

// The manager's timing given to a connection it made (+0x28, +0x2C,
// +0x30 of the connection).
void Give_Timing(IPXManagerClass const & manager, ConnectionClass * connection)
{
	connection->RetryDelta = manager.RetryDelta; // +0x58
	connection->MaxRetries = manager.MaxRetries; // +0x5C
	connection->Timeout = manager.Timeout;       // +0x60
}

} // namespace

// gamemd 0x5408F0 IPXManagerClass::IPXManagerClass(int, int, int, int, unsigned short, unsigned short)
IPXManagerClass::IPXManagerClass(int glb_maxlen, int pvt_maxlen, int glb_num_packets, int pvt_num_packets,
	unsigned short socket, unsigned short product_id)
{
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
		WinsockInterfaceClass::Instance = nullptr;
	}
	// operator new(0x3F310) and the constructor 0x7B0D90.
	WinsockInterfaceClass::Instance = new (std::nothrow) IPXInterfaceClass();
	bool made = true;
	if constexpr (Fixes::Enabled) {
		// FIX IpxInitNoInterface: the executable runs Init on the null
		// interface of a failed allocation; this leaves IPXStatus 0.
		made = WinsockInterfaceClass::Instance != nullptr;
	}
	IPXStatus = made && WinsockInterfaceClass::Instance->Init() ? 1 : 0; // +0x04; 0x7B1DE0
	if (WinsockInterfaceClass::Instance != nullptr) {
		delete WinsockInterfaceClass::Instance; // slot 0 with 1
	}
	WinsockInterfaceClass::Instance = nullptr;
	Glb_MaxPacketLen = static_cast<unsigned>(glb_maxlen);       // +0x08
	Glb_NumPackets = glb_num_packets;                           // +0x0C
	Ext_MaxPacketLen = static_cast<unsigned>(glb_maxlen);       // +0x18
	Pvt_NumPackets = static_cast<unsigned>(pvt_num_packets);    // +0x14
	Ext_MaxPackets = static_cast<unsigned>(pvt_num_packets);    // +0x1C
	ProductID = product_id;                                     // +0x20
	Socket = static_cast<std::uint16_t>((socket >> 8) | (socket << 8)); // +0x22, network byte order
	Listening = 0;            // +0x05
	Pvt_MaxPacketLen = static_cast<unsigned>(pvt_maxlen); // +0x10
	ConnectionNum = 0;        // +0x24
	NumConnections = 0;       // +0x44
	CurConnection = 0;        // +0x54
	for (IPXConnClass *& connection : Connection) { // +0x28, rep stosd 7
		connection = nullptr;
	}
	GlobalChannel = nullptr;  // +0x48
	BadConnection = -1;       // +0xA8
	MaxRetries = 0xFFFFFFFFu; // +0x5C
	IPXGlobalConn2 = nullptr; // +0x4C
	MulticastConnection = nullptr; // +0x50
	SendOverflows = 0;        // +0xA0
	ReceiveOverflows = 0;     // +0xA4
	RetryDelta = 2;           // +0x58
	Timeout = 60;             // +0x60
	// Global1RetryDelta .. unknown_70 are not set (zero here).
}

// gamemd 0x5409F0 IPXManagerClass::~IPXManagerClass()
// gamemd 0x5430E0 IPXManagerClass::~IPXManagerClass() (deleting)
IPXManagerClass::~IPXManagerClass()
{
	if (Listening != 0) { // +0x05
		IPXConnClass::Close_Socket(); // 0x53F5B0
		Listening = 0;
	}
	Delete_Channels(*this);
	// The table pointer becomes ConnManClass's (its destructor, inline).
}

// gamemd 0x540A80 IPXManagerClass::Init() (?)
int IPXManagerClass::Init()
{
	// "**** IPXManagerClass::Init ***" (the print 0x4068E0 is compiled out).
	WinsockInterfaceClass * const winsock = WinsockInterfaceClass::Instance; // 0x887628
	if (winsock != nullptr) {
		winsock->DiscardInBuffers();  // slot 5
		winsock->DiscardOutBuffers(); // slot 6, the interface read again
	}
	if (SessionClass::Instance.GameMode == 4) { // 0xA8B238; an Internet game
		IPXStatus = 1; // +0x04; Listening is left as it is
	} else {
		if (IPXStatus == 0) {
			return 0;
		}
		if (Listening != 0) { // +0x05
			IPXConnClass::Close_Socket(); // 0x53F5B0
			Listening = 0;
		}
	}
	Delete_Channels(*this);

	GlobalChannel = new IPXGlobalConnClass(Glb_NumPackets, Glb_NumPackets * 2, static_cast<int>(Glb_MaxPacketLen),
		ProductID, 0x1236); // 0xDC bytes; 0x53FA90
	if (GlobalChannel == nullptr) { // the executable's operator new can fail
		return 0;
	}
	GlobalChannel->Init(); // slot 1
	Give_Timing(*this, GlobalChannel);

	IPXGlobalConn2 = new IPXGlobalConnClass(static_cast<int>(Ext_MaxPackets), static_cast<int>(Ext_MaxPackets) * 2,
		static_cast<int>(Ext_MaxPacketLen), ProductID, 0xCDEF); // +0x1C, +0x18
	if (IPXGlobalConn2 == nullptr) {
		return 0;
	}
	IPXGlobalConn2->Init(); // slot 1
	Give_Timing(*this, IPXGlobalConn2);

	// Socket in CX, ConnectionNum in EDX, then five undeclared words.
	IPXConnClass::Configure(Socket, static_cast<int>(ConnectionNum), unknown_70[3], unknown_70[9], unknown_70[4],
		unknown_70[10], unknown_70[1]); // 0x53F4F0; +0x22, +0x24, +0x7C, +0x94, +0x80, +0x98, +0x74
	if (WinsockInterfaceClass::Instance == nullptr) {
		return 0;
	}
	if (SessionClass::Instance.GameMode != 4) {
		int const opened = IPXConnClass::Open_Socket(); // 0x53F540
		if (opened == 0) {
			return opened;
		}
	}
	Listening = 1;
	return 1;
}

// gamemd 0x540DC0 IPXManagerClass::Create_Connection(int, wchar_t *, IPXAddressClass *) (?)
int IPXManagerClass::Create_Connection(int id, WideChar const * name, IPXAddressClass const * address)
{
	if (IPXStatus == 0) { // +0x04
		return 0;
	}
	// Only seven is tested (FIX IPXConnectionSlots: any count outside 0 ..
	// 6 refuses as seven does).
	if (NumConnections == 7 || (Fixes::Enabled && (NumConnections < 0 || NumConnections > 7))) { // +0x44
		return 0;
	}
	// 0xB8 bytes; 0x53F430 (the private sizes, ProductID the magic number)
	IPXConnClass * const connection = new IPXConnClass(static_cast<int>(Pvt_NumPackets),
		static_cast<int>(Pvt_NumPackets), static_cast<int>(Pvt_MaxPacketLen), ProductID, address, id, name, 0);
	Connection[NumConnections] = connection; // +0x28
	if (connection == nullptr) {
		return 0;
	}
	connection->Init(); // slot 1
	Give_Timing(*this, connection);
	++NumConnections;
	return 1;
}

// gamemd 0x540E70 IPXManagerClass::Create_Multicast_Connection() (?)
int IPXManagerClass::Create_Multicast_Connection()
{
	if (IPXStatus == 0) { // +0x04
		return 0;
	}
	// The first node's address, read unchecked.
	bool node = true;
	if constexpr (Fixes::Enabled) {
		// FIX MulticastNoNode: the executable reads the first node of an
		// empty list; this gives the connection the broadcast address
		// (null).
		node = NodeNameType::Array.Count > 0; // 0xA8DA84
	}
	IPXAddressClass const * const address = node
		? reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[0]->Address) // 0xA8DA78, +0x28
		: nullptr;
	// 0xB8 bytes; 0x53F430. The old multicast connection is not deleted.
	MulticastConnection = new IPXConnClass(static_cast<int>(Pvt_NumPackets), static_cast<int>(Pvt_NumPackets),
		static_cast<int>(Pvt_MaxPacketLen), ProductID, address, -1, CharToWideRing("Multicast"), 0); // +0x50; 0x735120
	if (MulticastConnection == nullptr) {
		return 0;
	}
	MulticastConnection->Init(); // slot 1
	Give_Timing(*this, MulticastConnection);
	return 1;
}

// gamemd 0x541680 IPXManagerClass::Forward_Packet(void *, void *, int, IPXAddressClass *, unsigned short) (?)
bool IPXManagerClass::Forward_Packet(void * header, void const * buf, int buflen, IPXAddressClass const * from,
	unsigned short port)
{
	if (SessionClass::Instance.GameMode != 4 || !Game::Network::UseRouteServer // 0xA8B238, 0xA8DBA0
		|| OwnerTalkClass::Instance.RouterProcess == nullptr) { // 0xB052EC
		return false;
	}
	unsigned char * const bytes = static_cast<unsigned char *>(header);
	std::uint16_t target = 0;
	std::memcpy(&target, bytes + 0x0C, 2); // the header's RoutePort
	WinsockInterfaceClass * const winsock = WinsockInterfaceClass::Instance; // 0x887628
	if (target == static_cast<unsigned>(RouteServer::Port)) { // 0x841F3C, the dword against the word
		// To the route server process here: the sender's address and port
		// go into the header.
		std::memcpy(bytes + 0x0C, &port, 2);
		std::memcpy(bytes + 0x08, from->NodeAddress, 4); // +0x04 of the address
		// "Forwarding packet from %s ; %d to forwarder" (0x53F0E0 of `from`;
		// the print 0x4068E0 is compiled out).
		// The interface is called unchecked (Service calls this only with
		// one).
		bool send = true;
		if constexpr (Fixes::Enabled) {
			// FIX RouteNoInterface: the executable calls through a null
			// interface; this sends nothing.
			send = winsock != nullptr;
		}
		if (send) {
			winsock->WriteTo(buf, buflen, LoopbackAddress, 12, false, true,
				static_cast<unsigned short>(RouteServer::Port)); // slot 3
		}
		return true;
	}
	if (target == 0) {
		return false;
	}
	std::uint32_t address = 0;
	std::memcpy(&address, bytes + 0x08, 4);
	// This computer's own address and port: the packet is for this
	// computer. The first node is read unchecked (0xA8DA78).
	bool haveNode = true;
	if constexpr (Fixes::Enabled) {
		// FIX IPXForwardNoNode: the executable reads the first node of
		// NodeNameType::Array unchecked (a stale or null pointer without
		// one); this takes the packet as not this computer's then.
		haveNode = NodeNameType::Array.Count > 0; // 0xA8DA84
	}
	if (haveNode) {
		unsigned char own[6];
		reinterpret_cast<IPXAddressClass const *>(NodeNameType::Array.Items[0]->Address)->GetNode(own); // +0x28; 0x53EDC0
		std::uint32_t ownAddress = 0;
		std::memcpy(&ownAddress, own, 4);
		if (ownAddress == address && SessionClass::Instance.Ports[0] == target) { // 0xA8E2B2
			// "Packet is supposed to be forwarded to us - just adding it to
			// our queue" (compiled out).
			return false;
		}
	}
	if (address == 0) {
		return false;
	}
	IPXAddressClass to; // the broadcast address, 0x53ECB0
	// Modelling: the node's last two bytes are 0; the executable copies
	// two stack bytes it never wrote (whatever lay there).
	unsigned char node[6] = {};
	std::memcpy(node, &address, 4);
	to.SetNode(node);   // 0x53EDE0
	to.SetPort(target); // 0x53F200
	std::memset(bytes + 0x0C, 0, 2);
	std::memset(bytes + 0x08, 0, 4);
	// "Forwarding packet from router to %s" (compiled out).
	if (winsock != nullptr) { // Changed, as above
		winsock->WriteTo(buf, buflen, &to, 12, false, true, target); // slot 3
	}
	return true;
}

namespace {

// A node's address (the first twelve bytes of its sockaddr area, +0x28),
// copied out and back: the executable moves it as three words and calls
// IPXAddressClass methods on it in place.
IPXAddressClass Node_Address(NodeNameType const * node)
{
	IPXAddressClass address;
	std::memcpy(&address, node->Address, sizeof(address));
	return address;
}

void Set_Node_Address(NodeNameType * node, IPXAddressClass const & address)
{
	std::memcpy(node->Address, &address, sizeof(address));
}

// The word at the start of a node's address (its port under protocol 2).
unsigned short Node_Port(NodeNameType const * node)
{
	return static_cast<unsigned short>(node->Address[0] | (node->Address[1] << 8));
}

// SessionClass::Ports by node, read unchecked: the executable reads (and
// Translate_Port writes) on past the eight for a node past the eighth
// (FIX IPXNodePortBound, see Service: 0 and not written).
unsigned short Port_Of_Node(int node)
{
	if constexpr (Fixes::Enabled) {
		if (node < 0 || node >= 8) {
			return 0;
		}
	}
	return SessionClass::Instance.Ports[node];
}

// The house of a node, HouseClass's array indexed by its HouseIndex
// unchecked (FIX IPXNodeHouseBound, see Service: null for an index
// outside the array).
HouseClass * House_Of_Node(NodeNameType const * node)
{
	int const index = node->HouseIndex; // +0x6F
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index >= HouseClass::ArrayCount) { // 0xA80238
			return nullptr;
		}
	}
	return HouseClass::ArrayItems[index]; // 0xA8022C
}

// _stricmp (0x7C8D20) of two names, read unchecked (FIX IPXNullName, see
// Service: a null name matches nothing).
bool Same_Name(char const * left, char const * right)
{
	if constexpr (Fixes::Enabled) {
		if (left == nullptr || right == nullptr) {
			return false;
		}
	}
	return Platform_Stricmp(left, right) == 0;
}

// Service's port translation (0x54193E-0x541CFF): see the header.
void Translate_Port(IPXManagerClass & manager, unsigned char const * packet, unsigned length,
	IPXAddressClass const & from, unsigned short port)
{
	SessionClass & session = SessionClass::Instance;
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array; // 0xA8DA74
	// The fixes of this part: IPXNodePortBound, IPXNodeHouseBound,
	// IPXNullName, IPXEmptyRow and IPXNoMulticast (see Service).
	for (int i = 0; i < nodes.Count; ++i) { // 0xA8DA84
		if (Node_Address(nodes.Items[i]).IsSameNode(from) && Port_Of_Node(i) == port) { // 0x53EF30; 0xA8E2B2
			return;
		}
	}
	if (nodes.Count == 0) {
		return;
	}
	// "NAT Alert - port number fiddling" (0x8286DC; the print 0x4068E0 is
	// compiled out).
	if (length < 0x10 || packet[2] == 2 || length < 0x3F) { // the header's Code: PACKET_ACK
		return;
	}
	// The executable reads the packet through the address it keeps at
	// +0x8C (unknown_70[7]); the same bytes.
	int event = 0;
	std::memcpy(&event, packet + 0x10, 4);
	if (event != 0x27 && event != 0x29 && event != 0x0D) {
		return;
	}
	char name[0x16] = {};
	std::strncpy(name, reinterpret_cast<char const *>(packet + 0x14), 0x14); // 0x7C91D0
	int node = 0;
	for (;; ++node) {
		if (node >= nodes.Count) {
			return;
		}
		if (Same_Name(WideToCharRing(nodes.Items[node]->Name), name)) { // 0x7350C0
			break;
		}
	}
	NodeNameType * const entry = nodes.Items[node];
	if (Node_Address(entry).IsSameNode(from) && Node_Port(entry) == port) {
		return;
	}
	// "Player %s is having his port translated to %d" (compiled out).
	unsigned short const oldPort = Port_Of_Node(node);
	if constexpr (Fixes::Enabled) {
		if (node < 8) { // (FIX IPXNodePortBound)
			session.Ports[node] = port;
		}
	} else {
		session.Ports[node] = port; // unchecked
	}
	OwnerTalkClass::Instance.Set_Port(entry->HouseIndex, port); // 0x664400
	manager.GlobalChannel->Discard_Sends_To(&from, oldPort);            // slot 16
	manager.GlobalChannel->Discard_Sends_To(&from, Node_Port(entry));   // the node's port before the change
	IPXAddressClass moved = from;
	moved.SetPort(port); // 0x53F200
	Set_Node_Address(entry, moved);
	OwnerTalkClass::Instance.Set_Address(entry->HouseIndex, &moved); // 0x664240, the node's address
	// The node's player row (0x69BC60): its address, then its port (the
	// row looked up again, as the executable does: each lookup turns the
	// text ring).
	NodeNameType * const row = session.PlayerRowNodes[session.Row_Of_Node(node)]; // 0xA8DA90
	bool rowThere = true;
	if constexpr (Fixes::Enabled) {
		rowThere = row != nullptr; // (FIX IPXEmptyRow)
	}
	if (rowThere) {
		Set_Node_Address(row, from);
	}
	NodeNameType * const again = session.PlayerRowNodes[session.Row_Of_Node(node)];
	if (!Fixes::Enabled || again != nullptr) { // (FIX IPXEmptyRow)
		IPXAddressClass rowAddress = Node_Address(again);
		rowAddress.SetPort(port);
		Set_Node_Address(again, rowAddress);
	}
	for (int c = 0; c < manager.NumConnections && In_Slots(c); ++c) { // +0x44
		IPXConnClass * const connection = manager.Connection[c];
		if (Same_Name(WideToCharRing(connection->Name), name)) { // +0x68
			connection->Address = from; // +0x4C
			connection->Address.SetPort(port);
			// "Set address for connection %d to %s" (compiled out).
			break;
		}
	}
	if (session.InLobby || manager.NumConnections == 0) { // 0xA8D60E
		return;
	}
	HouseClass * const house = House_Of_Node(entry);
	if (house == nullptr || !session.Am_I_Master(house)) { // 0x697E70
		return;
	}
	// "Frame %d: Router apparently changed from %s to %s" (compiled out).
	// The multicast connection is written unchecked.
	bool haveMulticast = true;
	if constexpr (Fixes::Enabled) {
		haveMulticast = manager.MulticastConnection != nullptr; // (FIX IPXNoMulticast)
	}
	if (haveMulticast) {
		IPXConnClass * const multicast = static_cast<IPXConnClass *>(manager.MulticastConnection);
		multicast->Address = from; // +0x4C
		multicast->Address.SetPort(port);
	}
	session.RouterAddress = from; // 0xA8BB1C
	session.RouterAddress.SetPort(port);
	RouteServer::Address = from; // 0xA8DBA4
	RouteServer::Address.SetPort(port);
	// The port's word only: the high half of the dword stays.
	RouteServer::OwnPort = static_cast<int>((static_cast<unsigned>(RouteServer::OwnPort) & 0xFFFF0000u) | port); // 0xA8DBBC
}

// Service's router change seen from a routed packet (0x541FC1-0x542109):
// see the header.
void Follow_Router(IPXManagerClass & manager, IPXAddressClass const & from)
{
	if (SessionClass::Instance.GameMode != 4 || !Game::Network::UseRouteServer) { // 0xA8B238, 0xA8DBA0
		return;
	}
	if constexpr (Fixes::Enabled) {
		if (manager.MulticastConnection == nullptr) { // (FIX IPXNoMulticast, read unchecked)
			return;
		}
	}
	IPXConnClass * const multicast = static_cast<IPXConnClass *>(manager.MulticastConnection);
	if (!(from != multicast->Address)) { // 0x53EF60
		return;
	}
	DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array;
	for (int n = 1; n < nodes.Count; ++n) {
		NodeNameType * const node = nodes.Items[n];
		if (!Node_Address(node).IsSameNode(multicast->Address)) { // 0x53EF30
			continue;
		}
		HouseClass * const house = House_Of_Node(node);
		if (house == nullptr || !SessionClass::Instance.Am_I_Master(house)) { // 0x697E70
			continue;
		}
		// "Frame %d: Router apparently changed from %s to %s" (compiled out).
		Set_Node_Address(node, from);
		multicast->Address = from;
		SessionClass::Instance.RouterAddress = from; // 0xA8BB1C
		RouteServer::Address = from;                 // 0xA8DBA4
		OwnerTalkClass::Instance.Set_Address(node->HouseIndex, &from); // 0x664240
	}
}

} // namespace

// gamemd 0x541820 IPXManagerClass::Service()
int IPXManagerClass::Service()
{
	// The fixes of the port translation and the router change (inline
	// here; Translate_Port and Follow_Router above):
	// FIX IPXNodePortBound: the executable reads and writes
	// SessionClass::Ports (eight words) by node unchecked, past the array
	// for a node past the eighth; this reads 0 there and writes nothing.
	// FIX IPXNodeHouseBound: the executable indexes HouseClass's array with
	// a node's HouseIndex unchecked; this takes an index outside it as no
	// house.
	// FIX IPXNullName: the executable's _stricmp reads a null name; this
	// matches nothing with it.
	// FIX IPXEmptyRow: the executable writes the address and port through
	// an empty row's node (null); this leaves the row alone.
	// FIX IPXNoMulticast: the executable writes the router's address into
	// the multicast connection, reads its address and passes it the
	// acknowledgements for everyone unchecked (null when none was made);
	// this passes it over.
	bool fine = true;
	IPXAddressClass from; // 0x53ECB0
	if (WinsockInterfaceClass::Instance != nullptr) { // 0x887628
		SessionClass const & session = SessionClass::Instance;
		unsigned char packet[0x400];
		unsigned char address[0x80];
		for (;;) {
			int buflen = 0x400;
			int addresslen = 0x80;
			unsigned short port = 0;
			int length = WinsockInterfaceClass::Instance->Read(packet, &buflen, address, &addresslen, &port); // slot 2
			if (length == 0) {
				break;
			}
			std::memcpy(&from, address, sizeof(from));
			// The executable keeps the packet's (stack) address in +0x8C
			// (unknown_70[7]), dangling once Service returns; not kept here.
			std::uint16_t magic = 0;
			std::memcpy(&magic, packet, 2);
			// The global channel's and the second global connection's magic
			// numbers are read unchecked.
			bool haveGlobal = true;
			bool haveSecond = true;
			if constexpr (Fixes::Enabled) {
				// FIX IPXNoChannel: the executable reads the magic number
				// of a missing global channel or second global connection
				// (null); this matches nothing with it.
				haveGlobal = GlobalChannel != nullptr;
				haveSecond = IPXGlobalConn2 != nullptr;
			}
			if (haveGlobal && magic == GlobalChannel->MagicNum) { // +0x48; +0x24
				// The executable passes the whole address the interface
				// wrote; Forward_Packet reads its first twelve bytes.
				if (Forward_Packet(packet, packet, length, &from, port)) { // 0x541680
					continue;
				}
				if (GlobalChannel->Receive_Packet(packet, length, &from, port) == 0) { // slot 12
					++ReceiveOverflows; // +0xA4
					// "GlobalChannel recive buffer overflow %d" (compiled out).
					break;
				}
				if (session.GameMode == 4 && session.UseRouter) { // 0xA8B238; 0xA8E2C8
					Translate_Port(*this, packet, static_cast<unsigned>(length), from, port);
				}
				continue;
			}
			if (haveSecond && magic == IPXGlobalConn2->MagicNum) { // +0x4C
				if (!Game::Network::UseRouteServer) { // 0xA8DBA0
					continue;
				}
				if (IPXGlobalConn2->Receive_Packet(packet, length, &from, 0) == 0) { // slot 12
					++ReceiveOverflows;
					// "RouterChannel recive buffer overflow %d" (compiled out).
					break;
				}
				continue;
			}
			if (magic != ProductID) { // +0x20
				continue;
			}
			if (Forward_Packet(packet, packet, length, &from, port)) {
				continue;
			}
			unsigned char const code = packet[2];      // the header's Code
			signed char const forward = static_cast<signed char>(packet[3]); // its Forward byte
			if (Game::Network::UseRouteServer && forward == -1) {
				if (code == 2) {
					// An acknowledgement for everyone: the multicast
					// connection's (its answer not looked at).
					if constexpr (Fixes::Enabled) {
						if (MulticastConnection != nullptr) { // (FIX IPXNoMulticast) called unchecked
							MulticastConnection->Receive_Packet(packet, length); // slot 3
						}
					} else {
						MulticastConnection->Receive_Packet(packet, length); // slot 3, unchecked
					}
				} else if (NumConnections > 0) {
					// "Adding DATA_ACK / DATA_NOACK / ACK / ??? packet %d
					// from %s ; %d" by the code (compiled out).
					if (Connection[0]->Receive_Packet(packet, length) == 0) { // slot 3
						++ReceiveOverflows;
						length = 0;
						// "Receive buffer overflow %d" (compiled out).
					}
				}
				Follow_Router(*this, from);
				if (length == 0) {
					break;
				}
				continue;
			}
			int taker = -1;
			for (int c = 0; c < NumConnections && In_Slots(c); ++c) { // +0x44
				if (Game::Network::UseRouteServer) {
					if (OwnerTalkClass::Instance.GetChannel(Connection[c]->ID) == forward) { // 0x663D60; +0x64
						taker = c;
						break;
					}
					continue;
				}
				if (Connection[c]->Address == from) { // 0x53EE70; +0x4C
					taker = c;
					break;
				}
			}
			if (taker != -1) {
				if (Connection[taker]->Receive_Packet(packet, length) == 0) { // slot 3
					++ReceiveOverflows;
					length = 0;
					// "Reecive buffer overflow %d" (compiled out).
				}
				Follow_Router(*this, from);
				if (length == 0) {
					break;
				}
				continue;
			}
			// No connection took it: an event packet of event 0x19 from a
			// node's house gives that node and its connection the address.
			if (session.GameMode == 4 && Unsorted::ScenarioInit == 0 && Unsorted::CurrentFrame > 8 // 0xA8E7AC; 0xA8ED84
				&& !Game::Network::UseRouteServer && static_cast<unsigned>(length) > 0x0F && code == 1
				&& packet[0x0E] == 0x19) {
				int const house = static_cast<signed char>(packet[0x10]);
				DynamicVectorClass<NodeNameType *> & nodes = NodeNameType::Array;
				for (int n = 1; n < nodes.Count; ++n) {
					if (nodes.Items[n]->HouseIndex == house) { // +0x6F
						Set_Node_Address(nodes.Items[n], from);
						if (Connection_Index(house) != -1) { // slot 6, asked twice
							int const slot = Connection_Index(house);
							if (In_Slots(slot)) { // FIX IPXConnectionSlots
								Connection[slot]->Address = from; // +0x4C
							}
						}
						break;
					}
				}
			}
		}
	}

	if (GlobalChannel != nullptr && WinsockInterfaceClass::Instance != nullptr // +0x48; 0x887628
		&& GlobalChannel->Service() == 0) { // slot 5
		GlobalChannel->Discard_Bad_Sends(); // slot 6
		fine = false;
	}
	if (Game::Network::UseRouteServer) { // 0xA8DBA0
		if (IPXGlobalConn2 != nullptr) { // +0x4C
			if (IPXGlobalConn2->Service() == 0) {
				IPXGlobalConn2->Discard_Bad_Sends();
				fine = false;
			}
			if (!SessionClass::Instance.ChoosingHost) { // 0xA8E2D0
				OwnerTalkClass::Instance.Service(); // 0x6640E0
			}
		}
		if (Game::Network::UseRouteServer && MulticastConnection != nullptr // +0x50
			&& MulticastConnection->Service() == 0) {
			// "Multicast channel has gone bad" (compiled out).
			fine = false;
		}
	}
	if (WinsockInterfaceClass::Instance != nullptr) {
		for (int c = 0; c < NumConnections && In_Slots(c); ++c) {
			if (Connection[c]->Service() == 0) {
				fine = false;
				BadConnection = Connection[c]->ID; // +0xA8; +0x64
				// "Error - Connection %d has gone bad" (compiled out).
			}
		}
	}
	if (fine) {
		BadConnection = -1;
	}
	return fine ? 1 : 0; // the flag at +0x24 of the frame
}

// gamemd 0x542450 IPXManagerClass::ResponseTime()
unsigned IPXManagerClass::ResponseTime()
{
	unsigned longest = 0;
	// The count is read again each round.
	// FIX IPXConnectionSlots: the executable's loops over Connection (here
	// and throughout the manager) run while NumConnections says so,
	// reading on past the seven slots; this stops at the seventh.
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) { // +0x44
		unsigned const time = Connection[i]->Queue->AverageResponse(); // +0x28, +0x04; 0x48BA80
		if (time > longest) { // unsigned
			longest = time;
		}
	}
	if (MulticastConnection != nullptr) { // +0x50
		unsigned const time = MulticastConnection->Queue->AverageResponse();
		if (time > longest) {
			return time;
		}
	}
	return longest;
}

// gamemd 0x540C60 IPXManagerClass::SetTiming(int, int, int, bool)
void IPXManagerClass::SetTiming(int retrydelta, int maxretries, int timeout, bool global)
{
	RetryDelta = retrydelta; // +0x58
	MaxRetries = maxretries; // +0x5C
	Timeout = timeout;       // +0x60
	// Two debug prints ("IPX Manager: RetryDelta = %d", "MaxAhead is %d"
	// with 0xA8B550), compiled out (0x4068E0).
	if (global) {
		SetGlobalTiming(RetryDelta, MaxRetries, Timeout); // slot 14
	}
	// The count is read again each round.
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) { // +0x44
		Connection[i]->RetryDelta = RetryDelta; // +0x28; +0x28
		Connection[i]->MaxRetries = MaxRetries; // +0x2C
		Connection[i]->Timeout = Timeout;       // +0x30
	}
	if (MulticastConnection != nullptr) { // +0x50
		MulticastConnection->RetryDelta = RetryDelta;
		MulticastConnection->MaxRetries = MaxRetries;
		MulticastConnection->Timeout = Timeout;
	}
}

// gamemd 0x540D10 IPXManagerClass::SetGlobalTiming(int, int, int) (?)
void IPXManagerClass::SetGlobalTiming(int retrydelta, int maxretries, int timeout)
{
	if (GlobalChannel != nullptr) { // +0x48
		GlobalChannel->RetryDelta = retrydelta;
		GlobalChannel->MaxRetries = maxretries;
		GlobalChannel->Timeout = timeout;
	}
}

// gamemd 0x540D40 IPXManagerClass::SaveGlobalTiming() (?)
void IPXManagerClass::SaveGlobalTiming()
{
	if (GlobalChannel != nullptr) {
		Global1RetryDelta = GlobalChannel->RetryDelta; // +0x64
		Global1Timing = GlobalChannel->MaxRetries;     // +0x68
		Global1RetryTimeout = GlobalChannel->Timeout;  // +0x6C
	}
}

// gamemd 0x540D60 IPXManagerClass::RestoreGlobalTiming() (?)
void IPXManagerClass::RestoreGlobalTiming()
{
	if (GlobalChannel != nullptr) {
		GlobalChannel->RetryDelta = Global1RetryDelta;
		GlobalChannel->MaxRetries = Global1Timing;
		GlobalChannel->Timeout = Global1RetryTimeout;
	}
}

// gamemd 0x540D80 IPXManagerClass::SetSecondaryTiming(int, int, int) (?)
void IPXManagerClass::SetSecondaryTiming(int retrydelta, int maxretries, int timeout)
{
	if (IPXGlobalConn2 != nullptr) { // +0x4C
		IPXGlobalConn2->RetryDelta = retrydelta;
		IPXGlobalConn2->MaxRetries = maxretries;
		IPXGlobalConn2->Timeout = timeout;
	}
	if (MulticastConnection != nullptr) { // +0x50
		MulticastConnection->RetryDelta = retrydelta;
		MulticastConnection->MaxRetries = maxretries;
		MulticastConnection->Timeout = timeout;
	}
}

// gamemd 0x540F90 IPXManagerClass::Num_Connections() (?)
int IPXManagerClass::Num_Connections()
{
	return NumConnections; // +0x44
}

// gamemd 0x540FA0 IPXManagerClass::Connection_ID(int) (?)
int IPXManagerClass::Connection_ID(int index)
{
	// (FIX IPXConnectionSlots, see ResponseTime) an index past the seven
	// slots is refused too (the executable bounds it by NumConnections
	// alone).
	if (index > -1 && index < NumConnections && In_Slots(index)) {
		return Connection[index]->ID; // +0x28; +0x64
	}
	return -1;
}

// gamemd 0x540FC0 IPXManagerClass::Connection_Name(int) (?)
WideChar * IPXManagerClass::Connection_Name(int id)
{
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
		if (Connection[i]->ID == id) {
			return Connection[i]->Name; // +0x68
		}
	}
	return nullptr;
}

// gamemd 0x541000 IPXManagerClass::Connection_Address(int) (?)
IPXAddressClass * IPXManagerClass::Connection_Address(int id)
{
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
		if (Connection[i]->ID == id) {
			return &Connection[i]->Address; // +0x4C
		}
	}
	return nullptr;
}

// gamemd 0x541040 IPXManagerClass::Connection_Index(int) (?)
int IPXManagerClass::Connection_Index(int id)
{
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
		if (Connection[i]->ID == id) {
			return i;
		}
	}
	return -1;
}

// gamemd 0x541070 IPXManagerClass::Channel_Index(ConnectionClass const *) (?)
int IPXManagerClass::Channel_Index(ConnectionClass const * connection)
{
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
		if (Connection[i] == connection) {
			return i;
		}
	}
	if (connection == MulticastConnection) { // +0x50
		return -4;
	}
	if (connection == IPXGlobalConn2) { // +0x4C
		return -3;
	}
	// (connection != GlobalChannel) - 2 in the executable.
	return connection == GlobalChannel ? -2 : -1; // +0x48
}

// gamemd 0x5422D0 IPXManagerClass::Global_Num_Send() (?)
int IPXManagerClass::Global_Num_Send()
{
	if (IPXStatus != 0 && Listening != 0) { // +0x04, +0x05
		return GlobalChannel->Queue->SendQueued; // +0x48; +0x04; +0x28
	}
	return 0;
}

// gamemd 0x5422F0 IPXManagerClass::Global_Num_Receive() (?)
int IPXManagerClass::Global_Num_Receive()
{
	if (IPXStatus != 0 && Listening != 0) {
		return GlobalChannel->Queue->ReceiveQueued; // +0x38
	}
	return 0;
}

// gamemd 0x542310 IPXManagerClass::Second_Num_Send() (?)
int IPXManagerClass::Second_Num_Send()
{
	if (IPXStatus != 0 && Listening != 0 && IPXGlobalConn2 != nullptr) { // +0x4C
		return IPXGlobalConn2->Queue->SendQueued;
	}
	return 0;
}

// gamemd 0x542330 IPXManagerClass::Second_Num_Receive() (?)
int IPXManagerClass::Second_Num_Receive()
{
	if (IPXStatus != 0 && Listening != 0 && IPXGlobalConn2 != nullptr) {
		return IPXGlobalConn2->Queue->ReceiveQueued;
	}
	return 0;
}

// gamemd 0x542350 IPXManagerClass::Num_Send(int) (?)
int IPXManagerClass::Num_Send(int id)
{
	int const count = NumConnections; // read once
	if (IPXStatus == 0 || Listening == 0 || count == 0) {
		return 0;
	}
	if (id == -1) {
		int largest = 0;
		for (int i = 0; i < count && In_Slots(i); ++i) {
			int const queued = Connection[i]->Queue->SendQueued;
			if (largest < queued) {
				largest = queued;
			}
		}
		return largest;
	}
	int const index = Connection_Index(id); // slot 6
	if (index != -1) {
		return Connection[index]->Queue->SendQueued;
	}
	return 0;
}

// gamemd 0x5423C0 IPXManagerClass::Num_Receive(int) (?)
int IPXManagerClass::Num_Receive(int id)
{
	int const count = NumConnections;
	if (IPXStatus == 0 || Listening == 0 || count == 0) {
		return 0;
	}
	if (id == -1) {
		int largest = 0;
		for (int i = 0; i < count && In_Slots(i); ++i) {
			int const queued = Connection[i]->Queue->ReceiveQueued; // +0x38
			if (largest < queued) {
				largest = queued;
			}
		}
		return largest;
	}
	int const index = Connection_Index(id);
	if (index != -1) {
		return Connection[index]->Queue->ReceiveQueued;
	}
	return 0;
}

// gamemd 0x542430 IPXManagerClass::Set_Socket(int) (?)
void IPXManagerClass::Set_Socket(int socket)
{
	unsigned const low = static_cast<unsigned>(socket) & 0xFFu;
	unsigned const high = (static_cast<unsigned>(socket) >> 8) & 0xFFu;
	Socket = static_cast<std::uint16_t>((low << 8) | high); // +0x22
}

// gamemd 0x540F00 IPXManagerClass::Delete_Connection(int)
bool IPXManagerClass::Delete_Connection(int id)
{
	if (IPXStatus == 0 || NumConnections == 0) { // +0x04, +0x44
		return false;
	}
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
		// The executable reads the ID through the slot before its null check.
		if (Connection[i] == nullptr || Connection[i]->ID != id) {
			continue;
		}
		delete Connection[i]; // slot 0 with 1
		for (int j = i; j < NumConnections - 1 && j < 6; ++j) {
			Connection[j] = Connection[j + 1];
		}
		// The last slot keeps the pointer it had (a quirk).
		--NumConnections;
		if (NumConnections <= static_cast<int>(CurConnection)) { // +0x54
			CurConnection = 0;
		}
		return true;
	}
	return false;
}

// gamemd 0x5410F0 IPXManagerClass::Send_Global_Message(void *, int, int, IPXAddressClass *, unsigned short, int)
int IPXManagerClass::Send_Global_Message(void const * buf, int buflen, int ack_req, IPXAddressClass const * address,
	unsigned short port, int packet_id)
{
	if (IPXStatus == 0 || Listening == 0) {
		return 0;
	}
	if (ack_req != 0 && (address == nullptr || address->IsBroadcast())) { // 0x53EE00
		ack_req = 0;
	}
	int const sent = GlobalChannel->Send_Packet(buf, buflen, address, ack_req, port, packet_id); // its slot 11
	if (sent == 0) {
		++SendOverflows; // +0xA0; "Send overflow %d" (compiled out)
	}
	return sent;
}

// gamemd 0x541170 IPXManagerClass::Send_House_Message(void *, int, int, int) (?)
int IPXManagerClass::Send_House_Message(void const * buf, int buflen, int ack_req, int house)
{
	DynamicVectorClass<NodeNameType *> const & nodes = NodeNameType::Array; // 0xA8DA74
	if (nodes.Count != 0 && nodes.Items[0]->HouseIndex == house) { // 0xA8DA84, 0xA8DA78; +0x6F
		return 0; // this computer's own player
	}
	for (int i = 1; i < nodes.Count; ++i) {
		if (nodes.Items[i]->HouseIndex != house) {
			continue;
		}
		unsigned short const port = SessionClass::Instance.Ports[i]; // 0xA8E2B2
		IPXAddressClass address;
		std::memcpy(&address, nodes.Items[i]->Address, sizeof(address)); // +0x28, twelve bytes
		if (IPXStatus == 0 || Listening == 0) {
			return 0;
		}
		if (ack_req != 0 && address.IsBroadcast()) { // 0x53EE00
			ack_req = 0;
		}
		int const sent = GlobalChannel->Send_Packet(buf, buflen, &address, ack_req, port, 0); // slot 11
		if (sent == 0) {
			++SendOverflows; // +0xA0
			Debug::Log("Send overflow %d\n", SendOverflows); // 0x4068E0; 0x8283D4
		}
		return sent;
	}
	return 0;
}

// gamemd 0x542F30 IPXManagerClass::First_Unacknowledged() (?)
char * IPXManagerClass::First_Unacknowledged()
{
	unsigned earliest = 0xFFFFFFFFu;
	char * found = nullptr;
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) { // +0x44
		CommBufferClass * const queue = Connection[i]->Queue; // +0x28, +0x04
		// The count is read again through the connection on every step.
		if (queue->SendQueued <= 0) { // +0x28
			continue;
		}
		CommBufferClass::SendEntry * entry = nullptr;
		for (int j = 0; j < Connection[i]->Queue->SendQueued; ++j) {
			entry = Connection[i]->Queue->Get_Send(j); // 0x48B720
			if (entry != nullptr) {
				if (entry->Buffer[2] == 0 && (entry->Flags & 2) == 0) { // +0x14; PACKET_DATA_ACK; done
					break;
				}
				entry = nullptr;
			}
		}
		if (entry != nullptr && entry->FirstTime < earliest) { // +0x04, unsigned
			found = entry->Buffer;
			earliest = entry->FirstTime;
		}
	}
	return found;
}

// gamemd 0x541260 IPXManagerClass::Send_Named_Message(void *, int, int, wchar_t const *) (?)
int IPXManagerClass::Send_Named_Message(void const * buf, int buflen, int ack_req, WideChar const * name)
{
	DynamicVectorClass<NodeNameType *> const & nodes = NodeNameType::Array; // 0xA8DA74
	if (nodes.Count != 0 && Platform_Wcsicmp(nodes.Items[0]->Name, name) == 0) { // 0x7DD0F8
		return 0; // this computer's own player
	}
	for (int i = 1; i < nodes.Count; ++i) {
		if (Platform_Wcsicmp(nodes.Items[i]->Name, name) != 0) {
			continue;
		}
		unsigned short const port = SessionClass::Instance.Ports[i]; // 0xA8E2B2
		IPXAddressClass address;
		std::memcpy(&address, nodes.Items[i]->Address, sizeof(address)); // +0x28, twelve bytes
		if (IPXStatus == 0 || Listening == 0) {
			return 0;
		}
		if (ack_req != 0 && address.IsBroadcast()) {
			ack_req = 0;
		}
		int const sent = GlobalChannel->Send_Packet(buf, buflen, &address, ack_req, port, 0);
		if (sent == 0) {
			++SendOverflows;
		}
		return sent;
	}
	return 0;
}

// gamemd 0x541370 IPXManagerClass::Get_Global_Message(void *, int *, IPXAddressClass *, unsigned short *) (?)
int IPXManagerClass::Get_Global_Message(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid)
{
	if (IPXStatus != 0 && Listening != 0) {
		return GlobalChannel->Get_Packet(buf, buflen, address, productid); // its slot 13
	}
	return 0;
}

// gamemd 0x5413B0 IPXManagerClass::Get_Global_Message(int, void *, int *, IPXAddressClass *, unsigned short *, int *) (?)
int IPXManagerClass::Get_Global_Message(int index, void * buf, int * buflen, IPXAddressClass * address,
	unsigned short * productid, int * id)
{
	if (IPXStatus != 0 && Listening != 0) {
		return GlobalChannel->Get_Packet(index, buf, buflen, address, productid, id); // its slot 14
	}
	return 0;
}

// gamemd 0x5413F0 IPXManagerClass::Mark_Global_Read(int) (?)
void IPXManagerClass::Mark_Global_Read(int index)
{
	if (IPXStatus != 0 && Listening != 0) {
		GlobalChannel->Mark_Read(index); // its slot 15
	}
}

// gamemd 0x541410 IPXManagerClass::Send_Second_Message(void *, int, bool) (?)
int IPXManagerClass::Send_Second_Message(void const * buf, int buflen, bool ack_req)
{
	if (IPXStatus == 0 || Listening == 0 || IPXGlobalConn2 == nullptr) { // +0x4C
		return 0;
	}
	int const sent = IPXGlobalConn2->Send_Packet(buf, buflen, &IPXGlobalConn2->Address, ack_req ? 1 : 0, 0, 0);
	if (sent == 0) {
		++SendOverflows;
	}
	return sent;
}

// gamemd 0x541480 IPXManagerClass::Get_Second_Message(void *, int *, IPXAddressClass *, unsigned short *) (?)
int IPXManagerClass::Get_Second_Message(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid)
{
	if (IPXStatus != 0 && Listening != 0) {
		return IPXGlobalConn2->Get_Packet(buf, buflen, address, productid); // its slot 13
	}
	return 0;
}

// gamemd 0x5414C0 IPXManagerClass::Send_Private_Message(void *, int, int, int) (?)
int IPXManagerClass::Send_Private_Message(void const * buf, int buflen, int ack_req, int id)
{
	if (IPXStatus == 0 || Listening == 0 || NumConnections == 0) {
		return 0;
	}
	if (id == -1) {
		if (SessionClass::Instance.GameMode == 4 && Game::Network::UseRouteServer) { // 0xA8B238, 0xA8DBA0
			CommBufferClass const * queue = MulticastConnection->Queue;
			if (queue->SendQueued < queue->MaxSend) {
				return MulticastConnection->Send_Packet(buf, buflen, ack_req, 0xFF); // its slot 2
			}
		} else {
			bool full = false;
			for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
				if (Connection[i]->Queue->SendQueued == Connection[i]->Queue->MaxSend) {
					full = true;
					break;
				}
			}
			if (!full) {
				for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
					Connection[i]->Send_Packet(buf, buflen, ack_req, 0);
				}
				return 1;
			}
		}
	} else {
		int const index = Connection_Index(id); // slot 6
		if (index != -1 && Connection[index]->Queue->SendQueued != Connection[index]->Queue->MaxSend) {
			Connection[index]->Send_Packet(buf, buflen, ack_req, 0);
			return 1;
		}
	}
	++SendOverflows; // +0xA0
	return 0;
}

// gamemd 0x5415F0 IPXManagerClass::Get_Private_Message(void *, int *, int *) (?)
int IPXManagerClass::Get_Private_Message(void * buf, int * buflen, int * id)
{
	if (IPXStatus == 0 || Listening == 0 || NumConnections == 0) {
		return 0;
	}
	if (NumConnections <= static_cast<int>(CurConnection)) {
		CurConnection = 0;
	}
	for (int tried = 0; tried < NumConnections; ++tried) {
		// The turn's slot read unchecked (FIX IPXConnectionSlots: within
		// the seven).
		IPXConnClass * connection = Connection[In_Slots(static_cast<int>(CurConnection)) ? CurConnection : 0];
		int const got = connection->Get_Packet(buf, buflen); // its slot 4
		int const sender = connection->ID;
		++CurConnection;
		if (NumConnections <= static_cast<int>(CurConnection)) {
			CurConnection = 0;
		}
		if (got != 0) {
			*id = sender;
			return 1;
		}
	}
	return 0;
}

// gamemd 0x542280 IPXManagerClass::Set_Connection_Address(int, IPXAddressClass *) (?)
void IPXManagerClass::Set_Connection_Address(int id, IPXAddressClass const * address)
{
	int const index = Connection_Index(id); // slot 6
	if (index != -1 && index < NumConnections) {
		Connection[index]->Address = *address; // +0x4C, twelve bytes
	}
}

// gamemd 0x5424A0 IPXManagerClass::Connection_Response(int) (?)
unsigned IPXManagerClass::Connection_Response(int index)
{
	// Unchecked in the executable (FIX IPXConnectionSlots: 0 outside the
	// seven slots or for an empty one).
	if constexpr (Fixes::Enabled) {
		if (index < 0 || index >= 7 || Connection[index] == nullptr) {
			return 0;
		}
	}
	return Connection[index]->Queue->AverageResponse(); // 0x48BA80
}

// gamemd 0x542520 IPXManagerClass::Update_Stats() (?)
void IPXManagerClass::Update_Stats()
{
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
		IPXConnClass * connection = Connection[i];
		// HouseClass::Array's item at the ID (0xA8022C), read unchecked in
		// the executable.
		int const house = connection->ID;
		HouseClass * owner = (house >= 0 && house < HouseClass::ArrayCount) ? HouseClass::ArrayItems[house] : nullptr;
		if (owner == nullptr || owner == HouseClass::CurrentPlayer) { // 0xA83D4C
			continue;
		}
		SessionClass::MPStatsType & stats = SessionClass::Instance.MPStats[i]; // 0xA8B574 + i * 0x68
		if (stats.Name[0] == 0) {
			WideToCharString(stats.Name, connection->Name, -1); // 0x735090
			stats.Address = connection->Address;
		}
		int const maxTrip = static_cast<int>(connection->Queue->MaxResponse() * 1000u) / 60; // signed (imul)
		if (stats.MaxRoundTrip <= maxTrip) {
			stats.MaxRoundTrip = maxTrip;
		}
		int const avgTrip = static_cast<int>(connection->Queue->AverageResponse() * 1000u / 60u); // unsigned (mul)
		if (stats.MaxAvgRoundTrip < avgTrip) {
			stats.MaxAvgRoundTrip = avgTrip;
		}
		stats.Resends = connection->Resends;        // +0x08
		stats.Lost = connection->Lost;              // +0x0C
		stats.PercentLost = connection->PercentLost; // +0x10
	}
}

// gamemd 0x542EC0 IPXManagerClass::Reset_Response_Time(bool) (?)
void IPXManagerClass::Reset_Response_Time(bool reset)
{
	for (int i = 0; i < NumConnections && In_Slots(i); ++i) {
		Connection[i]->Queue->Reset_Response_Time(reset); // 0x48BAA0
	}
	if (GlobalChannel != nullptr) {
		GlobalChannel->Queue->Reset_Response_Time(true);
	}
	if (IPXGlobalConn2 != nullptr) {
		IPXGlobalConn2->Queue->Reset_Response_Time(true);
	}
	if (MulticastConnection != nullptr) {
		MulticastConnection->Queue->Reset_Response_Time(true);
	}
}

// gamemd 0x542FE0 IPXManagerClass::Configure_Queue(int, int, int, int, int, int) (?)
void IPXManagerClass::Configure_Queue(int index, int value44, int value48, int value4C, int value50, int value54)
{
	if (index == -1) {
		GlobalChannel->Queue->Configure(value44, value48, value4C, value50, value54); // 0x48BAD0
		return;
	}
	// The slot read unchecked by index (FIX IPXConnectionSlots: within the
	// seven); an empty one is passed over.
	if (In_Slots(index) && Connection[index] != nullptr) {
		Connection[index]->Queue->Configure(value44, value48, value4C, value50, value54);
	}
}

// gamemd 0x543040 IPXManagerClass::Idle() (?)
void IPXManagerClass::Idle()
{
}

// gamemd 0x5424C0 IPXManagerClass::Global_Response_Time() (?)
unsigned IPXManagerClass::Global_Response_Time()
{
	if (GlobalChannel != nullptr) { // +0x48
		return GlobalChannel->Queue->AverageResponse(); // 0x48BA80
	}
	return 0;
}

// gamemd 0x5424E0 IPXManagerClass::Global2_Response_Time() (?)
unsigned IPXManagerClass::Global2_Response_Time()
{
	if (IPXGlobalConn2 != nullptr) { // +0x4C
		return IPXGlobalConn2->Queue->AverageResponse(); // 0x48BA80
	}
	return 0;
}

// gamemd 0x542500 IPXManagerClass::Multicast_Response_Time() (?)
unsigned IPXManagerClass::Multicast_Response_Time()
{
	if (MulticastConnection != nullptr) { // +0x50
		return MulticastConnection->Queue->AverageResponse(); // 0x48BA80
	}
	return 0;
}

// gamemd 0x543080 IPXManagerClass::Global_Route_Off() (?)
void IPXManagerClass::Global_Route_Off()
{
	if (GlobalChannel != nullptr) {
		GlobalChannel->unknown_C8 = false; // +0xC8
	}
}

// gamemd 0x543090 IPXManagerClass::Global_Route_On() (?)
void IPXManagerClass::Global_Route_On()
{
	if (GlobalChannel != nullptr) {
		GlobalChannel->unknown_C8 = true;
	}
}

// gamemd 0x543050 IPXManagerClass::Set_Second_Address(IPXAddressClass *) (?)
void IPXManagerClass::Set_Second_Address(IPXAddressClass const * address)
{
	if (IPXGlobalConn2 != nullptr) { // +0x4C
		IPXGlobalConn2->Address = *address; // +0x4C of the connection, three words
	}
}

// gamemd 0x542FC0 IPXManagerClass::Clear_Global_Translation(int) (?)
void IPXManagerClass::Clear_Global_Translation(int value)
{
	if (GlobalChannel != nullptr) {
		GlobalChannel->Clear_Translation(value); // 0x5402B0
	}
}

// gamemd 0x5430A0 IPXManagerClass::Discard_Global_Sends_To(IPXAddressClass const *, unsigned short) (?)
void IPXManagerClass::Discard_Global_Sends_To(IPXAddressClass const * address, unsigned short port)
{
	if (GlobalChannel != nullptr) { // +0x48
		GlobalChannel->Discard_Sends_To(address, port); // its slot 16, the answer dropped
	}
}

// gamemd 0x540C50 IPXManagerClass::Get_IPX_Status() (?)
unsigned char IPXManagerClass::Get_IPX_Status()
{
	return IPXStatus; // +0x04
}

// gamemd 0x5422C0 IPXManagerClass::Get_Bad_Connection() (?)
int IPXManagerClass::Get_Bad_Connection()
{
	return BadConnection; // +0xA8
}

// gamemd 0x5410C0 IPXManagerClass::Set_Connection_Info(int, int, wchar_t const *) (?)
void IPXManagerClass::Set_Connection_Info(int index, int id, WideChar const * name)
{
	if constexpr (Fixes::Enabled) {
		// FIX IPXConnectionInfoNegative: the executable compares the index
		// only with the count (signed), so a negative one writes through
		// the word before Connection; this ignores it.
		if (index < 0) {
			return;
		}
	}
	if (index < NumConnections) { // +0x44
		IPXConnClass * const connection = Connection[index]; // +0x28
		connection->ID = id; // +0x64
		// wcscpy (0x7CA489) into the 40 units of +0x68, unbounded.
		WideChar * to = connection->Name;
		while ((*to++ = *name++) != 0) {
		}
	}
}

// gamemd 0x5430C0 IPXManagerClass::Discard_Old_Global(unsigned) (?)
void IPXManagerClass::Discard_Old_Global(unsigned age)
{
	if (GlobalChannel != nullptr) {
		GlobalChannel->Discard_Old_Receives(age); // its slot 17
	}
}

// gamemd 0x55CF10 Disconnect_Gracefully() (?)
void Disconnect_Gracefully()
{
	// "Disconnect Gracefully" (0x82A044) goes to 0x4068E0, which prints
	// nothing.
	SessionClass const & session = SessionClass::Instance; // 0xA8B238
	if (session.GameMode != 4 || WinsockInterfaceClass::Instance == nullptr // 0x887628
		|| !Game::Network::UseRouteServer) { // 0xA8DBA0
		return;
	}
	if (IPXManagerClass::Instance.IPXGlobalConn2 != nullptr) { // 0xA8EA0C (+0x4C)
		OwnerTalkClass & owner = OwnerTalkClass::Instance; // 0xB052D0
		owner.Send_Shutdown(); // 0x664530
		// A countdown of 0x1E0 ticks on the system clock (its start never -1
		// in practice; the arithmetic of CDTimerClass in line).
		int const start = static_cast<int>(SystemTimer::GetTime()); // 0x6C8C40
		int left = 0x1E0;
		for (;;) {
			if (start != -1) {
				int const elapsed = static_cast<int>(SystemTimer::GetTime()) - start;
				if (elapsed >= 0x1E0) {
					break;
				}
				left = 0x1E0 - elapsed;
			}
			if (left == 0) {
				break;
			}
			Game::CallBack(); // 0x48D080
			if (owner.Wait_For_Router(10, false)) { // 0x664610
				break;
			}
		}
	}
	MPGameModeClass * const mode = session.MPGameMode; // 0xA8B23C
	if (mode == nullptr || !mode->vt_entry_08()) { // slot 2
		NetQueue::Send_Port_Unreachable(); // 0x6523A0
	}
}
