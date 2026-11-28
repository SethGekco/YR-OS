#pragma once

#include "ipx/ipxaddressclass.h"
#include "runtime/vectorclass.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>

// The network interface over UDP (YRpp UDPInterfaceClass; vtable 0x7F7A6C,
// 31 slots; 0x3F5CC bytes): the primary socket (the base class's Socket)
// on the game port, the alternate socket that talks to the route server
// process on this computer, up to eight spare sockets bound to other
// ports, the broadcast addresses LAN packets go to, this computer's own
// addresses (whose echoed broadcasts are ignored) and up to sixteen
// addresses marked unreachable. Field names from YRpp; the slots past the
// base class's 23 (23 to 30) are named by behavior but OpenSocket (YRpp's
// name). The progress prints of every method are compiled out.
class UDPInterfaceClass : public WinsockInterfaceClass
{
public:
	// The four ports of the executable's data: the game's (0x841F30, 1234),
	// the one alternate packets to other computers are sent to on this one
	// (0x841F34, 1235), the alternate socket's own (0x841F38, 1236) and
	// the route server process's (0x841F3C, 1237, RouteServer::Port).
	static int const GamePort = 1234;
	static int const AlternateTargetPort = 1235;
	static int const AlternatePort = 1236;

	// (?) The address packets from this computer's route server process
	// (127.0.0.1) are taken to come from, and that packets to its internet
	// address are sent to that process instead (the twelve bytes at
	// 0xA8DBB0, after RouteServer::Address; nothing in the converted code
	// sets it). Named by behavior; MERGE with the route server globals.
	static IPXAddressClass LoopbackAddress; // 0xA8DBB0

	// (?) Set the first time a received packet fails its CRC check. Named
	// by behavior.
	static bool MalformedPacketSeen; // 0xB78124

	// The base class's constructor (0x7B19C0), then both address lists
	// empty (growing by 10), Port 0, no spare sockets, no address marked,
	// the selected spare socket none (-1). The arrays YRpp names are not
	// set (zero here).
	UDPInterfaceClass();

	// Slot 0 (0x7B4170; with the flag the object is freed as well): every
	// broadcast address and every local address freed and taken off its
	// list, then Close (StopListening and Close_Sockets through the
	// vtable, WSACleanup) and the two lists' storage let go; the base
	// class's destructor follows.
	~UDPInterfaceClass() override;

	// Slot 3: a packet to the broadcast address (IPXAddressClass::
	// IsBroadcast of `address`, when given) goes to every broadcast address
	// (Broadcast, through the vtable, with `buffer`, `buflen` and
	// `alternate`); any other is the base class's WriteTo.
	void WriteTo(void const * buffer, int buflen, void const * address, int addresslen, bool alternate, bool bool2,
		unsigned short port) override;

	// Slot 4: for each broadcast address, a new out buffer (of the
	// alternate queue when `alternate`; Get_New_Out_Buffer) gets the data
	// and its length, is marked broadcast, its header zeroed but for the
	// address (+0x04) and its port the address's (+0x1A); its CRC is built
	// (slot 21), it is queued (AddItem: lost when the queue is full and
	// may not grow) and the window is sent the socket's message (slot 14)
	// with FD_WRITE (wParam 0, lParam 2), then the message pump runs.
	void Broadcast(void const * buffer, int buflen, bool alternate) override;

	// Slot 7: the base class's StartListening (called directly); when it
	// succeeds every spare socket's reads and writes (3) go to the window
	// as the primary socket's message (slot 14 with -1): false at the first
	// that fails. Then the message pump runs and the answer is true, also
	// when the base class's StartListening failed (quirk kept).
	bool StartListening() override;

	// Slot 8: the base class's StopListening (called directly), then every
	// spare socket closed (slot 28).
	void StopListening() override;

	// (?) Slot 11: `address` ("a.b.c.d", parsed with sscanf) added to the
	// broadcast addresses with `port` (the game port when 0), the port
	// stored before the address is offered to the list (AddItem, so a
	// list that is full and may not grow keeps the port and drops the
	// address). Named by behavior.
	void Slot_11(char const * address, unsigned short port) override;

	// (?) Slot 12: every broadcast address freed and taken off the list.
	// Named by behavior.
	void Slot_12() override;

	// (?) Slot 13: 2, the protocol of this interface (the value
	// IPXAddressClass::Protocol takes for UDP). Named by behavior.
	int Slot_13() override;

	// (?) Slot 14: the window message `socket`'s events arrive as: 0x474
	// for the primary socket (and -1), 0x475 for the alternate one, 0 for
	// any other. Named by behavior.
	unsigned Socket_Message(int socket) override;

	// (?) Slot 15: opens the sockets (`socket` is not read). Unless set up
	// already, the interface is set up (slot 25); false when that fails.
	// The primary socket is opened on the game port (slot 23, its answer
	// not read); this computer's addresses are looked up (gethostname,
	// gethostbyname) and replace LocalAddresses; the alternate socket is
	// opened, bound to port 1236 on every interface (false, every socket
	// closed through slot 1, when that fails), lingers no more (SO_LINGER
	// 0) and gets the socket options (Set_Socket_Options, directly); true.
	// A failed gethostname looks up the uninitialized buffer as it is, and
	// a failed gethostbyname reads h_addr_list through the null host (a
	// fault), as the executable does (see FIX UDPHostNameUnset and
	// UDPNoHostEntry).
	bool Open_Socket(unsigned short socket) override;

