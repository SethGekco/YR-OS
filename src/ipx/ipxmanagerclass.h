#pragma once

#include "core/basicstructures.h"
#include "ipx/connmanclass.h"

#include <cstdint>

class ConnectionClass;
class IPXAddressClass;
class IPXConnClass;
class IPXGlobalConnClass;

// The game's network connections (YRpp IPXManagerClass; vtable 0x7EC16C,
// 25 slots; 0xAC bytes; derived from ConnManClass). Layout and field names
// from YRpp (its leading underscores dropped). The class is not
// polymorphic here (VTablePlaceholder): its slot functions are plain
// members, called directly where the executable calls through the table
// (one table, no class derives from it). The loops over Connection run
// while NumConnections says so, reading on past its seven slots, as in
// the executable (FIX IPXConnectionSlots: no more than the seven).
class IPXManagerClass : public ConnManClass
{
public:
	// The game's one manager (YRpp IPXManagerClass::Instance, an object).
	// The static initializer 0x4E80A0 (the lower range's) runs the
	// six-argument constructor on it with 0x1C7, 0x22E, 0xA0, 0x20, 0x8813
	// and 0xAA04 (which starts Windows sockets once to set IPXStatus), as
	// here. At exit the destructor runs on it (0x4E80E0), as here.
	static IPXManagerClass Instance; // 0xA8E9C0

	// Every field empty (not a game function).
	IPXManagerClass() = default;

	// Whether the network can be used at all, kept in IPXStatus: the
	// interface in WinsockInterfaceClass::Instance (when there is one) is
	// deleted, an IPXInterfaceClass made there and asked to Init; IPXStatus
	// is its answer, then it is deleted and Instance left null. Then the
	// sizes (`glb_maxlen` also Ext_MaxPacketLen, `pvt_num_packets` also
	// Ext_MaxPackets), ProductID, Socket (`socket` with its bytes
	// swapped), no connections, not listening, RetryDelta 2, MaxRetries -1,
	// Timeout 60, BadConnection -1. Global1* and unknown_70 are not set.
	IPXManagerClass(int glb_maxlen, int pvt_maxlen, int glb_num_packets, int pvt_num_packets,
		unsigned short socket, unsigned short product_id);

	// Stops listening when Listening (IPXConnClass::Close_Socket), then
	// deletes the global channel, the second global connection, the
	// multicast connection and the NumConnections connections (each
	// through its slot 0 when there is one; on past the seven slots as
	// NumConnections says, FIX IPXConnectionSlots stopping there), every
	// pointer nulled and NumConnections 0.
	~IPXManagerClass();

	// (?) Sets the network up for a game (the name from the executable's
	// log text "IPXManagerClass::Init"): the interface's in and out queues
	// emptied (its slots 5 and 6, when there is one); in an Internet game
	// (GameMode 4) IPXStatus is set, otherwise 0 is answered without it
	// and listening stops (Close_Socket) when Listening. The channels and
	// connections go as in the destructor; the global channel (GlobalChannel:
	// Glb_NumPackets to send, twice that to receive, Glb_MaxPacketLen,
	// ProductID, magic 0x1236) and the second global connection
	// (IPXGlobalConn2: the Ext_ sizes, magic 0xCDEF) are made new, Init
	// (slot 1) and given the manager's timing; 0 when one could not be
	// made. IPXConnClass::Configure keeps Socket, ConnectionNum and five
	// of the undeclared words. 0 without an interface; outside an Internet
	// game the socket is opened (IPXConnClass::Open_Socket), 0 when it
	// could not be. Then Listening is set and 1 answered.
	int Init();

	// (?) A connection to the player `id` named `name` at `address` (the
	// Pvt_ sizes, ProductID as the magic number) in the next slot, Init
	// (slot 1) and given the manager's timing; NumConnections one more.
	// 0 without IPXStatus, with seven connections or when it could not be
	// made. The name is the original C&C one.
	int Create_Connection(int id, WideChar const * name, IPXAddressClass const * address);

	// (?) The multicast connection made (any old one is not deleted): the
	// Pvt_ sizes, ProductID, the first node's address (NodeNameType::Array
	// item 0, read without a check), ID -1, the name "Multicast", Init
	// (slot 1) and the manager's timing. 0 without IPXStatus or when it
	// could not be made. Named by behavior.
	int Create_Multicast_Connection();

