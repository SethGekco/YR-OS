#pragma once

#include "core/basicstructures.h"
#include "ipx/connectionclass.h"
#include "ipx/ipxaddressclass.h"

// The connection to one other player (YRpp IPXConnClass, the type of
// IPXManagerClass::Connection; vtable 0x7EC0CC, 11 slots; 0xB8 bytes).
// Its packets go out through the game's WinsockInterfaceClass (slot 10),
// over the route server in an Internet game that uses one. Names are
// chosen by behavior unless YRpp gives them.
class IPXConnClass : public ConnectionClass
{
public:
	// The configuration the static Configure keeps (?): the values the
	// manager hands over before it opens the socket (see Configure).
	static unsigned short ConfiguredSocket;  // 0xAA0568  (?) the socket number Open_Socket listens on
	static int ConfiguredValue548;           // 0xAA0548  (?) the rest are kept and not read by anything converted
	static int ConfiguredValue55C;           // 0xAA055C
	static int ConfiguredValue578;           // 0xAA0578
	static int ConfiguredValue530;           // 0xAA0530
	static int ConfiguredValue508;           // 0xAA0508
	static int ConfiguredValue56C;           // 0xAA056C
	static int Configured;                   // 0xAA05A4  set by Configure
	static int SocketOpened;                 // 0xAA05A8  (?) the interface's Open_Socket answer (a byte)
	static int Listening;                    // 0xAA05AC  (?) set when the interface listens
	static int & NetCard;                    // 0xA8EBB4  (?) the network card Open_Socket hands the interface: GameOptionsClass::Instance.NetCard (+0x54) by its address

	// Not in the executable: an empty connection, for tests.
	IPXConnClass() = default;

	// ConnectionClass's (with RetryDelta 2, no retry limit and a Timeout
	// of 60), then the address (`address` copied when given, else the
	// broadcast address), `id` and the name (wcscpy; more than 39
	// characters are cut here, where the executable writes past Name).
	// The address's node is kept in Node.
	IPXConnClass(int numsend, int numreceive, int maxlen, unsigned short magicnum, IPXAddressClass const * address,
		int id, WideChar const * name, int extralen);

	// The deleting destructor is 0x53F850 (slot 0): ConnectionClass's.
	~IPXConnClass() override;

	// (?) Keeps the socket number (it arrives in CX) and six more values
	// (EDX, then the stack) and sets Configured. A __fastcall static.
	static void Configure(unsigned short socket, int value548, int value55C, int value578, int value530,
		int value508, int value56C);

	// (?) The interface (WinsockInterfaceClass::Instance) is given the
	// network card (slot 20, NetCard) and opens the socket (slot 15):
	// when it did, it starts listening (slot 7); when that works Listening
	// is set and 1 answered, else the sockets are closed (slot 1). 0 when
	// it did not. Static.
	static int Open_Socket();

	// (?) The interface stops listening (slot 8, when there is one);
	// Listening is cleared. Answers 1. Static.
	static int Close_Socket();

	// (?) Open_Socket's first half for `socket` (a __fastcall with the
	// socket in CX): the interface (read unchecked) takes the network card
	// (slot 20, NetCard) and opens the socket (slot 15); SocketOpened is
	// the byte answered. No listening. Named by behavior.
	static void Open_Socket(unsigned short socket);

	// (?) The interface's sockets closed (slot 1, the interface read
	// unchecked); SocketOpened cleared. Named by behavior.
	static void Close_Sockets();

	// (?) `buflen` bytes of `buf` broadcast (the interface's slot 4, not
	// through the alternate socket). Answers 1. A __fastcall static; the
	// executable reaches through a null interface, nothing is sent here.
	static int Broadcast(void const * buf, int buflen);

	// Slot 9: Send_To this connection's Address (no network override, no
	// port).
	int Send(void const * buf, int buflen, void const * extrabuf, int extralen, bool alternate,
		unsigned short port) override;

	// (?) Slot 10: `buflen` bytes of the packet `buf` (its header
	// included) sent to `address` (with the network number at `network`
	// when given) through the interface's WriteTo (slot 3), the header's
	// bytes +0x08 and +0x0C set on the way. In an Internet game over the
	// route server (and not through the alternate socket) the packet goes
	// to the route server instead, its Forward byte the player's channel
	// (0 unknown: nothing sent, 0 answered). In an Internet game without
	// it, a player's packet goes to the port SessionClass::Port_Of_House
	// gives, the multicast connection's to 0xA8DBBC. 1 otherwise. Named
	// by behavior.
	virtual int Send_To(void * buf, int buflen, IPXAddressClass const * address, void const * network, bool alternate,
		unsigned short port);

	IPXAddressClass Address;   // +0x4C  the other end's address
	unsigned char Node[6] = {}; // +0x58  (?) Address's node, kept by the constructor
	int unknown_60 = 0;        // +0x60  (the constructor: 0)
	int ID = 0;                // +0x64  the house index of the player at the other end
	WideChar Name[40] = {};    // +0x68  the player's name, to +0xB8
};

// (?) The route server of an Internet game (Game::Network::UseRouteServer).
// Named by behavior.
namespace RouteServer {
extern IPXAddressClass Address;  // 0xA8DBA4  where routed packets go
extern int Port;                 // 0x841F3C  (?) its port (1237 in the executable's data)
extern int OwnPort;              // 0xA8DBBC  (?) the port a packet goes to when this computer is not the route server
} // namespace RouteServer
