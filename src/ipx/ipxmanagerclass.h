#pragma once

#include "core/basicstructures.h"

#include <cstdint>

class ConnectionClass;
class IPXAddressClass;
class IPXConnClass;
class IPXGlobalConnClass;

// The game's network connections (YRpp IPXManagerClass; vtable 0x7EC16C,
// 25 slots; 0xAC bytes). Layout and field names from YRpp (its leading
// underscores dropped); the fields after Global1RetryTimeout are not
// declared. The constructor (0x5408F0, run on Instance by the static
// initializer 0x4E80A0) is not converted: the fields start empty here.
// The class is not polymorphic here (VTablePlaceholder): its slot
// functions are plain members, called directly where the executable calls
// through the table (one table, no class derives from it). The loops over
// Connection look at no more than its seven slots (deliberate: the
// executable reads on past them while NumConnections says so).
class IPXManagerClass
{
public:
	// The game's one manager (YRpp IPXManagerClass::Instance, an object).
	static IPXManagerClass Instance; // 0xA8E9C0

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
};