	// (?) Service's forwarding of packets in an Internet game over the
	// route server while the route server process runs here
	// (OwnerTalkClass::Instance.RouterProcess). The header's words +0x08
	// (an internet address) and +0x0C (a port) say where a packet is to
	// go: one naming the route server's port (RouteServer::Port) is passed
	// on to the route server process at 127.0.0.1 (a static address: the
	// network number 0, the node 7F 00 00 01 00 00) on that port, the
	// sender's internet address (the first four node bytes of `from`) and
	// `port` written into the header first; one naming another port (not
	// 0) is passed on to that address and port, both cleared in the header
	// first, unless they are this computer's own (the first node's address,
	// read without a check, and SessionClass::Ports[0]) or the address is
	// 0. Both go through the interface's WriteTo (slot 3: `buf`, the
	// twelve-byte address, not the alternate socket, Bool2 set): true.
	// False when nothing was forwarded. A static (no object); `header` and
	// `buf` are the same packet in Service's calls.
	static bool Forward_Packet(void * header, void const * buf, int buflen, IPXAddressClass const * from,
		unsigned short port);

	// The network served (YRpp IPXManagerClass::Service). With a Windows
	// sockets interface (WinsockInterfaceClass::Instance) every packet
	// waiting there is read (its Read, slot 2: 0x400 bytes, the sender's
	// address and port) and handed on by the magic number in its first
	// two bytes:
	// - the global channel's: forwarded when Forward_Packet says so, else
	//   to the global channel (its slot 12, with the sender's address and
	//   port); refused, ReceiveOverflows one more and the reading stops.
	//   Then in an Internet game over a router (SessionClass::UseRouter)
	//   a packet from a computer and port no node has (the node's address
	//   on the same computer, its SessionClass::Ports entry the port) is a
	//   port translated by a NAT box: from a packet of 0x3F bytes or more
	//   that is no acknowledgement and whose event (the word at +0x10) is
	//   0x27, 0x29 or 0x0D, the sender's name (the 20 bytes at +0x14) finds
	//   the node (by name without regard to case) whose port or computer
	//   changed: its Ports entry, OwnerTalkClass's port, the global
	//   channel's sends to the old ports dropped (Discard_Sends_To, slot
	//   16), the node's address, OwnerTalkClass's address, its player row's
	//   address and the connection of that name's address are set to the
	//   sender's address with the new port. Outside the lobby
	//   (SessionClass::InLobby), with connections and the node's house the
	//   host's (SessionClass::Am_I_Master), the router moved there as well:
	//   the multicast connection's address, SessionClass::RouterAddress,
	//   RouteServer::Address and the low half of RouteServer::OwnPort;
	// - the second global connection's: over the route server only, to it
	//   (slot 12, port 0); refused, ReceiveOverflows one more and the
	//   reading stops;
	// - ProductID: forwarded when Forward_Packet says so; over the route
	//   server a packet for everyone (Forward byte 0xFF) goes to the
	//   multicast connection when it is an acknowledgement, else to the
	//   first connection; otherwise to the first connection whose channel
	//   (OwnerTalkClass::GetChannel of its ID) is the Forward byte (over the
	//   route server) or whose address is the sender's (not). Refused by a
	//   connection: ReceiveOverflows one more and the reading stops after
	//   this packet. A packet no connection takes, in an Internet game past
	//   its eighth frame, without the route server and with the scenario
	//   loaded, that is an event packet (code 1) of event 0x19 (+0x0E)
	//   gives the node of the house at +0x10 (among the nodes after the
	//   first) and that house's connection the sender's address. Over the
	//   route server, a packet from another address than the multicast
	//   connection's moves the router (the node on the multicast
	//   connection's computer whose house is the host's: its address, the
	//   multicast connection's, RouterAddress, RouteServer::Address and
	//   OwnerTalkClass's address become the sender's).
	// Then the global channel is served (its Service, slot 5; failing,
	// its Discard_Bad_Sends, slot 6); over the route server the second
	// global connection likewise, OwnerTalkClass::Instance.Service unless
	// the session is choosing its host (SessionClass::ChoosingHost), and
	// the multicast connection; then each connection: one failing sets
	// BadConnection to its ID. BadConnection is -1 when nothing failed.
	// The answer: 1 when nothing failed, else 0 (EAX, the flag kept on the
	// stack; answering since wave 22b).
	int Service();

	// The longest average response time (CommBufferClass::AverageResponse,
	// unsigned) among the NumConnections connections and the multicast
	// connection when there is one; 0 without any.
	unsigned ResponseTime();

