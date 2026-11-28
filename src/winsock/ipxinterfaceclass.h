#pragma once

#include "platform/winsock.h"
#include "winsock/winsockinterfaceclass.h"

#include <cstdint>

// The network interface over IPX (the ledger's IPXInterfaceClass; vtable
// 0x7F794C, 23 slots; 0x3F310 bytes, the size its makers 0x52D9A0,
// 0x5408F0, 0x685670 and 0x685DC0 allocate). One socket (the base class's
// Socket) on the IPX socket number Open_Socket is given, bound to the net
// card's own address; no alternate socket. Packets carry the CRC word
// before the data, as over UDP. YRpp does not declare the class: the names
// of its fields and methods are by behavior. Slots 1 to 12 and 17 to 22
// are the base class's. The progress prints of every method are compiled
// out.
class IPXInterfaceClass : public WinsockInterfaceClass
{
public:
	// (?) Set the first time a received packet fails its CRC check. Named
	// by behavior.
	static bool MalformedPacketSeen; // 0xB7801C

	// The base class's constructor (0x7B19C0), then the network number,
	// the broadcast node and the local node all 0xFF bytes. SocketNumber is
	// not set (zero here).
	IPXInterfaceClass();

	// Slot 0 (0x7B1790; with the flag the object is freed as well): the
	// base class's destructor (0x7B1AB0); nothing of its own.
	~IPXInterfaceClass() override;

	// (?) Slot 13: 1, the protocol of this interface (the value
	// IPXAddressClass::Protocol takes for IPX). Named by behavior.
	int Slot_13() override;

	// (?) Slot 14: 0x473, the window message every socket's events arrive
	// as. Named by behavior.
	unsigned Socket_Message(int socket) override;

	// (?) Slot 15: the socket opened on the IPX socket number `socket`
	// (kept, SocketNumber). Windows sockets are set up first when they are
	// not (the base class's Init, directly; false when that fails); when
	// they are and the socket is open already the answer is false. An IPX
	// datagram socket (AF_IPX 6, SOCK_DGRAM, NSPROTO_IPX 1000): false when
	// none is made (closesocket is still called, on -1). The net card's
	// address (card NetCard; Get_Net_Card_Address) gives the address the
	// socket is bound to and LocalNode: false, the socket closed, when it is
	// not found; bind (with a length of 16) failing closes it as well. In
	// both cases the closed socket stays in Socket (quirk kept: a later
	// call finds it open and answers false). Then SO_BROADCAST is set, the
	// IPX packet type 4 (IPX_PTYPE) and its filter (IPX_FILTERPTYPE) (a
	// failure of these is only printed), the socket options
	// (Set_Socket_Options, directly); true. Named by behavior.
	bool Open_Socket(unsigned short socket) override;

	// (?) Slot 16: the window procedure's share for the socket message
	// 0x473 (`wParam` not read); any other message answers 1, these 0. The
	// low word of `lParam` is the event, the high word an error, which
	// clears the socket's error (slot 9). FD_READ (1) reads one packet
	// (recvfrom into ReceiveBuffer: the CRC word, then the data): nothing
	// waiting (WSAEWOULDBLOCK) or nothing read does nothing, another
	// failure clears the error; a packet from this computer (NetworkNumber
	// and LocalNode) is dropped, as is one the simulated loss
	// (Get_Unknown_B780A0, a percentage) draws or one that fails its CRC
	// check (MalformedPacketSeen set); otherwise it goes into InBuffers
	// with its sender's network number and node (IPXAddressClass::Set).
	// FD_WRITE (2) sends every queued out packet, oldest first, to its
	// header's address (a broadcast one to NetworkNumber and BroadcastNode)
	// on SocketNumber; a failure but WSAEWOULDBLOCK clears the error and
	// stops with the packet still queued, a packet refused with
	// WSAEWOULDBLOCK is dropped unsent (quirk kept). As over UDP, with no
	// free in buffer the packet is written through null and fewer than four
	// bytes copy past 4 GB (faults; see FIX IPXReadNoBuffer and
	// IPXReadShortPacket). Named by behavior.
	int Slot_16(void * window, unsigned message, std::uintptr_t wParam, std::intptr_t lParam) override;

	// (?) The address of net card `card` into `address` (its network
	// number at +2 and node at +6; this->NetworkNumber takes the network
	// number too), read through a scratch IPX socket bound to any address:
	// 0 when that socket is not made or bound (closed again), when the
	// card count can be read (IPX_MAX_ADAPTER_NUM, skipped on Windows 95)
	// and `card` is not below it (quirk kept: the scratch socket is left
	// open), or when the card's address cannot be read (IPX_ADDRESS); 1
	// with the scratch socket closed. Named by behavior.
	int Get_Net_Card_Address(int card, Platform::WinsockIpxAddress * address);

	// (?) The address of net card `card` as text ("nn nn nn nn : nn nn nn
	// nn nn nn", the network number, then the node) into `text`, when
	// sockets are set up, the address is found and the text is shorter than
	// `length`; answers Get_Net_Card_Address's answer (0 when sockets are
	// not set up, also when the text did not fit). Named by behavior.
	int Get_Net_Card_Address_String(int card, char * text, int length);

	unsigned char NetworkNumber[4] = {}; // +0x3F2FC  the net card's network number once read, 0xFF bytes before
	unsigned char BroadcastNode[6] = {}; // +0x3F300  0xFF bytes: the node of a broadcast
	unsigned char LocalNode[6] = {};     // +0x3F306  the net card's node once the socket is open, 0xFF bytes before
	int SocketNumber = 0;                // +0x3F30C  the IPX socket number (host order) Open_Socket was given
};
