#pragma once

#include <cstdint>

class ConnectionClass;
class IPXConnClass;
class IPXGlobalConnClass;

// The game's network connections (YRpp IPXManagerClass; vtable 0x7EC16C,
// 25 slots; 0xAC bytes). Layout and field names from YRpp (its leading
// underscores dropped); the fields after Timeout are not declared. The
// constructor (0x5408F0, run on Instance by the static initializer
// 0x4E80A0) is not converted: the fields start empty here.
class IPXManagerClass
{
public:
	// The game's one manager (YRpp IPXManagerClass::Instance, an object).
	static IPXManagerClass Instance; // 0xA8E9C0

	// The longest average response time (CommBufferClass::AverageResponse,
	// unsigned) among the NumConnections connections and the multicast
	// connection when there is one; 0 without any.
	unsigned ResponseTime();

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
};
