#pragma once

#include "runtime/vectorclass.h"

#include <cstdint>

// The network interface over Windows sockets (YRpp WinsockInterfaceClass;
// vtable 0x7F79BC, 23 slots; 0x3F2FC bytes): three queues of packet
// buffers (in, out, the alternate out), each served from 128 buffers of
// its own before the heap, and two sockets. UDPInterfaceClass and
// IPXInterfaceClass derive from it (not declared). Only the slots
// converted are declared; the constructors are not converted (the members
// start empty here, the sockets as none, -1).
class WinsockInterfaceClass
{
public:
	// One packet buffer, 0x2A0 bytes (YRpp WinsockBufferType; the RTTI
	// names it inside the class).
	struct WinsockBufferType
	{
		char Header[16] = {};     // +0x00
		int BufferLen = 0;        // +0x10
		bool IsBroadcast = false; // +0x14
		bool InUse = false;       // +0x15  one of the class's own 128, handed out
		bool Allocated = false;   // +0x16  from the heap (not one of the class's own)
		bool Bool1 = false;       // +0x17
		bool Bool2 = false;       // +0x18
		std::int16_t SrcPort = 0; // +0x1A
		int CRC = 0;              // +0x1C
		char Buffer[640] = {};    // +0x20
	};

	// The game's network interface (YRpp WinsockInterfaceClass::Instance);
	// null when there is none.
	static WinsockInterfaceClass * Instance; // 0x887628

	WinsockInterfaceClass() = default;

	// Slot 0 (0x7B2780; with the flag the object is freed as well): while
	// the sockets are set up (WinsockInitialised) this class's
	// StopListening (slot 8, called directly), Close_Sockets (slot 1) and
	// WSACleanup run and WinsockInitialised is cleared; then the three
	// queues' storage is let go (VectorClass's destructor, inline).
	virtual ~WinsockInterfaceClass();

	// (?) Slot 1: each socket that is open (not -1) is closed and becomes
	// -1. Named by behavior.
	virtual void Close_Sockets();

	// Slot 5: every buffer queued in InBuffers is taken out from the front:
	// one of the class's own is no longer in use (one fewer counted), one
	// from the heap is freed; then none is counted in use and the next of
	// the class's own to hand out is the first.
	virtual void DiscardInBuffers();

	// Slot 6: DiscardInBuffers' work for OutBuffers, then for
	// AltOutBuffers.
	virtual void DiscardOutBuffers();

	// Slot 8: with the game's window, each open socket's messages to it are
	// turned off (WSAAsyncSelect with message 0 and no events).
	virtual void StopListening();

	int MaxPacketSize = 0;                                    // +0x04
	DynamicVectorClass<WinsockBufferType *> InBuffers;        // +0x08
	DynamicVectorClass<WinsockBufferType *> OutBuffers;       // +0x20
	DynamicVectorClass<WinsockBufferType *> AltOutBuffers;    // +0x38
	WinsockBufferType StaticInBuffer[128];                    // +0x50
	WinsockBufferType StaticOutBuffer[128];                   // +0x15050
	WinsockBufferType StaticAltOutBuffer[128];                // +0x2A050
	int StaticInBufferPos = 0;                                // +0x3F050
	int StaticOutBufferPos = 0;                               // +0x3F054
	int StaticAltOutBufferPos = 0;                            // +0x3F058
	int StaticInBuffersInUse = 0;                             // +0x3F05C
	int StaticOutBuffersInUse = 0;                            // +0x3F060
	int StaticAltOutBuffersInUse = 0;                         // +0x3F064
	bool WinsockInitialised = false;                          // +0x3F068
	int Socket = -1;                                          // +0x3F06C
	int AlternateSocket = -1;                                 // +0x3F070
	char ReceiveBuffer[640] = {};                             // +0x3F074
	int field_3F2F4 = 0;                                      // +0x3F2F4
	int NetCard = 0;                                          // +0x3F2F8
};