	// (?) Slot 16: the window procedure's share for the socket messages.
	// 0x474 is a primary socket's message (`wParam` the socket: the
	// primary one, or a spare one that matches), 0x475 the alternate
	// socket's; any other message answers 1. For those the low word of
	// `lParam` is the event, the high word an error: FD_READ (1) reads one
	// packet, FD_WRITE (2) sends the oldest queued one; 0 is answered.
	// An error clears the socket's error (slot 9). A read packet (recvfrom
	// into ReceiveBuffer: the CRC word, then the data) is dropped when it
	// came from one of this computer's own addresses (not on the alternate
	// socket and not over a route server), when the simulated loss
	// (Get_Unknown_B780A0, a percentage) draws it, or when it fails its CRC
	// check (MalformedPacketSeen set); otherwise it goes into InBuffers
	// with the sender's address and port (LoopbackAddress and port 0 for
	// 127.0.0.1). A sent packet goes to its header's address and port (the
	// game port when 0); on the alternate socket anything not for
	// 127.0.0.1 goes to 127.0.0.1 port 1235 instead, and on the primary
	// socket a packet for LoopbackAddress's internet address goes to the
	// route server process (127.0.0.1 port 1237) when there are no nodes
	// or the first node is LoopbackAddress. A packet to an address marked
	// unreachable, or one sendto refused with WSAEWOULDBLOCK, is dropped
	// unsent; any other failure clears the socket's error and keeps it
	// queued. A spare socket that is selected (Socket) and open sends
	// whatever is written. Named by behavior.
	int Slot_16(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) override;

	// (?) Slot 18: how many local addresses there are. Named by behavior.
	int Slot_18() override;

	// (?) Slot 19: the local address `index` (four bytes), read unchecked.
	// Named by behavior.
	unsigned char * Slot_19(int index) override;

	// Slot 23 (YRpp's name): the primary socket (re)opened: an open one is
	// closed first. A UDP socket (AF_INET, SOCK_DGRAM); false when none is
	// made. Port becomes `port`, and the socket is bound to it (the game
	// port when 0, Port then 0) on every interface: false, every socket
	// closed (slot 1), when that fails. Then it lingers no more (SO_LINGER
	// 0) and gets the socket options (Set_Socket_Options(-1), directly);
	// true.
	virtual bool OpenSocket(int port);

	// (?) Slot 24: Port. Named by behavior.
	virtual unsigned short Get_Port();

	// (?) Slot 25: the base class's Init; when it succeeds no spare socket
	// is counted. Named by behavior.
	virtual bool Initialise();

	// (?) Slot 26: a spare socket opened and bound to `port` (on every
	// interface): false for port 0, for a port that has one already, when
	// no socket is made, and when binding fails (that socket closed); else
	// it is added and gets the socket options; true. A ninth is written
	// past the eight slots, as the executable does (see FIX
	// UDPSpareSocketBound). Named by behavior.
	virtual bool Open_Spare_Socket(unsigned short port);

	// (?) Slot 27: the spare socket bound to `port` (not 0) closed and
	// taken off the list (the later ones move down); Socket becomes -1 when
	// it was that one. Named by behavior.
	virtual void Close_Spare_Socket(unsigned short port);

	// (?) Slot 28: every spare socket's messages turned off
	// (WSAAsyncSelect with no message) and the socket closed; none left,
	// Socket -1. Named by behavior.
	virtual void Close_Spare_Sockets();

	// (?) Slot 29: Socket becomes the spare socket bound to `port`; -1 for
	// port 0, the game port, or a port with none. Named by behavior.
	virtual void Select_Spare_Socket(unsigned short port);

	// (?) Slot 30: the internet address at `address` with `port` marked
	// unreachable, once; nothing when sixteen are marked. Named by
	// behavior.
	virtual void Mark_Unreachable(unsigned const * address, unsigned short port);

	// (?) Whether the address at `address` with `port` is not marked
	// unreachable. Named by behavior.
	bool Is_Reachable(unsigned const * address, unsigned short port) const;

	std::int16_t Port = 0;                               // +0x3F2FC
	int SpareSockets[8] = {};                            // +0x3F300
	std::int16_t SpareSocketPorts[8] = {};               // +0x3F320
	int NextSpareSocket = 0;                             // +0x3F330  the number of spare sockets
	// YRpp's name; it hides the base class's Socket (+0x3F06C), the
	// primary socket, which this class's code names
	// WinsockInterfaceClass::Socket.
	int Socket = -1;                                     // +0x3F334  the spare socket selected for sending, -1 for none
	DynamicVectorClass<unsigned char *> BroadcastAddresses; // +0x3F338  four bytes each
	std::int16_t words3F350[256] = {};                   // +0x3F350  YRpp's name: each broadcast address's port
	DynamicVectorClass<unsigned char *> LocalAddresses;  // +0x3F550  four bytes each
	int NextAddressPort = 0;                             // +0x3F568  the number of addresses marked
	int Addresses[16] = {};                              // +0x3F56C  the addresses marked unreachable
	std::int16_t Ports[16] = {};                         // +0x3F5AC  their ports
};