	// Sets the manager's timing (RetryDelta, MaxRetries, Timeout), with
	// `global` the global channel's as well (SetGlobalTiming, through slot
	// 14, with the fields just set), then every connection's and the
	// multicast connection's (when there is one). YRpp declares a
	// ConnectionClass * answer; the executable leaves none (EAX holds the
	// null multicast connection or MaxRetries). Slot 13.
	void SetTiming(int retrydelta, int maxretries, int timeout, bool global);

	// (?) Sets the global channel's timing (when there is one). Slot 14,
	// named by behavior.
	void SetGlobalTiming(int retrydelta, int maxretries, int timeout);

	// (?) Keeps the global channel's timing in Global1RetryDelta,
	// Global1Timing and Global1RetryTimeout (when there is one). Slot 16,
	// named by behavior.
	void SaveGlobalTiming();

	// (?) Gives the global channel back the timing SaveGlobalTiming kept
	// (when there is one). Slot 17, named by behavior.
	void RestoreGlobalTiming();

	// (?) Sets the timing of the second global connection (IPXGlobalConn2)
	// and of the multicast connection, each when there is one. Slot 18,
	// named by behavior.
	void SetSecondaryTiming(int retrydelta, int maxretries, int timeout);

	// (?) NumConnections. Slot 4, named by behavior.
	int Num_Connections();

	// (?) The ID of the connection in slot `index`, -1 for an index outside
	// 0 .. NumConnections - 1. Slot 5, named by behavior.
	int Connection_ID(int index);

	// (?) The name of the first connection whose ID is `id`; null when none
	// is. Named by behavior.
	WideChar * Connection_Name(int id);

	// (?) The address of the first connection whose ID is `id`; null when
	// none is. Named by behavior.
	IPXAddressClass * Connection_Address(int id);

	// (?) The slot of the first connection whose ID is `id`, -1 when none
	// is. Slot 6, named by behavior.
	int Connection_Index(int id);

	// (?) Which channel `connection` is: its slot in Connection, else -4
	// for the multicast connection, -3 for the second global connection,
	// -2 for the global channel and -1 for anything else. Slot 19, named by
	// behavior.
	int Channel_Index(ConnectionClass const * connection);

	// (?) The global channel's queue counts (its CommBufferClass
	// SendQueued, ReceiveQueued); 0 unless IPXStatus and Listening are both
	// set. Slots 7 and 8, named by behavior.
	int Global_Num_Send();
	int Global_Num_Receive();

	// (?) The same for the second global connection (0 also without one).
	// Slots 20 and 21, named by behavior.
	int Second_Num_Send();
	int Second_Num_Receive();

	// (?) The queue count of the connection whose ID is `id`
	// (Connection_Index, through slot 6; 0 when none is), or for -1 the
	// largest among all the connections (0 when the largest is negative);
	// 0 unless IPXStatus and Listening are both set and there is a
	// connection. Slots 9 and 10, named by behavior.
	int Num_Send(int id);
	int Num_Receive(int id);

	// (?) Sets Socket to `socket` in network byte order (its two bytes
	// swapped). Named by behavior.
	void Set_Socket(int socket);

	// (?) The network half of the multiplayer debug text, on
	// DSurface::Composite in the scheme "Grey" (style 0x19), from y 402 in
	// steps of 10 at the left: the retry delta and the retry timeout (in
	// milliseconds), Game::Network::LatencyFudge, the frame-sync packets
	// per second (when the stopwatch has run a second or more; restarted
	// every 128th frame), and in an Internet game over the route server
	// the multicast connection's average response. Then a column per
	// connection, 100 pixels apart from x 100, in the house's colour
	// scheme, for every connection whose house exists and is not the
	// player's own (from y 302): the name, the average and longest
	// response (ms), the resends, the lost packets (a negative count shown
	// as 0), the percentage lost, the node's Time (0 without a node of
	// that house), the connection's Game::Network::PlayerFrames entry
	// negated, the two queue counts, the two "missed" counts, and over the
	// route server its Game::Network::ConnectionRouteResponse (ms). Named
	// by behavior.
	void DrawDebugInfo();

	// (?) Takes the connection whose ID is `id` out (deleting it through
	// its slot 0) and closes the slots up (the last slot keeps its old
	// pointer); CurConnection goes back to 0 when it is no longer below
	// NumConnections. 1 when one went; 0 without IPXStatus or connections.
	// YRpp's name.
	bool Delete_Connection(int id);

