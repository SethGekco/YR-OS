#pragma once

#include "runtime/vectorclass.h"

#include <cstdint>

// The network interface over Windows sockets (YRpp WinsockInterfaceClass;
// vtable 0x7F79BC, 23 slots; 0x3F2FC bytes): three queues of packet
// buffers (in, out, the alternate out), each served from 128 buffers of
// its own before the heap, and two sockets. UDPInterfaceClass and
// IPXInterfaceClass derive from it (not declared). Every slot is declared.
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

	// The three queues empty (growing by 10), the sockets none (-1), not
	// set up, the class's own buffers free (the alternate out buffers
	// marked alternate, Bool1), the counts and the in and out positions 0
	// (the alternate out position is not set: 0 here), MaxPacketSize
	// 0x240.
	WinsockInterfaceClass();

	// Slot 0 (0x7B2780; with the flag the object is freed as well): while
	// the sockets are set up (WinsockInitialised) this class's
	// StopListening (slot 8, called directly), Close_Sockets (slot 1) and
	// WSACleanup run and WinsockInitialised is cleared; then the three
	// queues' storage is let go (VectorClass's destructor, inline).
	virtual ~WinsockInterfaceClass();

	// (?) Slot 1: each socket that is open (not -1) is closed and becomes
	// -1. Named by behavior.
	virtual void Close_Sockets();

	// Slot 2: the oldest packet of InBuffers taken out: its data into
	// `buffer`, `*buflen` its length; up to `*addresslen` (at most 16) bytes
	// of its header (the sender's address) into `address`, `*addresslen`
	// that count; `*port` its source port. One of the class's own buffers
	// is free again, one from the heap freed. Answers the length; 0 when
	// none is queued. The input manager is checked first
	// (InputManagerClass::Check). Named by behavior.
	virtual int Read(void * buffer, int * buflen, void * address, int * addresslen, unsigned short * port);

	// (?) Slot 3: `buflen` bytes of `buffer` queued for sending to
	// `address` (`addresslen` bytes kept as the buffer's header) and
	// `port`, through the alternate socket when `alternate` (the buffer's
	// Bool2 `bool2`): its CRC built (slot 21), the buffer queued, the game's
	// window sent that socket's message (slot 14) with FD_WRITE (2), the
	// input manager checked. Named by behavior.
	virtual void WriteTo(void const * buffer, int buflen, void const * address, int addresslen, bool alternate,
		bool bool2, unsigned short port);

	// (?) Slot 4: WriteTo's work for a broadcast (no address; the buffer
	// marked IsBroadcast). Named by behavior.
	virtual void Broadcast(void const * buffer, int buflen, bool alternate);

	// Slot 5: every buffer queued in InBuffers is taken out from the front:
	// one of the class's own is no longer in use (one fewer counted), one
	// from the heap is freed; then none is counted in use and the next of
	// the class's own to hand out is the first.
	virtual void DiscardInBuffers();

	// Slot 6: DiscardInBuffers' work for OutBuffers, then for
	// AltOutBuffers.
	virtual void DiscardOutBuffers();

	// Slot 7: the game's window is to be sent the socket's message (slot
	// 14) on FD_READ and FD_WRITE (3) for each socket (WSAAsyncSelect);
	// false (with "Async select failed on primary/alternate socket" to the
	// compiled-out print and WSAGetLastError) when that fails.
	virtual bool StartListening();

	// Slot 8: with the game's window, each open socket's messages to it are
	// turned off (WSAAsyncSelect with message 0 and no events).
	virtual void StopListening();

	// (?) Slot 9: the socket's pending error (SO_ERROR) read and set to 0.
	// Named by behavior.
	virtual void Clear_Socket_Error(int socket);

	// (?) Slot 10: the socket's (-1: Socket) receive and send buffers set
	// to 0x20000 bytes each (SO_RCVBUF, SO_SNDBUF; the sizes from the
	// executable's data at 0x84DDA0 and 0x84DD9C). Answers 1. Named by
	// behavior.
	virtual int Set_Socket_Options(int socket);

	// (?) Slots 11, 12, 13, 16, 18 and 19: nothing in this class (the
	// stubs 0x7B1720, 0x7B1730, 0x7B2740, 0x7B2770, 0x7B1740 and 0x7B1750
	// answer as written); the protocol classes fill them
	// (UDPInterfaceClass: add a broadcast address, forget them all, the
	// protocol, the window procedure's share, the local addresses' count
	// and one of them). Named by slot.
	virtual void Slot_11(char const * address, unsigned short port);
	virtual void Slot_12();
	virtual int Slot_13();

	// (?) Slot 14: the window message a socket's events arrive as (-1:
	// Socket's); 0 in this class. Named by behavior.
	virtual unsigned Socket_Message(int socket);

	// (?) Slot 15: opens the socket `socket`; false in this class. Named by
	// behavior.
	virtual bool Open_Socket(unsigned short socket);

	// (?) Slot 16: see Slot_11.
	virtual int Slot_16(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam);

	// (?) Slot 17: the computer's host name into `name` (`length` bytes;
	// gethostname); false when that fails ("Error - WinsockInterface: Unable
	// to get host name", compiled out). Named by behavior.
	virtual bool Get_Host_Name(char * name, int length);

	// (?) Slots 18 and 19: see Slot_11.
	virtual int Slot_18();
	virtual unsigned char * Slot_19(int index);

	// Not game functions: the stubs under the integer arguments the wave
	// 16a tests call them with (tests/w16n_winsock_test.cpp); each does
	// what its slot does in this class. MERGE: drop them once that test
	// calls the typed slots.
	void Slot_11(int, int) {}
	int Slot_16(int, int, int, int) { return 1; }

	// (?) Slot 20: NetCard. Named by behavior.
	virtual void Set_Net_Card(int card);

	// (?) Slot 21: the buffer's CRC (+0x1C) worked out over its data, a
	// word at a time (the CRC step 0x64DE80), the last part word as well.
	// Named by behavior.
	virtual void Build_Packet_CRC(WinsockBufferType * buffer);

	// (?) Slot 22: whether the buffer's data (shorter than 640 bytes)
	// passes its CRC check: the steps of Build_Packet_CRC, run from 0,
	// must give the stored CRC ("Error in Winsock packet CRC" to the
	// compiled-out print otherwise). Named by behavior.
	virtual bool Passes_CRC_Check(WinsockBufferType * buffer);

	// (?) While set up: StopListening and Close_Sockets (through the
	// vtable), WSACleanup, no longer set up. Named by behavior.
	void Close();

	// (?) A free out buffer (of the alternate queue when `alternate`): one
	// of the class's own 128 from the next position on (null when all are
	// in use while fewer than 128 are counted), one from the heap
	// (operator new, Allocated) when all 128 are counted; Bool1 says
	// which queue, Bool2 cleared. Named by behavior.
	WinsockBufferType * Get_New_Out_Buffer(bool alternate);

	// (?) Get_New_Out_Buffer's work for the in buffers. Named by behavior.
	WinsockBufferType * Get_New_In_Buffer();

	// (?) A value of the interface code at 0xB780A0 (a __fastcall setter
	// with the value in ECX, and its getter); the receiving code reads it.
	// Named by behavior.
	static void Set_Unknown_B780A0(int value);
	static int Get_Unknown_B780A0();
	static int Unknown_B780A0; // 0xB780A0

	// Sets Windows sockets up, once: true at once when they already are
	// (WinsockInitialised). Otherwise, with Unknown_B780A0 above 0 a
	// message box "Warning - Packet Loss Simulation mode enabled" ("Note",
	// over the game window) is shown the first time (PacketLossWarned);
	// Socket becomes -1, the in and out queues are emptied (slots 5 and
	// 6) and WSAStartup is asked for version 1.1: false when it fails or
	// answers any version but exactly 1.1. MaxPacketSize is 0x222, or the
	// smallest frame size above 400 among the UDP and IPX protocols
	// EnumProtocols finds (sizes 0 and -1 left out; nothing taken when
	// the enumeration fails); WinsockInitialised is set; true. The
	// executable's progress prints are compiled out.
	bool Init();

	// (?) Init has shown the packet loss warning. Named by behavior.
	static bool PacketLossWarned; // 0xB7809C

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