	// Sends an out-of-band global packet through the global channel (its
	// slot 11): to `address` (every global peer, broadcast, for null), with
	// an acknowledgement asked for when `ack_req` and the address is given
	// and not the broadcast address, to `port`, as packet `packet_id` (0:
	// the next). 0 without IPXStatus or Listening, or when it could not be
	// queued (SendOverflows one more). YRpp's name.
	int Send_Global_Message(void const * buf, int buflen, int ack_req = 0, IPXAddressClass const * address = nullptr,
		unsigned short port = 0, int packet_id = 0);

	// (?) Send_Global_Message's work for the player named `name` (compared
	// without regard to case, _wcsicmp): to that node's address and its
	// port (SessionClass::Ports). 0 when the name is the first node's
	// (this computer's player) or no other node has it. Named by behavior.
	int Send_Named_Message(void const * buf, int buflen, int ack_req, WideChar const * name);

	// (?) Send_Global_Message's work for the player of house `house`
	// (NodeNameType +0x6F, HouseIndex): to that node's address and its
	// port (SessionClass::Ports). 0 when the first node (this computer's
	// player) has it or no other node does. One that could not be queued
	// counts SendOverflows one more and logs "Send overflow %d". No caller
	// in the executable reaches it. Named by behavior.
	int Send_House_Message(void const * buf, int buflen, int ack_req, int house);

	// (?) Of every connection's first unacknowledged packet (in its send
	// queue, the first entry whose packet is not an acknowledgement, byte
	// 2 of the buffer 0, and not done, flag 2) the one sent first (the
	// least FirstTime, unsigned; a tie keeps the earlier connection): its
	// buffer, or null. NullModemClass::First_Unacknowledged's work over
	// the connections; the loop runs while NumConnections says so (FIX
	// IPXConnectionSlots stops at the seventh). No caller in the
	// executable reaches it. Named by behavior.
	char * First_Unacknowledged();

	// (?) The global channel's next packet (its slot 13); 0 without
	// IPXStatus or Listening. Named by behavior.
	int Get_Global_Message(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid);

	// (?) The global channel's packet at `index` (its slot 14), not marked
	// read; 0 without IPXStatus or Listening. Named by behavior.
	int Get_Global_Message(int index, void * buf, int * buflen, IPXAddressClass * address,
		unsigned short * productid, int * id);

	// (?) The global channel's Mark_Read (its slot 15), with IPXStatus
	// and Listening. Named by behavior.
	void Mark_Global_Read(int index);

	// (?) A packet through the second global connection to its own
	// Address (its slot 11, port and id 0); SendOverflows one more when
	// it could not be queued. 0 without IPXStatus, Listening or the
	// connection. Named by behavior.
	int Send_Second_Message(void const * buf, int buflen, bool ack_req);

	// (?) The second global connection's next packet (its slot 13; read
	// without a null check); 0 without IPXStatus or Listening. Named by
	// behavior.
	int Get_Second_Message(void * buf, int * buflen, IPXAddressClass * address, unsigned short * productid);

	// (?) Slot 2: a packet to the player whose ID is `id` (its connection's
	// Send_Packet), or for -1 to every player: in an Internet game over the
	// route server through the multicast connection (Forward 0xFF), else
	// through each connection; refused (SendOverflows one more, 0) when
	// a connection's send queue it needs is full. 0 without IPXStatus,
	// Listening or connections. Named by behavior.
	int Send_Private_Message(void const * buf, int buflen, int ack_req, int id);

	// (?) Slot 3: the next packet of the connections, taken in turn from
	// CurConnection on (one each call); `*id` the sender's ID. 0 when none
	// has one, without IPXStatus, Listening or connections. Named by
	// behavior.
	int Get_Private_Message(void * buf, int * buflen, int * id);

	// (?) Gives the connection whose ID is `id` the address `address`
	// (when there is one). Named by behavior.
	void Set_Connection_Address(int id, IPXAddressClass const * address);

	// (?) Slot 22: the average response time of the connection in slot
	// `index`. Named by behavior.
	unsigned Connection_Response(int index);

	// (?) Slot 23: the multiplayer statistics (SessionClass::MPStats) of
	// every connection whose house exists and is not the player's own:
	// its name and address the first time, the longest round trip and
	// average round trip (ms) the largest seen, the resends, lost packets
	// and loss percentage. Named by behavior.
	void Update_Stats();

	// (?) Slot 11: every connection's queue starts its response times over
	// (CommBufferClass::Reset_Response_Time with `reset`), the global,
	// second and multicast connections' from 0. Named by behavior.
	void Reset_Response_Time(bool reset);

	// (?) Slot 15: CommBufferClass::Configure of the queue of the
	// connection in slot `index` (when there is one), or for -1 of the
	// global channel's. Named by behavior.
	void Configure_Queue(int index, int value44, int value48, int value4C, int value50, int value54);

	// (?) Slot 24: does nothing. Named by behavior.
	void Idle();

	// (?) The global channel's average response time
	// (CommBufferClass::AverageResponse); 0 without one. Named by behavior.
	unsigned Global_Response_Time();

	// (?) As Global_Response_Time for the second global connection
	// (IPXGlobalConn2): its queue's average response time, 0 without one.
	// Named by behavior.
	unsigned Global2_Response_Time();

	// (?) The multicast connection's; 0 without one. Named by behavior.
	unsigned Multicast_Response_Time();

	// (?) The global channel's route flag (IPXGlobalConnClass::
	// unknown_C8) cleared, or set (when there is a global channel). Named
	// by behavior.
	void Global_Route_Off();
	void Global_Route_On();

	// (?) The second global connection's Address set to the twelve bytes
	// at `address` (when there is one). Named by behavior.
	void Set_Second_Address(IPXAddressClass const * address);

	// (?) The global channel's Clear_Translation with `value` (when there
	// is one). Named by behavior.
	void Clear_Global_Translation(int value);

	// (?) The global channel's Discard_Old_Receives (its slot 17) with
	// `age` (when there is one). Named by behavior.
	void Discard_Old_Global(unsigned age);

	// (?) The global channel's Discard_Sends_To (its slot 16) with
	// `address` and `port` (when there is one); its answer dropped. Named
	// by behavior.
	void Discard_Global_Sends_To(IPXAddressClass const * address, unsigned short port);

	// (?) IPXStatus (+0x04). Named by behavior.
	unsigned char Get_IPX_Status();

	// (?) BadConnection (+0xA8). Named by behavior.
	int Get_Bad_Connection();

	// (?) The connection at `index` (below NumConnections, the index not
	// checked below 0: FIX IPXConnectionInfoNegative) takes the house index
	// `id` and a copy of `name` (wcscpy into its 40 units, unbounded as in
	// the executable). Named by behavior.
	void Set_Connection_Info(int index, int id, WideChar const * name);

	void * VTablePlaceholder = nullptr;      // +0x00  0x7EC16C in the executable
	unsigned char IPXStatus = 0;             // +0x04
	unsigned char Listening = 0;             // +0x05
	unsigned Glb_MaxPacketLen = 0;           // +0x08
	int Glb_NumPackets = 0;                  // +0x0C
	unsigned Pvt_MaxPacketLen = 0;           // +0x10
	unsigned Pvt_NumPackets = 0;             // +0x14
	unsigned Ext_MaxPacketLen = 0;           // +0x18
	unsigned Ext_MaxPackets = 0;             // +0x1C
	std::uint16_t ProductID = 0;             // +0x20
	std::uint16_t Socket = 0;                // +0x22
	unsigned ConnectionNum = 0;              // +0x24
	IPXConnClass * Connection[7] = {};       // +0x28
	int NumConnections = 0;                  // +0x44
	IPXGlobalConnClass * GlobalChannel = nullptr;   // +0x48
	IPXGlobalConnClass * IPXGlobalConn2 = nullptr;  // +0x4C
	ConnectionClass * MulticastConnection = nullptr; // +0x50
	unsigned CurConnection = 0;              // +0x54
	unsigned RetryDelta = 0;                 // +0x58
	unsigned MaxRetries = 0;                 // +0x5C
	unsigned Timeout = 0;                    // +0x60
	int Global1RetryDelta = 0;               // +0x64  the global channel's RetryDelta, kept by SaveGlobalTiming
	int Global1Timing = 0;                   // +0x68  its MaxRetries
	int Global1RetryTimeout = 0;             // +0x6C  its Timeout
	int unknown_70[12] = {};                 // +0x70  (YRpp field_70 .. field_9C)
	int SendOverflows = 0;                   // +0xA0
	int ReceiveOverflows = 0;                // +0xA4
	int BadConnection = 0;                   // +0xA8
};

// (?) "Disconnect Gracefully" (0x55CF10): in an Internet game with a
// network interface over the route server, the route server told to shut
// down (OwnerTalkClass::Send_Shutdown) when the second global connection
// exists, then up to 480 system clock ticks of the game's callback until
// the router process has ended (OwnerTalkClass::Wait_For_Router(10,
// false)); then, unless the game mode's slot 2 answers true (no mode:
// sent), the port-unreachable packets sent (Send_Port_Unreachable).
// Nothing in any other game. Named after its debug text. Wave 22b.
void Disconnect_Gracefully();
